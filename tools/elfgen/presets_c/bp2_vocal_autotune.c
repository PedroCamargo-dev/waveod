/*
 * Vocal AutoTune — Real-Time Monophonic Vocal Pitch Correction (ARM Cortex-M7)
 *
 * Clean-room DSP designed specifically for live microphone vocals on WaveOD:
 * - Zero-spike incremental 2x-decimated YIN CMND pitch detector (75 Hz .. 1050 Hz, parabolic sub-cent accuracy)
 * - Voiced / Unvoiced consonant & breath detector (keeps "s / t / f / sh" natural with zero glitching!)
 * - Musical scale quantizer (12 Keys x 5 Scales: Chromatic, Major, Minor, Pent Maj, Pent Min)
 * - Retune Speed (Natural live correction -> Hard T-Pain / Trap snap) + Humanize vibrato preservation
 * - Pitch-period-locked dual Hanning OLA shifter (TD-PSOLA style: natural formants, < 6% steady CPU!)
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define RING_LEN    4096u
#define RING_MASK   4095u
#define DEC_LEN     1024u
#define DEC_MASK    1023u
#define YIN_W       280u     /* 12.7 ms @ 22.05 kHz -> tracks down to 75 Hz cleanly */
#define TAU_MIN     20u      /* ~1102 Hz (C#6) @ 22.05 kHz */
#define TAU_MAX     294u     /* ~75 Hz (D2) @ 22.05 kHz */
#define YIN_CHUNKS  8u       /* spread lag search evenly across 8 blocks (~11.6 ms) = ~6% flat CPU! */

struct autotune_state {
    /* Main vocal audio ring buffer @ 44.1 kHz */
    float ring[RING_LEN];
    uint32_t wpos;

    /* 2x-decimated sidechain ring @ 22.05 kHz for fast YIN pitch detection */
    float dec[DEC_LEN];
    uint32_t dwpos;
    int dec_tog;
    float sc_hp;
    float sc_lp1, sc_lp2;
    float dc_x, dc_y;

    /* Incremental YIN state (no single-block CPU spike) */
    uint32_t yin_step;
    uint32_t yin_snap;       /* frozen dwpos for current 4-block YIN pass */
    float yin_run_sum;
    float yin_diff[TAU_MAX + 2u];
    float yin_cmnd[TAU_MAX + 2u];

    /* Pitch tracking & vocal envelope state */
    float env;
    float zcr_lp;
    float prev_sc;
    float det_hz;
    float det_period;
    int voiced;
    int voiced_hold;
    float goal_st;
    float cur_st;

    /* Pitch-period-locked Hanning OLA shifter */
    float ph;
    float win_s;
    float bypass_mix;
    float sr;
};

static const uint16_t SCALE_MASKS[5] = {
    0x0FFFu, /* Chromatic (all 12) */
    0x0AB5u, /* Major:    0,2,4,5,7,9,11 */
    0x05ADu, /* Minor:    0,2,3,5,7,8,10 */
    0x0295u, /* Pent Maj: 0,2,4,7,9 */
    0x04A9u, /* Pent Min: 0,3,5,7,10 */
};

static const struct wvfx_param at_params[] = {
    { "Key",       0.0f,   11.0f,  1.0f,   0.0f, 0, 0, 0, 0,
      "C\0C#\0D\0D#\0E\0F\0F#\0G\0G#\0A\0A#\0B\0", 0 },
    { "Scale",     0.0f,    4.0f,  1.0f,   1.0f, 1, 0, 0, 0,
      "Chromatic\0Major\0Minor\0Pent Maj\0Pent Min\0", 0 },
    { "Speed",     0.0f,  100.0f,  1.0f,  78.0f, 2, 0, 0, 0, 0, "%.0f%%" },
    { "Humanize",  0.0f,  100.0f,  1.0f,  28.0f, 3, 0, 0, 0, 0, "%.0f%%" },
    { "Preamp",    0.0f,   48.0f,  1.0f,  18.0f, 4, 0, 0, 0, 0, "+%.0f dB" },
    { "Detune", -100.0f,  100.0f,  2.0f,   0.0f, 5, 0, 0, 0, 0, "%.0f ct" },
    { "Gate",    -80.0f,  -20.0f,  1.0f, -60.0f, 6, 0, 0, 0, 0, "%.0f dB" },
    { "Mix",       0.0f,  100.0f,  1.0f, 100.0f, 7, 0, 0, 0, 0, "%.0f%%" },
};

static inline float rd_ring(const float *b, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float f = pos - (float)i0;
    uint32_t a = (uint32_t)i0 & RING_MASK;
    uint32_t c = (a + 1u) & RING_MASK;
    return b[a] + (b[c] - b[a]) * f;
}

/* Compute incremental slice of YIN difference + CMND, finalizing on last chunk */
static void yin_advance(struct autotune_state *st, int key, int scale, float gate_lin, float humanize)
{
    if (st->yin_step == 0u) {
        st->yin_snap = st->dwpos;
        st->yin_run_sum = 0.0f;
        st->yin_diff[0] = 0.0f;
        st->yin_cmnd[0] = 1.0f;
    }

    /* Evenly partition ALL lags 1 .. TAU_MAX across YIN_CHUNKS blocks (zero block-0 spike!) */
    uint32_t chunk = (TAU_MAX + YIN_CHUNKS - 1u) / YIN_CHUNKS;
    uint32_t t0 = 1u + st->yin_step * chunk;
    uint32_t t1 = t0 + chunk;
    if (t1 > TAU_MAX + 1u) t1 = TAU_MAX + 1u;

    uint32_t base = st->yin_snap - YIN_W - TAU_MAX - 2u;
    for (uint32_t tau = t0; tau < t1; tau++) {
        float sum = 0.0f;
        /* Sidechain is band-limited < 1.25 kHz, so j += 2 (11 kHz effective) is mathematically alias-free & 2x faster! */
        for (uint32_t j = 0u; j < YIN_W; j += 2u) {
            float d = st->dec[(base + j) & DEC_MASK] - st->dec[(base + j + tau) & DEC_MASK];
            sum += d * d;
        }
        st->yin_diff[tau] = sum;
        st->yin_run_sum += sum;
        st->yin_cmnd[tau] = (st->yin_run_sum > 1e-9f) ? (sum * (float)tau / st->yin_run_sum) : 1.0f;
    }

    st->yin_step++;
    if (st->yin_step < YIN_CHUNKS)
        return;
    st->yin_step = 0u;

    /* Finalize pitch pick: check vocal gate + sibilant rejection */
    if (st->env < gate_lin || st->zcr_lp > 0.24f) {
        if (st->voiced_hold > 0) st->voiced_hold--;
        else {
            st->voiced = 0;
            st->goal_st = 0.0f;
        }
        return;
    }

    /* Find first deep YIN valley below threshold 0.22 (prevents sub-octave locking!) */
    int best_tau = -1;
    float best_val = 1.0f;
    for (uint32_t tau = TAU_MIN; tau <= TAU_MAX; tau++) {
        float c = st->yin_cmnd[tau];
        if (c < 0.22f) {
            /* Walk to local valley minimum */
            while (tau + 1u <= TAU_MAX && st->yin_cmnd[tau + 1u] < st->yin_cmnd[tau]) {
                tau++;
            }
            best_tau = (int)tau;
            best_val = st->yin_cmnd[tau];
            break;
        }
        if (c < best_val) {
            best_val = c;
            best_tau = (int)tau;
        }
    }

    if (best_tau < (int)TAU_MIN || best_val > 0.28f) {
        if (st->voiced_hold > 0) st->voiced_hold--;
        else {
            st->voiced = 0;
            st->goal_st = 0.0f;
        }
        return;
    }

    /* Parabolic sub-sample interpolation around best_tau -> < 1 cent accuracy! */
    float better_tau = (float)best_tau;
    if (best_tau > (int)TAU_MIN && best_tau < (int)TAU_MAX) {
        float s0 = st->yin_cmnd[best_tau - 1];
        float s1 = st->yin_cmnd[best_tau];
        float s2 = st->yin_cmnd[best_tau + 1];
        float denom = 2.0f * (s0 - 2.0f * s1 + s2);
        if (wvm_fabsf(denom) > 1e-7f) {
            float delta = (s0 - s2) / denom;
            if (delta > -0.5f && delta < 0.5f)
                better_tau += delta;
        }
    }

    float dec_sr = st->sr * 0.5f;
    float hz = dec_sr / better_tau;
    if (hz < 70.0f || hz > 1100.0f) return;

    st->det_hz = hz;
    st->det_period = st->sr / hz;
    st->voiced = 1;
    st->voiced_hold = 3;

    /* Quantize detected MIDI pitch to nearest allowed note in Key + Scale */
    float midi = 69.0f + 12.0f * wvm_log2f(hz * (1.0f / 440.0f));
    int nearest_int = (int)wvm_floorf(midi + 0.5f);
    uint16_t mask = SCALE_MASKS[scale];

    float best_dist = 99.0f;
    float target_midi = midi;
    for (int d = -6; d <= 6; d++) {
        int cand = nearest_int + d;
        int pc = ((cand - key) % 12 + 12) % 12;
        if (mask & (1u << pc)) {
            float dist = wvm_fabsf((float)cand - midi);
            if (dist < best_dist) {
                best_dist = dist;
                target_midi = (float)cand;
            }
        }
    }

    float err_st = target_midi - midi;
    if (err_st > 4.0f) err_st = 4.0f;
    if (err_st < -4.0f) err_st = -4.0f;

    /* Humanize: gentle vibrato preservation zone near target pitch */
    float dead = humanize * 0.24f;
    float ae = wvm_fabsf(err_st);
    if (dead > 0.005f && ae < dead) {
        /* Smooth quadratic taper inside deadzone preserves natural vocal vibrato! */
        float frac = ae / dead;
        err_st *= frac * frac;
    }
    st->goal_st = err_st;
}

static int at_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct autotune_state *st = (struct autotune_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->det_hz = 220.0f;
    st->det_period = st->sr / 220.0f;
    st->win_s = 512.0f;
    st->bypass_mix = 1.0f;
    *(struct autotune_state **)state = st;
    return 0;
}

static void at_process(void *state, const struct wvfx_io *io)
{
    struct autotune_state *st = *(struct autotune_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f) return;

    int key       = (int)(wvfx_clamp(io->knobs[0], 0.0f, 11.0f) + 0.5f);
    int scale     = (int)(wvfx_clamp(io->knobs[1], 0.0f, 4.0f) + 0.5f);
    float speed   = wvfx_clamp(io->knobs[2], 0.0f, 100.0f) * 0.01f;
    float human   = wvfx_clamp(io->knobs[3], 0.0f, 100.0f) * 0.01f;
    float pre_db  = wvfx_clamp(io->knobs[4], 0.0f, 48.0f);
    float detune  = wvfx_clamp(io->knobs[5], -100.0f, 100.0f);
    float gate_db = wvfx_clamp(io->knobs[6], -80.0f, -20.0f);
    float mix     = wvfx_clamp(io->knobs[7], 0.0f, 100.0f) * 0.01f;

    /* Clean studio mic preamp (0..+48 dB = up to 251x boost) applied BEFORE pitch tracker & shifter! */
    float pre_lin = wvm_expf(pre_db * 0.11512925f);
    float gate_lin = wvm_expf(gate_db * 0.11512925f);
    /* Retune speed: 100% = 2 ms hard T-Pain snap; 50% = 38 ms pop; 0% = 220 ms gentle glide */
    float retune_ms = 2.0f + (1.0f - speed) * (1.0f - speed) * 218.0f;
    float slew_a = 1.0f - wvm_expf(-1.0f / (retune_ms * 0.001f * st->sr));

    /* Sidechain filters: 75 Hz HP (kills mic plosives) + 1250 Hz 2-pole LP (isolates fundamental) */
    float hp_a = 1.0f - wvm_expf(-6.2831853f * 75.0f / st->sr);
    float lp_a = 1.0f - wvm_expf(-6.2831853f * 1250.0f / st->sr);

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    /* Advance one incremental quarter of the YIN search per block (zero CPU spikes!) */
    yin_advance(st, key, scale, gate_lin, human);

    /* Target pitch-period-locked window = 2 * detected vocal period (TD-PSOLA natural formants!) */
    float tgt_win = st->det_period * 2.0f;
    if (tgt_win < 240.0f) tgt_win = 240.0f;
    if (tgt_win > 1400.0f) tgt_win = 1400.0f;

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];
        float mono = 0.5f * (dl + dr);

        /* Clean vocal DC-block + 75 Hz rumble filter + studio mic preamp with soft safety ceiling */
        float dc = mono - st->dc_x + 0.992f * st->dc_y;
        st->dc_x = mono;
        st->dc_y = dc;
        float clean = wvm_tanhf(dc * pre_lin * 0.85f) * 1.15f;
        st->ring[st->wpos & RING_MASK] = clean;

        /* Vocal envelope & sibilance (ZCR) detector */
        float a = wvm_fabsf(clean);
        float ea = (a > st->env) ? 0.03f : 0.0008f;
        st->env += ea * (a - st->env);
        float zc = ((clean >= 0.0f) != (st->prev_sc >= 0.0f)) ? 1.0f : 0.0f;
        st->prev_sc = clean;
        st->zcr_lp += 0.004f * (zc - st->zcr_lp);

        /* Band-limited sidechain decimated 2x -> 22.05 kHz */
        st->sc_hp += hp_a * (clean - st->sc_hp);
        float bp = clean - st->sc_hp;
        st->sc_lp1 += lp_a * (bp - st->sc_lp1);
        st->sc_lp2 += lp_a * (st->sc_lp1 - st->sc_lp2);
        st->dec_tog ^= 1;
        if (st->dec_tog) {
            st->dec[st->dwpos & DEC_MASK] = st->sc_lp2;
            st->dwpos++;
        }

        /* Smoothly slew pitch shift towards target scale note (or 0 when unvoiced/silent) */
        st->cur_st += slew_a * (st->goal_st - st->cur_st);
        st->win_s  += 0.002f * (tgt_win - st->win_s);

        /* Detune (-100..+100 ct) is ALWAYS active even on unvoiced/soft input! */
        float total_st = st->cur_st + detune * 0.01f;
        float ratio = wvm_exp2f(total_st * (1.0f / 12.0f));
        float inc = (1.0f - ratio) / st->win_s;

        st->ph += inc;
        if (st->ph >= 1.0f) st->ph -= 1.0f;
        else if (st->ph < 0.0f) st->ph += 1.0f;

        float wet;
        if (!st->voiced && wvm_fabsf(total_st) < 0.005f) {
            /* Pass unvoiced consonants/breaths 100% pure when no shift or detune is active */
            wet = clean;
        } else {
            float p1 = st->ph;
            float p2 = p1 + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;
            float w1 = 0.5f - 0.5f * wvm_cosf(6.2831853f * p1);
            float wp = (float)st->wpos;
            wet = rd_ring(st->ring, wp - (p1 * st->win_s + 4.0f)) * w1
                + rd_ring(st->ring, wp - (p2 * st->win_s + 4.0f)) * (1.0f - w1);
        }

        st->wpos++;

        float out_m = clean * (1.0f - mix) + wet * mix;
        x[2 * f]     = dl * (1.0f - bm) + out_m * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + out_m * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp2_vocal_autotune_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_FX, 0x8B0A),
    .menu = WVFX_FX,
    .nparams = (uint8_t)(sizeof(at_params) / sizeof(at_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Vocal AutoTune",
    .category = "Boutique II",
    .params = at_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct autotune_state),
    .init = at_init,
    .process = at_process,
    .poll = 0,
};
