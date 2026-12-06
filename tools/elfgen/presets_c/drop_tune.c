/*
 * Drop Tune — Polyphonic Drop-Tuning Pitch Shifter (DigiTech Drop / Whammy DT inspired)
 * Clean-room bare-metal ARM Cortex-M7 WaveOD .elf module.
 *
 * Dual Hann-window crossfaded pitch shifter with selectable Drop intervals (-1 to -7 st, -1 Oct, -Oct+Dry)
 * and selectable Low-Latency / Smooth window size for tight riffs or lush chords.
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define RING_LEN  4096u
#define RING_MASK 4095u

struct drop_state {
    float ring_l[RING_LEN];
    float ring_r[RING_LEN];
    uint32_t wpos;
    float phase;
    float cur_ratio;
    float lp_l, lp_r;
    float bypass_mix;
    float sr;
};

static const int8_t DROP_SEMITONES[9] = { -1, -2, -3, -4, -5, -6, -7, -12, -12 };

static const struct wvfx_param drop_params[] = {
    { "Drop",   0.0f,    8.0f,   1.0f,    1.0f, 0, 0, 0, 0,
      "-1 Eb\0-2 D\0-3 C#\0-4 C\0-5 B\0-6 Bb\0-7 A\0-12 Oct\0Oct+Dry\0", 0 },
    { "Feel",   0.0f,    1.0f,   1.0f,    0.0f, 1, 0, 0, 0,
      "Tight\0Smooth\0", 0 },
    { "Tone", 2000.0f, 12000.0f, 100.0f, 9500.0f, 2, 0, 0, 0, 0, "%.0f Hz" },
    { "Level",  0.0f,  150.0f,   1.0f,  100.0f, 3, 0, 0, 0, 0, "%.0f%%" },
};

static inline float read_lin(const float *buf, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float frac = pos - (float)i0;
    uint32_t a = (uint32_t)i0 & RING_MASK;
    uint32_t b = (a + 1u) & RING_MASK;
    return buf[a] + (buf[b] - buf[a]) * frac;
}

static int drop_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct drop_state *st = (struct drop_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->cur_ratio = 0.8908987f; /* -2 st default */
    st->bypass_mix = 1.0f;
    *(struct drop_state **)state = st;
    return 0;
}

static void drop_process(void *state, const struct wvfx_io *io)
{
    struct drop_state *st = *(struct drop_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f)
        return;

    int mode    = (int)(wvfx_clamp(io->knobs[0], 0.0f, 8.0f) + 0.5f);
    int smooth  = (int)(wvfx_clamp(io->knobs[1], 0.0f, 1.0f) + 0.5f);
    float tone  = wvfx_clamp(io->knobs[2], 2000.0f, 12000.0f);
    float level = wvfx_clamp(io->knobs[3], 0.0f, 150.0f) * 0.01f;

    float target_ratio = wvm_exp2f((float)DROP_SEMITONES[mode] * (1.0f / 12.0f));
    float win = smooth ? 1600.0f : 1024.0f;
    float dry_mix = (mode == 8) ? 0.65f : 0.0f;
    float wet_mix = (mode == 8) ? 0.80f : 1.0f;

    float lp_a = 1.0f - wvm_expf(-6.2831853f * tone / st->sr);
    if (lp_a > 0.99f) lp_a = 0.99f;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];

        st->ring_l[st->wpos & RING_MASK] = dl;
        st->ring_r[st->wpos & RING_MASK] = dr;
        st->wpos++;

        st->cur_ratio += (target_ratio - st->cur_ratio) * 0.008f;
        float rate = (1.0f - st->cur_ratio) / win;
        st->phase += rate;
        if (st->phase >= 1.0f) st->phase -= 1.0f;
        else if (st->phase < 0.0f) st->phase += 1.0f;

        float p1 = st->phase;
        float p2 = p1 + 0.5f;
        if (p2 >= 1.0f) p2 -= 1.0f;

        float w1 = 0.5f - 0.5f * wvm_cosf(6.2831853f * p1);
        float w2 = 1.0f - w1;

        float d1 = p1 * win + 4.0f;
        float d2 = p2 * win + 4.0f;
        float wp = (float)(st->wpos - 1u);

        float wl = read_lin(st->ring_l, wp - d1) * w1 + read_lin(st->ring_l, wp - d2) * w2;
        float wr = read_lin(st->ring_r, wp - d1) * w1 + read_lin(st->ring_r, wp - d2) * w2;

        st->lp_l += lp_a * (wl - st->lp_l);
        st->lp_r += lp_a * (wr - st->lp_r);

        float ol = (dl * dry_mix + st->lp_l * wet_mix) * level;
        float or_ = (dr * dry_mix + st->lp_r * wet_mix) * level;

        x[2 * f]     = dl * (1.0f - bm) + ol * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + or_ * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc f_drop_tune_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_FX, 0x89B1),
    .menu = WVFX_FX,
    .nparams = (uint8_t)(sizeof(drop_params) / sizeof(drop_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Drop Tune",
    .category = "Pitch",
    .params = drop_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct drop_state),
    .init = drop_init,
    .process = drop_process,
    .poll = 0,
};
