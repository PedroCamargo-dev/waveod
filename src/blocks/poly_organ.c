/*
 * Poly Organ (FX › Poly Organ, waveod's): a drawbar organ played by the guitar, chords included, on the
 * multi-resolution vocoder (shifter/mrv.h, docs/poly_shift.md; docs/poly_organ.md). Each drawbar is a voice of the vocoder: every partial of what is played is copied to the
 * drawbar's multiple of its frequency, so each note of a chord gets the drawbars' series. The nine voices share one
 * analysis and one inverse transform a frame; a drawbar pushed in is not made.
 *
 *   - 16' 5 1/3' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' 1': the drawbars, 0..8 (3 dB a step), at 1/2, 3/2, 1, 2, 3, 4, 5, 6
 *     and 8 times each partial. Their sum is normalised. A copy that would land above the tier's output band is
 *     left out (above 19 kHz at the latest).
 *   - Tone: how far up the input's partials drive the organ (500 Hz .. 8 kHz, a 4th-order roll-off).
 *   - Attack: each partial swells in over this (0 = as the string). Release: and falls this fast at most when the
 *     string stops (it is held up by 12 dB at most).
 *   - Sustain: 0 % follows the guitar's level, 100 % holds it flat (a compressor on the input's level, up to
 *     +24 dB, gated under -60 dBFS).
 *   - Dry: the signal. Level: the block's output.
 * The tiers' output rates follow the drawbars pulled (twice the rate for 2 2/3' and 2', four times for the three
 * highest: an inverse FFT of 1024 points in the tiers below the highest), without a break. The organ comes 6 to
 * 35 ms after the signal, by the note (the low notes later: Poly Shift's Medium response; a slot's 15 knobs leave
 * none for it). The input is mono (left and right averaged); the organ goes to both sides, the signal keeps its
 * own. Bypassed it passes the signal (a 5 ms fade) and the engine rests; it starts from silence when switched on.
 *
 *   Dry %  16'  5 1/3'  8'  4'  2 2/3'  2'  1 3/5'  1 1/3'  1'  Tone %  Attack ms  Release ms  Sustain %  Level dB
 */
#include "sdk/wvfx.h"
#define MV_VOICES 9
#define MV_PGAIN
#define MV_MUL4
#include "shifter/mrv.h"

enum {
    K_DRY, K_16, K_513, K_8, K_4, K_223, K_2, K_135, K_113, K_1, K_TONE, K_ATTACK, K_RELEASE, K_SUSTAIN, K_LEVEL,
    NKNOBS
};

static const struct wvfx_param params[] = {
    { "Dry", 0.0f, 100.0f, 1.0f, 0.0f, K_DRY, 0, 0, 0, 0, "%.0f%%" },
    { "16'", 0.0f, 8.0f, 1.0f, 8.0f, K_16, 0, 0, 0, 0, 0 },
    { "5 1/3'", 0.0f, 8.0f, 1.0f, 8.0f, K_513, 0, 0, 0, 0, 0 },
    { "8'", 0.0f, 8.0f, 1.0f, 8.0f, K_8, 0, 0, 0, 0, 0 },
    { "4'", 0.0f, 8.0f, 1.0f, 0.0f, K_4, 0, 0, 0, 0, 0 },
    { "2 2/3'", 0.0f, 8.0f, 1.0f, 0.0f, K_223, 0, 0, 0, 0, 0 },
    { "2'", 0.0f, 8.0f, 1.0f, 0.0f, K_2, 0, 0, 0, 0, 0 },
    { "1 3/5'", 0.0f, 8.0f, 1.0f, 0.0f, K_135, 0, 0, 0, 0, 0 },
    { "1 1/3'", 0.0f, 8.0f, 1.0f, 0.0f, K_113, 0, 0, 0, 0, 0 },
    { "1'", 0.0f, 8.0f, 1.0f, 0.0f, K_1, 0, 0, 0, 0, 0 },
    { "Tone", 0.0f, 100.0f, 1.0f, 50.0f, K_TONE, 0, 0, 0, 0, "%.0f%%" },
    { "Attack", 0.0f, 500.0f, 1.0f, 10.0f, K_ATTACK, 0, 0, 0, 0, "%.0f ms" },
    { "Release", 10.0f, 2000.0f, 10.0f, 150.0f, K_RELEASE, 0, 0, 0, 0, "%.0f ms" },
    { "Sustain", 0.0f, 100.0f, 1.0f, 50.0f, K_SUSTAIN, 0, 0, 0, 0, "%.0f%%" },
    { "Level", -20.0f, 20.0f, 0.5f, 0.0f, K_LEVEL, 0, 0, 0, 0, "%.1f dB" },
};

#define SMOOTH_MS  5.0f                         /* the bypass fade */
#define DRAWBARS   MV_VOICES
#define REF        0.01f                        /* Sustain: the input level (RMS) it leaves as it is, -40 dBFS */
#define FLOOR      0.001f                       /* under this (-60 dBFS) the organ is gated down */
#define GMAX       16.0f                        /* +24 dB at most */
#define LV_ATT_MS  5.0f
#define LV_REL_MS  150.0f
#define MAKEUP     1.41f                        /* +3 dB: the level of the organ this one took the place of, on
                                                   recordings (a filter bank: a partial between two bands sounded
                                                   in both) */
#define SLEW       0.2f                         /* a drawbar's level moves this much of the way a block (~10 ms) */
#define RATE_HOLD  48                           /* blocks the tiers keep their rates after the highest drawbar is out:
                                                   its last frames are still going out (70 ms) */

/* the drawbars in the knobs' order: the multiple of a partial's frequency */
static const float RATIO[DRAWBARS] = { 0.5f, 1.5f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 8.0f };

/* the tiers' falls, the highest tier first: Poly Shift's Medium */
static const int FALLS[MV_TIERS] = { 64, 64, 32, 24, 24 };

struct state {
    struct mv mv;
    int live;                                   /* the engine is running */
    float a[DRAWBARS];                          /* the drawbars' levels, gliding */
    float top;                                  /* the highest multiple the tiers' rates are set for */
    int wait;                                   /* blocks before they may come down */
    float lvp;                                  /* the input's power, followed */
    float ca_lv, cr_lv;                         /* its per-block steps */
    float katt, krel;                           /* the knobs the tiers' steps were made for */
    float dry, lv, on;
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

/* the drawbars' levels: 3 dB a step, their sum normalised */
static void registration(const float *k, float *a)
{
    float sum = 0.0f;
    for (int d = 0; d < DRAWBARS; d++) {
        const float v = wvfx_clamp(k[K_16 + d], 0.0f, 8.0f);
        a[d] = v > 0.0f ? wvfx_exp2(0.5f * (v - 8.0f)) : 0.0f;
        sum += a[d] * a[d];
    }
    const float g = sum > 0.0f ? 1.0f / root(sum) : 0.0f;
    for (int d = 0; d < DRAWBARS; d++)
        a[d] *= g;
}

/* The highest multiple that sounds or is about to: a drawbar pulled counts at once, one pushed in until its level
   has glided out. */
static float reach(const struct state *s, const float *k)
{
    float top = 0.0f;
    for (int d = 0; d < DRAWBARS; d++)
        if ((k[K_16 + d] > 0.0f || s->a[d] > 0.0f) && RATIO[d] > top)
            top = RATIO[d];
    return top;
}

/* The tiers' output rates by the highest multiple. A tier's band ends at bin 50 of 128 and its output at 0.9 of
   half its rate: twice a partial's frequency fits the tier's own rate, four times twice it, eight times four
   times it. The highest tier comes out at the full rate for anything above the partial itself. */
static void rates(float top, int *mul)
{
    mul[0] = top > 1.0f ? 2 : 1;
    for (int i = 1; i < MV_TIERS; i++)
        mul[i] = top > 4.0f ? 4 : top > 2.0f ? 2 : 1;
}

/* Attack and Release into the tiers' steps per frame (a tier's frames come at its own pace) */
static void dynamics(struct state *s, const float *k)
{
    const float att = k[K_ATTACK], rel = k[K_RELEASE] > 10.0f ? k[K_RELEASE] : 10.0f;
    for (int i = 0; i < MV_TIERS; i++) {
        struct mv_tier *t = &s->mv.t[i];
        const float fr = s->rate / (float)(t->H * (2 << i));       /* its frames a second */
        t->ea = att > 0.0f ? 1.0f - wvfx_coef(att, fr) : 1.0f;
        t->er = 1.0f - wvfx_coef(rel, fr);
    }
    s->katt = k[K_ATTACK];
    s->krel = k[K_RELEASE];
}

static void start(struct state *s, const float *k)
{
    registration(k, s->a);
    s->lvp = 0.0f;
    s->live = 1;
}

/* The rates for this block: up at once, down only RATE_HOLD blocks after the multiple that needed them is out (a
   tier brought down while that drawbar's last frames go out would fold them back). */
static void follow_rates(struct state *s, const float *k)
{
    const float top = reach(s, k);
    if (top >= s->top) {
        s->top = top;
        s->wait = RATE_HOLD;
    } else if (--s->wait <= 0) {
        s->top = top;
        s->wait = RATE_HOLD;
    }
    int mul[MV_TIERS];
    rates(s->top, mul);
    mv_set_mul(&s->mv, mul);
}

static int init(void *state, void *buffer, const struct wvfx_env *env, const float *k)
{
    struct state *s = state;
    (void)buffer;
    if (env->max_frames != MV_BLOCK)
        return -1;                              /* the engine's frames are laid out on blocks of 64 */
    s->rate = env->rate;
    const float blocks = env->rate / (float)MV_BLOCK;
    s->ca_lv = 1.0f - wvfx_coef(LV_ATT_MS, blocks);
    s->cr_lv = 1.0f - wvfx_coef(LV_REL_MS, blocks);
    s->dry = wvfx_clamp(k[K_DRY] * 0.01f, 0.0f, 1.0f);
    s->lv = wvfx_db(k[K_LEVEL]);
    s->on = 0.0f;
    mv_tables(&s->mv);
    registration(k, s->a);
    s->top = reach(s, k);
    s->wait = RATE_HOLD;
    int mul[MV_TIERS];
    rates(s->top, mul);
    if (mv_config(&s->mv, FALLS, mul))
        return -1;
    dynamics(s, k);
    start(s, k);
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
    if (!s->live) {
        mv_reset(&s->mv);                       /* switched on again: from silence */
        start(s, k);
    }
    if (k[K_ATTACK] != s->katt || k[K_RELEASE] != s->krel)
        dynamics(s, k);
    follow_rates(s, k);
    float x[MV_BLOCK], y[MV_BLOCK], g[DRAWBARS], at[DRAWBARS];
    float pw = 0.0f;
    for (int f = 0; f < n; f++) {
        x[f] = 0.5f * (p[2 * f] + p[2 * f + 1]);
        pw += x[f] * x[f];
    }
    /* Sustain: the input's level followed (fast up, slow down); the gain that brings it towards REF */
    pw *= 1.0f / (float)MV_BLOCK;
    s->lvp += (pw > s->lvp ? s->ca_lv : s->cr_lv) * (pw - s->lvp);
    const float lvl = root(s->lvp), sus = wvfx_clamp(k[K_SUSTAIN] * 0.01f, 0.0f, 1.0f);
    float G = wvfx_exp2(-sus * wvfx_log2((lvl > FLOOR ? lvl : FLOOR) * (1.0f / REF)));
    G = G > GMAX ? GMAX : G;
    if (lvl < FLOOR) {
        const float u = lvl * (1.0f / FLOOR);
        G *= u * u;
    }
    /* Tone: 500 Hz .. 8 kHz */
    s->mv.ift = 1.0f / (500.0f * wvfx_exp2(4.0f * wvfx_clamp(k[K_TONE] * 0.01f, 0.0f, 1.0f)));
    registration(k, at);
    for (int d = 0; d < DRAWBARS; d++) {        /* a drawbar pulled glides */
        const float df = at[d] - s->a[d];
        s->a[d] = df > 1e-5f || df < -1e-5f ? s->a[d] + SLEW * df : at[d];
        g[d] = s->a[d] * G * MAKEUP;
    }
    mv_run(&s->mv, x, RATIO, g, y);
    /* out: the signal and the organ, the level, the bypass fade */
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

const struct wvfx_desc poly_organ_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_FX, 11),
    .menu = WVFX_FX,
    .nparams = sizeof params / sizeof params[0],
    .name = "Poly Organ",
    .category = "Pitch",
    .params = params,
    .state_size = sizeof(struct state),
    .buffer_size = 0,
    .init = init,
    .process = process,
    .poll = 0,
};
