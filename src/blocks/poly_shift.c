/*
 * Poly Shift (FX › Poly Shift, waveod's): a pitch shifter for chords on an expression pedal, 100 % wet by default
 * (docs/poly_shift.md). The engine is the multi-resolution vocoder (shifter/mrv.h): short FFT frames at five
 * rates, each partial moved with the bins around it, so chords keep their notes apart.
 *
 *   - Pedal 0..100 % moves the pitch from Heel to Toe (semitones, -24..+24); link it to the EXP pedal or a
 *     footswitch (CONTROLES).
 *   - Rise / Fall: the time the pitch takes for the whole way up / down, however fast the pedal moves (0 = it
 *     follows the pedal, through a 5 ms smoothing that hides the knob's steps).
 *   - Mix: 0 = the signal, 50 = both, 100 = only the shifted signal. Level: the block's output.
 *   - Response: how long the low notes' frames overlap. Fast = the lowest octaves 23 / 12 ms late; Medium =
 *     35 / 17 ms, close low notes of a chord told apart better; Smooth = 46 / 17 ms. Above 540 Hz always 12 ms
 *     (6 ms above 2.2 kHz).
 * The shifted signal's level is matched to the input's (150 ms, +-6 dB): what the engine leaves out (the weakest
 * peaks, the far skirts) costs 0.5 to 2 dB on a guitar.
 * The input is mono (left and right averaged), the shifted signal goes to both sides. Bypassed it passes the
 * signal (a 5 ms fade) and the engine rests; it starts from silence when switched on (the shifted signal then
 * comes 6 to 48 ms after the switch, by the note and Response).
 *
 *   Pedal %  Toe st  Heel st  Rise ms  Fall ms  Mix %  Level dB  Response (Fast, Medium, Smooth)
 */
#include "sdk/wvfx.h"
#include "shifter/mrv.h"

enum { K_PEDAL, K_TOE, K_HEEL, K_RISE, K_FALL, K_MIX, K_LEVEL, K_RESP, NKNOBS };

static const struct wvfx_param params[] = {
    { "Pedal", 0.0f, 100.0f, 1.0f, 0.0f, K_PEDAL, 0, 0, 0, 0, "%.0f%%" },
    { "Toe", -24.0f, 24.0f, 1.0f, 12.0f, K_TOE, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "Heel", -24.0f, 24.0f, 1.0f, 0.0f, K_HEEL, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "Rise", 0.0f, 2000.0f, 10.0f, 0.0f, K_RISE, 0, 0, 0, 0, "%.0f ms" },
    { "Fall", 0.0f, 2000.0f, 10.0f, 0.0f, K_FALL, 0, 0, 0, 0, "%.0f ms" },
    { "Mix", 0.0f, 100.0f, 1.0f, 100.0f, K_MIX, 0, 0, 0, 0, "%.0f%%" },
    { "Level", -20.0f, 20.0f, 0.5f, 0.0f, K_LEVEL, 0, 0, 0, 0, "%.1f dB" },
    { "Response", 0.0f, 2.0f, 1.0f, 1.0f, K_RESP, 0, 0, 0, "Fast\0Medium\0Smooth\0", 0 },
};

#define SMOOTH_MS 5.0f                          /* the pitch's smoothing (the pedal's steps), and the bypass fade */
#define MATCH_MS  150.0f                        /* the level match's time */
#define MATCH_MAX 2.0f                          /* and its range, +-6 dB */

/* the tiers' falls by Response, the highest tier first */
static const int FALLS[3][MV_TIERS] = {
    { 64, 64, 32, 16, 16 },
    { 64, 64, 32, 24, 24 },
    { 64, 64, 32, 24, 32 },
};

struct state {
    struct mv mv;
    int live;                                   /* the engine is running */
    int resp, wide;                             /* what it was set up for */
    float ein, eout, gm;                        /* input and output power, the level match's gain */
    float am;                                   /* the match's per-block coefficient */
    float pos;                                  /* the pedal after Rise / Fall, 0..1 */
    float semi;                                 /* the pitch, semitones, smoothed */
    float on;                                   /* 0..1: the bypass fade */
    float wet, dry;                             /* the gains at the end of the last block */
    float c;                                    /* the smoothing's coefficient */
    float rate;
    float lsemi, lratio;                        /* the last semitones and their ratio (exp2 once while it rests) */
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

static float target_semi(const float *k, float pos)
{
    return k[K_HEEL] + (k[K_TOE] - k[K_HEEL]) * pos;
}

static void gains(const float *k, float *wet, float *dry)
{
    float mix = wvfx_clamp(k[K_MIX] * 0.01f, 0.0f, 1.0f), lv = wvfx_db(k[K_LEVEL]);
    *wet = (mix < 0.5f ? 2.0f * mix : 1.0f) * lv;
    *dry = (mix > 0.5f ? 2.0f * (1.0f - mix) : 1.0f) * lv;
}

/* which tiers come out at twice their rate: none while the pitch only goes down, the highest for shifts up to an
   octave (its band doubled passes half its rate), the others above an octave (the highest then stops at 11 kHz) */
static int wide_of(const float *k)
{
    const float top = k[K_TOE] > k[K_HEEL] ? k[K_TOE] : k[K_HEEL];
    return top > 12.0f ? 2 : top > 0.0f ? 1 : 0;
}

static void setup(struct state *s, const float *k)
{
    int mul[MV_TIERS];
    s->resp = (int)wvfx_clamp(k[K_RESP] + 0.5f, 0.0f, 2.0f);
    s->wide = wide_of(k);
    for (int i = 0; i < MV_TIERS; i++)
        mul[i] = s->wide == 2 ? (i ? 2 : 1) : s->wide == 1 && i == 0 ? 2 : 1;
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
    s->lsemi = 1e9f;
    s->lratio = 1.0f;
    s->c = wvfx_coef(SMOOTH_MS, env->rate);
    s->pos = wvfx_clamp(k[K_PEDAL] * 0.01f, 0.0f, 1.0f);
    s->semi = target_semi(k, s->pos);
    s->on = 0.0f;
    gains(k, &s->wet, &s->dry);
    s->am = 1.0f - wvfx_coef(MATCH_MS, env->rate / (float)MV_BLOCK);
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
        s->pos = wvfx_clamp(k[K_PEDAL] * 0.01f, 0.0f, 1.0f);
        s->semi = target_semi(k, s->pos);
        return;
    }
    if (s->resp != (int)wvfx_clamp(k[K_RESP] + 0.5f, 0.0f, 2.0f) || s->wide != wide_of(k)) {
        setup(s, k);                            /* another set-up: its windows, then silence */
    } else if (!s->live) {
        mv_reset(&s->mv);                       /* switched on again: from silence */
        s->ein = s->eout = 0.0f;
        s->gm = 1.0f;
        s->live = 1;
    }
    float x[MV_BLOCK], r[MV_BLOCK], y[MV_BLOCK];
    for (int f = 0; f < n; f++)
        x[f] = 0.5f * (p[2 * f] + p[2 * f + 1]);
    /* the pitch, sample by sample: the pedal through Rise / Fall, the semitones smoothed, the ratio */
    const float goal = wvfx_clamp(k[K_PEDAL] * 0.01f, 0.0f, 1.0f);
    const float up = k[K_RISE] > 0.0f ? 1000.0f / (k[K_RISE] * s->rate) : 2.0f;
    const float down = k[K_FALL] > 0.0f ? 1000.0f / (k[K_FALL] * s->rate) : 2.0f;
    float pos = s->pos, semi = s->semi;
    const float c = s->c;
    float lsemi = s->lsemi, lratio = s->lratio;
    for (int f = 0; f < n; f++) {
        if (pos < goal)
            pos = pos + up < goal ? pos + up : goal;
        else if (pos > goal)
            pos = pos - down > goal ? pos - down : goal;
        const float t = target_semi(k, pos);
        semi = t + c * (semi - t);
        if (semi - t < 1e-4f && semi - t > -1e-4f)
            semi = t;
        if (semi != lsemi) {
            lsemi = semi;
            lratio = wvfx_exp2(semi * (1.0f / 12.0f));
        }
        r[f] = lratio;
    }
    s->lsemi = lsemi;
    s->lratio = lratio;
    s->pos = pos;
    s->semi = semi;
    const float one = 1.0f;
    mv_run(&s->mv, x, &r[MV_BLOCK - 1], &one, y);
    /* the level match: the output's power brought to the input's */
    float pi = 0.0f, po = 0.0f;
    for (int f = 0; f < n; f++) {
        pi += x[f] * x[f];
        po += y[f] * y[f];
    }
    s->ein += s->am * (pi - s->ein);
    s->eout += s->am * (po - s->eout);
    const float gt = wvfx_clamp(root((s->ein + 1e-12f) / (s->eout + 1e-12f)), 1.0f / MATCH_MAX, MATCH_MAX);
    const float dg = (gt - s->gm) / (float)n;
    float gm = s->gm;
    for (int f = 0; f < n; f++) {
        gm += dg;
        y[f] *= gm;
    }
    s->gm = gt;
    /* out: the gains ramp over the block, the bypass fades */
    float tw, td;
    gains(k, &tw, &td);
    const float on1 = io->enabled ? 1.0f : 0.0f;
    float on = s->on;
    const float don = 1.0f / (SMOOTH_MS * 0.001f * s->rate);
    const float dw = wvfx_ramp_step(s->wet, tw, n), dd = wvfx_ramp_step(s->dry, td, n);
    float wet = s->wet, dry = s->dry;
    for (int f = 0; f < n; f++) {
        wet += dw;
        dry += dd;
        if (on < on1)
            on = on + don < on1 ? on + don : on1;
        else if (on > on1)
            on = on - don > on1 ? on - don : on1;
        const float g = 1.0f - on + on * dry, v = on * wet * y[f];
        p[2 * f] = p[2 * f] * g + v;
        p[2 * f + 1] = p[2 * f + 1] * g + v;
    }
    s->wet = tw;
    s->dry = td;
    s->on = on;
}

const struct wvfx_desc poly_shift_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_FX, 8),
    .menu = WVFX_FX,
    .nparams = sizeof params / sizeof params[0],
    .name = "Poly Shift",
    .category = "Pitch",
    .params = params,
    .state_size = sizeof(struct state),
    .buffer_size = 0,
    .init = init,
    .process = process,
    .poll = 0,
};
