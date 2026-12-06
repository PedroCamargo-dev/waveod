/*
 * Vintage Spring — Fender 6G15 / SurfyBear Authentic Spring Tank Reverb (ARM Cortex-M7)
 *
 * Clean-room physical-inspired model:
 * - Tube driver saturation ("Dwell") pushing a 12-stage dispersive allpass chirp chain
 *   (creates the unmistakable metallic spring "drip / boing" on pick transients!)
 * - 3 coupled spring delay lines (short/med/long Accutronics 3-spring tank) with high-frequency
 *   spring damping & classic surf tone filter.
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define NCHIRP 12
#define SP1 1907
#define SP2 2311
#define SP3 2687

struct spring_state {
    float chirp_z[NCHIRP];
    float sp1[SP1], sp2[SP2], sp3[SP3];
    uint32_t p1, p2, p3;
    float lp1, lp2, lp3;
    float hp_out, lp_out;
    float bypass_mix;
    float sr;
};

static const struct wvfx_param spring_params[] = {
    { "Dwell",   10.0f,  100.0f,   1.0f,  62.0f, 0, 0, 0, 0, 0, "%.0f%%" },
    { "Drip",     0.0f,  100.0f,   1.0f,  65.0f, 1, 0, 0, 0, 0, "%.0f%%" },
    { "Tone",  1200.0f, 8000.0f, 100.0f, 3800.0f, 2, 0, 0, 0, 0, "%.0f Hz" },
    { "Mix",      0.0f,  100.0f,   1.0f,  38.0f, 3, 0, 0, 0, 0, "%.0f%%" },
    { "Level",    0.0f,  150.0f,   1.0f, 100.0f, 4, 0, 0, 0, 0, "%.0f%%" },
};

static int spring_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct spring_state *st = (struct spring_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->bypass_mix = 1.0f;
    *(struct spring_state **)state = st;
    return 0;
}

static void spring_process(void *state, const struct wvfx_io *io)
{
    struct spring_state *st = *(struct spring_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f)
        return;

    float dwell   = wvfx_clamp(io->knobs[0], 10.0f, 100.0f) * 0.01f;
    float drip    = wvfx_clamp(io->knobs[1], 0.0f, 100.0f) * 0.01f;
    float tone_hz = wvfx_clamp(io->knobs[2], 1200.0f, 8000.0f);
    float mix     = wvfx_clamp(io->knobs[3], 0.0f, 100.0f) * 0.01f;
    float level   = wvfx_clamp(io->knobs[4], 0.0f, 150.0f) * 0.01f;

    /* 1st-order allpass dispersion coefficient: creates classic surf spring chirp */
    float ap_c = 0.62f + drip * 0.22f;
    float fb = 0.64f + dwell * 0.31f;
    float drv = 1.0f + dwell * 2.2f;
    float lp_a = 1.0f - wvm_expf(-6.2831853f * tone_hz / st->sr);
    if (lp_a > 0.96f) lp_a = 0.96f;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];
        float mono = 0.5f * (dl + dr);

        /* Tube spring driver (warm 6K6/12AT7 drive into tank) */
        float driven = wvm_tanhf(mono * drv) * (0.75f / drv + 0.30f);

        /* 12-stage dispersive allpass chain = authentic metallic spring chirp/drip */
        float s = driven;
        for (int k = 0; k < NCHIRP; k++) {
            float z = st->chirp_z[k];
            float y = -ap_c * s + z;
            st->chirp_z[k] = s + ap_c * y;
            s = y;
        }

        /* 3 coupled springs (Accutronics 3-spring tank) */
        float r1 = st->sp1[st->p1];
        float r2 = st->sp2[st->p2];
        float r3 = st->sp3[st->p3];

        st->lp1 += 0.56f * (r1 - st->lp1);
        st->lp2 += 0.52f * (r2 - st->lp2);
        st->lp3 += 0.48f * (r3 - st->lp3);

        /* Subtle cross-coupling between springs */
        float c1 = st->lp1 * 0.85f - st->lp2 * 0.15f;
        float c2 = st->lp2 * 0.85f + st->lp3 * 0.15f;
        float c3 = st->lp3 * 0.85f - st->lp1 * 0.15f;

        st->sp1[st->p1] = wvm_tanhf(s * 0.65f + c1 * fb);
        st->sp2[st->p2] = wvm_tanhf(-s * 0.60f + c2 * fb * 0.96f);
        st->sp3[st->p3] = wvm_tanhf(s * 0.55f + c3 * fb * 0.92f);

        st->p1++; if (st->p1 >= SP1) st->p1 = 0;
        st->p2++; if (st->p2 >= SP2) st->p2 = 0;
        st->p3++; if (st->p3 >= SP3) st->p3 = 0;

        float raw_l = 0.55f * (r1 - 0.7f * r2 + 0.5f * r3);
        float raw_r = 0.55f * (r2 - 0.7f * r3 + 0.5f * r1);
        float raw_m = 0.5f * (raw_l + raw_r);

        /* Classic spring tank bandpass (160 Hz .. tone_hz) */
        st->lp_out += lp_a * (raw_m - st->lp_out);
        st->hp_out += 0.022f * (st->lp_out - st->hp_out);
        float body = st->lp_out - st->hp_out;

        /* Slight stereo tank shimmer while keeping classic spring focus */
        float wl = body + (raw_l - raw_m) * 0.35f;
        float wr = body + (raw_r - raw_m) * 0.35f;

        float dry_g = 1.0f - mix * 0.45f;
        float wet_g = mix * 1.25f;
        x[2 * f]     = dl * (1.0f - bm) + (dl * dry_g + wl * wet_g) * level * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + (dr * dry_g + wr * wet_g) * level * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp_spring_tank_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_RVB, 0x8A03),
    .menu = WVFX_RVB,
    .nparams = (uint8_t)(sizeof(spring_params) / sizeof(spring_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Vintage Spring",
    .category = "Boutique",
    .params = spring_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct spring_state),
    .init = spring_init,
    .process = spring_process,
    .poll = 0,
};
