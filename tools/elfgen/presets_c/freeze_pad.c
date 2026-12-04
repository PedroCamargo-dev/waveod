/*
 * Freeze Pad — Infinite Sustain / Drone Freeze (EHX Freeze / Gamechanger Plus inspired)
 * Clean-room bare-metal ARM Cortex-M7 WaveOD .elf module.
 *
 * - Manual mode: assign "Hold" (Off / Freeze) to any footswitch (momentary or latch!) to capture
 *   and hold any chord infinitely while you solo cleanly over it!
 * - Auto mode: striking a new chord automatically captures and sustains a lush crossfaded ambient pad!
 * - Smooth Hann overlap-add grain playback + gentle stereo micro-chorus for organ/pad smoothness.
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

#define CAP_LEN   8192u
#define CAP_MASK  8191u
#define GRAIN_LEN 4096u     /* 92.8 ms seamless overlap-add drone loop */
#define CHOR_LEN  512u
#define CHOR_MASK 511u

struct freeze_state {
    float live_ring[CAP_LEN];
    float frozen[GRAIN_LEN];
    float chor_l[CHOR_LEN];
    float chor_r[CHOR_LEN];
    uint32_t wpos;
    uint32_t cpos;
    uint32_t grain_pos;
    float lfo_phase;
    float pad_env;          /* 0..1 smooth attack/release envelope */
    float lp_l, lp_r;
    float fast_env, slow_env;
    int was_held;
    int has_capture;
    int auto_cooldown;
    int auto_arm_delay;     /* wait ~100 ms after strum so ring fills with clean sustained chord */
    float bypass_mix;
    float sr;
};

static const struct wvfx_param freeze_params[] = {
    { "Hold",    0.0f,    1.0f,   1.0f,    0.0f, 0, 0, 0, 0, "Off\0Freeze\0", 0 },
    { "Mode",    0.0f,    1.0f,   1.0f,    1.0f, 1, 0, 0, 0, "Manual\0Auto Pad\0", 0 },
    { "Attack", 15.0f, 1500.0f,  15.0f,  180.0f, 2, 0, 0, 0, 0, "%.0f ms" },
    { "Release",30.0f, 2500.0f,  25.0f,  600.0f, 3, 0, 0, 0, 0, "%.0f ms" },
    { "Tone",  800.0f, 9000.0f, 100.0f, 3200.0f, 4, 0, 0, 0, 0, "%.0f Hz" },
    { "Pad Lvl", 0.0f,  100.0f,   1.0f,   72.0f, 5, 0, 0, 0, 0, "%.0f%%" },
    { "Dry Lvl", 0.0f,  100.0f,   1.0f,  100.0f, 6, 0, 0, 0, 0, "%.0f%%" },
};

static void capture_snapshot(struct freeze_state *st)
{
    /* Copy most recent GRAIN_LEN samples from live_ring into frozen buffer */
    uint32_t start = (st->wpos - GRAIN_LEN) & CAP_MASK;
    for (uint32_t i = 0; i < GRAIN_LEN; i++) {
        st->frozen[i] = st->live_ring[(start + i) & CAP_MASK];
    }
    st->has_capture = 1;
}

static inline float read_chor(const float *buf, float pos)
{
    int i0 = (int)wvm_floorf(pos);
    float frac = pos - (float)i0;
    uint32_t a = (uint32_t)i0 & CHOR_MASK;
    uint32_t b = (a + 1u) & CHOR_MASK;
    return buf[a] + (buf[b] - buf[a]) * frac;
}

static int freeze_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)knobs;
    struct freeze_state *st = (struct freeze_state *)buffer;
    if (!st) return WVFX_ERR_NO_MEMORY;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->bypass_mix = 1.0f;
    *(struct freeze_state **)state = st;
    return 0;
}

static void freeze_process(void *state, const struct wvfx_io *io)
{
    struct freeze_state *st = *(struct freeze_state **)state;
    if (!st) return;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f)
        return;

    int hold      = (int)(wvfx_clamp(io->knobs[0], 0.0f, 1.0f) + 0.5f);
    int auto_mode = (int)(wvfx_clamp(io->knobs[1], 0.0f, 1.0f) + 0.5f);
    float att_ms  = wvfx_clamp(io->knobs[2], 15.0f, 1500.0f);
    float rel_ms  = wvfx_clamp(io->knobs[3], 30.0f, 2500.0f);
    float tone_hz = wvfx_clamp(io->knobs[4], 800.0f, 9000.0f);
    float pad_lvl = wvfx_clamp(io->knobs[5], 0.0f, 100.0f) * 0.01f;
    float dry_lvl = wvfx_clamp(io->knobs[6], 0.0f, 100.0f) * 0.01f;

    float att_step = 1.0f / (att_ms * 0.001f * st->sr);
    float rel_step = 1.0f / (rel_ms * 0.001f * st->sr);
    float lp_a = 1.0f - wvm_expf(-6.2831853f * tone_hz / st->sr);
    if (lp_a > 0.99f) lp_a = 0.99f;

    /* Manual trigger on rising edge of Hold */
    if (!auto_mode && hold && !st->was_held) {
        capture_snapshot(st);
    }
    st->was_held = hold;

    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);
    const float inv_g = 1.0f / (float)GRAIN_LEN;

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        float dl = x[2 * f];
        float dr = x[2 * f + 1];
        float mono = 0.5f * (dl + dr);

        /* Continuously feed capture ring */
        st->live_ring[st->wpos & CAP_MASK] = mono;
        st->wpos++;

        /* Auto-pad chord detector: arm a 100 ms capture delay after strum onset so ring fills with clean chord */
        float am = wvm_fabsf(mono);
        st->fast_env += (am - st->fast_env) * (am > st->fast_env ? 0.04f : 0.0015f);
        st->slow_env += (am - st->slow_env) * 0.0004f;
        if (st->auto_cooldown > 0) st->auto_cooldown--;
        if (auto_mode && st->auto_cooldown == 0 && st->auto_arm_delay == 0 &&
            st->fast_env > 0.025f && st->fast_env > st->slow_env * 1.5f) {
            st->auto_arm_delay = 4400; /* ~100 ms after attack: skips pick click & fills full 4096-sample grain */
            st->auto_cooldown = 20000; /* ~450 ms debounce */
        }
        if (st->auto_arm_delay > 0) {
            st->auto_arm_delay--;
            if (st->auto_arm_delay == 0 && st->fast_env > 0.012f) {
                capture_snapshot(st);
            }
        }

        int active = (auto_mode && st->has_capture) || (hold && st->has_capture);
        if (active) {
            st->pad_env += att_step;
            if (st->pad_env > 1.0f) st->pad_env = 1.0f;
        } else {
            st->pad_env -= rel_step;
            if (st->pad_env < 0.0f) st->pad_env = 0.0f;
        }

        float pad_l = 0.0f, pad_r = 0.0f;
        if (st->pad_env > 1e-5f && st->has_capture) {
            /* Two overlapping 50%-shifted Hann-windowed reads from the frozen capture = seamless drone! */
            uint32_t i1 = st->grain_pos;
            uint32_t i2 = (i1 + (GRAIN_LEN / 2u)) & (GRAIN_LEN - 1u);
            float p1 = (float)i1 * inv_g;
            float w1 = 0.5f - 0.5f * wvm_cosf(6.2831853f * p1);
            float w2 = 1.0f - w1;
            float drone = st->frozen[i1] * w1 + st->frozen[i2] * w2;
            st->grain_pos = (st->grain_pos + 1u) & (GRAIN_LEN - 1u);

            /* Subtle lush stereo chorus on the pad so it breathes like a real synthesizer/organ pad */
            st->chor_l[st->cpos & CHOR_MASK] = drone;
            st->chor_r[st->cpos & CHOR_MASK] = drone;
            st->cpos++;
            st->lfo_phase += 0.48f / st->sr;
            if (st->lfo_phase >= 1.0f) st->lfo_phase -= 1.0f;
            float s = wvm_sinf(6.2831853f * st->lfo_phase);
            float c = wvm_cosf(6.2831853f * st->lfo_phase);
            float cl = read_chor(st->chor_l, (float)(st->cpos - 1u) - (120.0f + s * 42.0f));
            float cr = read_chor(st->chor_r, (float)(st->cpos - 1u) - (140.0f + c * 42.0f));

            st->lp_l += lp_a * ((drone * 0.55f + cl * 0.55f) - st->lp_l);
            st->lp_r += lp_a * ((drone * 0.55f + cr * 0.55f) - st->lp_r);

            float g = st->pad_env * pad_lvl * 1.25f;
            pad_l = st->lp_l * g;
            pad_r = st->lp_r * g;
        }

        float ol = dl * dry_lvl + pad_l;
        float or_ = dr * dry_lvl + pad_r;
        x[2 * f]     = dl * (1.0f - bm) + ol * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + or_ * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc f_freeze_pad_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_FX, 0x89B2),
    .menu = WVFX_FX,
    .nparams = (uint8_t)(sizeof(freeze_params) / sizeof(freeze_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "Freeze Pad",
    .category = "Freeze",
    .params = freeze_params,
    .state_size = (uint32_t)sizeof(void *),
    .buffer_size = (uint32_t)sizeof(struct freeze_state),
    .init = freeze_init,
    .process = freeze_process,
    .poll = 0,
};
