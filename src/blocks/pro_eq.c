/*
 * Pro EQ (EQ, waveod's): the global EQ (dsp/global_eq.c) as a block, for any place in the chain. The same eight
 * stages in the same order, stereo: low cut, low shelf, four peaking bands, high shelf and high cut, then the
 * level (50 = unity, 100 = +6 dB). The same designs (Audio EQ Cookbook, computed like the original's global EQ) and
 * the same direct form I with the a0 division per sample, so with the knobs still it gives the global EQ's output
 * for the same settings (to the last bits of the sine and the exponential: tests/test_pro_eq.c).
 *
 * A slot has 15 knob words and the global EQ has 31 parameters, so the Q is fixed at the global EQ's default, 0.71,
 * and the stages' switches are the knobs' ends: a cut is off at its far end ("Off"), a shelf or a band at 0 dB is
 * left out (its filter with b = a is the identity).
 *
 * Nothing clicks: the frequencies glide in octaves and the gains in dB, by a quarter of the way per block (about
 * 6 ms), the stage recomputed while it moves; a cut fades in and out over one block (its filter starts from rest);
 * the level and the bypass move over one block. Bypassed it passes the signal.
 */
#include "sdk/wvfx.h"
#include "amps/stock.h"

#define STAGES 8
#define Q      0.7099999785423279f      /* the global EQ's default Q (fw/globals_default.c) */
#define GLIDE  0.25f                    /* of the way to the knob per block */

#define TWO_PI 6.2831854820251465f      /* as dsp/biquad.c */
#define INV_FS 2.2675736545352265e-05f

enum kind { LOW_CUT, LOW_SHELF, PEAK, HIGH_SHELF, HIGH_CUT };

enum {
    K_LOCUT, K_LS_F, K_LS_G, K_B1_F, K_B1_G, K_B2_F, K_B2_G, K_B3_F, K_B3_G, K_B4_F, K_B4_G, K_HS_F, K_HS_G, K_HICUT,
    K_LEVEL
};

#define LOCUT_OFF 19.0f                 /* the low cut's minimum: off */
#define HICUT_OFF 20000.0f              /* the high cut's maximum: off */

static const struct wvfx_param params[] = {
    { "Low Cut", LOCUT_OFF, 20000.0f, 1.0f, LOCUT_OFF, K_LOCUT, WVFX_FMT_OFF_AT_MIN, 0, 0, 0, 0 },
    { "Lo Shelf Freq", 20.0f, 20000.0f, 1.0f, 80.0f, K_LS_F, 0, 0, 0, 0, "%.0f Hz" },
    { "Lo Shelf Gain", -20.0f, 20.0f, 1.0f, 0.0f, K_LS_G, 0, 0, 0, 0, "%.0f dB" },
    { "Band 1 Freq", 20.0f, 20000.0f, 1.0f, 100.0f, K_B1_F, 0, 0, 0, 0, "%.0f Hz" },
    { "Band 1 Gain", -20.0f, 20.0f, 1.0f, 0.0f, K_B1_G, 0, 0, 0, 0, "%.0f dB" },
    { "Band 2 Freq", 20.0f, 20000.0f, 1.0f, 500.0f, K_B2_F, 0, 0, 0, 0, "%.0f Hz" },
    { "Band 2 Gain", -20.0f, 20.0f, 1.0f, 0.0f, K_B2_G, 0, 0, 0, 0, "%.0f dB" },
    { "Band 3 Freq", 20.0f, 20000.0f, 1.0f, 1000.0f, K_B3_F, 0, 0, 0, 0, "%.0f Hz" },
    { "Band 3 Gain", -20.0f, 20.0f, 1.0f, 0.0f, K_B3_G, 0, 0, 0, 0, "%.0f dB" },
    { "Band 4 Freq", 20.0f, 20000.0f, 1.0f, 5000.0f, K_B4_F, 0, 0, 0, 0, "%.0f Hz" },
    { "Band 4 Gain", -20.0f, 20.0f, 1.0f, 0.0f, K_B4_G, 0, 0, 0, 0, "%.0f dB" },
    { "Hi Shelf Freq", 20.0f, 20000.0f, 1.0f, 8000.0f, K_HS_F, 0, 0, 0, 0, "%.0f Hz" },
    { "Hi Shelf Gain", -20.0f, 20.0f, 1.0f, 0.0f, K_HS_G, 0, 0, 0, 0, "%.0f dB" },
    { "High Cut", 20.0f, HICUT_OFF, 1.0f, HICUT_OFF, K_HICUT, WVFX_FMT_OFF_AT_MAX, 0, 0, 0, 0 },
    { "Level", 0.0f, 100.0f, 1.0f, 50.0f, K_LEVEL, 0, 0, 0, 0, 0 },
};

/* the stages in processing order: kind, frequency knob, gain knob (-1: none) */
static const struct {
    uint8_t kind;
    int8_t f, g;
} stages[STAGES] = {
    { LOW_CUT, K_LOCUT, -1 }, { LOW_SHELF, K_LS_F, K_LS_G }, { PEAK, K_B1_F, K_B1_G },   { PEAK, K_B2_F, K_B2_G },
    { PEAK, K_B3_F, K_B3_G }, { PEAK, K_B4_F, K_B4_G },      { HIGH_SHELF, K_HS_F, K_HS_G }, { HIGH_CUT, K_HICUT, -1 },
};

struct coef {
    float b0, b1, b2, a0, a1, a2;
};

struct stage {
    struct coef c;
    float x1[2], x2[2], y1[2], y2[2];   /* L, R */
    float oct, db;                      /* where the frequency (log2 Hz) and the gain are now */
    float hz;                           /* the frequency the coefficients were computed for, 0 = none yet */
    float cdb;                          /* and the gain */
    float mix;                          /* a cut: 0 = off, 1 = on */
};

struct state {
    struct stage s[STAGES];
    float level;                        /* the level's gain (x 2 knob / 100) */
    float wet;                          /* the bypass: 0 = passing the signal, 1 = on */
};

/* ---------------------------------------------------------------- the designs (dsp/biquad.c) */

/* 10^(dB / 40) */
static float amplitude(float db)
{
    return st_expf(db * 0.025f * 2.302585093f);
}

static void design(struct coef *c, int kind, float hz, float db)
{
    float w = hz * TWO_PI * INV_FS, alpha = st_sinf(w) / (Q * 2.0f), cs = st_cosf(w);
    if (kind == LOW_CUT || kind == HIGH_CUT) {
        float e = kind == LOW_CUT ? cs + 1.0f : 1.0f - cs;
        c->b0 = e * 0.5f;
        c->b1 = kind == LOW_CUT ? -1.0f - cs : 1.0f - cs;
        c->b2 = e * 0.5f;
        c->a0 = alpha + 1.0f;
        c->a1 = cs * -2.0f;
        c->a2 = 1.0f - alpha;
        return;
    }
    float a = amplitude(db);
    if (kind == PEAK) {
        c->b0 = alpha * a + 1.0f;
        c->b1 = cs * -2.0f;
        c->b2 = 1.0f - alpha * a;
        c->a0 = alpha / a + 1.0f;
        c->a1 = cs * -2.0f;
        c->a2 = 1.0f - alpha / a;
        return;
    }
    float k = 2.0f * st_sqrt(a) * alpha, p = a + 1.0f, m = a - 1.0f;
    if (kind == LOW_SHELF) {
        c->b0 = ((p - m * cs) + k) * a;
        c->b1 = (m - p * cs) * a * 2.0f;
        c->b2 = ((p - m * cs) - k) * a;
        c->a0 = (p + m * cs) + k;
        c->a1 = (m + p * cs) * -2.0f;
        c->a2 = (p + m * cs) - k;
    } else {
        c->b0 = ((p + m * cs) + k) * a;
        c->b1 = (m + p * cs) * a * -2.0f;
        c->b2 = ((p + m * cs) - k) * a;
        c->a0 = (p - m * cs) + k;
        c->a1 = (m - p * cs) * 2.0f;
        c->a2 = (p - m * cs) - k;
    }
}

/* ---------------------------------------------------------------- the block */

static void stage_rest(struct stage *s)
{
    for (int ch = 0; ch < 2; ch++)
        s->x1[ch] = s->x2[ch] = s->y1[ch] = s->y2[ch] = 0.0f;
}

/* a stage's filter over `frames` interleaved frames in place: y = (b0 x + b1 x1 + b2 x2 - a1 y1 - a2 y2) / a0,
   summed in dsp/biquad.c's order */
static void stage_run(struct stage *s, float *buf, int frames)
{
    const float b0 = s->c.b0, b1 = s->c.b1, b2 = s->c.b2, a0 = s->c.a0, a1 = s->c.a1, a2 = s->c.a2;
    for (int ch = 0; ch < 2; ch++) {
        float x1 = s->x1[ch], x2 = s->x2[ch], y1 = s->y1[ch], y2 = s->y2[ch];
        for (int f = 0; f < frames; f++) {
            float x = buf[2 * f + ch];
            float y = ((((x * b0 + x1 * b1) + x2 * b2) - y1 * a1) - y2 * a2) / a0;
            x2 = x1;
            x1 = x;
            y2 = y1;
            y1 = y;
            buf[2 * f + ch] = y;
        }
        s->x1[ch] = x1;
        s->x2[ch] = x2;
        s->y1[ch] = y1;
        s->y2[ch] = y2;
    }
}

static float knob(const float *k, int i)
{
    return wvfx_clamp(k[i], params[i].min, params[i].max);
}

/* one step of a glide: a quarter of the way, then there */
static float glide(float cur, float to, float snap)
{
    float d = to - cur;
    return d < snap && d > -snap ? to : cur + d * GLIDE;
}

/* a stage's frequency, gain and on / off towards the knobs; its coefficients follow. `jump` = no glide (init) */
static void stage_follow(struct stage *s, int i, const float *k, int jump)
{
    int kind = stages[i].kind;
    float hz = knob(k, stages[i].f), db = stages[i].g >= 0 ? knob(k, stages[i].g) : 0.0f;
    int on = kind == LOW_CUT ? hz > LOCUT_OFF : kind == HIGH_CUT ? hz < HICUT_OFF : 1;
    if (on || jump) {               /* an off cut keeps its frequency: it fades out where it was */
        float oct = wvfx_log2(hz);
        s->oct = jump ? oct : glide(s->oct, oct, 1e-3f);
        s->db = jump ? db : glide(s->db, db, 0.01f);
        /* there: the knob's own value, as the global EQ designs it */
        float to_hz = s->oct == oct ? hz : wvfx_exp2(s->oct);
        if (to_hz != s->hz || s->db != s->cdb) {
            s->hz = to_hz;
            s->cdb = s->db;
            design(&s->c, kind, s->hz, s->db);
        }
    }
    if (kind == LOW_CUT || kind == HIGH_CUT)
        s->mix = jump ? (float)on : s->mix;     /* process() moves it over the block */
}

static int init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)buffer;
    (void)env;
    struct state *st = state;
    for (int i = 0; i < STAGES; i++) {
        struct stage *s = &st->s[i];
        stage_rest(s);
        s->hz = 0.0f;
        s->cdb = 0.0f;
        s->mix = 0.0f;
        stage_follow(s, i, knobs, 1);
    }
    st->level = knob(knobs, K_LEVEL) * 0.02f;
    st->wet = 1.0f;
    return 0;
}

/* a cut over the block: on, off or fading (x + (y - x) m, m moving to its target over the block) */
static void cut_run(struct stage *s, float *io, int n, float to)
{
    float m = s->mix;
    if (m == 0.0f && to == 0.0f)
        return;
    if (m == 1.0f && to == 1.0f) {
        stage_run(s, io, n);
        return;
    }
    if (m == 0.0f)                  /* coming in: from rest */
        stage_rest(s);
    float y[2 * WVFX_MAX_FRAMES], d = wvfx_ramp_step(m, to, n);
    for (int f = 0; f < 2 * n; f++)
        y[f] = io[f];
    stage_run(s, y, n);
    for (int f = 0; f < n; f++) {
        m += d;
        io[2 * f] += (y[2 * f] - io[2 * f]) * m;
        io[2 * f + 1] += (y[2 * f + 1] - io[2 * f + 1]) * m;
    }
    s->mix = to;
}

static void process(void *state, const struct wvfx_io *io)
{
    struct state *st = state;
    const float *k = io->knobs;
    const int n = io->frames <= WVFX_MAX_FRAMES ? io->frames : WVFX_MAX_FRAMES;
    float wet_to = io->enabled ? 1.0f : 0.0f;
    if (n <= 0)
        return;
    if (st->wet == 0.0f && wet_to == 0.0f)
        return;                                 /* bypassed: the signal as it is */
    if (st->wet == 0.0f)                        /* back from bypass: the filters from rest */
        for (int i = 0; i < STAGES; i++)
            stage_rest(&st->s[i]);

    float *x = io->io, dry[2 * WVFX_MAX_FRAMES];
    int fading = st->wet != wet_to;
    if (fading)
        for (int f = 0; f < 2 * n; f++)
            dry[f] = x[f];

    for (int i = 0; i < STAGES; i++) {
        struct stage *s = &st->s[i];
        stage_follow(s, i, k, 0);
        int kind = stages[i].kind;
        if (kind == LOW_CUT || kind == HIGH_CUT) {
            float hz = knob(k, stages[i].f);
            cut_run(s, x, n, (kind == LOW_CUT ? hz > LOCUT_OFF : hz < HICUT_OFF) ? 1.0f : 0.0f);
        } else if (s->db != 0.0f) {
            stage_run(s, x, n);
        } else {
            stage_rest(s);                      /* 0 dB is the identity: left out, from rest when it comes back */
        }
    }

    float lv = st->level, to = knob(k, K_LEVEL) * 0.02f, dl = wvfx_ramp_step(lv, to, n);
    if (dl != 0.0f || lv != 1.0f) {
        for (int f = 0; f < n; f++) {
            lv += dl;
            x[2 * f] *= lv;
            x[2 * f + 1] *= lv;
        }
    }
    st->level = to;

    if (fading) {
        float w = st->wet, dw = wvfx_ramp_step(w, wet_to, n);
        for (int f = 0; f < n; f++) {
            w += dw;
            x[2 * f] = dry[2 * f] + (x[2 * f] - dry[2 * f]) * w;
            x[2 * f + 1] = dry[2 * f + 1] + (x[2 * f + 1] - dry[2 * f + 1]) * w;
        }
        st->wet = wet_to;
    }
}

const struct wvfx_desc pro_eq_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_EQ, 1),
    .menu = WVFX_EQ,
    .nparams = sizeof params / sizeof params[0],
    .flags = 0,
    .name = "Pro EQ",
    .category = "EQ",
    .params = params,
    .state_size = sizeof(struct state),
    .buffer_size = 0,
    .init = init,
    .process = process,
    .poll = 0,
};
