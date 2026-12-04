/*
 * Rev/Gate Verb — Reverse, Gated & Non-Linear Stereo Reverb (Boss RV-500 / Alesis Midiverb inspired)
 * Clean-room bare-metal ARM Cortex-M7 WaveOD .elf module.
 *
 * - Reverse: rising-envelope dense multi-tap stereo reflection network (classic shoegaze/Midiverb Bloom)
 * - Gated: punchy 80s dense burst that slams shut cleanly at Time (classic Midiverb / RV-500 Gate)
 * - Non-Lin: flat-envelope thick studio room reflection cluster
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define DLY_LEN   65536u    /* 1.48 s @ 44.1 kHz */
#define DLY_MASK  65535u
#define AP1_LEN   256u
#define AP2_LEN   384u
#define NTAPS     16

struct revgate_state {
    float buf_l[DLY_LEN];
    float buf_r[DLY_LEN];
    float ap1_l[AP1_LEN], ap1_r[AP1_LEN];
    float ap2_l[AP2_LEN], ap2_r[AP2_LEN];
    uint32_t wpos;
    uint32_t ap1_p, ap2_p;
    float lp_l, lp_r;
    float hp_l, hp_r;
    float bypass_mix;
    float sr;
};

/* Prime-spaced normalized reflection positions (0.08..1.00) with alternating polarity for dense diffusion */
static const float TAP_POS_L[NTAPS] = {
    0.07f, 0.14f, 0.20f, 0.27f, 0.33f, 0.40f, 0.46f, 0.52f,
    0.58f, 0.65f, 0.71f, 0.77f, 0.83f, 0.89f, 0.94f, 1.00f
};
static const float TAP_POS_R[NTAPS] = {
    0.09f, 0.16f, 0.23f, 0.29f, 0.36f, 0.43f, 0.49f, 0.55f,
    0.61f, 0.68f, 0.74f, 0.80f, 0.86f, 0.91f, 0.96f, 0.99f
};
static const float TAP_SIGN[NTAPS] = {
    1, -1, 1, 1, -1, 1, -1, -1, 1, -1, 1, 1, -1, 1, -1, 1
};

static const struct wvfx_param revgate_params[] = {
    { "Mode",     0.0f,     2.0f,   1.0f,    0.0f, 0, 0, 0, 0,
      "Reverse\0Gated\0Non-Lin\0", 0 },
    { "Time",    80.0f,   900.0f,  10.0f,  360.0f, 1, 0, 0, 0, 0, "%.0f ms" },
    { "PreDelay", 0.0f,   120.0f,   2.0f,   16.0f, 2, 0, 0, 0, 0, "%.0f ms" },
    { "Tone",  1200.0f, 12000.0f, 100.0f, 5800.0f, 3, 0, 0, 0, 0, "%.0f Hz" },
    { "Mix",      0.0f,   100.0f,   1.0f,   45.0f, 4, 0, 0, 0, 0, "%.0f%%" },
    { "Level",    0.0f,   150.0f,   1.0f,  100.0f, 5, 0, 0, 0, 0, "%.0f%%" },
};

static int revgate_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct revgate_state *st = (struct revgate_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->bypass_mix = 1.0f;
    *(struct revgate_state **)state = st;
    return 0;
}

static void revgate_process(void *state, const struct wvfx_io *io)
{
    struct revgate_state *st = *(struct revgate_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f)
        return;

    int mode      = (int)(wvfx_clamp(io->knobs[0], 0.0f, 2.0f) + 0.5f);
    float time_ms = wvfx_clamp(io->knobs[1], 80.0f, 900.0f);
    float pred_ms = wvfx_clamp(io->knobs[2], 0.0f, 120.0f);
    float tone_hz = wvfx_clamp(io->knobs[3], 1200.0f, 12000.0f);
    float mix     = wvfx_clamp(io->knobs[4], 0.0f, 100.0f) * 0.01f;
    float level   = wvfx_clamp(io->knobs[5], 0.0f, 150.0f) * 0.01f;

    float pred_s = pred_ms * 0.001f * st->sr;
    float span_s = time_ms * 0.001f * st->sr;

    /* Pre-compute integer tap offsets and envelope weights per block (ultra-fast inner loop!) */
    uint32_t off_l[NTAPS], off_r[NTAPS];
    float gain_t[NTAPS];
    float norm = 0.0f;
    for (int t = 0; t < NTAPS; t++) {
        float fl = pred_s + TAP_POS_L[t] * span_s;
        float fr = pred_s + TAP_POS_R[t] * span_s;
        off_l[t] = (uint32_t)fl;
        off_r[t] = (uint32_t)fr;
        float u = TAP_POS_L[t]; /* 0.07..1.00 */
        float env;
        if (mode == 0) {
            /* Reverse: steep rising envelope peaking right at the end, then cutting off cleanly */
            env = u * u * u;
        } else if (mode == 1) {
            /* Gated: strong immediate punchy reflection burst that holds high then drops abruptly */
            env = 1.0f - 0.35f * u;
        } else {
            /* Non-Linear: smooth thick plateau with soft edges */
            env = 0.75f + 0.25f * wvm_sinf(3.1415926f * u);
        }
        gain_t[t] = env * TAP_SIGN[t];
        norm += env * env;
    }
    float inv_norm = 0.88f / wvm_sqrtf(norm > 1e-6f ? norm : 1.0f);
    for (int t = 0; t < NTAPS; t++) gain_t[t] *= inv_norm;

    float lp_a = 1.0f - wvm_expf(-6.2831853f * tone_hz / st->sr);
    if (lp_a > 0.99f) lp_a = 0.99f;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];

        /* Pre-diffuse input through 2 short stereo Schroeder allpasses so multi-taps sound silky dense */
        float a1l = st->ap1_l[st->ap1_p];
        float in1l = dl + 0.62f * a1l;
        st->ap1_l[st->ap1_p] = in1l;
        float d1l = a1l - 0.62f * in1l;

        float a1r = st->ap1_r[st->ap1_p];
        float in1r = dr + 0.62f * a1r;
        st->ap1_r[st->ap1_p] = in1r;
        float d1r = a1r - 0.62f * in1r;
        st->ap1_p++; if (st->ap1_p >= AP1_LEN) st->ap1_p = 0;

        float a2l = st->ap2_l[st->ap2_p];
        float in2l = d1l + 0.58f * a2l;
        st->ap2_l[st->ap2_p] = in2l;
        float d2l = a2l - 0.58f * in2l;

        float a2r = st->ap2_r[st->ap2_p];
        float in2r = d1r + 0.58f * a2r;
        st->ap2_r[st->ap2_p] = in2r;
        float d2r = a2r - 0.58f * in2r;
        st->ap2_p++; if (st->ap2_p >= AP2_LEN) st->ap2_p = 0;

        uint32_t wp = st->wpos;
        st->buf_l[wp & DLY_MASK] = d2l;
        st->buf_r[wp & DLY_MASK] = d2r;
        st->wpos = wp + 1u;

        /* Sum 16 shaped taps per stereo channel */
        float sum_l = 0.0f, sum_r = 0.0f;
        for (int t = 0; t < NTAPS; t++) {
            float g = gain_t[t];
            sum_l += st->buf_l[(wp - off_l[t]) & DLY_MASK] * g;
            sum_r += st->buf_r[(wp - off_r[t]) & DLY_MASK] * g;
        }

        /* Warm tone LP + gentle 90 Hz HP */
        st->lp_l += lp_a * (sum_l - st->lp_l);
        st->lp_r += lp_a * (sum_r - st->lp_r);
        st->hp_l += 0.012f * (st->lp_l - st->hp_l);
        st->hp_r += 0.012f * (st->lp_r - st->hp_r);
        float wl = st->lp_l - st->hp_l;
        float wr = st->lp_r - st->hp_r;

        float ol = (dl * (1.0f - mix * 0.6f) + wl * mix * 1.25f) * level;
        float or_ = (dr * (1.0f - mix * 0.6f) + wr * mix * 1.25f) * level;
        x[2 * f]     = dl * (1.0f - bm) + ol * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + or_ * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc f_rev_gate_verb_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_RVB, 0x89B5),
    .menu = WVFX_RVB,
    .nparams = (uint8_t)(sizeof(revgate_params) / sizeof(revgate_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Rev/Gate Verb",
    .category = "Reverb",
    .params = revgate_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct revgate_state),
    .init = revgate_init,
    .process = revgate_process,
    .poll = 0,
};
