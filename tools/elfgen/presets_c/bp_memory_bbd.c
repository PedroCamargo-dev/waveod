/*
 * Memory BBD — EHX Deluxe Memory Man Analog BBD Delay (ARM Cortex-M7)
 *
 * Clean-room analog model:
 * - Warm MN3005 bucket-brigade dark repeats with compander warmth & progressive HF rolloff
 * - Iconic Chorus / Vibrato modulation switch with stereo L/R phase spread
 * - Smooth analog time glide
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define BBD_LEN  65536u
#define BBD_MASK 65535u

struct bbd_state {
    float buf[BBD_LEN];
    uint32_t wpos;
    float time_sm;
    float lfo_ph;
    float lp1, lp2, hp1;
    float bypass_mix;
    float sr;
};

static const struct wvfx_param bbd_params[] = {
    { "Time",    30.0f,  900.0f,   5.0f, 380.0f, 0, 0, 1, 0, 0, "%.0f ms" },
    { "Feedback", 0.0f,   96.0f,   1.0f,  46.0f, 1, 0, 0, 0, 0, "%.0f%%" },
    { "Mod Mode", 0.0f,    1.0f,   1.0f,   0.0f, 2, 0, 0, 0, "Chorus\0Vibrato\0", 0 },
    { "Mod Depth",0.0f,  100.0f,   1.0f,  42.0f, 3, 0, 0, 0, 0, "%.0f%%" },
    { "Darkness", 0.0f,  100.0f,   1.0f,  45.0f, 4, 0, 0, 0, 0, "%.0f%%" },
    { "Blend",    0.0f,  100.0f,   1.0f,  38.0f, 5, 0, 0, 0, 0, "%.0f%%" },
};

static inline float read_bbd(const float *buf, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float f = pos - (float)i0;
    uint32_t a = (uint32_t)i0 & BBD_MASK;
    uint32_t b = (a + 1u) & BBD_MASK;
    return buf[a] + (buf[b] - buf[a]) * f;
}

static int bbd_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct bbd_state *st = (struct bbd_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->time_sm = 380.0f * 0.001f * st->sr;
    st->bypass_mix = 1.0f;
    *(struct bbd_state **)state = st;
    return 0;
}

static void bbd_process(void *state, const struct wvfx_io *io)
{
    struct bbd_state *st = *(struct bbd_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f)
        return;

    float t_ms   = wvfx_clamp(io->knobs[0], 30.0f, 900.0f);
    float fb     = wvfx_clamp(io->knobs[1], 0.0f, 96.0f) * 0.01f;
    int vib      = (int)(wvfx_clamp(io->knobs[2], 0.0f, 1.0f) + 0.5f);
    float depth  = wvfx_clamp(io->knobs[3], 0.0f, 100.0f) * 0.01f;
    float dark   = wvfx_clamp(io->knobs[4], 0.0f, 100.0f) * 0.01f;
    float blend  = wvfx_clamp(io->knobs[5], 0.0f, 100.0f) * 0.01f;

    float target_s = t_ms * 0.001f * st->sr;
    /* Classic DMM rates: Chorus ~0.75 Hz lush sweep, Vibrato ~3.4 Hz warble */
    float lfo_hz = vib ? 3.4f : 0.75f;
    float mod_s  = depth * (vib ? 72.0f : 115.0f);

    /* 2-pole BBD anti-aliasing dark filter (4.8 kHz down to 1.2 kHz) */
    float cut_hz = 4800.0f - dark * 3600.0f;
    float lp_a = 1.0f - wvm_expf(-6.2831853f * cut_hz / st->sr);
    if (lp_a > 0.95f) lp_a = 0.95f;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];
        float mono = 0.5f * (dl + dr);

        st->time_sm += (target_s - st->time_sm) * 0.002f;
        st->lfo_ph += lfo_hz / st->sr;
        if (st->lfo_ph >= 1.0f) st->lfo_ph -= 1.0f;
        float s = wvm_sinf(6.2831853f * st->lfo_ph);
        float c = wvm_cosf(6.2831853f * st->lfo_ph);

        float wp = (float)st->wpos;
        float wl = read_bbd(st->buf, wp - (st->time_sm + s * mod_s));
        float wr = read_bbd(st->buf, wp - (st->time_sm + c * mod_s));
        float tap = 0.5f * (wl + wr);

        /* 2-pole dark BBD compander saturation in feedback loop */
        st->lp1 += lp_a * (tap - st->lp1);
        st->lp2 += lp_a * (st->lp1 - st->lp2);
        st->hp1 += 0.012f * (st->lp2 - st->hp1);
        float dark_fb = st->lp2 - st->hp1;

        st->buf[st->wpos & BBD_MASK] = wvm_tanhf((mono + dark_fb * fb) * 1.35f) * 0.80f;
        st->wpos++;

        float dry_g = 1.0f - blend * 0.45f;
        float wet_g = blend * 1.15f;
        x[2 * f]     = dl * (1.0f - bm) + (dl * dry_g + wl * wet_g) * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + (dr * dry_g + wr * wet_g) * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp_memory_bbd_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_DLY, 0x8A06),
    .menu = WVFX_DLY,
    .nparams = (uint8_t)(sizeof(bbd_params) / sizeof(bbd_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Memory BBD",
    .category = "Boutique",
    .params = bbd_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct bbd_state),
    .init = bbd_init,
    .process = bbd_process,
    .poll = 0,
};
