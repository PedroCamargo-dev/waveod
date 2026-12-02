/*
 * Scale Harmony (FX › Scale Harmony, waveod's): two voices a third, a fifth, ... above or below what is played, in
 * a key and scale, so the interval follows the scale (a third up from C in C major is E, from D it is F)
 * (docs/scale_harmony.md). For single-note lines: the note comes from the Synth's tracker (synth/track.h), each
 * voice is a splice shifter (shifter/splice.h), as clean as the Pitch Pedal's Mono.
 *
 *   - Key, Scale: the scale the voices stay in. A note outside it (a passing note) is shifted as the scale's note
 *     below it.
 *   - V1 / V2 Interval: scale steps, -Oct .. +Oct. Level, Pan: each voice (Level 0 = off).
 *   - Dry: the signal's level. Level: the block's output.
 * The note: the nearest semitone of a clear pitch (clarity 0.7, above -70 dBFS), taken after two agreeing
 * estimates (~3 ms), with 0.25 st of hysteresis. Only its pitch class matters, so the tracker's octave errors do not
 * change the interval. Without a clear pitch (between notes, a chord) the last interval holds; until the first note
 * the voices are silent. A new interval glides over ~5 ms. The input is mono (left and right averaged); the signal
 * keeps its own stereo, the voices are panned (balance). Bypassed it passes the signal (a 5 ms fade); the tracker
 * and the voices start afresh when it comes back.
 *
 *   Dry %  Key  Scale  V1 step  V1 %  V1 pan  V2 step  V2 %  V2 pan  Level dB
 */
#include "sdk/wvfx.h"
/* the tracker at 1/8 of the rate (5512 Hz), a quarter of the Synth's cost: the voices need the note's semitone, not
   its cents */
#define TRK_DEC     8
#define TRK_TMIN    4                           /* 1378 Hz: the 24th fret of the high E is 1319 */
#define TRK_TMAX    90                          /* 61.3 Hz */
#define TRK_WMIN    20                          /* 3.6 ms */
#define TRK_RING    512
#define TRK_LEVEL_N 80                          /* 14.5 ms */
#include "synth/track.h"
#include "shifter/splice.h"

#define VOICES 2

enum { K_DRY, K_KEY, K_SCALE, K_V1_IV, K_V1_LV, K_V1_PAN, K_V2_IV, K_V2_LV, K_V2_PAN, K_LEVEL, NKNOBS };

static const struct wvfx_param params[] = {
    { "Dry", 0.0f, 100.0f, 1.0f, 100.0f, K_DRY, 0, 0, 0, 0, "%.0f%%" },
    { "Key", 0.0f, 11.0f, 1.0f, 0.0f, K_KEY, 0, 0, 0, "C\0C#\0D\0D#\0E\0F\0F#\0G\0G#\0A\0A#\0B\0", 0 },
    { "Scale", 0.0f, 8.0f, 1.0f, 0.0f, K_SCALE, 0, 0, 0,
      "Major\0Minor\0Dorian\0Phrygian\0Lydian\0Mixolydian\0Locrian\0Harm Minor\0Mel Minor\0", 0 },
    { "V1 Interval", 0.0f, 13.0f, 1.0f, 8.0f, K_V1_IV, 0, 0, 0,
      "-Oct\0-7th\0-6th\0-5th\0-4th\0-3rd\0-2nd\0+2nd\0+3rd\0+4th\0+5th\0+6th\0+7th\0+Oct\0", 0 },
    { "V1 Level", 0.0f, 100.0f, 1.0f, 70.0f, K_V1_LV, 0, 0, 0, 0, "%.0f%%" },
    { "V1 Pan", -100.0f, 100.0f, 1.0f, 0.0f, K_V1_PAN, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "V2 Interval", 0.0f, 13.0f, 1.0f, 10.0f, K_V2_IV, 0, 0, 0,
      "-Oct\0-7th\0-6th\0-5th\0-4th\0-3rd\0-2nd\0+2nd\0+3rd\0+4th\0+5th\0+6th\0+7th\0+Oct\0", 0 },
    { "V2 Level", 0.0f, 100.0f, 1.0f, 0.0f, K_V2_LV, 0, 0, 0, 0, "%.0f%%" },
    { "V2 Pan", -100.0f, 100.0f, 1.0f, 0.0f, K_V2_PAN, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "Level", -20.0f, 20.0f, 0.5f, 0.0f, K_LEVEL, 0, 0, 0, 0, "%.1f dB" },
};

#define SMOOTH_MS 5.0f                          /* an interval's glide, the gains, the bypass fade */
#define CLEAR     0.7f                          /* the tracker's clarity a note needs */
#define FLOOR     3.16e-4f                      /* and its level (-70 dBFS RMS) */
#define AGREE     2                             /* estimates of a new note in a row */
#define HYST      0.25f                         /* semitones past the half-way a new note needs */

/* the scales: the semitones of their seven steps above the key */
static const int8_t SCALES[9][7] = {
    { 0, 2, 4, 5, 7, 9, 11 },                   /* Major */
    { 0, 2, 3, 5, 7, 8, 10 },                   /* Minor (natural) */
    { 0, 2, 3, 5, 7, 9, 10 },                   /* Dorian */
    { 0, 1, 3, 5, 7, 8, 10 },                   /* Phrygian */
    { 0, 2, 4, 6, 7, 9, 11 },                   /* Lydian */
    { 0, 2, 4, 5, 7, 9, 10 },                   /* Mixolydian */
    { 0, 1, 3, 5, 6, 8, 10 },                   /* Locrian */
    { 0, 2, 3, 5, 7, 8, 11 },                   /* Harmonic minor */
    { 0, 2, 3, 5, 7, 9, 11 },                   /* Melodic minor (ascending) */
};
/* the Interval knob's values: scale steps */
static const int8_t STEPS[14] = { -7, -6, -5, -4, -3, -2, -1, 1, 2, 3, 4, 5, 6, 7 };

static const uint8_t K_IV[VOICES] = { K_V1_IV, K_V2_IV }, K_LV[VOICES] = { K_V1_LV, K_V2_LV };
static const uint8_t K_PAN[VOICES] = { K_V1_PAN, K_V2_PAN };

struct state {
    struct trk trk;
    struct splice sp[VOICES];
    float zl[VOICES][SP_NZ];                    /* the splices' decimated lines (their searches'), fast */
    int live;                                   /* the tracker and the voices are running */
    int sp_live[VOICES];                        /* a voice's lines are current */
    int note;                                   /* the note (69 = A 440), -1 = none yet */
    int cand, cand_n;                           /* a new note and its estimates in a row */
    float semi[VOICES];                         /* each voice's interval, semitones, gliding */
    float gl[VOICES], gr[VOICES];               /* each voice's gains at the end of the last block */
    float dry, lv;
    float on;                                   /* 0..1: the bypass fade */
    float c;                                    /* the glide's per-sample coefficient */
    float rate;
};

static int knob_i(float v, int hi)
{
    const int i = (int)(v + 0.5f);
    return i < 0 ? 0 : i > hi ? hi : i;
}

/* the semitones a voice `steps` scale steps away moves note (any octave) in the key and scale */
static int shift_of(int note, int key, int scale, int steps)
{
    const int8_t *sc = SCALES[scale];
    const int rel = ((note - key) % 12 + 12) % 12;
    int i = 6;
    while (sc[i] > rel)                         /* the scale's note at or below it */
        i--;
    int j = i + steps, oct = 0;
    while (j < 0)
        j += 7, oct -= 12;
    while (j > 6)
        j -= 7, oct += 12;
    return sc[j] + oct - sc[i];
}

/* the tracker's estimate into the note */
static void follow(struct state *s)
{
    const struct trk *t = &s->trk;
    if (!(t->hz > 0.0f && t->clarity >= CLEAR && t->level >= FLOOR))
        return;                                 /* no clear pitch: the note holds (the candidate too) */
    const float e = 69.0f + 12.0f * wvfx_log2(t->hz * (1.0f / 440.0f));
    if (s->note >= 0) {
        const float d = e - (float)s->note;
        if (d < 0.5f + HYST && d > -0.5f - HYST) {
            s->cand_n = 0;
            return;
        }
    }
    const int q = (int)(e + 0.5f);
    if (q == s->cand)
        s->cand_n++;
    else
        s->cand = q, s->cand_n = 1;
    if (s->cand_n >= AGREE) {
        s->note = q;
        s->cand_n = 0;
    }
}

static void start(struct state *s, float *buffer)
{
    trk_init(&s->trk);
    for (int v = 0; v < VOICES; v++) {
        sp_init(&s->sp[v], buffer + v * SP_N, s->zl[v]);
        s->sp_live[v] = 1;
        s->gl[v] = s->gr[v] = 0.0f;
    }
    s->note = -1;
    s->cand = -1;
    s->cand_n = 0;
    s->live = 1;
}

static int init(void *state, void *buffer, const struct wvfx_env *env, const float *k)
{
    struct state *s = state;
    if (!buffer || env->max_frames > WVFX_MAX_FRAMES)
        return -1;
    s->rate = env->rate;
    s->c = wvfx_coef(SMOOTH_MS, env->rate);
    start(s, buffer);
    s->live = 0;
    s->dry = wvfx_clamp(k[K_DRY] * 0.01f, 0.0f, 1.0f);
    s->lv = wvfx_db(k[K_LEVEL]);
    s->on = 0.0f;
    return 0;
}

static void process(void *state, const struct wvfx_io *io)
{
    struct state *s = state;
    const float *k = io->knobs;
    const int n = io->frames;
    float *p = io->io;
    if (!io->enabled && s->on == 0.0f) {
        s->live = 0;
        return;
    }
    float *buffer = s->sp[0].line;
    if (!s->live)
        start(s, buffer);
    /* the note */
    trk_feed(&s->trk, p, n);
    trk_estimate(&s->trk);
    follow(s);
    float x[WVFX_MAX_FRAMES];
    for (int f = 0; f < n; f++)
        x[f] = 0.5f * (p[2 * f] + p[2 * f + 1]);
    const int key = knob_i(k[K_KEY], 11), scale = knob_i(k[K_SCALE], 8);
    /* each voice: its interval for the note, gliding; shifted; panned into the sum */
    float wl[WVFX_MAX_FRAMES], wr[WVFX_MAX_FRAMES];
    for (int f = 0; f < n; f++)
        wl[f] = wr[f] = 0.0f;
    for (int v = 0; v < VOICES; v++) {
        const float lv = s->note >= 0 ? wvfx_clamp(k[K_LV[v]] * 0.01f, 0.0f, 1.0f) : 0.0f;
        const float pan = wvfx_clamp(k[K_PAN[v]] * 0.01f, -1.0f, 1.0f);
        const float tl = lv * (pan > 0.0f ? 1.0f - pan : 1.0f), tr = lv * (pan < 0.0f ? 1.0f + pan : 1.0f);
        if (tl == 0.0f && tr == 0.0f && s->gl[v] == 0.0f && s->gr[v] == 0.0f) {
            s->sp_live[v] = 0;                  /* off: its lines rest */
            continue;
        }
        const float t = s->note >= 0 ? (float)shift_of(s->note, key, scale, STEPS[knob_i(k[K_IV[v]], 13)])
                                     : s->semi[v];
        if (!s->sp_live[v]) {
            sp_init(&s->sp[v], buffer + v * SP_N, s->zl[v]);
            s->sp_live[v] = 1;
            s->semi[v] = t;                     /* a voice coming in: no glide */
        }
        float r[WVFX_MAX_FRAMES], y[WVFX_MAX_FRAMES];
        float semi = s->semi[v];
        if (semi == t) {
            const float rr = wvfx_exp2(t * (1.0f / 12.0f));
            for (int f = 0; f < n; f++)
                r[f] = rr;
        } else {
            const float c = s->c;
            for (int f = 0; f < n; f++) {
                semi = t + c * (semi - t);
                if (semi - t < 1e-4f && semi - t > -1e-4f)
                    semi = t;
                r[f] = wvfx_exp2(semi * (1.0f / 12.0f));
            }
        }
        s->semi[v] = semi;
        sp_run(&s->sp[v], x, r, y, n);
        const float dl = wvfx_ramp_step(s->gl[v], tl, n), dr = wvfx_ramp_step(s->gr[v], tr, n);
        float gl = s->gl[v], gr = s->gr[v];
        for (int f = 0; f < n; f++) {
            gl += dl;
            gr += dr;
            wl[f] += gl * y[f];
            wr[f] += gr * y[f];
        }
        s->gl[v] = tl;
        s->gr[v] = tr;
    }
    /* out: the signal and the voices, the level, the bypass fade */
    const float td = wvfx_clamp(k[K_DRY] * 0.01f, 0.0f, 1.0f), tlv = wvfx_db(k[K_LEVEL]);
    const float dd = wvfx_ramp_step(s->dry, td, n), dlv = wvfx_ramp_step(s->lv, tlv, n);
    const float on1 = io->enabled ? 1.0f : 0.0f;
    const float don = 1.0f / (SMOOTH_MS * 0.001f * s->rate);
    float dry = s->dry, lv = s->lv, o = s->on;
    for (int f = 0; f < n; f++) {
        dry += dd;
        lv += dlv;
        if (o < on1)
            o = o + don < on1 ? o + don : on1;
        else if (o > on1)
            o = o - don > on1 ? o - don : on1;
        const float g = 1.0f - o + o * dry * lv;
        p[2 * f] = p[2 * f] * g + o * lv * wl[f];
        p[2 * f + 1] = p[2 * f + 1] * g + o * lv * wr[f];
    }
    s->dry = td;
    s->lv = tlv;
    s->on = o;
}

const struct wvfx_desc scale_harmony_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_FX, 5),
    .menu = WVFX_FX,
    .nparams = sizeof params / sizeof params[0],
    .name = "Scale Harmony",
    .category = "Pitch",
    .params = params,
    .state_size = sizeof(struct state),
    .buffer_size = VOICES * SP_N * sizeof(float),
    .init = init,
    .process = process,
    .poll = 0,
};
