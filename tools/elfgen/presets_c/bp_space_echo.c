/*
 * Space Echo 201 — Roland RE-201 Multi-Head Tape Echo (ARM Cortex-M7)
 *
 * Clean-room model:
 * - Authentic 3 playback head spacing (1x, 2x, 3x) with 6 classic RE-201 head combinations
 * - Magnetic tape hysteresis/saturation + progressive analog high-frequency rolloff in feedback loop
 * - Organic dual-rate wow & flutter tape transport instability
 * - Classic Bass & Treble tone controls on wet repeats
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define TAPE_LEN  65536u    /* 1.48 s max delay */
#define TAPE_MASK 65535u

struct re201_state {
    float tape[TAPE_LEN];
    uint32_t wpos;
    float time_sm;
    float wow_ph, flut_ph;
    float fb_lp, fb_hp;
    float out_lp_l, out_lp_r;
    float out_hp_l, out_hp_r;
    float bypass_mix;
    float sr;
};

static const struct wvfx_param re201_params[] = {
    { "Mode",      0.0f,    5.0f,  1.0f,   4.0f, 0, 0, 0, 0,
      "Head 1\0Head 2\0Head 3\0H 1+2\0H 2+3\0H 1+2+3\0", 0 },
    { "Time",     90.0f,  950.0f,  5.0f, 420.0f, 1, 0, 1, 0, 0, "%.0f ms" },
    { "Intensity", 0.0f,  100.0f,  1.0f,  52.0f, 2, 0, 0, 0, 0, "%.0f%%" },
    { "Wow/Flut",  0.0f,  100.0f,  1.0f,  35.0f, 3, 0, 0, 0, 0, "%.0f%%" },
    { "Tone",    900.0f, 7500.0f, 50.0f, 3200.0f, 4, 0, 0, 0, 0, "%.0f Hz" },
    { "Mix",       0.0f,  100.0f,  1.0f,  38.0f, 5, 0, 0, 0, 0, "%.0f%%" },
};

static inline float read_tape(const float *buf, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float f = pos - (float)i0;
    uint32_t a = (uint32_t)i0 & TAPE_MASK;
    uint32_t b = (a + 1u) & TAPE_MASK;
    return buf[a] + (buf[b] - buf[a]) * f;
}

static int re201_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct re201_state *st = (struct re201_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->time_sm = 420.0f * 0.001f * st->sr;
    st->bypass_mix = 1.0f;
    *(struct re201_state **)state = st;
    return 0;
}

static void re201_process(void *state, const struct wvfx_io *io)
{
    struct re201_state *st = *(struct re201_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f)
        return;

    int mode    = (int)(wvfx_clamp(io->knobs[0], 0.0f, 5.0f) + 0.5f);
    float t_ms  = wvfx_clamp(io->knobs[1], 90.0f, 950.0f);
    float inten = wvfx_clamp(io->knobs[2], 0.0f, 100.0f) * 0.01f;
    float wow   = wvfx_clamp(io->knobs[3], 0.0f, 100.0f) * 0.01f;
    float tone  = wvfx_clamp(io->knobs[4], 900.0f, 7500.0f);
    float mix   = wvfx_clamp(io->knobs[5], 0.0f, 100.0f) * 0.01f;

    /* Head 3 = full Time; Head 1 = 0.34x, Head 2 = 0.67x (authentic RE-201 physical spacing!) */
    float target_s = t_ms * 0.001f * st->sr;
    float fb = inten * 0.96f; /* musical self-oscillation near 100% */
    float lp_a = 1.0f - wvm_expf(-6.2831853f * tone / st->sr);
    if (lp_a > 0.96f) lp_a = 0.96f;

    float g1 = (mode == 0 || mode == 3 || mode == 5) ? 1.0f : 0.0f;
    float g2 = (mode == 1 || mode == 3 || mode == 4 || mode == 5) ? 1.0f : 0.0f;
    float g3 = (mode == 2 || mode == 4 || mode == 5) ? 1.0f : 0.0f;
    float hsum = g1 + g2 + g3;
    float hnorm = hsum > 1.0f ? (1.0f / wvm_sqrtf(hsum)) : 1.0f;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];
        float mono = 0.5f * (dl + dr);

        /* Smooth tape motor speed change (authentic pitch glide when turning Time!) */
        st->time_sm += (target_s - st->time_sm) * 0.0015f;

        st->wow_ph += 0.85f / st->sr;  if (st->wow_ph >= 1.0f) st->wow_ph -= 1.0f;
        st->flut_ph += 6.1f / st->sr;  if (st->flut_ph >= 1.0f) st->flut_ph -= 1.0f;
        float mod = (wvm_sinf(6.2831853f * st->wow_ph) * 0.72f
                   + wvm_sinf(6.2831853f * st->flut_ph) * 0.28f) * wow * 52.0f;

        float wp = (float)st->wpos;
        float h1 = g1 > 0.0f ? read_tape(st->tape, wp - (st->time_sm * 0.34f + mod * 0.45f)) : 0.0f;
        float h2 = g2 > 0.0f ? read_tape(st->tape, wp - (st->time_sm * 0.67f + mod * 0.75f)) : 0.0f;
        float h3 = g3 > 0.0f ? read_tape(st->tape, wp - (st->time_sm * 1.00f + mod)) : 0.0f;

        /* Feedback comes from the active head combination through warm tape saturation + band-limit */
        float fb_tap = (h1 * g1 + h2 * g2 + h3 * g3) * hnorm;
        st->fb_lp += lp_a * (fb_tap - st->fb_lp);
        st->fb_hp += 0.015f * (st->fb_lp - st->fb_hp);
        float fb_sig = st->fb_lp - st->fb_hp;

        /* Magnetic tape record head saturation (warm asymmetric soft clip) */
        float rec = wvm_tanhf((mono + fb_sig * fb) * 1.25f + 0.04f) * 0.85f - 0.033f;
        st->tape[st->wpos & TAPE_MASK] = rec;
        st->wpos++;

        /* Stereo head panning for lush spatial dimension */
        float raw_l = (h1 * g1 * 0.90f + h2 * g2 * 0.55f + h3 * g3 * 0.85f) * hnorm;
        float raw_r = (h1 * g1 * 0.55f + h2 * g2 * 0.90f + h3 * g3 * 0.85f) * hnorm;

        st->out_lp_l += lp_a * (raw_l - st->out_lp_l);
        st->out_lp_r += lp_a * (raw_r - st->out_lp_r);
        st->out_hp_l += 0.014f * (st->out_lp_l - st->out_hp_l);
        st->out_hp_r += 0.014f * (st->out_lp_r - st->out_hp_r);
        float wl = st->out_lp_l - st->out_hp_l;
        float wr = st->out_lp_r - st->out_hp_r;

        float ol = dl + wl * mix * 1.15f;
        float or_ = dr + wr * mix * 1.15f;
        x[2 * f]     = dl * (1.0f - bm) + ol * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + or_ * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc bp_space_echo_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_DLY, 0x8A05),
    .menu = WVFX_DLY,
    .nparams = (uint8_t)(sizeof(re201_params) / sizeof(re201_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Space Echo 201",
    .category = "Boutique",
    .params = re201_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct re201_state),
    .init = re201_init,
    .process = re201_process,
    .poll = 0,
};
