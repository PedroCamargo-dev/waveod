/*
 * Cloud Shimmer — Strymon BigSky Cloud + Shimmer inspired Stereo Reverb (ARM Cortex-M7)
 *
 * Clean-room DSP:
 * - Dattorro-style 4-allpass input diffuser -> modulated figure-8 stereo tank
 * - Dual Hann-windowed pitch shifters (+12 st and +7/+24 st) INSIDE the reverb feedback path
 *   for genuine angelic rising shimmer clouds without metallic ringing
 * - Separate low/high tank damping + pre-delay + modulation depth
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define PRED_LEN  8192u
#define PRED_MASK 8191u
#define SHIM_LEN  2048u
#define SHIM_MASK 2047u
#define SHIM_WIN  1024.0f

/* Prime delay line lengths for silky dense figure-8 Dattorro tank */
#define IA1 142
#define IA2 107
#define IA3 379
#define IA4 277
#define TA1 672
#define TD1 4453
#define TA2 1800
#define TD2 3720
#define TB1 908
#define TD3 4217
#define TB2 2656
#define TD4 3163

struct cloud_state {
    float pred[PRED_LEN];
    float ia1[IA1], ia2[IA2], ia3[IA3], ia4[IA4];
    float ta1[TA1 + 64], td1[TD1], ta2[TA2], td2[TD2];
    float tb1[TB1 + 64], td3[TD3], tb2[TB2], td4[TD4];
    float shim_l[SHIM_LEN], shim_r[SHIM_LEN];
    uint32_t p_w, ia1_p, ia2_p, ia3_p, ia4_p;
    uint32_t ta1_p, td1_p, ta2_p, td2_p;
    uint32_t tb1_p, td3_p, tb2_p, td4_p;
    uint32_t s_w;
    float s_ph1, s_ph2;
    float mod_ph;
    float damp_l, damp_r;
    float hp_l, hp_r;
    float tank_l, tank_r;
    float bypass_mix;
    float sr;
};

static const struct wvfx_param cloud_params[] = {
    { "Decay",    10.0f,  98.0f,   1.0f,  76.0f, 0, 0, 0, 0, 0, "%.0f%%" },
    { "Shimmer",   0.0f, 100.0f,   1.0f,  58.0f, 1, 0, 0, 0, 0, "%.0f%%" },
    { "Mode",      0.0f,   3.0f,   1.0f,   0.0f, 2, 0, 0, 0,
      "+Oct\0+Oct+5th\0+2 Oct\0Cloud\0", 0 },
    { "PreDelay",  0.0f, 150.0f,   2.0f,  18.0f, 3, 0, 0, 0, 0, "%.0f ms" },
    { "Tone",   1200.0f, 12000.0f, 100.0f, 6500.0f, 4, 0, 0, 0, 0, "%.0f Hz" },
    { "Mod",       0.0f, 100.0f,   1.0f,  45.0f, 5, 0, 0, 0, 0, "%.0f%%" },
    { "Mix",       0.0f, 100.0f,   1.0f,  46.0f, 6, 0, 0, 0, 0, "%.0f%%" },
};

static inline float ap_step(float *buf, uint32_t len, uint32_t *pos, float in, float g)
{
    uint32_t p = *pos;
    float d = buf[p];
    float v = in + g * d;
    buf[p] = v;
    p++; if (p >= len) p = 0;
    *pos = p;
    return d - g * v;
}

static inline float read_mod(const float *buf, uint32_t len, uint32_t wpos, float delay)
{
    float rp = (float)wpos - delay;
    while (rp < 0.0f) rp += (float)len;
    while (rp >= (float)len) rp -= (float)len;
    uint32_t i0 = (uint32_t)rp;
    uint32_t i1 = i0 + 1u; if (i1 >= len) i1 = 0;
    float f = rp - (float)i0;
    return buf[i0] + (buf[i1] - buf[i0]) * f;
}

static inline float read_shim(const float *buf, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float f = pos - (float)i0;
    uint32_t a = (uint32_t)i0 & SHIM_MASK;
    uint32_t b = (a + 1u) & SHIM_MASK;
    return buf[a] + (buf[b] - buf[a]) * f;
}

static int cloud_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct cloud_state *st = (struct cloud_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->bypass_mix = 1.0f;
    *(struct cloud_state **)state = st;
    return 0;
}

static void cloud_process(void *state, const struct wvfx_io *io)
{
    struct cloud_state *st = *(struct cloud_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f)
        return;

    float dec_p   = wvfx_clamp(io->knobs[0], 10.0f, 98.0f) * 0.01f;
    float shim    = wvfx_clamp(io->knobs[1], 0.0f, 100.0f) * 0.01f;
    int mode      = (int)(wvfx_clamp(io->knobs[2], 0.0f, 3.0f) + 0.5f);
    float pred_ms = wvfx_clamp(io->knobs[3], 0.0f, 150.0f);
    float tone_hz = wvfx_clamp(io->knobs[4], 1200.0f, 12000.0f);
    float mod     = wvfx_clamp(io->knobs[5], 0.0f, 100.0f) * 0.01f;
    float mix     = wvfx_clamp(io->knobs[6], 0.0f, 100.0f) * 0.01f;

    /* Nonlinear decay scaling: 10% = short room, 75% = lush hall, 98% = near-infinite ambient cloud */
    float decay = 0.25f + 0.72f * (1.0f - (1.0f - dec_p) * (1.0f - dec_p));
    uint32_t pred_s = (uint32_t)(pred_ms * 0.001f * st->sr);
    if (pred_s >= PRED_LEN - 4u) pred_s = PRED_LEN - 4u;
    float damp_a = 1.0f - wvm_expf(-6.2831853f * tone_hz / st->sr);
    if (damp_a > 0.98f) damp_a = 0.98f;

    float ratio1 = (mode == 2) ? 4.0f : 2.0f;            /* +1 Oct or +2 Oct */
    float ratio2 = (mode == 1) ? 1.498307f : 2.0f;       /* +5th or +1 Oct */
    float shim_amt = (mode == 3) ? 0.0f : shim * 0.65f;
    float mod_depth = mod * 16.0f;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];
        float mono = 0.5f * (dl + dr);

        /* Pre-delay */
        st->pred[st->p_w & PRED_MASK] = mono;
        float pin = st->pred[(st->p_w - pred_s) & PRED_MASK];
        st->p_w++;

        /* 4-stage Dattorro input diffusion (turns transients into silky cloud) */
        float d = ap_step(st->ia1, IA1, &st->ia1_p, pin, 0.75f);
        d = ap_step(st->ia2, IA2, &st->ia2_p, d, 0.75f);
        d = ap_step(st->ia3, IA3, &st->ia3_p, d, 0.625f);
        d = ap_step(st->ia4, IA4, &st->ia4_p, d, 0.625f);

        /* Tank modulation LFO */
        st->mod_ph += 0.68f / st->sr;
        if (st->mod_ph >= 1.0f) st->mod_ph -= 1.0f;
        float ms = wvm_sinf(6.2831853f * st->mod_ph);
        float mc = wvm_cosf(6.2831853f * st->mod_ph);

        /* Dual shimmer pitch shifters fed from diffused cloud + tank outputs */
        float sh_l = 0.0f, sh_r = 0.0f;
        if (shim_amt > 0.001f) {
            st->shim_l[st->s_w & SHIM_MASK] = d * 0.55f + st->tank_l;
            st->shim_r[st->s_w & SHIM_MASK] = d * 0.55f + st->tank_r;
            st->s_w++;

            st->s_ph1 += (1.0f - ratio1) / SHIM_WIN;
            if (st->s_ph1 >= 1.0f) st->s_ph1 -= 1.0f;
            else if (st->s_ph1 < 0.0f) st->s_ph1 += 1.0f;
            float p1a = st->s_ph1, p1b = p1a + 0.5f; if (p1b >= 1.0f) p1b -= 1.0f;
            float w1a = 0.5f - 0.5f * wvm_cosf(6.2831853f * p1a);
            float wp = (float)(st->s_w - 1u);
            sh_l = read_shim(st->shim_l, wp - (p1a * SHIM_WIN + 4.0f)) * w1a
                 + read_shim(st->shim_l, wp - (p1b * SHIM_WIN + 4.0f)) * (1.0f - w1a);

            st->s_ph2 += (1.0f - ratio2) / SHIM_WIN;
            if (st->s_ph2 >= 1.0f) st->s_ph2 -= 1.0f;
            else if (st->s_ph2 < 0.0f) st->s_ph2 += 1.0f;
            float p2a = st->s_ph2, p2b = p2a + 0.5f; if (p2b >= 1.0f) p2b -= 1.0f;
            float w2a = 0.5f - 0.5f * wvm_cosf(6.2831853f * p2a);
            sh_r = read_shim(st->shim_r, wp - (p2a * SHIM_WIN + 4.0f)) * w2a
                 + read_shim(st->shim_r, wp - (p2b * SHIM_WIN + 4.0f)) * (1.0f - w2a);
        }

        /* Tank side A (left) fed from diffused input + tank side B + shimmer */
        float in_a = d + decay * (st->tank_r * (1.0f - shim_amt * 0.55f) + sh_r * shim_amt);
        /* Soft safety limiter inside feedback loop so shimmer never runs away */
        in_a = wvm_tanhf(in_a);
        float ta1_rd = read_mod(st->ta1, TA1 + 64, st->ta1_p, (float)TA1 + ms * mod_depth);
        float ta1_v = in_a + 0.70f * ta1_rd;
        st->ta1[st->ta1_p] = ta1_v;
        st->ta1_p++; if (st->ta1_p >= TA1 + 64) st->ta1_p = 0;
        float a1 = ta1_rd - 0.70f * ta1_v;

        float d1_out = st->td1[st->td1_p];
        st->td1[st->td1_p] = a1;
        st->td1_p++; if (st->td1_p >= TD1) st->td1_p = 0;

        st->damp_l += damp_a * (d1_out - st->damp_l);
        st->hp_l += 0.011f * (st->damp_l - st->hp_l);
        float filt_a = (st->damp_l - st->hp_l) * decay;
        float a2 = ap_step(st->ta2, TA2, &st->ta2_p, filt_a, 0.50f);
        float d2_out = st->td2[st->td2_p];
        st->td2[st->td2_p] = a2;
        st->td2_p++; if (st->td2_p >= TD2) st->td2_p = 0;
        st->tank_l = d2_out;

        /* Tank side B (right) */
        float in_b = d + decay * (st->tank_l * (1.0f - shim_amt * 0.55f) + sh_l * shim_amt);
        in_b = wvm_tanhf(in_b);
        float tb1_rd = read_mod(st->tb1, TB1 + 64, st->tb1_p, (float)TB1 + mc * mod_depth);
        float tb1_v = in_b + 0.70f * tb1_rd;
        st->tb1[st->tb1_p] = tb1_v;
        st->tb1_p++; if (st->tb1_p >= TB1 + 64) st->tb1_p = 0;
        float b1 = tb1_rd - 0.70f * tb1_v;

        float d3_out = st->td3[st->td3_p];
        st->td3[st->td3_p] = b1;
        st->td3_p++; if (st->td3_p >= TD3) st->td3_p = 0;

        st->damp_r += damp_a * (d3_out - st->damp_r);
        st->hp_r += 0.011f * (st->damp_r - st->hp_r);
        float filt_b = (st->damp_r - st->hp_r) * decay;
        float b2 = ap_step(st->tb2, TB2, &st->tb2_p, filt_b, 0.50f);
        float d4_out = st->td4[st->td4_p];
        st->td4[st->td4_p] = b2;
        st->td4_p++; if (st->td4_p >= TD4) st->td4_p = 0;
        st->tank_r = d4_out;

        /* Multi-tap stereo cloud readout + silky shimmer halo */
        float wl = 0.55f * (st->td3[(st->td3_p + 266) % TD3] + st->td3[(st->td3_p + 2974) % TD3]
                          - st->tb2[(st->tb2_p + 1913) % TB2] + st->td4[(st->td4_p + 1996) % TD4]
                          - st->td1[(st->td1_p + 1990) % TD1] - st->ta2[(st->ta2_p + 187) % TA2])
                 + sh_l * shim_amt * 0.28f;
        float wr = 0.55f * (st->td1[(st->td1_p + 353) % TD1] + st->td1[(st->td1_p + 3627) % TD1]
                          - st->ta2[(st->ta2_p + 1228) % TA2] + st->td2[(st->td2_p + 2673) % TD2]
                          - st->td3[(st->td3_p + 2111) % TD3] - st->tb2[(st->tb2_p + 335) % TB2])
                 + sh_r * shim_amt * 0.28f;

        float dry_g = 1.0f - mix * 0.55f;
        float wet_g = mix * 0.85f;
        float ol = dl * dry_g + wl * wet_g;
        float or_ = dr * dry_g + wr * wet_g;
        x[2 * f]     = dl * (1.0f - bm) + ol * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + or_ * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp_cloud_shimmer_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_RVB, 0x8A01),
    .menu = WVFX_RVB,
    .nparams = (uint8_t)(sizeof(cloud_params) / sizeof(cloud_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Cloud Shimmer",
    .category = "Boutique",
    .params = cloud_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct cloud_state),
    .init = cloud_init,
    .process = cloud_process,
    .poll = 0,
};
