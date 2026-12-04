/*
 * Oil Can Delay — Tel-Ray / Catalinbread Adineko Electrostatic Drum Delay (ARM Cortex-M7)
 *
 * Clean-room DSP:
 * - Dual rotating-can playback heads (ratio 1 : 1.38 = hypnotic lopsided dark pulse!)
 * - Syrupy dark bandpass voicing (240 Hz .. 2.3 kHz) + asymmetrical rubber-belt pulley wobble (Viscosity)
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define BUF_LEN  65536u
#define BUF_MASK 65535u

struct oil_state {
    float buf[BUF_LEN];
    uint32_t wpos;
    float lfo_ph;
    float lp1, lp2, hp1;
    float bypass_mix;
    float sr;
};

static const struct wvfx_param oil_params[] = {
    { "Timing",    80.0f, 800.0f,  5.0f, 340.0f, 0, 0, 0, 0, 0, "%.0f ms" },
    { "Reverb",     0.0f,  92.0f,  1.0f,  52.0f, 1, 0, 0, 0, 0, "%.0f%%" },
    { "Viscosity",  0.0f, 100.0f,  1.0f,  60.0f, 2, 0, 0, 0, 0, "%.0f%%" },
    { "Balance",    0.0f, 100.0f,  1.0f,  50.0f, 3, 0, 0, 0, 0, "%.0f%%" },
    { "Mix",        0.0f, 100.0f,  1.0f,  44.0f, 4, 0, 0, 0, 0, "%.0f%%" },
};

static inline float rd_lin(const float *b, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float f = pos - (float)i0;
    uint32_t a = (uint32_t)i0 & BUF_MASK;
    uint32_t c = (a + 1u) & BUF_MASK;
    return b[a] + (b[c] - b[a]) * f;
}

static int oil_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct oil_state *st = (struct oil_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->bypass_mix = 1.0f;
    *(struct oil_state **)state = st;
    return 0;
}

static void oil_process(void *state, const struct wvfx_io *io)
{
    struct oil_state *st = *(struct oil_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f) return;

    float t_ms = wvfx_clamp(io->knobs[0], 80.0f, 800.0f);
    float fb   = wvfx_clamp(io->knobs[1], 0.0f, 92.0f) * 0.01f;
    float visc = wvfx_clamp(io->knobs[2], 0.0f, 100.0f) * 0.01f;
    float bal  = wvfx_clamp(io->knobs[3], 0.0f, 100.0f) * 0.01f;
    float mix  = wvfx_clamp(io->knobs[4], 0.0f, 100.0f) * 0.01f;

    float d1 = t_ms * 0.001f * st->sr;
    float d2 = d1 * 1.38f;
    if (d2 > (float)(BUF_LEN - 256u)) d2 = (float)(BUF_LEN - 256u);

    float lfo_hz = 1.1f + visc * 2.8f;
    float mod_s  = 8.0f + visc * 46.0f;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];
        float mono = 0.5f * (dl + dr);

        /* Asymmetrical belt-pulley liquid pitch warble */
        st->lfo_ph += lfo_hz / st->sr;
        if (st->lfo_ph >= 1.0f) st->lfo_ph -= 1.0f;
        float s1 = wvm_sinf(6.2831853f * st->lfo_ph);
        float s2 = wvm_sinf(12.5663706f * st->lfo_ph + 0.6f);
        float wob = (s1 + 0.35f * s2) * mod_s;

        float h1 = rd_lin(st->buf, (float)st->wpos - (d1 + wob));
        float h2 = rd_lin(st->buf, (float)st->wpos - (d2 - wob * 0.7f));
        float raw = h1 * (1.0f - bal * 0.65f) + h2 * (0.35f + bal * 0.65f);

        /* Syrupy dark oil-can 2-pole LP (~2.2 kHz) + 220 Hz HP */
        st->lp1 += 0.28f * (raw - st->lp1);
        st->lp2 += 0.28f * (st->lp1 - st->lp2);
        st->hp1 += 0.032f * (st->lp2 - st->hp1);
        float wet = wvm_tanhf((st->lp2 - st->hp1) * 1.35f);

        st->buf[st->wpos & BUF_MASK] = wvm_tanhf(mono + wet * fb * 0.94f);
        st->wpos++;

        /* Dual-head stereo spread */
        float wl = wet * 0.78f + h1 * 0.25f;
        float wr = wet * 0.78f + h2 * 0.25f;
        float ol = dl * (1.0f - mix * 0.45f) + wl * mix * 1.15f;
        float or_ = dr * (1.0f - mix * 0.45f) + wr * mix * 1.15f;
        x[2 * f]     = dl * (1.0f - bm) + ol * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + or_ * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp2_oil_can_dly_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_DLY, 0x8B05),
    .menu = WVFX_DLY,
    .nparams = (uint8_t)(sizeof(oil_params) / sizeof(oil_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Oil Can Delay",
    .category = "Boutique II",
    .params = oil_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct oil_state),
    .init = oil_init,
    .process = oil_process,
    .poll = 0,
};
