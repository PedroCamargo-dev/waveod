/*
 * LA-2A Opto Comp — Teletronix LA-2A Optical Tube Leveller (ARM Cortex-M7)
 *
 * Clean-room optical studio leveller model:
 * - Authentic T4B electro-optical photocell detector: smooth ~10 ms attack + dual-stage
 *   program-dependent release (fast initial 60 ms recovery + slow musical 0.8 s optical tail!)
 * - Warm 12AX7/12BH7 makeup tube bloom + parallel Blend + Comp/Limit switch!
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

struct la2a_state {
    float env_fast;
    float env_slow;
    float sc_lp;
    float bypass_mix;
    float sr;
};

static const struct wvfx_param la2a_params[] = {
    { "Peak Red", 0.0f, 100.0f, 1.0f, 48.0f, 0, 0, 0, 0, 0, "%.0f%%" },
    { "Gain",     0.0f, 100.0f, 1.0f, 52.0f, 1, 0, 0, 0, 0, "%.0f%%" },
    { "Mode",     0.0f,   1.0f, 1.0f,  0.0f, 2, 0, 0, 0, "Comp\0Limit\0", 0 },
    { "Blend",    0.0f, 100.0f, 1.0f, 80.0f, 3, 0, 0, 0, 0, "%.0f%%" },
    { "Warmth",   0.0f, 100.0f, 1.0f, 40.0f, 4, 0, 0, 0, 0, "%.0f%%" },
};

static int la2a_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)buffer; (void)knobs;
    struct la2a_state *st = (struct la2a_state *)state;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->bypass_mix = 1.0f;
    return 0;
}

static void la2a_process(void *state, const struct wvfx_io *io)
{
    struct la2a_state *st = (struct la2a_state *)state;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f)
        return;

    float peak_r = wvfx_clamp(io->knobs[0], 0.0f, 100.0f) * 0.01f;
    float gain_p = wvfx_clamp(io->knobs[1], 0.0f, 100.0f) * 0.01f;
    int limit    = (int)(wvfx_clamp(io->knobs[2], 0.0f, 1.0f) + 0.5f);
    float blend  = wvfx_clamp(io->knobs[3], 0.0f, 100.0f) * 0.01f;
    float warmth = wvfx_clamp(io->knobs[4], 0.0f, 100.0f) * 0.01f;

    /* T4B optical cell timings */
    float att_a     = 1.0f - wvm_expf(-1.0f / (0.010f * st->sr)); /* 10 ms smooth optical attack */
    float rel_fast  = 1.0f - wvm_expf(-1.0f / (0.065f * st->sr)); /* 65 ms fast half-recovery */
    float rel_slow  = 1.0f - wvm_expf(-1.0f / (0.750f * st->sr)); /* 750 ms slow phosphor memory */

    float sc_drive  = 0.5f + peak_r * peak_r * 16.0f;
    float ratio_exp = limit ? 0.88f : 0.66f; /* Limit ~8:1+, Comp ~3:1 smooth leveling */
    float makeup    = wvm_exp2f((gain_p * 24.0f - 6.0f) * (1.0f / 6.0206f));
    float tube_sat  = 1.0f + warmth * 1.4f;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];
        float mono = wvm_fabsf(0.5f * (dl + dr)) * sc_drive;

        /* Dual-stage T4B optical envelope */
        st->env_fast += ((mono > st->env_fast) ? att_a : rel_fast) * (mono - st->env_fast);
        st->env_slow += ((mono > st->env_slow) ? att_a * 0.35f : rel_slow) * (mono - st->env_slow);
        float opto_env = 0.62f * st->env_fast + 0.38f * st->env_slow;

        /* Smooth optical gain reduction (never harsh, zero zippering) */
        float gr = 1.0f / (1.0f + wvm_powf(opto_env * 2.2f, ratio_exp));

        /* Warm 12AX7 tube output stage */
        float wl = wvm_tanhf(dl * gr * makeup * tube_sat + 0.02f * warmth) / tube_sat - 0.019f * warmth;
        float wr = wvm_tanhf(dr * gr * makeup * tube_sat + 0.02f * warmth) / tube_sat - 0.019f * warmth;

        float ol = dl * (1.0f - blend) + wl * blend;
        float or_ = dr * (1.0f - blend) + wr * blend;
        x[2 * f]     = dl * (1.0f - bm) + ol * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + or_ * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp_la2a_opto_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_DYN, 0x8A0A),
    .menu = WVFX_DYN,
    .nparams = (uint8_t)(sizeof(la2a_params) / sizeof(la2a_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "LA-2A Opto Comp",
    .category = "Boutique",
    .params = la2a_params,
    .state_size = (uint32_t)sizeof(struct la2a_state),
    .buffer_size = 0,
    .init = la2a_init,
    .process = la2a_process,
    .poll = 0,
};
