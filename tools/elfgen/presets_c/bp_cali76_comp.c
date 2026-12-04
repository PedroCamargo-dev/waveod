/*
 * Cali76 FET Comp — Origin Effects Cali76 / UREI 1176 Parallel FET Compressor (ARM Cortex-M7)
 *
 * Clean-room studio FET compressor model:
 * - Ultra-fast FET attack (0.2 ms .. 15 ms) + snappy release (40 ms .. 800 ms)
 * - Classic 1176 Ratios: 4:1, 8:1, 12:1, and iconic "All-Btn" (20:1 aggressive punch + harmonic grit)
 * - Built-in parallel "Dry Blend" (NYC compression: keep natural pick attack + endless sustain!)
 * - Sidechain HPF (keeps low E string punchy without pumping!)
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

struct cali76_state {
    float env_db;
    float sc_hp;
    float bypass_mix;
    float sr;
};

static const float RATIOS[4] = { 4.0f, 8.0f, 12.0f, 20.0f };

static const struct wvfx_param cali76_params[] = {
    { "In / Comp", 0.0f, 100.0f, 1.0f, 52.0f, 0, 0, 0, 0, 0, "%.0f%%" },
    { "Out",       0.0f, 100.0f, 1.0f, 55.0f, 1, 0, 0, 0, 0, "%.0f%%" },
    { "Dry Blend", 0.0f, 100.0f, 1.0f, 35.0f, 2, 0, 0, 0, 0, "%.0f%%" },
    { "Ratio",     0.0f,   3.0f, 1.0f,  0.0f, 3, 0, 0, 0, "4:1\08:1\012:1\0All-Btn\0", 0 },
    { "Attack",    0.2f,  15.0f, 0.2f,  1.8f, 4, 0, 0, 0, 0, "%.1f ms" },
    { "Release",  40.0f, 800.0f,10.0f,180.0f, 5, 0, 0, 0, 0, "%.0f ms" },
};

static int cali76_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)buffer; (void)knobs;
    struct cali76_state *st = (struct cali76_state *)state;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->env_db = -90.0f;
    st->bypass_mix = 1.0f;
    return 0;
}

static void cali76_process(void *state, const struct wvfx_io *io)
{
    struct cali76_state *st = (struct cali76_state *)state;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f)
        return;

    float in_p   = wvfx_clamp(io->knobs[0], 0.0f, 100.0f) * 0.01f;
    float out_p  = wvfx_clamp(io->knobs[1], 0.0f, 100.0f) * 0.01f;
    float dry_b  = wvfx_clamp(io->knobs[2], 0.0f, 100.0f) * 0.01f;
    int r_idx    = (int)(wvfx_clamp(io->knobs[3], 0.0f, 3.0f) + 0.5f);
    float att_ms = wvfx_clamp(io->knobs[4], 0.2f, 15.0f);
    float rel_ms = wvfx_clamp(io->knobs[5], 40.0f, 800.0f);

    /* Input gain drives into fixed -24 dBFS FET threshold (just like a real 1176!) */
    float in_gain = wvm_exp2f((in_p * 30.0f - 4.0f) * (1.0f / 6.0206f));
    float out_gain = wvm_exp2f((out_p * 26.0f - 10.0f) * (1.0f / 6.0206f));
    float ratio = RATIOS[r_idx];
    float slope = 1.0f - (1.0f / ratio);
    float thresh_db = -24.0f;
    float knee = (r_idx == 3) ? 8.0f : 4.0f;

    float att_a = 1.0f - wvm_expf(-1.0f / (att_ms * 0.001f * st->sr));
    float rel_a = 1.0f - wvm_expf(-1.0f / (rel_ms * 0.001f * st->sr));

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];

        /* Sidechain HPF @ 110 Hz so low strings stay tight & punchy */
        float mono = 0.5f * (dl + dr) * in_gain;
        st->sc_hp += 0.015f * (mono - st->sc_hp);
        float sc = wvm_fabsf(mono - st->sc_hp);

        float lvl_db = (sc > 1e-5f) ? (6.0205999f * wvm_log2f(sc)) : -100.0f;
        float coeff = (lvl_db > st->env_db) ? att_a : rel_a;
        st->env_db += coeff * (lvl_db - st->env_db);

        /* Soft-knee FET gain reduction */
        float over = st->env_db - thresh_db;
        float gr_db = 0.0f;
        if (over > knee * 0.5f) {
            gr_db = over * slope;
        } else if (over > -knee * 0.5f) {
            float u = over + knee * 0.5f;
            gr_db = (u * u / (2.0f * knee)) * slope;
        }

        float gr = wvm_exp2f(-gr_db * (1.0f / 6.0206f));
        /* Subtle FET class-A transformer warmth (slightly stronger in All-Btn mode!) */
        float sat = (r_idx == 3) ? 1.45f : 1.08f;
        float wl = wvm_tanhf(dl * in_gain * gr * sat) * (out_gain / sat);
        float wr = wvm_tanhf(dr * in_gain * gr * sat) * (out_gain / sat);

        /* Parallel NYC Dry Blend */
        float ol = dl * dry_b + wl * (1.0f - dry_b * 0.55f);
        float or_ = dr * dry_b + wr * (1.0f - dry_b * 0.55f);
        x[2 * f]     = dl * (1.0f - bm) + ol * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + or_ * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp_cali76_comp_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_DYN, 0x8A09),
    .menu = WVFX_DYN,
    .nparams = (uint8_t)(sizeof(cali76_params) / sizeof(cali76_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Cali76 FET Comp",
    .category = "Boutique",
    .params = cali76_params,
    .state_size = (uint32_t)sizeof(struct cali76_state),
    .buffer_size = 0,
    .init = cali76_init,
    .process = cali76_process,
    .poll = 0,
};
