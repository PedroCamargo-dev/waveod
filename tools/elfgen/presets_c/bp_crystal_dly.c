/*
 * Crystal Pitch Dly — Eventide MicroPitch / Crystal Shimmer Delay (ARM Cortex-M7)
 *
 * Clean-room DSP:
 * - Dual stereo pitch-shifted delay with pitch shifters INSIDE the feedback loop!
 * - Modes: MicroPitch (+9/-9 cents huge 80s studio width!), +Oct Shimmer, +5th/+Oct Crystal,
 *   -Oct Deep, +Oct/-Oct Dual!
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define CD_LEN    65536u
#define CD_MASK   65535u
#define PS_LEN    2048u
#define PS_MASK   2047u
#define PS_WIN    1024.0f

struct crystal_state {
    float buf_l[CD_LEN];
    float buf_r[CD_LEN];
    float ps_l[PS_LEN];
    float ps_r[PS_LEN];
    uint32_t wpos, pw;
    float ph_l, ph_r;
    float lp_l, lp_r;
    float bypass_mix;
    float sr;
};

static const struct wvfx_param crystal_params[] = {
    { "Mode",     0.0f,    4.0f,   1.0f,   1.0f, 0, 0, 0, 0,
      "MicroP\0+Oct\0+5/+Oct\0-Oct\0+Oct/-Oct\0", 0 },
    { "Time",    15.0f,  900.0f,   5.0f, 360.0f, 1, 0, 1, 0, 0, "%.0f ms" },
    { "Feedback", 0.0f,   88.0f,   1.0f,  44.0f, 2, 0, 0, 0, 0, "%.0f%%" },
    { "Spread",   0.0f,  100.0f,   1.0f,  60.0f, 3, 0, 0, 0, 0, "%.0f%%" },
    { "Tone",  1500.0f, 12000.0f, 100.0f, 6500.0f, 4, 0, 0, 0, 0, "%.0f Hz" },
    { "Mix",      0.0f,  100.0f,   1.0f,  38.0f, 5, 0, 0, 0, 0, "%.0f%%" },
};

static inline float rd_ps(const float *b, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float f = pos - (float)i0;
    uint32_t a = (uint32_t)i0 & PS_MASK;
    uint32_t b1 = (a + 1u) & PS_MASK;
    return b[a] + (b[b1] - b[a]) * f;
}

static int crystal_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct crystal_state *st = (struct crystal_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->bypass_mix = 1.0f;
    *(struct crystal_state **)state = st;
    return 0;
}

static void crystal_process(void *state, const struct wvfx_io *io)
{
    struct crystal_state *st = *(struct crystal_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f)
        return;

    int mode    = (int)(wvfx_clamp(io->knobs[0], 0.0f, 4.0f) + 0.5f);
    float t_ms  = wvfx_clamp(io->knobs[1], 15.0f, 900.0f);
    float fb    = wvfx_clamp(io->knobs[2], 0.0f, 88.0f) * 0.01f;
    float spr   = wvfx_clamp(io->knobs[3], 0.0f, 100.0f) * 0.01f;
    float tone  = wvfx_clamp(io->knobs[4], 1500.0f, 12000.0f);
    float mix   = wvfx_clamp(io->knobs[5], 0.0f, 100.0f) * 0.01f;

    float ratio_l = 2.0f, ratio_r = 2.0f;
    switch (mode) {
    case 0: ratio_l = 1.00521f; ratio_r = 0.99481f; break; /* Eventide MicroPitch +9 / -9 cents! */
    case 1: ratio_l = 2.0f;     ratio_r = 2.0f;     break; /* +1 Oct Crystal Shimmer */
    case 2: ratio_l = 1.49831f; ratio_r = 2.0f;     break; /* +5th L / +1 Oct R */
    case 3: ratio_l = 0.5f;     ratio_r = 0.5f;     break; /* -1 Oct Deep */
    default:ratio_l = 2.0f;     ratio_r = 0.5f;     break; /* +1 Oct L / -1 Oct R */
    }

    uint32_t del_l = (uint32_t)(t_ms * 0.001f * st->sr);
    uint32_t del_r = (uint32_t)(t_ms * (1.0f - 0.25f * spr) * 0.001f * st->sr);
    if (mode == 0) {
        /* MicroPitch classic short Haas stereo offset (12..45 ms) */
        del_l = (uint32_t)((12.0f + spr * 18.0f) * 0.001f * st->sr);
        del_r = (uint32_t)((20.0f + spr * 26.0f) * 0.001f * st->sr);
    }
    if (del_l < 16u) del_l = 16u;
    if (del_r < 16u) del_r = 16u;
    if (del_l >= CD_LEN - 4u) del_l = CD_LEN - 4u;
    if (del_r >= CD_LEN - 4u) del_r = CD_LEN - 4u;

    float lp_a = 1.0f - wvm_expf(-6.2831853f * tone / st->sr);
    if (lp_a > 0.98f) lp_a = 0.98f;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];

        /* Read delayed stereo signal */
        float tap_l = st->buf_l[(st->wpos - del_l) & CD_MASK];
        float tap_r = st->buf_r[(st->wpos - del_r) & CD_MASK];

        /* Pitch-shift each channel */
        st->ps_l[st->pw & PS_MASK] = tap_l;
        st->ps_r[st->pw & PS_MASK] = tap_r;
        st->pw++;

        st->ph_l += (1.0f - ratio_l) / PS_WIN;
        if (st->ph_l >= 1.0f) st->ph_l -= 1.0f; else if (st->ph_l < 0.0f) st->ph_l += 1.0f;
        st->ph_r += (1.0f - ratio_r) / PS_WIN;
        if (st->ph_r >= 1.0f) st->ph_r -= 1.0f; else if (st->ph_r < 0.0f) st->ph_r += 1.0f;

        float wp = (float)(st->pw - 1u);
        float p1a = st->ph_l, p1b = p1a + 0.5f; if (p1b >= 1.0f) p1b -= 1.0f;
        float w1 = 0.5f - 0.5f * wvm_cosf(6.2831853f * p1a);
        float sl = rd_ps(st->ps_l, wp - (p1a * PS_WIN + 4.0f)) * w1
                 + rd_ps(st->ps_l, wp - (p1b * PS_WIN + 4.0f)) * (1.0f - w1);

        float p2a = st->ph_r, p2b = p2a + 0.5f; if (p2b >= 1.0f) p2b -= 1.0f;
        float w2 = 0.5f - 0.5f * wvm_cosf(6.2831853f * p2a);
        float sr_ = rd_ps(st->ps_r, wp - (p2a * PS_WIN + 4.0f)) * w2
                  + rd_ps(st->ps_r, wp - (p2b * PS_WIN + 4.0f)) * (1.0f - w2);

        st->lp_l += lp_a * (sl - st->lp_l);
        st->lp_r += lp_a * (sr_ - st->lp_r);

        /* In MicroPitch mode, don't pitch-shift feedback repeatedly; in Crystal modes, cascade pitch! */
        float fb_l = (mode == 0) ? tap_l : st->lp_l;
        float fb_r = (mode == 0) ? tap_r : st->lp_r;
        st->buf_l[st->wpos & CD_MASK] = wvm_tanhf(dl + fb_r * fb);
        st->buf_r[st->wpos & CD_MASK] = wvm_tanhf(dr + fb_l * fb);
        st->wpos++;

        float ol = dl + st->lp_l * mix;
        float or_ = dr + st->lp_r * mix;
        x[2 * f]     = dl * (1.0f - bm) + ol * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + or_ * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp_crystal_dly_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_DLY, 0x8A08),
    .menu = WVFX_DLY,
    .nparams = (uint8_t)(sizeof(crystal_params) / sizeof(crystal_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Crystal Pitch Dly",
    .category = "Boutique",
    .params = crystal_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct crystal_state),
    .init = crystal_init,
    .process = crystal_process,
    .poll = 0,
};
