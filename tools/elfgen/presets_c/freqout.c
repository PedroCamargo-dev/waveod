/*
 * FreqOut Feedback — Natural Harmonic Feedback Creator (DigiTech FreqOut inspired)
 * Clean-room bare-metal ARM Cortex-M7 WaveOD .elf module.
 *
 * Tracks the sustained guitar note using lightweight decimated YIN pitch detection,
 * then organically swells in a tube-warm harmonic overtone oscillator (Sub, 1st, 2nd, 3rd, 5th, Nat Hi)
 * controlled by Onset time and Gain — real controlled amp feedback at any volume or on headphones!
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define DECIM_FACTOR 4
#define TRACK_N      320
#define TAU_MIN      10
#define TAU_MAX      152
#define TRACK_HOP    64

struct freqout_state {
    float dec_buf[TRACK_N];
    float dec_acc;
    int dec_cnt;
    int dec_wpos;
    int hop_cnt;

    float tracked_hz;
    float osc_hz;
    float osc_phase;
    float vib_phase;
    float fb_env;           /* 0..1 organic feedback bloom */
    float sig_env;
    float hold_sec;         /* how long current note has been held steadily */
    int locked;

    float bypass_mix;
    float sr;
};

static const struct wvfx_param freqout_params[] = {
    { "Type",   0.0f,    5.0f,   1.0f,   2.0f, 0, 0, 0, 0,
      "Sub\01st\02nd\03rd\05th\0Nat Hi\0", 0 },
    { "Onset", 50.0f, 2000.0f,  25.0f, 450.0f, 1, 0, 0, 0, 0, "%.0f ms" },
    { "Gain",   0.0f,  100.0f,   1.0f,  68.0f, 2, 0, 0, 0, 0, "%.0f%%" },
    { "Dry",    0.0f,    1.0f,   1.0f,   1.0f, 3, 0, 0, 0, "Mute\0On\0", 0 },
    { "Tone", 1200.0f, 9000.0f, 100.0f, 4500.0f, 4, 0, 0, 0, 0, "%.0f Hz" },
};

static float detect_hz(const struct freqout_state *st)
{
    float win[TRACK_N];
    int rp = st->dec_wpos;
    float energy = 0.0f;
    for (int i = 0; i < TRACK_N; i++) {
        float v = st->dec_buf[rp];
        win[i] = v;
        energy += v * v;
        rp++;
        if (rp >= TRACK_N) rp = 0;
    }
    if (energy < (float)TRACK_N * 2.0e-5f)
        return 0.0f;

    const int W = TRACK_N - TAU_MAX;
    float cmnd_min = 1.0f;
    int best_tau = 0;
    float running_sum = 0.0f;
    float d_prev = 1.0f, d_best_prev = 1.0f, d_best_next = 1.0f;

    for (int tau = 1; tau <= TAU_MAX; tau++) {
        float diff = 0.0f;
        for (int j = 0; j < W; j++) {
            float e = win[j] - win[j + tau];
            diff += e * e;
        }
        running_sum += diff;
        float cmnd = (running_sum > 1e-12f) ? (diff * (float)tau / running_sum) : 1.0f;

        if (tau >= TAU_MIN) {
            if (best_tau == 0) {
                if (cmnd < 0.24f) {
                    cmnd_min = cmnd;
                    best_tau = tau;
                    d_best_prev = d_prev;
                }
            } else {
                if (cmnd < cmnd_min) {
                    cmnd_min = cmnd;
                    best_tau = tau;
                    d_best_prev = d_prev;
                } else {
                    d_best_next = cmnd;
                    break;
                }
            }
        }
        d_prev = cmnd;
    }
    if (best_tau <= 0)
        return 0.0f;

    float denom = 2.0f * (d_best_prev - 2.0f * cmnd_min + d_best_next);
    float delta = (wvm_fabsf(denom) > 1e-9f) ? ((d_best_prev - d_best_next) / denom) : 0.0f;
    if (delta > 0.5f) delta = 0.5f;
    if (delta < -0.5f) delta = -0.5f;
    return (st->sr / (float)DECIM_FACTOR) / ((float)best_tau + delta);
}

static float harmonic_mult(int type, float f0)
{
    switch (type) {
    case 0: return 0.5f;                    /* Sub (-1 Oct) */
    case 1: return 1.0f;                    /* 1st (Fundamental) */
    case 2: return 2.0f;                    /* 2nd (+1 Oct) */
    case 3: return 3.0f;                    /* 3rd (+Oct+5th screaming harmonic) */
    case 4: return 4.0f;                    /* 5th / +2 Oct */
    default:                                /* Nat Hi: picks natural sweet-spot harmonic by pitch */
        return f0 < 220.0f ? 3.0f : (f0 < 450.0f ? 2.0f : 1.0f);
    }
}

static int freqout_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)buffer;
    (void)knobs;
    struct freqout_state *st = (struct freqout_state *)state;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->osc_hz = 440.0f;
    st->bypass_mix = 1.0f;
    return 0;
}

static void freqout_process(void *state, const struct wvfx_io *io)
{
    struct freqout_state *st = (struct freqout_state *)state;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f)
        return;

    int type      = (int)(wvfx_clamp(io->knobs[0], 0.0f, 5.0f) + 0.5f);
    float onset_s = wvfx_clamp(io->knobs[1], 50.0f, 2000.0f) * 0.001f;
    float gain    = wvfx_clamp(io->knobs[2], 0.0f, 100.0f) * 0.01f;
    int dry_on    = (int)(wvfx_clamp(io->knobs[3], 0.0f, 1.0f) + 0.5f);
    float tone_hz = wvfx_clamp(io->knobs[4], 1200.0f, 9000.0f);
    (void)tone_hz;

    float bloom_step = 1.0f / (onset_s * st->sr);
    float decay_step = 1.0f / (0.14f * st->sr);

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);
    int run_detect = 0;

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];
        float mono = 0.5f * (dl + dr);

        float am = wvm_fabsf(mono);
        st->sig_env += (am - st->sig_env) * (am > st->sig_env ? 0.02f : 0.0015f);

        st->dec_acc += mono;
        st->dec_cnt++;
        if (st->dec_cnt >= DECIM_FACTOR) {
            st->dec_buf[st->dec_wpos] = st->dec_acc * (1.0f / (float)DECIM_FACTOR);
            st->dec_acc = 0.0f;
            st->dec_cnt = 0;
            st->dec_wpos++;
            if (st->dec_wpos >= TRACK_N) st->dec_wpos = 0;
            st->hop_cnt++;
            if (st->hop_cnt >= TRACK_HOP) {
                st->hop_cnt = 0;
                run_detect = 1;
            }
        }

        int sustaining = st->locked && (st->sig_env > 0.006f);
        if (sustaining) {
            st->hold_sec += 1.0f / st->sr;
            if (st->hold_sec > onset_s * 0.15f) {
                st->fb_env += bloom_step;
                if (st->fb_env > 1.0f) st->fb_env = 1.0f;
            }
        } else {
            st->hold_sec = 0.0f;
            st->fb_env -= decay_step;
            if (st->fb_env < 0.0f) st->fb_env = 0.0f;
        }

        /* Smoothly glide oscillator frequency to harmonic target + subtle organic vibrato */
        float target_hz = st->tracked_hz * harmonic_mult(type, st->tracked_hz);
        if (target_hz > 2800.0f) target_hz *= 0.5f;
        if (target_hz > 50.0f) {
            st->osc_hz += (target_hz - st->osc_hz) * 0.004f;
        }

        st->vib_phase += 4.6f / st->sr;
        if (st->vib_phase >= 1.0f) st->vib_phase -= 1.0f;
        float vib = 1.0f + 0.0022f * wvm_sinf(6.2831853f * st->vib_phase);

        st->osc_phase += (st->osc_hz * vib) / st->sr;
        if (st->osc_phase >= 1.0f) st->osc_phase -= 1.0f;

        /* Warm tube-like harmonic feedback voice (sine + gentle 2nd/3rd saturation) */
        float s1 = wvm_sinf(6.2831853f * st->osc_phase);
        float fb_raw = wvm_tanhf(s1 * 1.45f + 0.12f * s1 * s1);
        float shaped = st->fb_env * st->fb_env; /* smooth musical S-bloom */
        float fb_amp = shaped * gain * (0.28f + 0.65f * wvfx_clamp(st->sig_env * 2.5f, 0.0f, 1.0f));
        float fb = fb_raw * fb_amp;

        float dry_g = dry_on ? 1.0f : 0.0f;
        float ol = dl * dry_g + fb;
        float or_ = dr * dry_g + fb;
        x[2 * f]     = dl * (1.0f - bm) + ol * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + or_ * bm;
    }

    if (run_detect) {
        float hz = detect_hz(st);
        if (hz > 68.0f && hz < 1100.0f) {
            /* If note jumped by > 1.5 semitones, restart onset bloom cleanly on the new note */
            if (st->locked && st->tracked_hz > 50.0f) {
                float ratio = hz / st->tracked_hz;
                if (ratio > 1.09f || ratio < 0.91f) {
                    st->fb_env *= 0.25f;
                    st->hold_sec = 0.0f;
                }
            }
            st->tracked_hz = hz;
            st->locked = 1;
        } else {
            st->locked = 0;
        }
    }

    st->bypass_mix = target_bp;
}

const struct wvfx_desc f_freqout_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_FX, 0x89B4),
    .menu = WVFX_FX,
    .nparams = (uint8_t)(sizeof(freqout_params) / sizeof(freqout_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "FreqOut Fdbk",
    .category = "Feedback",
    .params = freqout_params,
    .state_size = (uint32_t)sizeof(struct freqout_state),
    .buffer_size = 0,
    .init = freqout_init,
    .process = freqout_process,
    .poll = 0,
};
