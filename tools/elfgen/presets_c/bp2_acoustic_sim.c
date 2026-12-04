/*
 * Acoustic Sim — Electric-to-Acoustic Steel-String Resonator (Boss AC-3 inspired, ARM Cortex-M7)
 *
 * Clean-room DSP:
 * - Pickup de-hump notch removes electric midrange nasal peak (calibrated for Single Coil or Humbucker)
 * - 4-mode parallel wooden acoustic body resonator bank (Helmholtz air + top/back plate modes!)
 * - Crisp bronze-string piezo top-end shimmer + compact stereo studio room ambience
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define R1 613u
#define R2 857u
#define R3 1151u

struct bq {
    float b0, b1, b2, a1, a2;
    float z1, z2;
};

struct acsim_state {
    struct bq dehump;
    struct bq res[4];
    struct bq top_shelf;
    float rb1[R1], rb2[R2], rb3[R3];
    uint32_t p1, p2, p3;
    float rlp1, rlp2, rlp3;
    float bypass_mix;
    float sr;
};

static const struct wvfx_param acsim_params[] = {
    { "Mode",    0.0f,   3.0f,  1.0f,   0.0f, 0, 0, 0, 0,
      "Standard\0Jumbo\0Bright\0Piezo\0", 0 },
    { "Body",    0.0f, 100.0f,  1.0f,  62.0f, 1, 0, 0, 0, 0, "%.0f%%" },
    { "Top",     0.0f, 100.0f,  1.0f,  65.0f, 2, 0, 0, 0, 0, "%.0f%%" },
    { "Pickup",  0.0f,   1.0f,  1.0f,   0.0f, 3, 0, 0, 0,
      "Single\0Humbucker\0", 0 },
    { "Reverb",  0.0f, 100.0f,  1.0f,  28.0f, 4, 0, 0, 0, 0, "%.0f%%" },
    { "Level",   0.0f, 150.0f,  1.0f, 105.0f, 5, 0, 0, 0, 0, "%.0f%%" },
};

static inline void bq_peak(struct bq *q, float sr, float fc, float Q, float db)
{
    float A = wvm_expf(db * 0.05756463f); /* 10^(db/40) */
    float w0 = 6.2831853f * fc / sr;
    float cw = wvm_cosf(w0), sw = wvm_sinf(w0);
    float alpha = sw / (2.0f * Q);
    float a0 = 1.0f + alpha / A;
    float inv = 1.0f / a0;
    q->b0 = (1.0f + alpha * A) * inv;
    q->b1 = (-2.0f * cw) * inv;
    q->b2 = (1.0f - alpha * A) * inv;
    q->a1 = (-2.0f * cw) * inv;
    q->a2 = (1.0f - alpha / A) * inv;
}

static inline void bq_hshelf(struct bq *q, float sr, float fc, float db)
{
    float A = wvm_expf(db * 0.05756463f);
    float w0 = 6.2831853f * fc / sr;
    float cw = wvm_cosf(w0), sw = wvm_sinf(w0);
    float beta = wvm_sqrtf(A) * 1.4142135f * sw * 0.5f;
    float a0 = (A + 1.0f) - (A - 1.0f) * cw + 2.0f * beta;
    float inv = 1.0f / a0;
    q->b0 = A * ((A + 1.0f) + (A - 1.0f) * cw + 2.0f * beta) * inv;
    q->b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cw) * inv;
    q->b2 = A * ((A + 1.0f) + (A - 1.0f) * cw - 2.0f * beta) * inv;
    q->a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cw) * inv;
    q->a2 = ((A + 1.0f) - (A - 1.0f) * cw - 2.0f * beta) * inv;
}

static inline float bq_step(struct bq *q, float x)
{
    float y = q->b0 * x + q->z1;
    q->z1 = q->b1 * x - q->a1 * y + q->z2;
    q->z2 = q->b2 * x - q->a2 * y;
    return y;
}

static int acsim_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct acsim_state *st = (struct acsim_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->bypass_mix = 1.0f;
    *(struct acsim_state **)state = st;
    return 0;
}

static void acsim_process(void *state, const struct wvfx_io *io)
{
    struct acsim_state *st = *(struct acsim_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f) return;

    int mode   = (int)(wvfx_clamp(io->knobs[0], 0.0f, 3.0f) + 0.5f);
    float body = wvfx_clamp(io->knobs[1], 0.0f, 100.0f) * 0.01f;
    float top  = wvfx_clamp(io->knobs[2], 0.0f, 100.0f) * 0.01f;
    int hb     = (int)(wvfx_clamp(io->knobs[3], 0.0f, 1.0f) + 0.5f);
    float rev  = wvfx_clamp(io->knobs[4], 0.0f, 100.0f) * 0.01f;
    float lvl  = wvfx_clamp(io->knobs[5], 0.0f, 150.0f) * 0.01f;

    /* Electric pickup nasal de-hump (HB has stronger 680 Hz thick mids; SC has 1.1 kHz bite) */
    float deh_f = hb ? 680.0f : 1150.0f;
    float deh_db = hb ? -7.5f : -5.0f;
    bq_peak(&st->dehump, st->sr, deh_f, 1.15f, deh_db);

    /* Authentic wooden acoustic guitar body resonance profiles */
    static const float M_F[4][4] = {
        { 112.0f, 228.0f, 465.0f, 1850.0f }, /* Standard Dreadnought */
        {  94.0f, 192.0f, 395.0f, 1650.0f }, /* Jumbo (deep rich lows) */
        { 128.0f, 260.0f, 540.0f, 2350.0f }, /* Bright Auditorium */
        { 140.0f, 320.0f, 820.0f, 3100.0f }, /* Piezo Stage Acoustic */
    };
    float b_db = (body - 0.15f) * 8.5f;
    bq_peak(&st->res[0], st->sr, M_F[mode][0], 3.2f, b_db * 1.05f);
    bq_peak(&st->res[1], st->sr, M_F[mode][1], 3.6f, b_db * 0.85f);
    bq_peak(&st->res[2], st->sr, M_F[mode][2], 2.4f, -3.5f + b_db * 0.35f);
    bq_peak(&st->res[3], st->sr, M_F[mode][3], 1.8f, top * 5.5f);

    float top_db = -2.0f + top * (hb ? 11.5f : 9.0f) + (mode == 3 ? 2.5f : 0.0f);
    bq_hshelf(&st->top_shelf, st->sr, 3600.0f, top_db);

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];
        float s = 0.5f * (dl + dr);

        /* Electric -> Acoustic spectral sculpting */
        s = bq_step(&st->dehump, s);
        s = bq_step(&st->res[0], s);
        s = bq_step(&st->res[1], s);
        s = bq_step(&st->res[2], s);
        s = bq_step(&st->res[3], s);
        s = bq_step(&st->top_shelf, s);

        /* Subtle bronze-string compression & clarity */
        s = wvm_tanhf(s * 0.95f) * 0.85f;

        /* Compact stereo acoustic room ambience */
        float c1 = st->rb1[st->p1];
        float c2 = st->rb2[st->p2];
        float c3 = st->rb3[st->p3];
        st->rlp1 += 0.38f * (c1 - st->rlp1);
        st->rlp2 += 0.34f * (c2 - st->rlp2);
        st->rlp3 += 0.30f * (c3 - st->rlp3);
        st->rb1[st->p1] = s * 0.55f + st->rlp1 * 0.68f;
        st->rb2[st->p2] = s * 0.55f - st->rlp2 * 0.65f;
        st->rb3[st->p3] = s * 0.55f + st->rlp3 * 0.62f;
        st->p1++; if (st->p1 >= R1) st->p1 = 0;
        st->p2++; if (st->p2 >= R2) st->p2 = 0;
        st->p3++; if (st->p3 >= R3) st->p3 = 0;

        float amb_l = (c1 - c2 * 0.6f + c3 * 0.5f) * rev * 0.55f;
        float amb_r = (c2 - c3 * 0.6f + c1 * 0.5f) * rev * 0.55f;

        float ol = (s + amb_l) * lvl;
        float or_ = (s + amb_r) * lvl;
        x[2 * f]     = dl * (1.0f - bm) + ol * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + or_ * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp2_acoustic_sim_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_FX, 0x8B08),
    .menu = WVFX_FX,
    .nparams = (uint8_t)(sizeof(acsim_params) / sizeof(acsim_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Acoustic Sim",
    .category = "Boutique II",
    .params = acsim_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct acsim_state),
    .init = acsim_init,
    .process = acsim_process,
    .poll = 0,
};
