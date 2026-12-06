/*
 * SL-2 Slicer — Rhythmic Stereo Step Slicer / Gate Tremolo (Boss SL-2 inspired)
 * Clean-room bare-metal ARM Cortex-M7 WaveOD .elf module.
 *
 * 10 musical 16-step groove patterns, Tempo (BPM synced!), Duty cycle, click-free Attack,
 * and Mono / Ping-Pong / Wide Stereo panning modes.
 */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);

struct slicer_state {
    float step_phase;       /* 0..16 across 16 sixteenth-note steps (1 bar) */
    float env_l, env_r;
    float bypass_mix;
    float sr;
};

/* 10 rhythmic 16-step patterns: 0 = mute, 1 = accent/full, 2 = soft ghost, 3 = pan L, 4 = pan R */
static const uint8_t PATTERNS[10][16] = {
    { 1,0,1,0, 1,0,1,0, 1,0,1,0, 1,0,1,0 }, /* 0: 8th Pulse */
    { 1,1,1,1, 1,1,1,1, 1,1,1,1, 1,1,1,1 }, /* 1: 16th Stutter */
    { 1,0,1,1, 0,1,1,0, 1,0,1,1, 0,1,0,1 }, /* 2: Trance Gate */
    { 1,0,0,1, 0,0,1,0, 1,0,0,1, 0,1,1,0 }, /* 3: Funk Synco */
    { 1,0,1,0, 0,1,1,0, 1,0,1,0, 0,1,1,1 }, /* 4: Gallop */
    { 3,0,4,0, 3,0,4,0, 3,0,4,0, 3,0,4,0 }, /* 5: Ping-Pong 8th */
    { 3,4,3,4, 0,3,4,0, 3,4,3,4, 3,0,4,4 }, /* 6: Ping-Pong 16th */
    { 1,0,0,1, 0,0,1,0, 0,1,0,0, 1,0,1,0 }, /* 7: Dotted 8th */
    { 1,2,0,1, 2,0,1,2, 1,0,2,1, 0,1,2,0 }, /* 8: Dynamic Ghost */
    { 3,3,0,4, 1,0,3,4, 0,1,4,4, 3,0,1,0 }, /* 9: Glitch Break */
};

static const struct wvfx_param slicer_params[] = {
    { "Pattern", 0.0f,   9.0f,  1.0f,   2.0f, 0, 0, 0, 0,
      "8th\016th\0Trance\0Funk\0Gallop\0Ping 8\0Ping 16\0Dot 8th\0Ghost\0Glitch\0", 0 },
    { "Tempo",  40.0f, 240.0f,  1.0f, 120.0f, 1, 0, 1, 0, 0, "%.0f BPM" },
    { "Duty",   15.0f,  95.0f,  1.0f,  58.0f, 2, 0, 0, 0, 0, "%.0f%%" },
    { "Attack",  1.0f,  35.0f,  1.0f,   5.0f, 3, 0, 0, 0, 0, "%.0f ms" },
    { "Stereo",  0.0f,   2.0f,  1.0f,   1.0f, 4, 0, 0, 0, "Mono\0Bounce\0Wide\0", 0 },
    { "Mix",     0.0f, 100.0f,  1.0f,  90.0f, 5, 0, 0, 0, 0, "%.0f%%" },
};

static int slicer_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)buffer;
    (void)knobs;
    struct slicer_state *st = (struct slicer_state *)state;
    memset(st, 0, sizeof(*st));
    st->sr = env->rate > 0.0f ? env->rate : 44100.0f;
    st->bypass_mix = 1.0f;
    return 0;
}

static void slicer_process(void *state, const struct wvfx_io *io)
{
    struct slicer_state *st = (struct slicer_state *)state;
    int frames = io->frames;
    if (frames <= 0) return;
    if (frames > WVFX_MAX_FRAMES) frames = WVFX_MAX_FRAMES;

    float target_bp = io->enabled ? 1.0f : 0.0f;
    if (target_bp == 0.0f && st->bypass_mix == 0.0f)
        return;

    int pat_idx = (int)(wvfx_clamp(io->knobs[0], 0.0f, 9.0f) + 0.5f);
    float bpm   = wvfx_clamp(io->knobs[1], 40.0f, 240.0f);
    float duty  = wvfx_clamp(io->knobs[2], 15.0f, 95.0f) * 0.01f;
    float att_ms= wvfx_clamp(io->knobs[3], 1.0f, 35.0f);
    int st_mode = (int)(wvfx_clamp(io->knobs[4], 0.0f, 2.0f) + 0.5f);
    float mix   = wvfx_clamp(io->knobs[5], 0.0f, 100.0f) * 0.01f;

    /* 4 sixteenth-note steps per beat -> steps/sec = bpm / 15 */
    float step_inc = (bpm / 15.0f) / st->sr;
    float env_a = 1.0f - wvm_expf(-1.0f / (att_ms * 0.001f * st->sr));
    if (env_a > 0.99f) env_a = 0.99f;

    const uint8_t *pat = PATTERNS[pat_idx];
    float *x = io->io;
    float bm = st->bypass_mix;
    float dbm = wvfx_ramp_step(bm, target_bp, frames);

    for (int f = 0; f < frames; f++) {
        bm += dbm;
        int step = (int)st->step_phase;
        if (step < 0) step = 0;
        if (step > 15) step = 15;
        float frac = st->step_phase - (float)step;

        uint8_t cell = pat[step];
        float gl = 0.0f, gr = 0.0f;
        if (cell != 0 && frac < duty) {
            float amp = (cell == 2) ? 0.52f : 1.0f;
            if (cell == 3) {
                gl = amp;
                gr = (st_mode == 0) ? amp : 0.12f * amp;
            } else if (cell == 4) {
                gl = (st_mode == 0) ? amp : 0.12f * amp;
                gr = amp;
            } else if (st_mode == 1) {
                /* Bounce mode alternates L/R on even/odd active steps */
                gl = (step & 1) ? 0.25f * amp : amp;
                gr = (step & 1) ? amp : 0.25f * amp;
            } else if (st_mode == 2) {
                /* Wide hard ping-pong */
                gl = (step & 1) ? 0.0f : amp;
                gr = (step & 1) ? amp : 0.0f;
            } else {
                gl = amp;
                gr = amp;
            }
        }

        st->env_l += env_a * (gl - st->env_l);
        st->env_r += env_a * (gr - st->env_r);

        st->step_phase += step_inc;
        if (st->step_phase >= 16.0f) st->step_phase -= 16.0f;

        float dl = x[2 * f];
        float dr = x[2 * f + 1];
        float ol = dl * (1.0f - mix + mix * st->env_l);
        float or_ = dr * (1.0f - mix + mix * st->env_r);

        x[2 * f]     = dl * (1.0f - bm) + ol * bm;
        x[2 * f + 1] = dr * (1.0f - bm) + or_ * bm;
    }
    st->bypass_mix = target_bp;
}

const struct wvfx_desc f_sl2_slicer_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_MOD, 0x89B3),
    .menu = WVFX_MOD,
    .nparams = (uint8_t)(sizeof(slicer_params) / sizeof(slicer_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "SL-2 Slicer",
    .category = "Slicer",
    .params = slicer_params,
    .state_size = (uint32_t)sizeof(struct slicer_state),
    .buffer_size = 0,
    .init = slicer_init,
    .process = slicer_process,
    .poll = 0,
};
