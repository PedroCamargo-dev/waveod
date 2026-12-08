/*
 * Ambient Bloom — Auto-Swelling Cinematic Reverb (Strymon NightSky / Bloom inspired, ARM Cortex-M7)
 *
 * Clean-room DSP:
 * - Dynamic attack-ducker/bloom envelope delays the reverb surge so chords bloom behind your playing!
 * - 6-stage massive diffuser + 4-line modulated Hadamard FDN + optional ethereal +1 Oct shimmer voice
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define DIFF_LEN 1024u
#define DIFF_MASK 1023u
#define FDN_LEN 8192u
#define FDN_MASK 8191u
#define SHIM_LEN 4096u
#define SHIM_MASK 4095u
#define SHIM_WIN 1024.0f

struct bloom_state {
    float diff[6][DIFF_LEN];
    uint32_t dp[6];
    float fdn[4][FDN_LEN];
    uint32_t fw;
    float lp[4], hp[4];
    float shim_buf[SHIM_LEN];
    uint32_t sw;
    float s_ph;
    float mod_ph;
    float fast_env;
    float bloom_gain;
    float bypass_mix;
    float sr;
};

static const uint32_t D_DEL[6] = { 181, 293, 419, 577, 739, 887 };
static const float F_DEL[4] = { 1823.0f, 2503.0f, 3319.0f, 4217.0f };

static const struct wvfx_param bloom_params[] = {
    { "Bloom",    60.0f,  900.0f,  10.0f,  260.0f, 0, 0, 0, 0, 0, "%.0f ms" },
    { "Decay",    20.0f,   98.0f,   1.0f,   82.0f, 1, 0, 0, 0, 0, "%.0f%%" },
    { "Shimmer",   0.0f,  100.0f,   1.0f,   35.0f, 2, 0, 0, 0, 0, "%.0f%%" },
    { "Tone",   1200.0f, 12000.0f, 100.0f, 5400.0f, 3, 0, 0, 0, 0, "%.0f Hz" },
    { "Mod",       0.0f,  100.0f,   1.0f,   55.0f, 4, 0, 0, 0, 0, "%.0f%%" },
    { "Mix",       0.0f,  100.0f,   1.0f,   48.0f, 5, 0, 0, 0, 0, "%.0f%%" },
};

static inline float rd_fdn(const float *b, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float f = pos - (float)i0;
    uint32_t a = (uint32_t)i0 & FDN_MASK;
    uint32_t c = (a + 1u) & FDN_MASK;
    return b[a] + (b[c] - b[a]) * f;
}

static inline float rd_shim(const float *b, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float f = pos - (float)i0;
    uint32_t a = (uint32_t)i0 & SHIM_MASK;
    uint32_t c = (a + 1u) & SHIM_MASK;
    return b[a] + (b[c] - b[a]) * f;
}

static int bloom_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct bloom_state *st = (struct bloom_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->bloom_gain = 1.0f;
    st->bypass_mix = 1.0f;
    *(struct bloom_state **)state = st;
    return 0;
}

static void bloom_process(void *state, const struct wvfx_io *io)
{
    struct bloom_state *st = *(struct bloom_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f) return;

    float bloom_ms = wvfx_clamp(io->knobs[0], 60.0f, 900.0f);
    float dec_p    = wvfx_clamp(io->knobs[1], 20.0f, 98.0f) * 0.01f;
    float shim     = wvfx_clamp(io->knobs[2], 0.0f, 100.0f) * 0.01f;
    float tone_hz  = wvfx_clamp(io->knobs[3], 1200.0f, 12000.0f);
    float mod      = wvfx_clamp(io->knobs[4], 0.0f, 100.0f) * 0.01f;
    float mix      = wvfx_clamp(io->knobs[5], 0.0f, 100.0f) * 0.01f;

    float fb = 0.56f + 0.41f * (1.0f - (1.0f - dec_p) * (1.0f - dec_p));
    float lp_a = 1.0f - wvm_expf(-6.2831853f * tone_hz / st->sr);
    if (lp_a > 0.98f) lp_a = 0.98f;
    float swell_rel = 1.0f - wvm_expf(-1.0f / (bloom_ms * 0.001f * st->sr));
    float mod_amp = mod * 24.0f;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];
        float mono = 0.5f * (dl + dr);

        /* Auto-Bloom envelope: ducks output slightly right on new pick transient, then blooms up! */
        float a = wvm_fabsf(mono);
        float c_env = (a > st->fast_env) ? 0.012f : 0.00045f;
        st->fast_env += c_env * (a - st->fast_env);
        float duck_tgt = 1.0f / (1.0f + st->fast_env * 8.5f);
        float c_bl = (duck_tgt < st->bloom_gain) ? 0.015f : swell_rel;
        st->bloom_gain += c_bl * (duck_tgt - st->bloom_gain);

        /* 6-stage dense cloud diffuser */
        float s = mono;
        for (int k = 0; k < 6; k++) {
            uint32_t p = st->dp[k];
            float d = st->diff[k][(p - D_DEL[k]) & DIFF_MASK];
            float v = s + 0.68f * d;
            st->diff[k][p & DIFF_MASK] = v;
            st->dp[k] = p + 1u;
            s = d - 0.68f * v;
        }

        /* Optional +1 Oct shimmer voice */
        float sh = 0.0f;
        if (shim > 0.01f) {
            st->shim_buf[st->sw & SHIM_MASK] = s * 0.65f + st->lp[0] * 0.45f;
            st->sw++;
            st->s_ph += (1.0f - 2.0f) / SHIM_WIN;
            if (st->s_ph < 0.0f) st->s_ph += 1.0f;
            float p1 = st->s_ph, p2 = p1 + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;
            float w1 = 0.5f - 0.5f * wvm_cosf(6.2831853f * p1);
            float wp = (float)(st->sw - 1u);
            sh = rd_shim(st->shim_buf, wp - (p1 * SHIM_WIN + 4.0f)) * w1
               + rd_shim(st->shim_buf, wp - (p2 * SHIM_WIN + 4.0f)) * (1.0f - w1);
        }

        st->mod_ph += 0.36f / st->sr;
        if (st->mod_ph >= 1.0f) st->mod_ph -= 1.0f;
        float ph = 6.2831853f * st->mod_ph;
        float mods[4] = {
            wvm_sinf(ph), wvm_cosf(ph),
            wvm_sinf(ph * 1.31f + 1.2f), wvm_cosf(ph * 0.79f + 2.4f)
        };

        float y[4];
        float wp = (float)st->fw;
        for (int i = 0; i < 4; i++) {
            float raw = rd_fdn(st->fdn[i], wp - (F_DEL[i] + mods[i] * mod_amp));
            st->lp[i] += lp_a * (raw - st->lp[i]);
            st->hp[i] += 0.012f * (st->lp[i] - st->hp[i]);
            y[i] = st->lp[i] - st->hp[i];
        }

        float h0 = 0.5f * ( y[0] + y[1] + y[2] + y[3]);
        float h1 = 0.5f * ( y[0] - y[1] + y[2] - y[3]);
        float h2 = 0.5f * ( y[0] + y[1] - y[2] - y[3]);
        float h3 = 0.5f * ( y[0] - y[1] - y[2] + y[3]);
        float hm[4] = { h0, h1, h2, h3 };

        float inj = s * 0.48f + sh * shim * 0.34f;
        uint32_t wi = st->fw & FDN_MASK;
        for (int i = 0; i < 4; i++) {
            st->fdn[i][wi] = wvm_tanhf(((i & 1) ? -inj : inj) + hm[i] * fb);
        }
        st->fw++;

        float env_g = 0.25f + 0.85f * st->bloom_gain;
        float wl = 0.58f * (y[0] + y[2] - 0.45f * y[1]) * env_g;
        float wr = 0.58f * (y[1] + y[3] - 0.45f * y[0]) * env_g;

        float dry_g = 1.0f - mix * 0.55f;
        float wet_g = mix * 1.25f;
        x[2 * f]     = dl * (1.0f - bm) + (dl * dry_g + wl * wet_g) * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + (dr * dry_g + wr * wet_g) * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp2_bloom_verb_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_RVB, 0x8B02),
    .menu = WVFX_RVB,
    .nparams = (uint8_t)(sizeof(bloom_params) / sizeof(bloom_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Ambient Bloom",
    .category = "Boutique II",
    .params = bloom_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct bloom_state),
    .init = bloom_init,
    .process = bloom_process,
    .poll = 0,
};
