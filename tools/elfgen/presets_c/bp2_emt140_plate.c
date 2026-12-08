/*
 * EMT 140 Plate — Classic Studio Steel-Plate Reverb (ARM Cortex-M7)
 *
 * Clean-room DSP:
 * - Instantaneous dense steel-plate onset (4 fast dispersive input allpasses)
 * - 4-line Householder-coupled stereo plate tank with gentle mechanical damping & subtle pitch-drift
 * - Bright metallic midrange sheen & clean 120 Hz low-cut so guitar solos cut effortlessly!
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define PRED_LEN  4096u
#define PRED_MASK 4095u
#define AP1 113u
#define AP2 167u
#define AP3 239u
#define AP4 331u
#define PL_MAX 4096u
#define PL_MASK 4095u

struct plate_state {
    float pred[PRED_LEN];
    uint32_t pw;
    float ap1[AP1], ap2[AP2], ap3[AP3], ap4[AP4];
    uint32_t p1, p2, p3, p4;
    float line[4][PL_MAX];
    uint32_t lw;
    float lp[4];
    float hp[4];
    float mod_ph;
    float bypass_mix;
    float sr;
};

static const float PL_DEL[4] = { 1091.0f, 1453.0f, 1877.0f, 2389.0f };

static const struct wvfx_param plate_params[] = {
    { "Decay",    0.4f,    6.5f,   0.1f,    2.2f, 0, 0, 0, 0, 0, "%.1f s" },
    { "Damp",  1500.0f, 14000.0f, 100.0f, 7800.0f, 1, 0, 0, 0, 0, "%.0f Hz" },
    { "PreDelay", 0.0f,   80.0f,   1.0f,    8.0f, 2, 0, 0, 0, 0, "%.0f ms" },
    { "Lo Cut",  40.0f,  500.0f,  10.0f,  150.0f, 3, 0, 0, 0, 0, "%.0f Hz" },
    { "Width",    0.0f,  100.0f,   1.0f,   85.0f, 4, 0, 0, 0, 0, "%.0f%%" },
    { "Mix",      0.0f,  100.0f,   1.0f,   36.0f, 5, 0, 0, 0, 0, "%.0f%%" },
};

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

static inline float rd_lin(const float *b, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float f = pos - (float)i0;
    uint32_t a = (uint32_t)i0 & PL_MASK;
    uint32_t c = (a + 1u) & PL_MASK;
    return b[a] + (b[c] - b[a]) * f;
}

static int plate_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct plate_state *st = (struct plate_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->bypass_mix = 1.0f;
    *(struct plate_state **)state = st;
    return 0;
}

static void plate_process(void *state, const struct wvfx_io *io)
{
    struct plate_state *st = *(struct plate_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f) return;

    float rt60   = wvfx_clamp(io->knobs[0], 0.4f, 6.5f);
    float damp_hz = wvfx_clamp(io->knobs[1], 1500.0f, 14000.0f);
    float pred_ms = wvfx_clamp(io->knobs[2], 0.0f, 80.0f);
    float locut_hz = wvfx_clamp(io->knobs[3], 40.0f, 500.0f);
    float width  = wvfx_clamp(io->knobs[4], 0.0f, 100.0f) * 0.01f;
    float mix    = wvfx_clamp(io->knobs[5], 0.0f, 100.0f) * 0.01f;

    /* Per-line exact RT60 gain: g = 10^(-3 * T_line / RT60) */
    float g[4];
    for (int i = 0; i < 4; i++) {
        float t_sec = PL_DEL[i] / st->sr;
        g[i] = wvm_expf(-6.907755f * t_sec / rt60);
        if (g[i] > 0.985f) g[i] = 0.985f;
    }

    uint32_t pred_s = (uint32_t)(pred_ms * 0.001f * st->sr);
    if (pred_s >= PRED_LEN - 4u) pred_s = PRED_LEN - 4u;
    float lp_a = 1.0f - wvm_expf(-6.2831853f * damp_hz / st->sr);
    float hp_a = 1.0f - wvm_expf(-6.2831853f * locut_hz / st->sr);
    if (lp_a > 0.98f) lp_a = 0.98f;
    if (hp_a > 0.45f) hp_a = 0.45f;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];
        float mono = 0.5f * (dl + dr);

        st->pred[st->pw & PRED_MASK] = mono;
        float pin = st->pred[(st->pw - pred_s) & PRED_MASK];
        st->pw++;

        /* Fast metallic steel-plate dispersion (high density right from ms 0!) */
        float d = ap_run(st->ap1, AP1, &st->p1, pin, 0.72f);
        d = ap_run(st->ap2, AP2, &st->p2, d, 0.72f);
        d = ap_run(st->ap3, AP3, &st->p3, d, 0.65f);
        d = ap_run(st->ap4, AP4, &st->p4, d, 0.65f);

        st->mod_ph += 0.95f / st->sr;
        if (st->mod_ph >= 1.0f) st->mod_ph -= 1.0f;
        float ms = wvm_sinf(6.2831853f * st->mod_ph) * 4.5f;
        float mc = wvm_cosf(6.2831853f * st->mod_ph) * 4.5f;
        float mods[4] = { ms, -ms, mc, -mc };

        float y[4];
        float wp = (float)st->lw;
        for (int i = 0; i < 4; i++) {
            float r = rd_lin(st->line[i], wp - (PL_DEL[i] + mods[i]));
            st->lp[i] += lp_a * (r - st->lp[i]);
            st->hp[i] += hp_a * (st->lp[i] - st->hp[i]);
            y[i] = st->lp[i] - st->hp[i];
        }

        /* Orthogonal Householder reflection matrix (y_i - 0.5 * sum(y)) */
        float sum = 0.5f * (y[0] + y[1] + y[2] + y[3]);
        uint32_t wi = st->lw & PL_MASK;
        st->line[0][wi] = wvm_tanhf(d * 0.55f + (y[0] - sum) * g[0]);
        st->line[1][wi] = wvm_tanhf(-d * 0.52f + (y[1] - sum) * g[1]);
        st->line[2][wi] = wvm_tanhf(d * 0.50f + (y[2] - sum) * g[2]);
        st->line[3][wi] = wvm_tanhf(-d * 0.48f + (y[3] - sum) * g[3]);
        st->lw++;

        float mid  = 0.45f * (y[0] + y[1] + y[2] + y[3]);
        float side = 0.55f * (y[0] - y[1] + y[2] - y[3]) * width;
        float wl = mid + side;
        float wr = mid - side;

        float dry_g = 1.0f - mix * 0.45f;
        float wet_g = mix * 1.15f;
        x[2 * f]     = dl * (1.0f - bm) + (dl * dry_g + wl * wet_g) * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + (dr * dry_g + wr * wet_g) * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp2_emt140_plate_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_RVB, 0x8B01),
    .menu = WVFX_RVB,
    .nparams = (uint8_t)(sizeof(plate_params) / sizeof(plate_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "EMT 140 Plate",
    .category = "Boutique II",
    .params = plate_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct plate_state),
    .init = plate_init,
    .process = plate_process,
    .poll = 0,
};
