/*
 * H3000 MicroPitch — Eventide H3000 Stereo Detune + Dual Pitch Delay (ARM Cortex-M7)
 *
 * Clean-room DSP:
 * - Dual Hanning-windowed pitch shifters: Voice A = -Detune cents + Delay L, Voice B = +Detune cents + Delay R
 * - Wide, unmistakable ranges: Detune 0..50 ct, Delay L/R 0..250 ms, Feedback 0..85%, 2-pole Tone 450..12000 Hz
 * - Works massively in stereo AND keeps both detuned voices audible when summed/used in mono!
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define BUF_LEN  32768u
#define BUF_MASK 32767u
#define WIN_S    1400.0f

struct mp_state {
    float buf_l[BUF_LEN];
    float buf_r[BUF_LEN];
    uint32_t wpos;
    float ph_l, ph_r;
    float sm_dl, sm_dr;
    float lp1_l, lp2_l;
    float lp1_r, lp2_r;
    float fb_l, fb_r;
    float bypass_mix;
    float sr;
};

static const struct wvfx_param mp_params[] = {
    { "Detune",   0.0f,    50.0f,   1.0f,   15.0f, 0, 0, 0, 0, 0, "%.0f ct" },
    { "Delay L",  0.0f,   250.0f,   1.0f,   14.0f, 1, 0, 0, 0, 0, "%.0f ms" },
    { "Delay R",  0.0f,   250.0f,   1.0f,   29.0f, 2, 0, 0, 0, 0, "%.0f ms" },
    { "Feedback", 0.0f,    85.0f,   1.0f,   28.0f, 3, 0, 0, 0, 0, "%.0f%%" },
    { "Tone",   450.0f, 12000.0f,  50.0f, 5400.0f, 4, 0, 0, 0, 0, "%.0f Hz" },
    { "Mix",      0.0f,   100.0f,   1.0f,   50.0f, 5, 0, 0, 0, 0, "%.0f%%" },
};

static inline float rd_lin(const float *b, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float f = pos - (float)i0;
    uint32_t a = (uint32_t)i0 & BUF_MASK;
    uint32_t c = (a + 1u) & BUF_MASK;
    return b[a] + (b[c] - b[a]) * f;
}

static int mp_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    struct mp_state *st = (struct mp_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->ph_r = 0.25f;
    st->sm_dl = (knobs ? wvfx_clamp(knobs[1], 0.0f, 250.0f) : 14.0f) * 0.001f * st->sr;
    st->sm_dr = (knobs ? wvfx_clamp(knobs[2], 0.0f, 250.0f) : 29.0f) * 0.001f * st->sr;
    st->bypass_mix = 1.0f;
    *(struct mp_state **)state = st;
    return 0;
}

static void mp_process(void *state, const struct wvfx_io *io)
{
    struct mp_state *st = *(struct mp_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f) return;

    float cents   = wvfx_clamp(io->knobs[0], 0.0f, 50.0f);
    float tgt_dl  = wvfx_clamp(io->knobs[1], 0.0f, 250.0f) * 0.001f * st->sr;
    float tgt_dr  = wvfx_clamp(io->knobs[2], 0.0f, 250.0f) * 0.001f * st->sr;
    float fb      = wvfx_clamp(io->knobs[3], 0.0f, 85.0f) * 0.01f;
    float tone_hz = wvfx_clamp(io->knobs[4], 450.0f, 12000.0f);
    float mix     = wvfx_clamp(io->knobs[5], 0.0f, 100.0f) * 0.01f;

    /* Symmetrical pitch ratios: Left = -cents, Right = +cents */
    float r_down = wvm_exp2f(-cents / 1200.0f);
    float r_up   = wvm_exp2f( cents / 1200.0f);
    float inc_l  = (1.0f - r_down) / WIN_S;
    float inc_r  = (1.0f - r_up)   / WIN_S;

    float lp_a = 1.0f - wvm_expf(-6.2831853f * tone_hz / st->sr);
    if (lp_a > 0.98f) lp_a = 0.98f;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];

        st->sm_dl += 0.004f * (tgt_dl - st->sm_dl);
        st->sm_dr += 0.004f * (tgt_dr - st->sm_dr);

        /* Cross-feedback creates lush cascading Eventide pitch echoes */
        st->buf_l[st->wpos & BUF_MASK] = wvm_tanhf(dl + st->fb_r * fb * 0.92f);
        st->buf_r[st->wpos & BUF_MASK] = wvm_tanhf(dr + st->fb_l * fb * 0.92f);
        float wp = (float)st->wpos;
        st->wpos++;

        /* Voice L: -Detune + Delay L */
        float sl;
        if (cents < 0.25f) {
            sl = rd_lin(st->buf_l, wp - (st->sm_dl + 4.0f));
        } else {
            st->ph_l += inc_l;
            if (st->ph_l >= 1.0f) st->ph_l -= 1.0f;
            else if (st->ph_l < 0.0f) st->ph_l += 1.0f;
            float pl1 = st->ph_l, pl2 = pl1 + 0.5f; if (pl2 >= 1.0f) pl2 -= 1.0f;
            float wl1 = 0.5f - 0.5f * wvm_cosf(6.2831853f * pl1);
            sl = rd_lin(st->buf_l, wp - (st->sm_dl + pl1 * WIN_S + 4.0f)) * wl1
               + rd_lin(st->buf_l, wp - (st->sm_dl + pl2 * WIN_S + 4.0f)) * (1.0f - wl1);
        }

        /* Voice R: +Detune + Delay R */
        float sr_;
        if (cents < 0.25f) {
            sr_ = rd_lin(st->buf_r, wp - (st->sm_dr + 4.0f));
        } else {
            st->ph_r += inc_r;
            if (st->ph_r >= 1.0f) st->ph_r -= 1.0f;
            else if (st->ph_r < 0.0f) st->ph_r += 1.0f;
            float pr1 = st->ph_r, pr2 = pr1 + 0.5f; if (pr2 >= 1.0f) pr2 -= 1.0f;
            float wr1 = 0.5f - 0.5f * wvm_cosf(6.2831853f * pr1);
            sr_ = rd_lin(st->buf_r, wp - (st->sm_dr + pr1 * WIN_S + 4.0f)) * wr1
                + rd_lin(st->buf_r, wp - (st->sm_dr + pr2 * WIN_S + 4.0f)) * (1.0f - wr1);
        }

        /* Crisp 2-pole Tone filter (450 Hz dark analog .. 12 kHz glassy hi-fi) */
        st->lp1_l += lp_a * (sl - st->lp1_l);
        st->lp2_l += lp_a * (st->lp1_l - st->lp2_l);
        st->lp1_r += lp_a * (sr_ - st->lp1_r);
        st->lp2_r += lp_a * (st->lp1_r - st->lp2_r);
        st->fb_l = st->lp2_l;
        st->fb_r = st->lp2_r;

        /* Strong stereo separation + subtle 24% cross-presence so Delay L & R are BOTH heard even in mono! */
        float wl = st->lp2_l * 0.90f + st->lp2_r * 0.24f;
        float wr = st->lp2_r * 0.90f + st->lp2_l * 0.24f;

        float dry_g = 1.0f - mix;
        float wet_g = mix * 1.15f;
        /* Keep dry slightly stronger around 50% mix (classic constant-power feel) */
        float d_bal = (mix <= 0.5f) ? 1.0f : (dry_g * 2.0f);
        x[2 * f]     = dl * (1.0f - bm) + (dl * d_bal + wl * wet_g) * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + (dr * d_bal + wr * wet_g) * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp2_h3000_micropitch_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_MOD, 0x8B06),
    .menu = WVFX_MOD,
    .nparams = (uint8_t)(sizeof(mp_params) / sizeof(mp_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "H3000 MicroPitch",
    .category = "Boutique II",
    .params = mp_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct mp_state),
    .init = mp_init,
    .process = mp_process,
    .poll = 0,
};
