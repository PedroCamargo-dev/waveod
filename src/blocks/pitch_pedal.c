/*
 * Pitch Pedal (FX › Pitch Pedal, waveod's): a pitch shifter for an expression pedal, 100 % wet by default
 * (docs/pitch_pedal.md). The splice engine (shifter/splice.h) shifts by jumps of whole periods of what is playing,
 * so single notes and power chords come out clean, without the comb of fixed rotating heads.
 *
 *   - Pedal 0..100 % moves the pitch from Heel to Toe (semitones, -24..+24); link it to the EXP pedal or a
 *     footswitch (CONTROLES).
 *   - Rise / Fall: the time the pitch takes for the whole way up / down, however fast the pedal moves (0 = it
 *     follows the pedal, through a 5 ms smoothing that hides the knob's steps).
 *   - Mix: 0 = the signal, 50 = both, 100 = only the shifted signal. Level: the block's output.
 * It follows one voice (2..10 ms late); for chords, which the splice cannot follow, there is FX > Poly Shift
 * (docs/poly_shift.md). The input is mono (left and right averaged), the shifted signal goes to both sides.
 * Bypassed it passes the signal (a 5 ms fade) and the lines keep listening, so it comes back without a stale blip.
 *
 *   Pedal %  Toe st  Heel st  Rise ms  Fall ms  Mix %  Level dB
 */
#include "sdk/wvfx.h"
#include "shifter/splice.h"

enum { K_PEDAL, K_TOE, K_HEEL, K_RISE, K_FALL, K_MIX, K_LEVEL, NKNOBS };

static const struct wvfx_param params[] = {
    { "Pedal", 0.0f, 100.0f, 1.0f, 0.0f, K_PEDAL, 0, 0, 0, 0, "%.0f%%" },
    { "Toe", -24.0f, 24.0f, 1.0f, 12.0f, K_TOE, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "Heel", -24.0f, 24.0f, 1.0f, 0.0f, K_HEEL, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "Rise", 0.0f, 2000.0f, 10.0f, 0.0f, K_RISE, 0, 0, 0, 0, "%.0f ms" },
    { "Fall", 0.0f, 2000.0f, 10.0f, 0.0f, K_FALL, 0, 0, 0, 0, "%.0f ms" },
    { "Mix", 0.0f, 100.0f, 1.0f, 100.0f, K_MIX, 0, 0, 0, 0, "%.0f%%" },
    { "Level", -20.0f, 20.0f, 0.5f, 0.0f, K_LEVEL, 0, 0, 0, 0, "%.1f dB" },
};

#define SMOOTH_MS 5.0f                          /* the pitch's smoothing (the pedal's steps), and the bypass fade */

struct state {
    struct splice sp;
    float zl[SP_NZ];                            /* the decimated line (the search's), fast */
    float pos;                                  /* the pedal after Rise / Fall, 0..1 */
    float semi;                                 /* the pitch, semitones, smoothed */
    float on;                                   /* 0..1: the bypass fade */
    float wet, dry;                             /* the gains at the end of the last block */
    float c;                                    /* the smoothing's coefficient */
    float rate;
};

static float target_semi(const float *k, float pos)
{
    return k[K_HEEL] + (k[K_TOE] - k[K_HEEL]) * pos;
}

static void gains(const float *k, float *wet, float *dry);

static int init(void *state, void *buffer, const struct wvfx_env *env, const float *k)
{
    struct state *s = state;
    if (!buffer)
        return -1;
    sp_init(&s->sp, buffer, s->zl);
    s->rate = env->rate;
    s->c = wvfx_coef(SMOOTH_MS, env->rate);
    s->pos = wvfx_clamp(k[K_PEDAL] * 0.01f, 0.0f, 1.0f);
    s->semi = target_semi(k, s->pos);
    s->on = 0.0f;
    gains(k, &s->wet, &s->dry);
    return 0;
}

static void gains(const float *k, float *wet, float *dry)
{
    float mix = wvfx_clamp(k[K_MIX] * 0.01f, 0.0f, 1.0f), lv = wvfx_db(k[K_LEVEL]);
    *wet = (mix < 0.5f ? 2.0f * mix : 1.0f) * lv;
    *dry = (mix > 0.5f ? 2.0f * (1.0f - mix) : 1.0f) * lv;
}

static void process(void *state, const struct wvfx_io *io)
{
    struct state *s = state;
    const float *k = io->knobs;
    const int n = io->frames;
    float *p = io->io;
    float x[WVFX_MAX_FRAMES], r[WVFX_MAX_FRAMES];
    for (int f = 0; f < n; f++)
        x[f] = 0.5f * (p[2 * f] + p[2 * f + 1]);
    if (!io->enabled && s->on == 0.0f) {
        sp_feed(&s->sp, x, n);
        s->pos = wvfx_clamp(k[K_PEDAL] * 0.01f, 0.0f, 1.0f);
        s->semi = target_semi(k, s->pos);
        return;
    }
    /* the pitch, sample by sample: the pedal through Rise / Fall, the semitones smoothed, the ratio */
    const float goal = wvfx_clamp(k[K_PEDAL] * 0.01f, 0.0f, 1.0f);
    const float up = k[K_RISE] > 0.0f ? 1000.0f / (k[K_RISE] * s->rate) : 2.0f;
    const float down = k[K_FALL] > 0.0f ? 1000.0f / (k[K_FALL] * s->rate) : 2.0f;
    float pos = s->pos, semi = s->semi;
    const float c = s->c;
    if (pos == goal && semi == target_semi(k, pos)) {       /* at rest: one ratio for the block */
        const float r0 = wvfx_exp2(semi * (1.0f / 12.0f));
        for (int f = 0; f < n; f++)
            r[f] = r0;
    } else {
        for (int f = 0; f < n; f++) {
            if (pos < goal)
                pos = pos + up < goal ? pos + up : goal;
            else if (pos > goal)
                pos = pos - down > goal ? pos - down : goal;
            const float t = target_semi(k, pos);
            semi = t + c * (semi - t);
            if (semi - t < 1e-4f && semi - t > -1e-4f)
                semi = t;
            r[f] = wvfx_exp2(semi * (1.0f / 12.0f));
        }
    }
    s->pos = pos;
    s->semi = semi;
    float y[WVFX_MAX_FRAMES];
    sp_run(&s->sp, x, r, y, n);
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

const struct wvfx_desc pitch_pedal_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_FX, 2),
    .menu = WVFX_FX,
    .nparams = sizeof params / sizeof params[0],
    .name = "Pitch Pedal",
    .category = "Pitch",
    .params = params,
    .state_size = sizeof(struct state),
    .buffer_size = SP_N * sizeof(float),
    .init = init,
    .process = process,
    .poll = 0,
};
