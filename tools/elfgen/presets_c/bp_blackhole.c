/*
 * Blackhole Space — Eventide Blackhole inspired Cosmic Modulated Reverb (ARM Cortex-M7)
 *
 * Clean-room DSP:
 * - Huge 6-stage allpass diffusion cascade -> 4-line Hadamard FDN with modulated delay lengths
 * - Dual-polarity Gravity knob: +100% = infinite cosmic bloom, 0% = dense studio room,
 *   -100% = inverted reverse-swelling blackhole suction!
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define MAX_FDN 8192u
#define FDN_MASK 8191u
#define DIFF_LEN 1024u
#define DIFF_MASK 1023u

struct bh_state {
    float diff[6][DIFF_LEN];
    uint32_t diff_p[6];
    float fdn[4][MAX_FDN];
    uint32_t wpos;
    float lp[4];
    float hp[4];
    float mod_ph;
    float bypass_mix;
    float sr;
};

static const uint32_t DIFF_DEL[6] = { 131, 223, 337, 463, 599, 733 };
static const float FDN_BASE[4]    = { 1543.0f, 2137.0f, 2897.0f, 3821.0f };

static const struct wvfx_param bh_params[] = {
    { "Gravity", -100.0f, 100.0f,   2.0f,  68.0f, 0, 0, 0, 0, 0, "%.0f%%" },
    { "Size",      20.0f, 150.0f,   2.0f, 100.0f, 1, 0, 0, 0, 0, "%.0f%%" },
    { "Mod",        0.0f, 100.0f,   1.0f,  55.0f, 2, 0, 0, 0, 0, "%.0f%%" },
    { "Hi Cut",  1500.0f, 14000.0f, 100.0f, 7200.0f, 3, 0, 0, 0, 0, "%.0f Hz" },
    { "Lo Cut",    40.0f,  600.0f,  10.0f,  110.0f, 4, 0, 0, 0, 0, "%.0f Hz" },
    { "Mix",        0.0f,  100.0f,   1.0f,   45.0f, 5, 0, 0, 0, 0, "%.0f%%" },
};

static inline float read_fdn(const float *buf, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float f = pos - (float)i0;
    uint32_t a = (uint32_t)i0 & FDN_MASK;
    uint32_t b = (a + 1u) & FDN_MASK;
    return buf[a] + (buf[b] - buf[a]) * f;
}

static int bh_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct bh_state *st = (struct bh_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->bypass_mix = 1.0f;
    *(struct bh_state **)state = st;
    return 0;
}

static void bh_process(void *state, const struct wvfx_io *io)
{
    struct bh_state *st = *(struct bh_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f)
        return;

    float grav   = wvfx_clamp(io->knobs[0], -100.0f, 100.0f) * 0.01f;
    float size   = wvfx_clamp(io->knobs[1], 20.0f, 150.0f) * 0.01f;
    float mod    = wvfx_clamp(io->knobs[2], 0.0f, 100.0f) * 0.01f;
    float hi_hz  = wvfx_clamp(io->knobs[3], 1500.0f, 14000.0f);
    float lo_hz  = wvfx_clamp(io->knobs[4], 40.0f, 600.0f);
    float mix    = wvfx_clamp(io->knobs[5], 0.0f, 100.0f) * 0.01f;

    float lp_a = 1.0f - wvm_expf(-6.2831853f * hi_hz / st->sr);
    float hp_a = 1.0f - wvm_expf(-6.2831853f * lo_hz / st->sr);
    if (lp_a > 0.98f) lp_a = 0.98f;
    if (hp_a > 0.50f) hp_a = 0.50f;

    /* Positive gravity = lush forward decay up to 0.97; Negative = reverse-suction bloom! */
    float ag = wvm_fabsf(grav);
    float fb = (grav >= 0.0f) ? (0.50f + 0.47f * ag) : (0.58f + 0.35f * ag);
    float diff_g = (grav >= 0.0f) ? 0.66f : -0.72f; /* negative allpass creates reverse-bloom swell */
    float mod_amp = mod * 26.0f * size;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];
        float s = 0.5f * (dl + dr);

        /* 6-stage massive cosmic diffuser */
        for (int k = 0; k < 6; k++) {
            uint32_t p = st->diff_p[k];
            uint32_t del = (uint32_t)((float)DIFF_DEL[k] * (0.5f + 0.5f * size));
            if (del >= DIFF_LEN - 2u) del = DIFF_LEN - 2u;
            float d = st->diff[k][(p - del) & DIFF_MASK];
            float v = s + diff_g * d;
            st->diff[k][p & DIFF_MASK] = v;
            st->diff_p[k] = p + 1u;
            s = d - diff_g * v;
        }

        st->mod_ph += 0.42f / st->sr;
        if (st->mod_ph >= 1.0f) st->mod_ph -= 1.0f;
        float ph = 6.2831853f * st->mod_ph;
        float m0 = wvm_sinf(ph);
        float m1 = wvm_cosf(ph);
        float m2 = wvm_sinf(ph * 1.37f + 1.1f);
        float m3 = wvm_cosf(ph * 0.83f + 2.3f);
        float mods[4] = { m0, m1, m2, m3 };

        float y[4];
        float wp = (float)st->wpos;
        for (int i = 0; i < 4; i++) {
            float d = FDN_BASE[i] * size + mods[i] * mod_amp;
            if (d < 64.0f) d = 64.0f;
            if (d > (float)(MAX_FDN - 8u)) d = (float)(MAX_FDN - 8u);
            float raw = read_fdn(st->fdn[i], wp - d);
            st->lp[i] += lp_a * (raw - st->lp[i]);
            st->hp[i] += hp_a * (st->lp[i] - st->hp[i]);
            y[i] = st->lp[i] - st->hp[i];
        }

        /* 4x4 orthogonal Hadamard mixing matrix (unitary: factor 0.5) */
        float h0 = 0.5f * ( y[0] + y[1] + y[2] + y[3]);
        float h1 = 0.5f * ( y[0] - y[1] + y[2] - y[3]);
        float h2 = 0.5f * ( y[0] + y[1] - y[2] - y[3]);
        float h3 = 0.5f * ( y[0] - y[1] - y[2] + y[3]);
        float hm[4] = { h0, h1, h2, h3 };

        uint32_t wi = st->wpos & FDN_MASK;
        for (int i = 0; i < 4; i++) {
            float inject = (i & 1) ? -s : s;
            st->fdn[i][wi] = wvm_tanhf(inject * 0.45f + hm[i] * fb);
        }
        st->wpos++;

        float wl = 0.55f * (y[0] + y[2] - 0.5f * y[1]);
        float wr = 0.55f * (y[1] + y[3] - 0.5f * y[0]);

        float dry_g = 1.0f - mix * 0.60f;
        float wet_g = mix * 1.15f;
        x[2 * f]     = dl * (1.0f - bm) + (dl * dry_g + wl * wet_g) * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + (dr * dry_g + wr * wet_g) * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp_blackhole_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_RVB, 0x8A02),
    .menu = WVFX_RVB,
    .nparams = (uint8_t)(sizeof(bh_params) / sizeof(bh_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Blackhole Space",
    .category = "Boutique",
    .params = bh_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct bh_state),
    .init = bh_init,
    .process = bh_process,
    .poll = 0,
};
