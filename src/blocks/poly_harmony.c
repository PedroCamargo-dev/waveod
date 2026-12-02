/*
 * Poly Harmony (FX › Poly Harmony, waveod's): two voices at fixed intervals over the signal, which follow
 * chords as well as single notes, on the multi-resolution vocoder (shifter/mrv.h, docs/poly_shift.md;
 * docs/poly_harmony.md). Both voices are made of one analysis and, while they sit at the same place between left
 * and right, of one inverse transform too.
 *
 *   - Dry: the signal's level.
 *   - V1 / V2 Interval (semitones), Fine (cents), Level, Pan: each voice. Interval 0 with a few cents of Fine
 *     doubles the signal.
 *   - Formant: On keeps the input's spectral envelope where it was, so a voice a fifth up does not sound smaller.
 *     Off shifts the envelope with the partials.
 *   - Level: the block's output.
 *   - Response: how long the low notes' frames overlap (Fast / Medium / Smooth, as in Poly Shift).
 * The voices' level is matched to what their levels ask of the input's (150 ms, -6..+4 dB). They come 6 to 48 ms
 * after the signal, by the note and Response. The input is mono (left and right averaged); the signal keeps its
 * own stereo, the voices are panned (balance: the centre is both sides at full level). Voices away from the centre
 * need a second output, which the engine starts and stops without a break; two voices that sound at different
 * places need a second inverse transform as well. An Interval or a Fine turned glides over ~5 ms. Bypassed it
 * passes the signal (a 5 ms fade) and the engine rests; it starts from silence when switched on.
 *
 *   Dry %  V1 st  V1 ct  V1 %  V1 pan  V2 st  V2 ct  V2 %  V2 pan  Formant  Level dB  Response
 */
#include "sdk/wvfx.h"
#define MV_VOICES 2
#define MV_CH 2
#define MV_FORMANT
#include "shifter/mrv.h"

enum {
    K_DRY, K_V1_ST, K_V1_CT, K_V1_LV, K_V1_PAN, K_V2_ST, K_V2_CT, K_V2_LV, K_V2_PAN, K_FORMANT, K_LEVEL, K_RESP,
    NKNOBS
};

static const struct wvfx_param params[] = {
    { "Dry", 0.0f, 100.0f, 1.0f, 100.0f, K_DRY, 0, 0, 0, 0, "%.0f%%" },
    { "V1 Interval", -24.0f, 24.0f, 1.0f, 7.0f, K_V1_ST, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "V1 Fine", -50.0f, 50.0f, 1.0f, 0.0f, K_V1_CT, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "V1 Level", 0.0f, 100.0f, 1.0f, 70.0f, K_V1_LV, 0, 0, 0, 0, "%.0f%%" },
    { "V1 Pan", -100.0f, 100.0f, 1.0f, 0.0f, K_V1_PAN, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "V2 Interval", -24.0f, 24.0f, 1.0f, 12.0f, K_V2_ST, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "V2 Fine", -50.0f, 50.0f, 1.0f, 0.0f, K_V2_CT, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "V2 Level", 0.0f, 100.0f, 1.0f, 0.0f, K_V2_LV, 0, 0, 0, 0, "%.0f%%" },
    { "V2 Pan", -100.0f, 100.0f, 1.0f, 0.0f, K_V2_PAN, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "Formant", 0.0f, 1.0f, 1.0f, 1.0f, K_FORMANT, 0, 0, 0, "Off\0On\0", 0 },
    { "Level", -20.0f, 20.0f, 0.5f, 0.0f, K_LEVEL, 0, 0, 0, 0, "%.1f dB" },
    { "Response", 0.0f, 2.0f, 1.0f, 1.0f, K_RESP, 0, 0, 0, "Fast\0Medium\0Smooth\0", 0 },
};

#define SMOOTH_MS 5.0f                          /* the intervals' glide, the bypass fade */
#define MATCH_MS  150.0f                        /* the level match's time */
#define MATCH_LO  0.5f                          /* and its range: -6 dB .. */
#define MATCH_HI  1.6f                          /* .. +4 dB */
#define MONO_HOLD 128                           /* blocks the second output goes on after the voices came back to the
                                                   centre (186 ms: longer than the engine's delay, so the two are the
                                                   same) */

static const uint8_t K_ST[MV_VOICES] = { K_V1_ST, K_V2_ST }, K_CT[MV_VOICES] = { K_V1_CT, K_V2_CT };
static const uint8_t K_LV[MV_VOICES] = { K_V1_LV, K_V2_LV }, K_PAN[MV_VOICES] = { K_V1_PAN, K_V2_PAN };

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
    int hold;                                   /* blocks left of the second output */
    float semi[MV_VOICES];                      /* each voice's interval, smoothed */
    float ein, eout, gm;                        /* input and output power, the level match's gain */
    float am, cs;                               /* per block: the level match's, the glide's */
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

static float target(const float *k, int v)
{
    return k[K_ST[v]] + 0.01f * k[K_CT[v]];
}

/* Which tiers come out at twice their rate, by the highest voice that sounds (now or where it glides to): above an
   octave up all but the highest (which then stops at 10 kHz), for any shift up the highest, else none. */
static void rates(const struct state *s, const float *k, int *mul)
{
    float top = 0.0f;
    for (int v = 0; v < MV_VOICES; v++)
        if (k[K_LV[v]] > 0.0f) {
            const float t = target(k, v);
            top = t > top ? t : top;
            top = s->semi[v] > top ? s->semi[v] : top;
        }
    for (int i = 0; i < MV_TIERS; i++)
        mul[i] = top > 12.0f ? (i ? 2 : 1) : top > 0.0f && i == 0 ? 2 : 1;
}

static void start(struct state *s, const float *k, int config)
{
    for (int v = 0; v < MV_VOICES; v++)
        s->semi[v] = target(k, v);
    if (config) {
        int mul[MV_TIERS];
        s->resp = (int)wvfx_clamp(k[K_RESP] + 0.5f, 0.0f, 2.0f);
        rates(s, k, mul);
        mv_config(&s->mv, FALLS[s->resp], mul);
    } else {
        mv_reset(&s->mv);
        mv_set_channels(&s->mv, 1);
    }
    s->hold = 0;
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
    const float blocks = env->rate / (float)MV_BLOCK;
    s->am = 1.0f - wvfx_coef(MATCH_MS, blocks);
    s->cs = wvfx_coef(SMOOTH_MS, blocks);
    s->dry = wvfx_clamp(k[K_DRY] * 0.01f, 0.0f, 1.0f);
    s->lv = wvfx_db(k[K_LEVEL]);
    s->on = 0.0f;
    mv_tables(&s->mv);
    start(s, k, 1);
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
    if (s->resp != (int)wvfx_clamp(k[K_RESP] + 0.5f, 0.0f, 2.0f))
        start(s, k, 1);                         /* another Response: its windows, then silence */
    else if (!s->live)
        start(s, k, 0);                         /* switched on again: from silence */
    /* each voice: its ratio (the interval glides), its levels left and right */
    float r[MV_VOICES], g[MV_CH * MV_VOICES], want = 0.0f;
    float pl = 1.0f, pr = 1.0f;                 /* where the voices that sound sit, while it is one place */
    int wide = 0, share = 1, heard = 0;
    for (int v = 0; v < MV_VOICES; v++) {
        const float t = target(k, v);
        float s1 = t + s->cs * (s->semi[v] - t);
        if (s1 - t < 1e-4f && s1 - t > -1e-4f)
            s1 = t;
        s->semi[v] = s1;
        r[v] = wvfx_exp2(s1 * (1.0f / 12.0f));
        const float lv = wvfx_clamp(k[K_LV[v]] * 0.01f, 0.0f, 1.0f);
        const float pan = wvfx_clamp(k[K_PAN[v]] * 0.01f, -1.0f, 1.0f);
        const float gl = pan > 0.0f ? 1.0f - pan : 1.0f, gr = pan < 0.0f ? 1.0f + pan : 1.0f;
        g[v] = lv * gl;
        g[MV_VOICES + v] = lv * gr;
        want += g[v] * g[v] + g[MV_VOICES + v] * g[MV_VOICES + v];
        if (g[v] != g[MV_VOICES + v])
            wide = 1;
        if (lv > 0.0f) {
            if (heard && (gl != pl || gr != pr))
                share = 0;
            pl = gl;
            pr = gr;
            heard = 1;
        }
    }
    /* one output while the voices' left and right are the same; a second one otherwise, and a while longer. And
       while the voices that sound sit at one place, the two outputs are one synthesis at that place's levels. */
    if (wide)
        s->hold = MONO_HOLD;
    else if (s->hold > 0)
        s->hold--;
    mv_set_channels(&s->mv, wide || s->hold > 0 ? 2 : 1);
    s->mv.share = share;
    s->mv.cg[0] = pl;
    s->mv.cg[1] = pr;
    if (share)
        for (int v = 0; v < MV_VOICES; v++)
            g[v] = wvfx_clamp(k[K_LV[v]] * 0.01f, 0.0f, 1.0f);
    int mul[MV_TIERS];
    rates(s, k, mul);
    mv_set_mul(&s->mv, mul);
    s->mv.formant = k[K_FORMANT] >= 0.5f;
    float x[MV_BLOCK], y[MV_CH * MV_BLOCK];
    for (int f = 0; f < n; f++)
        x[f] = 0.5f * (p[2 * f] + p[2 * f + 1]);
    mv_run(&s->mv, x, r, g, y);
    const float *yl = y, *yr = s->mv.nch == 2 ? y + MV_BLOCK : y;
    /* the level match: the voices' power, both sides, brought to what their levels ask of the input's */
    float pi = 0.0f, po = 0.0f;
    for (int f = 0; f < n; f++) {
        pi += x[f] * x[f];
        po += yl[f] * yl[f] + yr[f] * yr[f];
    }
    s->ein += s->am * (pi - s->ein);
    s->eout += s->am * (po - s->eout);
    const float gt = wvfx_clamp(root((want * s->ein + 1e-12f) / (s->eout + 1e-12f)), MATCH_LO, MATCH_HI);
    const float dg = (gt - s->gm) / (float)n;
    float gm = s->gm;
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
        gm += dg;
        if (o < on1)
            o = o + don < on1 ? o + don : on1;
        else if (o > on1)
            o = o - don > on1 ? o - don : on1;
        const float gd = 1.0f - o + o * dry * lv, w = o * lv * gm;
        p[2 * f] = p[2 * f] * gd + w * yl[f];
        p[2 * f + 1] = p[2 * f + 1] * gd + w * yr[f];
    }
    s->dry = td;
    s->lv = tl;
    s->on = o;
}

const struct wvfx_desc poly_harmony_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_FX, 10),
    .menu = WVFX_FX,
    .nparams = sizeof params / sizeof params[0],
    .name = "Poly Harmony",
    .category = "Pitch",
    .params = params,
    .state_size = sizeof(struct state),
    .buffer_size = 0,
    .init = init,
    .process = process,
    .poll = 0,
};
