#include "dsp/global_eq.h"
#include "dsp/fmath.h"
#include <string.h>

#define LEVEL_STEP 1e-4f            /* DAT_00029ED8 */

enum kind { LOW_CUT, LOW_SHELF, PEAK, HIGH_SHELF, HIGH_CUT };

/* first parameter (the switch) of each stage, in processing order */
static const struct {
    uint8_t first;
    uint8_t kind;
} stages[GEQ_STAGES] = {
    { EQ_LOCUT_ON, LOW_CUT }, { EQ_LOSHELF_ON, LOW_SHELF }, { EQ_B1_ON, PEAK }, { EQ_B2_ON, PEAK },
    { EQ_B3_ON, PEAK },       { EQ_B4_ON, PEAK },           { EQ_HISHELF_ON, HIGH_SHELF }, { EQ_HICUT_ON, HIGH_CUT },
};

static int has_gain(int kind)
{
    return kind == LOW_SHELF || kind == PEAK || kind == HIGH_SHELF;
}

static void design(struct biquad_coef *c, int kind, const float *p)
{
    float hz = p[1], q = p[2], db = has_gain(kind) ? p[3] : 0.0f;
    switch (kind) {
    case LOW_CUT:    biquad_highpass(c, hz, q); break;
    case LOW_SHELF:  biquad_low_shelf(c, hz, q, db); break;
    case PEAK:       biquad_peak(c, hz, q, db); break;
    case HIGH_SHELF: biquad_high_shelf(c, hz, q, db); break;
    default:         biquad_lowpass(c, hz, q); break;
    }
}

void global_eq_init(struct global_eq *eq)
{
    memset(eq, 0, sizeof *eq);
}

static void update(struct global_eq *eq, const float *params)
{
    for (int s = 0; s < GEQ_STAGES; s++) {
        const float *p = params + stages[s].first;
        float *seen = eq->seen + stages[s].first;
        int n = has_gain(stages[s].kind) ? 3 : 2;            /* frequency, Q (, gain) after the switch */
        if (eq->valid && memcmp(seen + 1, p + 1, (size_t)n * sizeof *p) == 0)
            continue;
        memcpy(seen + 1, p + 1, (size_t)n * sizeof *p);
        design(&eq->coef[s], stages[s].kind, p);
    }
    eq->valid = 1;
}

void global_eq_process(struct global_eq *eq, float *io, int frames, const float params[EQ_PARAMS], int on)
{
    update(eq, params);
    if (!on)
        return;
    /* stage by stage over the block (each sample through the stages in the same order as sample by sample; the
       switches are read once per block), then the level */
    for (int s = 0; s < GEQ_STAGES; s++)
        if (params[stages[s].first] != 0.0f)
            biquad_stereo(eq->state[s], &eq->coef[s], io, frames);
    float target = params[EQ_LEVEL] * 0.01f, lv = eq->level;
    for (int f = 0; f < frames; f++) {
        if (lv < target)
            lv = lv + LEVEL_STEP > target ? target : lv + LEVEL_STEP;
        else if (lv > target)
            lv = lv - LEVEL_STEP < target ? target : lv - LEVEL_STEP;
        io[2 * f] *= lv * 2.0f;
        io[2 * f + 1] *= lv * 2.0f;
    }
    eq->level = lv;
}

/* ---------------------------------------------------------------- global_eq_run */

#define LOW_CUT_REST  19.0f             /* the low cut's lowest frequency: off on the stock editor */
#define HIGH_CUT_REST 20001.0f          /* the high cut's highest */

/* What the EQ is heading for: the parameters, with every stage that is off (or all, with the EQ off) where it does
   nothing and the level at unity; a stage's switch is 1 or 0. */
static void aim(float *e, const float *p, int on)
{
    memcpy(e, p, sizeof(float) * EQ_PARAMS);
    for (int s = 0; s < GEQ_STAGES; s++) {
        float *st = e + stages[s].first;
        if (on && st[0] != 0.0f) {
            st[0] = 1.0f;
            continue;
        }
        st[0] = 0.0f;
        if (has_gain(stages[s].kind))
            st[3] = 0.0f;
        else
            st[1] = stages[s].kind == LOW_CUT ? LOW_CUT_REST : HIGH_CUT_REST;
    }
    if (!on)
        e[EQ_LEVEL] = 50.0f;
}

/* one glide step: cur from `from` to `to`, `t` of the way (the last step lands on `to` exactly) */
static void glide(struct global_eq *eq, float t)
{
    for (int s = 0; s < GEQ_STAGES; s++) {
        int k = stages[s].first, n = has_gain(stages[s].kind) ? 3 : 2;
        float *c = eq->cur + k;
        const float *a = eq->from + k, *b = eq->to + k;
        c[0] = eq->left ? (a[0] != 0.0f || b[0] != 0.0f ? 1.0f : 0.0f) : b[0];
        if (!eq->left) {
            memcpy(c + 1, b + 1, (size_t)n * sizeof *c);
            continue;
        }
        c[1] = a[1] * expf(eq->span[s] * t);
        for (int i = 2; i <= n; i++)
            c[i] = a[i] + (b[i] - a[i]) * t;
    }
    eq->cur[EQ_LEVEL] = eq->to[EQ_LEVEL];   /* the level ramps by itself, sample by sample */
}

void global_eq_run(struct global_eq *eq, float *io, float *send, int frames, const float params[EQ_PARAMS], int on,
                   unsigned outs)
{
    float e[EQ_PARAMS];
    aim(e, params, on);
    if (!eq->started) {                     /* from doing nothing: the first settings glide in */
        aim(eq->cur, params, 0);
        memcpy(eq->to, eq->cur, sizeof eq->to);
        eq->level = 0.5f;
        eq->started = 1;
    }
    if (!send) {
        outs &= ~(unsigned)GEQ_OUT_SEND;
        eq->wet[2] = 0.0f;
    }
    if (memcmp(e, eq->to, sizeof e) != 0) {
        memcpy(eq->from, eq->cur, sizeof eq->from);
        memcpy(eq->to, e, sizeof eq->to);
        for (int s = 0; s < GEQ_STAGES; s++) {
            int k = stages[s].first + 1;
            eq->span[s] = eq->from[k] > 0.0f && eq->to[k] > 0.0f ? logf(eq->to[k] / eq->from[k]) : 0.0f;
        }
        eq->left = GEQ_GLIDE;
        if (!eq->running) {                 /* back from doing nothing: empty filters, the outputs as chosen */
            memset(eq->state, 0, sizeof eq->state);
            eq->lit = 0;
            for (int c = 0; c < GEQ_OUTS; c++)
                eq->wet[c] = outs & (1u << c) ? 1.0f : 0.0f;
            eq->running = 1;
        }
    }
    if (!eq->running)
        return;
    if (eq->left) {
        eq->left--;
        glide(eq, (float)(GEQ_GLIDE - eq->left) / (float)GEQ_GLIDE);
    }
    update(eq, eq->cur);

    unsigned lit = 0;
    for (int s = 0; s < GEQ_STAGES; s++)
        if (eq->cur[stages[s].first] != 0.0f)
            lit |= 1u << s;
    for (int s = 0; s < GEQ_STAGES; s++)    /* a stage coming in starts empty */
        if ((lit & ~eq->lit) & (1u << s))
            memset(eq->state[s], 0, sizeof eq->state[s]);
    eq->lit = (uint8_t)lit;

    float target = eq->cur[EQ_LEVEL] * 0.01f;
    if (!lit && eq->level == target && target == 0.5f) {
        /* every stage off at unity: nothing to do (and the outputs need no fade); off and got there, the EQ rests */
        for (int c = 0; c < GEQ_OUTS; c++)
            eq->wet[c] = outs & (1u << c) ? 1.0f : 0.0f;
        if (!eq->left && !on)
            eq->running = 0;
        return;
    }

    /* the outputs: which run, which fade (their input kept for the mix) */
    float *buf[GEQ_OUTS] = { io, io + 1, send };
    unsigned run = 0, fading = 0;
    for (int c = 0; c < GEQ_OUTS; c++) {
        int want = (outs >> c) & 1;
        if (eq->wet[c] == 0.0f && want)     /* coming in: empty filters */
            for (int s = 0; s < GEQ_STAGES; s++)
                eq->state[s][c] = (struct biquad_state){ 0 };
        if (eq->wet[c] > 0.0f || want)
            run |= 1u << c;
        if (eq->wet[c] != (float)want) {
            fading |= 1u << c;
            for (int f = 0; f < frames; f++)
                eq->dry[c][f] = buf[c][2 * f];
        }
    }

    for (int s = 0; s < GEQ_STAGES; s++) {
        if (!(lit & (1u << s)))
            continue;
        if ((run & 3u) == 3u)
            biquad_stereo(eq->state[s], &eq->coef[s], io, frames);
        else
            for (int c = 0; c < 2; c++)
                if (run & (1u << c))
                    biquad_channel(&eq->state[s][c], &eq->coef[s], buf[c], 2, frames);
        if (run & 4u)
            biquad_channel(&eq->state[s][2], &eq->coef[s], send, 2, frames);
    }

    float lv = eq->level;
    for (int f = 0; f < frames; f++) {
        if (lv < target)
            lv = lv + LEVEL_STEP > target ? target : lv + LEVEL_STEP;
        else if (lv > target)
            lv = lv - LEVEL_STEP < target ? target : lv - LEVEL_STEP;
        for (int c = 0; c < GEQ_OUTS; c++)
            if (run & (1u << c))
                buf[c][2 * f] *= lv * 2.0f;
    }
    eq->level = lv;

    for (int c = 0; c < GEQ_OUTS; c++) {
        if (!(fading & (1u << c)))
            continue;
        float w = eq->wet[c], to = (float)((outs >> c) & 1), step = 1.0f / (float)(GEQ_FADE * frames);
        float *x = buf[c];
        for (int f = 0; f < frames; f++) {
            w = to > w ? (w + step > to ? to : w + step) : (w - step < to ? to : w - step);
            x[2 * f] = eq->dry[c][f] + (x[2 * f] - eq->dry[c][f]) * w;
        }
        eq->wet[c] = w;
    }
}

/* 10 log10(r) without a math library log: mantissa / exponent, ln m = 2 atanh((m - 1) / (m + 1)) */
static float power_db(float r)
{
    if (!(r > 1e-12f))
        return -120.0f;
    int e = 0;
    while (r >= 2.0f) {
        r *= 0.5f;
        e++;
    }
    while (r < 1.0f) {
        r *= 2.0f;
        e--;
    }
    float t = (r - 1.0f) / (r + 1.0f), t2 = t * t;
    float ln = 2.0f * t * (1.0f + t2 * (1.0f / 3.0f + t2 * (0.2f + t2 / 7.0f))) + (float)e * 0.69314718f;
    return 4.3429448f * ln;
}

/* |H(e^jw)|^2 of one biquad, in dB */
static float magnitude_db(const struct biquad_coef *c, float w)
{
    float c1 = cosf(w), c2 = cosf(2.0f * w), s1 = sinf(w), s2 = sinf(2.0f * w);
    float nr = c->b0 + c->b1 * c1 + c->b2 * c2, ni = -(c->b1 * s1 + c->b2 * s2);
    float dr = c->a0 + c->a1 * c1 + c->a2 * c2, di = -(c->a1 * s1 + c->a2 * s2);
    float den = dr * dr + di * di;
    return den > 0.0f ? power_db((nr * nr + ni * ni) / den) : 0.0f;
}

float global_eq_response_db(const float params[EQ_PARAMS], float hz)
{
    float w = hz * 6.2831854820251465f * 2.2675736545352265e-05f;
    float level = params[EQ_LEVEL] * 0.02f, db = power_db(level * level);
    for (int s = 0; s < GEQ_STAGES; s++) {
        const float *p = params + stages[s].first;
        if (p[0] == 0.0f)
            continue;
        struct biquad_coef c;
        design(&c, stages[s].kind, p);
        db += magnitude_db(&c, w);
    }
    return db;
}