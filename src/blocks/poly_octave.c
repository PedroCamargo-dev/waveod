/*
 * Poly Octave (FX › Poly Octave, waveod's): octaves below and above the signal that follow chords, on the
 * multi-resolution vocoder (shifter/mrv.h, docs/poly_shift.md; docs/poly_octave.md). One analysis feeds the four voices, -2, -1, +1 and +2 octaves: each is one more copy of
 * every partial's bins into the same output spectrum, so the four share one inverse transform; a voice at 0 % is
 * not made.
 *
 *   - Dry, Sub 2, Sub 1, Up 1, Up 2: the levels of the signal and of each voice, 0..100 %.
 *   - Level: the block's output.
 *   - Response: how long the low notes' frames overlap (Fast / Medium / Smooth, as in Poly Shift): the delay of
 *     the low notes against how well close low notes are told apart.
 * The voices' level is matched to what their levels ask of the input's (150 ms, -6..+4 dB). They come 6 to 48 ms
 * after the signal, by the note and Response; the signal itself passes without delay. The input is mono (left
 * and right averaged); the voices go to both sides, the signal keeps its own. Bypassed it passes the signal (a
 * 5 ms fade) and the engine rests; it starts from silence when switched on.
 *
 *   Dry %  Sub 2 %  Sub 1 %  Up 1 %  Up 2 %  Level dB  Response (Fast, Medium, Smooth)
 */
#include "sdk/wvfx.h"
#define MV_VOICES 4
#include "shifter/mrv.h"

enum { K_DRY, K_SUB2, K_SUB1, K_UP1, K_UP2, K_LEVEL, K_RESP, NKNOBS };

static const struct wvfx_param params[] = {
    { "Dry", 0.0f, 100.0f, 1.0f, 100.0f, K_DRY, 0, 0, 0, 0, "%.0f%%" },
    { "Sub 2", 0.0f, 100.0f, 1.0f, 0.0f, K_SUB2, 0, 0, 0, 0, "%.0f%%" },
    { "Sub 1", 0.0f, 100.0f, 1.0f, 100.0f, K_SUB1, 0, 0, 0, 0, "%.0f%%" },
    { "Up 1", 0.0f, 100.0f, 1.0f, 0.0f, K_UP1, 0, 0, 0, 0, "%.0f%%" },
    { "Up 2", 0.0f, 100.0f, 1.0f, 0.0f, K_UP2, 0, 0, 0, 0, "%.0f%%" },
    { "Level", -20.0f, 20.0f, 0.5f, 0.0f, K_LEVEL, 0, 0, 0, 0, "%.1f dB" },
    { "Response", 0.0f, 2.0f, 1.0f, 1.0f, K_RESP, 0, 0, 0, "Fast\0Medium\0Smooth\0", 0 },
};

#define SMOOTH_MS 5.0f                          /* the bypass fade */
#define MATCH_MS  150.0f                        /* the level match's time */
#define MATCH_LO  0.5f                          /* and its range: -6 dB .. */
#define MATCH_HI  1.6f                          /* .. +4 dB (an octave up loses what would land above the top) */

static const float RATIO[MV_VOICES] = { 0.25f, 0.5f, 2.0f, 4.0f };
static const uint8_t KNOB[MV_VOICES] = { K_SUB2, K_SUB1, K_UP1, K_UP2 };

/* the tiers' falls by Response, the highest tier first (as Poly Shift's) */
static const int FALLS[3][MV_TIERS] = {
    { 64, 64, 32, 16, 16 },
    { 64, 64, 32, 24, 24 },
    { 64, 64, 32, 24, 32 },
};

struct state {
    struct mv mv;
    int live;                                   /* the engine is running */
    int resp;                                   /* what it was set up for */
    float ein, eout, gm;                        /* input and output power, the level match's gain */
    float am;                                   /* the match's per-block coefficient */
    float dry, lv;                              /* the gains at the end of the last block */
    float on;                                   /* 0..1: the bypass fade */
    float rate;
};

static inline float root(float x)
{
#if defined(__ARM_FP)
    float y;
    __asm__("vsqrt.f32 %0, %1" : "=t"(y) : "t"(x));
    return y;
#else
    return __builtin_sqrtf(x);
#endif
}

/* Which tiers come out at twice their rate, by the voices that sound: with Up 2 all but the highest (which then
   stops at 10 kHz), with Up 1 the highest, else none. The engine changes over without a break. */
static void rates(const float *k, int *mul)
{
    const int up2 = k[K_UP2] > 0.0f, up1 = k[K_UP1] > 0.0f;
    for (int i = 0; i < MV_TIERS; i++)
        mul[i] = up2 ? (i ? 2 : 1) : up1 && i == 0 ? 2 : 1;
}

static void setup(struct state *s, const float *k)
{
    int mul[MV_TIERS];
    s->resp = (int)wvfx_clamp(k[K_RESP] + 0.5f, 0.0f, 2.0f);
    rates(k, mul);
    mv_config(&s->mv, FALLS[s->resp], mul);
    s->ein = s->eout = 0.0f;
    s->gm = 1.0f;
    s->live = 1;
}

static int init(void *state, void *buffer, const struct wvfx_env *env, const float *k)
{
    struct state *s = state;
    (void)buffer;
    if (env->max_frames != MV_BLOCK)
        return -1;                              /* the engine's frames are laid out on blocks of 64 */
    s->rate = env->rate;
    s->am = 1.0f - wvfx_coef(MATCH_MS, env->rate / (float)MV_BLOCK);
    s->dry = wvfx_clamp(k[K_DRY] * 0.01f, 0.0f, 1.0f);
    s->lv = wvfx_db(k[K_LEVEL]);
    s->on = 0.0f;
    mv_tables(&s->mv);
    setup(s, k);
    return 0;
}

static void process(void *state, const struct wvfx_io *io)
{
    struct state *s = state;
    const float *k = io->knobs;
    const int n = io->frames;
    float *p = io->io;
    if (n != MV_BLOCK)
        return;
    if (!io->enabled && s->on == 0.0f) {
        s->live = 0;                            /* the engine rests and starts afresh */
        return;
    }
    if (s->resp != (int)wvfx_clamp(k[K_RESP] + 0.5f, 0.0f, 2.0f)) {
        setup(s, k);                            /* another Response: its windows, then silence */
    } else if (!s->live) {
        mv_reset(&s->mv);                       /* switched on again: from silence */
        s->ein = s->eout = 0.0f;
        s->gm = 1.0f;
        s->live = 1;
    }
    int mul[MV_TIERS];
    rates(k, mul);
    mv_set_mul(&s->mv, mul);
    float x[MV_BLOCK], y[MV_BLOCK], g[MV_VOICES], want = 0.0f;
    for (int f = 0; f < n; f++)
        x[f] = 0.5f * (p[2 * f] + p[2 * f + 1]);
    for (int v = 0; v < MV_VOICES; v++) {
        g[v] = wvfx_clamp(k[KNOB[v]] * 0.01f, 0.0f, 1.0f);
        want += g[v] * g[v];
    }
    mv_run(&s->mv, x, RATIO, g, y);
    /* the level match: the voices' power brought to what their levels ask of the input's */
    float pi = 0.0f, po = 0.0f;
    for (int f = 0; f < n; f++) {
        pi += x[f] * x[f];
        po += y[f] * y[f];
    }
    s->ein += s->am * (pi - s->ein);
    s->eout += s->am * (po - s->eout);
    const float gt = wvfx_clamp(root((want * s->ein + 1e-12f) / (s->eout + 1e-12f)), MATCH_LO, MATCH_HI);
    const float dg = (gt - s->gm) / (float)n;
    float gm = s->gm;
    for (int f = 0; f < n; f++) {
        gm += dg;
        y[f] *= gm;
    }
    s->gm = gt;
    /* out: the signal and the voices, the level, the bypass fade */
    const float td = wvfx_clamp(k[K_DRY] * 0.01f, 0.0f, 1.0f), tl = wvfx_db(k[K_LEVEL]);
    const float dd = wvfx_ramp_step(s->dry, td, n), dl = wvfx_ramp_step(s->lv, tl, n);
    const float on1 = io->enabled ? 1.0f : 0.0f;
    const float don = 1.0f / (SMOOTH_MS * 0.001f * s->rate);
    float dry = s->dry, lv = s->lv, o = s->on;
    for (int f = 0; f < n; f++) {
        dry += dd;
        lv += dl;
        if (o < on1)
            o = o + don < on1 ? o + don : on1;
        else if (o > on1)
            o = o - don > on1 ? o - don : on1;
        const float gd = 1.0f - o + o * dry * lv, w = o * lv * y[f];
        p[2 * f] = p[2 * f] * gd + w;
        p[2 * f + 1] = p[2 * f + 1] * gd + w;
    }
    s->dry = td;
    s->lv = tl;
    s->on = o;
}

const struct wvfx_desc poly_octave_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_FX, 9),
    .menu = WVFX_FX,
    .nparams = sizeof params / sizeof params[0],
    .name = "Poly Octave",
    .category = "Pitch",
    .params = params,
    .state_size = sizeof(struct state),
    .buffer_size = 0,
    .init = init,
    .process = process,
    .poll = 0,
};
