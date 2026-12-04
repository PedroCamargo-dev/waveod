/*
 * Tight Metal Gate — Ultra-Fast High-Gain Noise Gate (Fortin Zuul / ISP Decimator inspired, ARM Cortex-M7)
 *
 * Clean-room DSP:
 * - High-pass sidechain (320 Hz) ignores 50/60 Hz hum & cab rumble while tracking pick transients instantaneously
 * - True dual-threshold hysteresis (Open vs Close -6 dB) eliminates gate chatter on sustaining solos
 * - Smooth mode (musical lead decay) vs Chug mode (razor-sharp djent / high-gain palm-mute stops!)
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

struct gate_state {
    float sc_hp_lp;
    float env;
    float gain;
    int is_open;
    uint32_t hold_cnt;
    float bypass_mix;
    float sr;
};

static const struct wvfx_param gate_params[] = {
    { "Threshold", -72.0f, -12.0f,  1.0f, -44.0f, 0, 0, 0, 0, 0, "%.0f dB" },
    { "Release",     5.0f, 350.0f,  5.0f,  45.0f, 1, 0, 0, 0, 0, "%.0f ms" },
    { "Hold",        0.0f, 200.0f,  5.0f,  25.0f, 2, 0, 0, 0, 0, "%.0f ms" },
    { "Range",     -80.0f, -12.0f,  2.0f, -72.0f, 3, 0, 0, 0, 0, "%.0f dB" },
    { "Mode",        0.0f,   1.0f,  1.0f,   1.0f, 4, 0, 0, 0,
      "Smooth\0Chug\0", 0 },
};

static int gate_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs; (void)buffer;
    struct gate_state *st = (struct gate_state *)state;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->gain = 1.0f;
    st->bypass_mix = 1.0f;
    return 0;
}

static void gate_process(void *state, const struct wvfx_io *io)
{
    struct gate_state *st = (struct gate_state *)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f) return;

    float thr_db   = wvfx_clamp(io->knobs[0], -72.0f, -12.0f);
    float rel_ms   = wvfx_clamp(io->knobs[1], 5.0f, 350.0f);
    float hold_ms  = wvfx_clamp(io->knobs[2], 0.0f, 200.0f);
    float rng_db   = wvfx_clamp(io->knobs[3], -80.0f, -12.0f);
    int chug       = (int)(wvfx_clamp(io->knobs[4], 0.0f, 1.0f) + 0.5f);

    /* Convert dB -> linear (exp(db * ln(10)/20)) */
    float thr_open  = wvm_expf(thr_db * 0.11512925f);
    float thr_close = thr_open * (chug ? 0.65f : 0.50f); /* 3.7 dB or 6 dB hysteresis */
    float floor_g   = wvm_expf(rng_db * 0.11512925f);
    if (rng_db <= -78.0f) floor_g = 0.0f;

    uint32_t hold_s = (uint32_t)(hold_ms * 0.001f * st->sr);
    float atk_a = 1.0f - wvm_expf(-1.0f / (0.00035f * st->sr)); /* 0.35 ms ultra-fast open */
    float rel_eff = chug ? (rel_ms * 0.45f) : rel_ms;
    if (rel_eff < 3.0f) rel_eff = 3.0f;
    float rel_a = 1.0f - wvm_expf(-1.0f / (rel_eff * 0.001f * st->sr));
    float sc_a  = 1.0f - wvm_expf(-6.2831853f * 320.0f / st->sr);

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];
        float mono = 0.5f * (dl + dr);

        /* High-passed sidechain rejects 60 Hz hum, responds to string pick energy */
        st->sc_hp_lp += sc_a * (mono - st->sc_hp_lp);
        float sc = mono - st->sc_hp_lp;
        float det = wvm_fabsf(sc) + 0.35f * wvm_fabsf(mono);

        float e_a = (det > st->env) ? 0.25f : 0.006f;
        st->env += e_a * (det - st->env);

        if (st->env >= thr_open) {
            st->is_open = 1;
            st->hold_cnt = hold_s;
        } else if (st->is_open && st->env < thr_close) {
            if (st->hold_cnt > 0u) st->hold_cnt--;
            else st->is_open = 0;
        }

        float tgt = st->is_open ? 1.0f : floor_g;
        float ga = (tgt > st->gain) ? atk_a : rel_a;
        st->gain += ga * (tgt - st->gain);

        float ol = dl * st->gain;
        float or_ = dr * st->gain;
        x[2 * f]     = dl * (1.0f - bm) + ol * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + or_ * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp2_tight_gate_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_DYN, 0x8B09),
    .menu = WVFX_DYN,
    .nparams = (uint8_t)(sizeof(gate_params) / sizeof(gate_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Tight Metal Gate",
    .category = "Boutique II",
    .params = gate_params,
    .state_size = (uint32_t)sizeof(struct gate_state),
    .buffer_size = 0,
    .init = gate_init,
    .process = gate_process,
    .poll = 0,
};
