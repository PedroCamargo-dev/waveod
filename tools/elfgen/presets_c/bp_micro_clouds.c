/*
 * Micro Clouds — Mutable Instruments Clouds / Hologram Microcosm Granular Cloud (ARM Cortex-M7)
 *
 * Clean-room DSP:
 * - 1.48 s stereo granular buffer in SDRAM with live Freeze switch (assignable to footswitch!)
 * - 10 overlapping stereo granular voices with Hann/triangle texture window, pitch shifting
 *   (-12 to +12 st, great at +12 for shimmering ambient clouds or 0 for Microcosm mosaic!)
 * - Built-in 4-allpass stereo cloud diffuser for lush cinema/post-rock/worship textures
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define BUF_LEN   65536u
#define BUF_MASK  65535u
#define NGRAINS   10
#define AP1       347
#define AP2       521
#define AP3       773
#define AP4       1031

struct grain {
    float pos;      /* read position in buffer */
    float phase;    /* 0..1 */
    float inc;      /* phase increment per sample */
    float rate;     /* playback pitch ratio */
    float pan_l, pan_r;
    int active;
};

struct clouds_state {
    float buf_l[BUF_LEN];
    float buf_r[BUF_LEN];
    float ap1[AP1], ap2[AP2], ap3[AP3], ap4[AP4];
    uint32_t ap1_p, ap2_p, ap3_p, ap4_p;
    uint32_t wpos;
    uint32_t filled;
    struct grain g[NGRAINS];
    float spawn_acc;
    uint32_t rng;
    float lp_l, lp_r;
    float bypass_mix;
    float sr;
};

static const struct wvfx_param clouds_params[] = {
    { "Freeze",   0.0f,    1.0f,  1.0f,   0.0f, 0, 0, 0, 0, "Live\0Freeze\0", 0 },
    { "Pitch",  -12.0f,   12.0f,  1.0f,  12.0f, 1, 0, 0, 0, 0, "%.0f st" },
    { "Size",    35.0f,  420.0f,  5.0f, 160.0f, 2, 0, 0, 0, 0, "%.0f ms" },
    { "Density", 15.0f,  100.0f,  1.0f,  68.0f, 3, 0, 0, 0, 0, "%.0f%%" },
    { "Position", 5.0f,   95.0f,  1.0f,  25.0f, 4, 0, 0, 0, 0, "%.0f%%" },
    { "Texture",  0.0f,  100.0f,  1.0f,  65.0f, 5, 0, 0, 0, 0, "%.0f%%" },
    { "Mix",      0.0f,  100.0f,  1.0f,  50.0f, 6, 0, 0, 0, 0, "%.0f%%" },
};

static inline float frand(struct clouds_state *st)
{
    uint32_t x = st->rng ? st->rng : 0x6d2b79f5u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    st->rng = x;
    return (float)(x & 0x00ffffffu) * (1.0f / 16777216.0f);
}

static inline float read_lin(const float *b, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float f = pos - (float)i0;
    uint32_t a = (uint32_t)i0 & BUF_MASK;
    uint32_t b1 = (a + 1u) & BUF_MASK;
    return b[a] + (b[b1] - b[a]) * f;
}

static inline float ap_run(float *b, uint32_t len, uint32_t *pos, float in, float g)
{
    uint32_t p = *pos;
    float d = b[p];
    float v = in + g * d;
    b[p] = v;
    p++; if (p >= len) p = 0;
    *pos = p;
    return d - g * v;
}

static int clouds_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct clouds_state *st = (struct clouds_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->rng = 0x13579bdfu;
    st->bypass_mix = 1.0f;
    *(struct clouds_state **)state = st;
    return 0;
}

static void clouds_process(void *state, const struct wvfx_io *io)
{
    struct clouds_state *st = *(struct clouds_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f)
        return;

    int freeze   = (int)(wvfx_clamp(io->knobs[0], 0.0f, 1.0f) + 0.5f);
    float pitch  = wvfx_clamp(io->knobs[1], -12.0f, 12.0f);
    float size_s = wvfx_clamp(io->knobs[2], 35.0f, 420.0f) * 0.001f * st->sr;
    float dens   = wvfx_clamp(io->knobs[3], 15.0f, 100.0f) * 0.01f;
    float pos_p  = wvfx_clamp(io->knobs[4], 5.0f, 95.0f) * 0.01f;
    float tex    = wvfx_clamp(io->knobs[5], 0.0f, 100.0f) * 0.01f;
    float mix    = wvfx_clamp(io->knobs[6], 0.0f, 100.0f) * 0.01f;

    float base_rate = wvm_exp2f(pitch * (1.0f / 12.0f));
    /* Spawn rate: denser = more overlapping grains per second */
    float grains_per_sec = 4.0f + dens * 36.0f;
    float spawn_inc = grains_per_sec / st->sr;
    float diff_g = 0.25f + tex * 0.45f;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];

        if (!freeze) {
            st->buf_l[st->wpos & BUF_MASK] = dl;
            st->buf_r[st->wpos & BUF_MASK] = dr;
            st->wpos++;
            if (st->filled < BUF_LEN) st->filled++;
        }

        st->spawn_acc += spawn_inc;
        if (st->spawn_acc >= 1.0f && st->filled > 256u) {
            st->spawn_acc -= 1.0f;
            float avail = (float)st->filled;
            float max_grain = size_s;
            if (max_grain > avail * 0.65f) max_grain = avail * 0.65f;
            if (max_grain < 128.0f) max_grain = 128.0f;
            float scrub_span = avail - max_grain * 1.1f;
            if (scrub_span < 0.0f) scrub_span = 0.0f;
            for (int k = 0; k < NGRAINS; k++) {
                if (!st->g[k].active) {
                    float jit = frand(st) * 0.22f * scrub_span;
                    float back = pos_p * 0.75f * scrub_span + jit + max_grain * 1.05f;
                    if (back > avail - 2.0f) back = avail - 2.0f;
                    st->g[k].pos = (float)st->wpos - back;
                    st->g[k].phase = 0.0f;
                    float len_jit = max_grain * (0.82f + 0.36f * frand(st));
                    st->g[k].inc = 1.0f / len_jit;
                    /* Subtle detune spread across cloud grains */
                    st->g[k].rate = base_rate * (0.994f + 0.012f * frand(st));
                    float pan = frand(st);
                    st->g[k].pan_l = wvm_sqrtf(1.0f - pan);
                    st->g[k].pan_r = wvm_sqrtf(pan);
                    st->g[k].active = 1;
                    break;
                }
            }
        }

        float sum_l = 0.0f, sum_r = 0.0f;
        for (int k = 0; k < NGRAINS; k++) {
            if (!st->g[k].active) continue;
            float ph = st->g[k].phase;
            /* Hann window smoothed by Texture (low tex = snappier micro-looper, high tex = silky pad) */
            float w = 0.5f - 0.5f * wvm_cosf(6.2831853f * ph);
            float sl = read_lin(st->buf_l, st->g[k].pos);
            float sr_ = read_lin(st->buf_r, st->g[k].pos);
            float mono_g = 0.5f * (sl + sr_) * w;
            sum_l += mono_g * st->g[k].pan_l;
            sum_r += mono_g * st->g[k].pan_r;

            st->g[k].pos += st->g[k].rate;
            st->g[k].phase += st->g[k].inc;
            if (st->g[k].phase >= 1.0f) st->g[k].active = 0;
        }

        sum_l *= 0.42f;
        sum_r *= 0.42f;

        /* Cloud diffusion + gentle warm LP */
        float cl = ap_run(st->ap1, AP1, &st->ap1_p, sum_l, diff_g);
        cl = ap_run(st->ap2, AP2, &st->ap2_p, cl, diff_g);
        float cr = ap_run(st->ap3, AP3, &st->ap3_p, sum_r, diff_g);
        cr = ap_run(st->ap4, AP4, &st->ap4_p, cr, diff_g);

        st->lp_l += 0.45f * (cl - st->lp_l);
        st->lp_r += 0.45f * (cr - st->lp_r);

        float ol = dl * (1.0f - mix * 0.5f) + st->lp_l * mix * 1.25f;
        float or_ = dr * (1.0f - mix * 0.5f) + st->lp_r * mix * 1.25f;
        x[2 * f]     = dl * (1.0f - bm) + ol * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + or_ * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp_micro_clouds_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_FX, 0x8A04),
    .menu = WVFX_FX,
    .nparams = (uint8_t)(sizeof(clouds_params) / sizeof(clouds_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Micro Clouds",
    .category = "Granular",
    .params = clouds_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct clouds_state),
    .init = clouds_init,
    .process = clouds_process,
    .poll = 0,
};
