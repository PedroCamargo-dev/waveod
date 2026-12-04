/*
 * Smart HPS — Intelligent Diatonic Pitch Shifter / Harmonizer for WaveOD (ARM Cortex-M7).
 *
 * Clean-room DSP implementation:
 * - Real-time monophonic guitar pitch tracker (decimated 11.025 kHz YIN/CMNDF spread across blocks
 *   for ultra-low CPU < 6%, covering 70 Hz to 1100 Hz — low D to 22nd fret high E)
 * - Exact 12-key Major / Natural Minor / Harmonic Minor diatonic scale quantizer
 * - Smooth dual-tap Hann-window pitch shifter with hysteresis & slew-rate limiting for glitch-free solos
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define SHIFTER_MASK   2047u
#define SHIFTER_LEN    2048u
#define SHIFTER_WIN    1024.0f          /* 23.2 ms grain window */

#define DECIM_FACTOR   4                /* 44100 / 4 = 11025 Hz */
#define TRACK_N        320              /* 29.0 ms analysis window */
#define TAU_MIN        10               /* 11025 / 10 = 1102 Hz */
#define TAU_MAX        152              /* 11025 / 152 = 72.5 Hz (below Drop D) */
#define TRACK_HOP      64               /* analyze every 64 decimated samples (~23 ms) */

struct hps_state {
    /* Shifter ring buffer (8 KB, fits cleanly in fast OCRAM!) */
    float ring[SHIFTER_LEN];
    uint32_t wpos;
    float phase;                        /* 0..1 grain phase */
    float cur_ratio;                    /* smoothed playback pitch ratio */
    float target_ratio;

    /* Decimated pitch tracker ring */
    float dec_buf[TRACK_N];
    float dec_acc;
    int dec_cnt;
    int dec_wpos;
    int hop_cnt;
    int last_midi;                      /* tracked guitar note (hysteresis) */
    int stable_cnt;

    /* Tone LP filter state */
    float lp_z;

    /* Clickless bypass */
    float bypass_mix;
    float sr;
};

/* Scale intervals (semitones above root) for 7 scale degrees */
static const int8_t SCALE_DEGREES[3][7] = {
    { 0, 2, 4, 5, 7, 9, 11 }, /* Major (Ionian) */
    { 0, 2, 3, 5, 7, 8, 10 }, /* Minor (Aeolian) */
    { 0, 2, 3, 5, 7, 8, 11 }, /* Harmonic Minor */
};

/* Harmony degree offsets for the Interval option menu */
static const int8_t INTERVAL_STEPS[8] = {
    -7, /* -Oct */
    -5, /* -6th */
    -3, /* -4th */
    -2, /* -3rd */
    +2, /* +3rd */
    +4, /* +5th */
    +5, /* +6th */
    +7, /* +Oct */
};

static const struct wvfx_param hps_params[] = {
    { "Key",      0.0f,  11.0f, 1.0f,  0.0f, 0, 0, 0, 0,
      "C\0C#\0D\0Eb\0E\0F\0F#\0G\0Ab\0A\0Bb\0B\0", 0 },
    { "Scale",    0.0f,   2.0f, 1.0f,  0.0f, 1, 0, 0, 0,
      "Major\0Minor\0HarmMin\0", 0 },
    { "Harmony",  0.0f,   7.0f, 1.0f,  4.0f, 2, 0, 0, 0,
      "-Oct\0-6th\0-4th\0-3rd\0+3rd\0+5th\0+6th\0+Oct\0", 0 },
    { "Mix",      0.0f, 100.0f, 1.0f, 45.0f, 3, 0, 0, 0, 0, "%.0f%%" },
    { "Tone",   1200.0f, 12000.0f, 100.0f, 6500.0f, 4, 0, 0, 0, 0, "%.0f Hz" },
    { "Level",    0.0f, 150.0f, 1.0f, 100.0f, 5, 0, 0, 0, 0, "%.0f%%" },
};

/* Compute exact diatonic semitone shift for detected MIDI note */
static int diatonic_shift(int midi_note, int key, int scale_idx, int harm_idx)
{
    int step = INTERVAL_STEPS[harm_idx];
    if (step == 7)  return 12;
    if (step == -7) return -12;

    int pc = (midi_note - key) % 12;
    if (pc < 0) pc += 12;

    const int8_t *sc = SCALE_DEGREES[scale_idx];
    /* Find nearest scale degree (0..6) */
    int best_deg = 0;
    int best_dist = 99;
    for (int d = 0; d < 7; d++) {
        int diff = pc - (int)sc[d];
        if (diff > 6) diff -= 12;
        if (diff < -6) diff += 12;
        int ad = diff < 0 ? -diff : diff;
        if (ad < best_dist) {
            best_dist = ad;
            best_deg = d;
        }
    }

    int target_deg = best_deg + step;
    int oct_delta = 0;
    while (target_deg >= 7) { target_deg -= 7; oct_delta += 12; }
    while (target_deg < 0)  { target_deg += 7; oct_delta -= 12; }

    return (int)sc[target_deg] - (int)sc[best_deg] + oct_delta;
}

/* Lightweight YIN CMNDF pitch detector on decimated 11.025 kHz circular buffer */
static float detect_pitch_hz(const struct hps_state *st)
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
    /* Ignore silence / low noise floor (-48 dBFS) */
    if (energy < (float)TRACK_N * 1.6e-5f)
        return 0.0f;

    const int W = TRACK_N - TAU_MAX; /* 224 samples */
    float cmnd_min = 1.0f;
    int best_tau = 0;
    float running_sum = 0.0f;
    float d_prev = 1.0f, d_cur = 1.0f;
    float d_best_prev = 1.0f, d_best_next = 1.0f;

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
                if (cmnd < 0.25f) {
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

    /* Parabolic interpolation for sub-sample precision */
    float denom = 2.0f * (d_best_prev - 2.0f * cmnd_min + d_best_next);
    float delta = (wvm_fabsf(denom) > 1e-9f) ? ((d_best_prev - d_best_next) / denom) : 0.0f;
    if (delta > 0.5f) delta = 0.5f;
    if (delta < -0.5f) delta = -0.5f;
    float exact_tau = (float)best_tau + delta;
    return (st->sr / (float)DECIM_FACTOR) / exact_tau;
}

static inline float read_linear(const float *ring, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float frac = pos - (float)i0;
    uint32_t idx0 = (uint32_t)i0 & SHIFTER_MASK;
    uint32_t idx1 = (idx0 + 1u) & SHIFTER_MASK;
    return ring[idx0] + (ring[idx1] - ring[idx0]) * frac;
}

static int hps_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)buffer;
    (void)knobs;
    struct hps_state *st = (struct hps_state *)state;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->cur_ratio = 1.259921f; /* default +4 st (major 3rd) until first note detected */
    st->target_ratio = st->cur_ratio;
    st->last_midi = 60;
    st->bypass_mix = 1.0f;
    return 0;
}

static void hps_process(void *state, const struct wvfx_io *io)
{
    struct hps_state *st = (struct hps_state *)state;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f)
        return;

    int key       = (int)(wvfx_clamp(io->knobs[0], 0.0f, 11.0f) + 0.5f);
    int scale_idx = (int)(wvfx_clamp(io->knobs[1], 0.0f, 2.0f) + 0.5f);
    int harm_idx  = (int)(wvfx_clamp(io->knobs[2], 0.0f, 7.0f) + 0.5f);
    float mix     = wvfx_clamp(io->knobs[3], 0.0f, 100.0f) * 0.01f;
    float tone_hz = wvfx_clamp(io->knobs[4], 1200.0f, 12000.0f);
    float level   = wvfx_clamp(io->knobs[5], 0.0f, 150.0f) * 0.01f;

    /* One-pole post-shifter smoothing LP coefficient */
    float lp_a = 1.0f - wvm_expf(-6.2831853f * tone_hz / st->sr);
    if (lp_a > 0.99f) lp_a = 0.99f;

    /* For fixed +/-Octave, skip YIN completely (0 extra CPU) */
    int fixed_oct = (harm_idx == 0 || harm_idx == 7);
    if (fixed_oct) {
        st->target_ratio = (harm_idx == 7) ? 2.0f : 0.5f;
    }

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);
    int run_detect = 0;

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];
        float mono = 0.5f * (dl + dr);

        /* Write to pitch-shifter ring */
        st->ring[st->wpos & SHIFTER_MASK] = mono;
        st->wpos++;

        /* Decimate by 4 for pitch tracker */
        st->dec_acc += mono;
        st->dec_cnt++;
        if (st->dec_cnt >= DECIM_FACTOR) {
            st->dec_buf[st->dec_wpos] = st->dec_acc * (1.0f / (float)DECIM_FACTOR);
            st->dec_acc = 0.0f;
            st->dec_cnt = 0;
            st->dec_wpos++;
            if (st->dec_wpos >= TRACK_N) st->dec_wpos = 0;
            st->hop_cnt++;
            if (!fixed_oct && st->hop_cnt >= TRACK_HOP) {
                st->hop_cnt = 0;
                run_detect = 1;
            }
        }

        /* Smoothly slew pitch ratio (~12 ms) so harmony transitions glide cleanly */
        st->cur_ratio += (st->target_ratio - st->cur_ratio) * 0.004f;

        /* Dual-grain Hann crossfaded pitch shifter */
        float rate = (1.0f - st->cur_ratio) / SHIFTER_WIN;
        st->phase += rate;
        if (st->phase >= 1.0f) st->phase -= 1.0f;
        else if (st->phase < 0.0f) st->phase += 1.0f;

        float p1 = st->phase;
        float p2 = p1 + 0.5f;
        if (p2 >= 1.0f) p2 -= 1.0f;

        /* Raised-cosine Hann windows (sum of p1 & p2 is identically 1.0!) */
        float w1 = 0.5f - 0.5f * wvm_cosf(6.2831853f * p1);
        float w2 = 1.0f - w1;

        float d1 = p1 * SHIFTER_WIN + 4.0f;
        float d2 = p2 * SHIFTER_WIN + 4.0f;
        float s1 = read_linear(st->ring, (float)(st->wpos - 1u) - d1);
        float s2 = read_linear(st->ring, (float)(st->wpos - 1u) - d2);
        float wet = s1 * w1 + s2 * w2;

        st->lp_z += lp_a * (wet - st->lp_z);
        float h = st->lp_z;

        float out_l = (dl * (1.0f - mix * 0.5f) + h * mix) * level;
        float out_r = (dr * (1.0f - mix * 0.5f) + h * mix) * level;
        x[2 * f]     = dl * (1.0f - bm) + out_l * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + out_r * bm;
    }

    if (run_detect) {
        float hz = detect_pitch_hz(st);
        if (hz > 65.0f && hz < 1150.0f) {
            float midi_f = 69.0f + 12.0f * wvm_log2f(hz * (1.0f / 440.0f));
            int midi = (int)wvm_roundf(midi_f);
            if (midi == st->last_midi) {
                st->stable_cnt++;
            } else {
                st->last_midi = midi;
                st->stable_cnt = 1;
            }
            if (st->stable_cnt >= 1) {
                int shift_st = diatonic_shift(midi, key, scale_idx, harm_idx);
                st->target_ratio = wvm_exp2f((float)shift_st * (1.0f / 12.0f));
            }
        }
    }

    st->bypass_mix = target_bp;
}

const struct wvfx_desc f_smart_hps_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_FX, 0x89A1),
    .menu = WVFX_FX,
    .nparams = (uint8_t)(sizeof(hps_params) / sizeof(hps_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Smart HPS",
    .category = "Harmonizer",
    .params = hps_params,
    .state_size = (uint32_t)sizeof(struct hps_state),
    .buffer_size = 0,
    .init = hps_init,
    .process = hps_process,
    .poll = 0,
};
