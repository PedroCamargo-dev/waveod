/*
 * Echoplex EP-3 — Single-Head Tape Delay + Iconic JFET Preamp (ARM Cortex-M7)
 *
 * Clean-room DSP:
 * - Authentic always-on EP-3 JFET preamp stage (adds 3D harmonic warmth & sparkle even on dry signal!)
 * - Single moving tape head with Tape Age darkening, oxide magnetic saturation & capstan Flutter/Crinkle
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define BUF_LEN  65536u
#define BUF_MASK 65535u

struct ep3_state {
    float buf[BUF_LEN];
    uint32_t wpos;
    float lfo1, lfo2;
    float smooth_del;
    float tape_lp, tape_hp;
    float pre_hp;
    float fb_val;
    float bypass_mix;
    float sr;
};

static const struct wvfx_param ep3_params[] = {
    { "Time",     45.0f, 1100.0f,  5.0f, 360.0f, 0, 0, 0, 0, 0, "%.0f ms" },
    { "Repeats",   0.0f,   95.0f,  1.0f,  46.0f, 1, 0, 0, 0, 0, "%.0f%%" },
    { "Preamp",    0.0f,  100.0f,  1.0f,  45.0f, 2, 0, 0, 0, 0, "%.0f%%" },
    { "Tape Age",  0.0f,  100.0f,  1.0f,  42.0f, 3, 0, 0, 0, 0, "%.0f%%" },
    { "Flutter",   0.0f,  100.0f,  1.0f,  35.0f, 4, 0, 0, 0, 0, "%.0f%%" },
    { "Mix",       0.0f,  100.0f,  1.0f,  38.0f, 5, 0, 0, 0, 0, "%.0f%%" },
};

static inline float rd_lin(const float *b, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float f = pos - (float)i0;
    uint32_t a = (uint32_t)i0 & BUF_MASK;
    uint32_t c = (a + 1u) & BUF_MASK;
    return b[a] + (b[c] - b[a]) * f;
}

static int ep3_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct ep3_state *st = (struct ep3_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->smooth_del = 0.360f * st->sr;
    st->bypass_mix = 1.0f;
    *(struct ep3_state **)state = st;
    return 0;
}

static void ep3_process(void *state, const struct wvfx_io *io)
{
    struct ep3_state *st = *(struct ep3_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f) return;

    float time_ms = wvfx_clamp(io->knobs[0], 45.0f, 1100.0f);
    float fb      = wvfx_clamp(io->knobs[1], 0.0f, 95.0f) * 0.01f;
    float pre_amt = wvfx_clamp(io->knobs[2], 0.0f, 100.0f) * 0.01f;
    float age     = wvfx_clamp(io->knobs[3], 0.0f, 100.0f) * 0.01f;
    float flutter = wvfx_clamp(io->knobs[4], 0.0f, 100.0f) * 0.01f;
    float mix     = wvfx_clamp(io->knobs[5], 0.0f, 100.0f) * 0.01f;

    float tgt_del = time_ms * 0.001f * st->sr;
    if (tgt_del > (float)(BUF_LEN - 256u)) tgt_del = (float)(BUF_LEN - 256u);

    /* Tape Age: fresh tape = 7.5 kHz, worn 1970s cassette = 1.6 kHz */
    float lp_hz = 7500.0f * wvm_expf(-age * 1.55f);
    float lp_a = 1.0f - wvm_expf(-6.2831853f * lp_hz / st->sr);
    if (lp_a > 0.96f) lp_a = 0.96f;

    float pre_drv = 1.0f + pre_amt * 1.35f;
    float pre_comp = 1.0f / (1.0f + pre_amt * 0.35f);

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];

        /* Authentic EP-3 JFET Preamp coloration on input (warm 2nd harmonic + gentle presence) */
        float pl = (wvm_tanhf(dl * pre_drv + 0.03f * pre_amt) - 0.03f * pre_amt) * pre_comp;
        float pr = (wvm_tanhf(dr * pre_drv + 0.03f * pre_amt) - 0.03f * pre_amt) * pre_comp;
        float mono = 0.5f * (pl + pr);

        st->smooth_del += 0.0018f * (tgt_del - st->smooth_del);

        /* Dual-rate tape wow (0.65 Hz) + capstan flutter/crinkle (5.8 Hz) */
        st->lfo1 += 0.65f / st->sr; if (st->lfo1 >= 1.0f) st->lfo1 -= 1.0f;
        st->lfo2 += 5.80f / st->sr; if (st->lfo2 >= 1.0f) st->lfo2 -= 1.0f;
        float wow = wvm_sinf(6.2831853f * st->lfo1) * (flutter * 28.0f + age * 14.0f);
        float flt = wvm_sinf(6.2831853f * st->lfo2) * (flutter * 6.5f);

        float rd = rd_lin(st->buf, (float)st->wpos - (st->smooth_del + wow + flt));

        /* Magnetic tape head EQ (bandpass + warm hysteresis compression) */
        st->tape_lp += lp_a * (rd - st->tape_lp);
        st->tape_hp += 0.018f * (st->tape_lp - st->tape_hp);
        float tap = wvm_tanhf((st->tape_lp - st->tape_hp) * (1.15f + age * 0.55f));

        /* Slight stereo ping width from delayed micro-offset */
        float tap_r = rd_lin(st->buf, (float)st->wpos - (st->smooth_del + wow * 0.85f + 220.0f));
        tap_r = 0.5f * (tap + tap_r * 0.7f);

        st->buf[st->wpos & BUF_MASK] = wvm_tanhf(mono + tap * fb * 1.06f);
        st->wpos++;

        float ol = pl + tap * mix * 1.12f;
        float or_ = pr + tap_r * mix * 1.12f;
        x[2 * f]     = dl * (1.0f - bm) + ol * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + or_ * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp2_ep3_tape_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_DLY, 0x8B04),
    .menu = WVFX_DLY,
    .nparams = (uint8_t)(sizeof(ep3_params) / sizeof(ep3_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Echoplex EP-3",
    .category = "Boutique II",
    .params = ep3_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct ep3_state),
    .init = ep3_init,
    .process = ep3_process,
    .poll = 0,
};
