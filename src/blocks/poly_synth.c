/*
 * Poly Synth (FX › Poly Synth, waveod's): a polyphonic synth played by the guitar, chords included
 * (docs/poly_synth.md). The notes played are found from the magnitude peaks of the multi-resolution vocoder's
 * analysis (shifter/mrn.h: a pyramid of five rates, a frame of FFT per tier) by the note detector
 * (shifter/mf0.h), and each gets a voice of its own, up to six: oscillators
 * (the Synth's band-limited waves), a ladder filter and a filter envelope per voice, a gate that opens and closes
 * with the note. ~37 ms from a pick to the voice (the median; nine in ten within 75 ms).
 *
 *   - Wave: the oscillator, Saw, Square, Pulse 25 % or Soft (a triangle).
 *   - Sub: a square an octave below, 0..100 % of the wave.
 *   - Detune: a second oscillator, the two this many cents apart (0: one).
 *   - Cutoff (60 Hz .. 11 kHz), Resonance: the filter, a 4-pole ladder (zero-delay feedback, soft-clipped input,
 *     the Synth's).
 *   - Env Amt: how far up a pick sends the cutoff, 0..6 octaves. Decay: how fast it comes back.
 *   - Attack, Release: the voices' swell and fall. Sustain: the level held against the string's decay.
 *   - Gate: a note starts only with the input's peak at this level or above (and within 30 dB of the loudest of
 *     late: a finger or the pick touching the strings while playing does not start one); every note ends 14 dB
 *     under it.
 *   - Dry: the signal. Level: the block's output.
 * A pick is the input's first difference peaking 3 times over its 50 ms mean with the level rising (the Synth's
 * test), at most one each 50 ms. The input is mono (left and right averaged); the synth goes to both sides, the
 * signal keeps its own. Bypassed it passes the signal (a 5 ms fade); the analysis and the voices start afresh when
 * it comes back.
 *
 *   Dry %  Wave  Sub %  Detune ct  Cutoff %  Reso %  Env %  Decay ms  Attack ms  Release ms  Sustain %  Gate dB
 *   Level dB
 */
#include "sdk/wvfx.h"
#include "modfx/modfx.h"
#include "shifter/mf0.h"
#include "shifter/mrn.h"

enum {
    K_DRY, K_WAVE, K_SUB, K_DETUNE, K_CUTOFF, K_RESO, K_ENV, K_DECAY, K_ATTACK, K_RELEASE, K_SUSTAIN, K_GATE, K_LEVEL,
    NKNOBS
};

static const struct wvfx_param params[] = {
    { "Dry", 0.0f, 100.0f, 1.0f, 0.0f, K_DRY, 0, 0, 0, 0, "%.0f%%" },
    { "Wave", 0.0f, 3.0f, 1.0f, 0.0f, K_WAVE, 0, 0, 0, "Saw\0Square\0Pulse\0Soft\0", 0 },
    { "Sub", 0.0f, 100.0f, 1.0f, 0.0f, K_SUB, 0, 0, 0, 0, "%.0f%%" },
    { "Detune", 0.0f, 50.0f, 1.0f, 10.0f, K_DETUNE, 0, 0, 0, 0, "%.0f ct" },
    { "Cutoff", 0.0f, 100.0f, 1.0f, 30.0f, K_CUTOFF, 0, 0, 0, 0, "%.0f%%" },
    { "Resonance", 0.0f, 100.0f, 1.0f, 40.0f, K_RESO, 0, 0, 0, 0, "%.0f%%" },
    { "Env Amt", 0.0f, 100.0f, 1.0f, 60.0f, K_ENV, 0, 0, 0, 0, "%.0f%%" },
    { "Decay", 10.0f, 2000.0f, 10.0f, 300.0f, K_DECAY, 0, 0, 0, 0, "%.0f ms" },
    { "Attack", 0.0f, 500.0f, 1.0f, 5.0f, K_ATTACK, 0, 0, 0, 0, "%.0f ms" },
    { "Release", 10.0f, 2000.0f, 10.0f, 150.0f, K_RELEASE, 0, 0, 0, 0, "%.0f ms" },
    { "Sustain", 0.0f, 100.0f, 1.0f, 60.0f, K_SUSTAIN, 0, 0, 0, 0, "%.0f%%" },
    { "Gate", -90.0f, -30.0f, 1.0f, -60.0f, K_GATE, 0, 0, 0, 0, "%.0f dB" },
    { "Level", -20.0f, 20.0f, 0.5f, 0.0f, K_LEVEL, 0, 0, 0, 0, "%.1f dB" },
};

#define SMOOTH_MS  5.0f                         /* the bypass fade */
#define WAVES      4
#define SUB        16                           /* frames per control step of the filter */
#define CUT_LO     60.0f                        /* Cutoff 0 %; 100 % is 7.5 octaves up */
#define PICK_RISE  1.3f                         /* a pick: the level this much over its 30 ms mean */
#define PICK_MIN   0.002f                       /* and its peak above -54 dBFS */
#define PICK_HOLD  35                           /* blocks: at most one each 50 ms */
#define VOICES     6
#define NOTE_GAIN  1.2f                         /* a voice against the input's level */
#define REF        0.01f                        /* Sustain: the input level (RMS) it leaves as it is, -40 dBFS */
#define FLOOR      0.001f                       /* under this (-60 dBFS) the voices are gated down */
#define GMAX       16.0f                        /* +24 dB at most */
#define LV_ATT_MS  5.0f
#define LV_REL_MS  150.0f

/* a 4-pole ladder: its stages and its coefficients at the last control step */
struct ladder {
    float y[4];
    float G, inv;
};

struct voice {
    int note;                                   /* MIDI, -1 = free */
    int gate;
    float env;                                  /* the amplitude envelope, 0..1 */
    float ph, ph2, phs;                         /* the oscillators' phases: main, detuned, sub */
    float fenv;                                 /* the filter's envelope */
    uint32_t age;                               /* when it started (blocks) */
    struct ladder lad;
};

struct state {
    struct mn an;                               /* the analysis: the partials */
    struct mf0 det;                             /* the notes */
    struct mf_gate gate;
    float pm[MF_MAXP], pa[MF_MAXP];             /* the partials the detector takes next */
    int np;
    struct voice v[VOICES];
    float lvp, amp;                             /* the input's power followed, the voices' level */
    float ca_lv, cr_lv;
    uint32_t blocks;
    float hprev, fast, slow, hfast, hslow;      /* the picks */
    int hold;
    int live;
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

static void start(struct state *s)
{
    mn_reset(&s->an);
    mf_init(&s->det);
    s->gate.hold = 0.0f;
    s->np = 0;
    for (int i = 0; i < VOICES; i++) {
        struct voice *v = &s->v[i];
        *v = (struct voice){ .note = -1, .lad = { .inv = 1.0f } };
        v->ph = 0.13f * (float)i;               /* apart: no phasing between voices at first */
        v->ph2 = 0.5f + 0.29f * (float)i;
        v->ph2 -= (float)(int)v->ph2;
    }
    s->lvp = s->amp = 0.0f;
    s->blocks = 0;
    s->hprev = s->fast = s->slow = s->hfast = s->hslow = 0.0f;
    s->hold = 0;
    s->live = 1;
}

static int init(void *state, void *buffer, const struct wvfx_env *env, const float *k)
{
    struct state *s = state;
    (void)buffer;
    if (env->max_frames != MV_BLOCK)
        return -1;                              /* the analysis is laid out on blocks of 64 */
    s->rate = env->rate;
    const float blocks = env->rate / (float)MV_BLOCK;
    s->ca_lv = 1.0f - wvfx_coef(LV_ATT_MS, blocks);
    s->cr_lv = 1.0f - wvfx_coef(LV_REL_MS, blocks);
    s->dry = wvfx_clamp(k[K_DRY] * 0.01f, 0.0f, 1.0f);
    s->lv = wvfx_db(k[K_LEVEL]);
    s->on = 0.0f;
    mn_init(&s->an);
    start(s);
    return 0;
}

/* the picks in the block: the input's first difference (a pick is bright) peaking over its mean while the level
   rises (a finger sliding on the frets is bright too, but the level does not rise) */
static MF_FN int picked(struct state *s, const float *x, int n)
{
    const float rel = 0.99984884f, slow_c = 0.99924443f, hrel = 0.99924443f, hslow_c = 0.99954657f;
    float fast = s->fast, slow = s->slow, hprev = s->hprev, hfast = s->hfast, hslow = s->hslow;
    for (int f = 0; f < n; f++) {
        const float v = x[f] < 0.0f ? -x[f] : x[f], d = x[f] - hprev, h = d < 0.0f ? -d : d;
        hprev = x[f];
        fast = v > fast ? v : fast * rel;
        slow = fast + (slow - fast) * slow_c;
        hfast = h > hfast ? h : hfast * hrel;
        hslow = hfast + (hslow - hfast) * hslow_c;
    }
    s->fast = fast;
    s->slow = slow;
    s->hprev = hprev;
    s->hfast = hfast;
    s->hslow = hslow;
    if (s->hold) {
        s->hold--;
        return 0;
    }
    if (hfast > 3.0f * hslow && fast > PICK_RISE * slow && fast > PICK_MIN) {
        s->hold = PICK_HOLD;
        return 1;
    }
    return 0;
}

static inline float ladder_g(float hz)
{
    return modfx_prewarp(wvfx_clamp(hz, 20.0f, 18000.0f), MODFX_FS);
}

/* the ladder over m samples of y in place, its coefficients moving to G1, inv1 over them: y3 = G^4 u + S with
   u = x - k y3, solved for y3; then the stages (zero-delay feedback, soft-clipped input: the Synth's) */
static inline void ladder_run(struct ladder *l, float *y, int m, float G1, float inv1, float res)
{
    float y0 = l->y[0], y1 = l->y[1], y2 = l->y[2], y3 = l->y[3];
    float G = l->G, inv = l->inv;
    const float rm = 1.0f / (float)m, Gs = (G1 - G) * rm, is = (inv1 - inv) * rm;
    for (int f = 0; f < m; f++) {
        G += Gs;
        inv += is;
        const float G2 = G * G;
        const float S = (1.0f - G) * (G2 * G * y0 + G2 * y1 + G * y2 + y3);
        float u = (y[f] * (1.0f + 0.5f * res) - res * S) * inv;
        u = u / (1.0f + (u < 0.0f ? -u : u) * 0.3f);
        float a = G * (u - y0);
        const float o0 = a + y0;
        y0 = o0 + a;
        a = G * (o0 - y1);
        const float o1 = a + y1;
        y1 = o1 + a;
        a = G * (o1 - y2);
        const float o2 = a + y2;
        y2 = o2 + a;
        a = G * (o2 - y3);
        const float o3 = a + y3;
        y3 = o3 + a;
        y[f] = o3;
    }
    l->y[0] = y0;
    l->y[1] = y1;
    l->y[2] = y2;
    l->y[3] = y3;
    l->G = G1;
    l->inv = inv1;
}

/* the cutoff's coefficients: CUT_LO, cut octaves over it, env_oct more at fenv 1 */
static inline void ladder_coef(float cut, float env_oct, float fenv, float res, float *G1, float *inv1)
{
    const float g1 = ladder_g(CUT_LO * modfx_exp2(cut + env_oct * fenv));
    *G1 = g1 / (1.0f + g1);
    *inv1 = 1.0f / (1.0f + res * *G1 * *G1 * *G1 * *G1);
}

/* PolyBLEP: the step's correction near a discontinuity at phase 0 (the Synth's) */
static inline float blep(float p, float dt)
{
    if (p < dt) {
        p /= dt;
        return p + p - p * p - 1.0f;
    }
    if (p > 1.0f - dt) {
        p = (p - 1.0f) / dt;
        return p * p + p + p + 1.0f;
    }
    return 0.0f;
}

static inline float pulse_at(float p, float dt, float w)
{
    float q = p - w;
    if (q < 0.0f)
        q += 1.0f;
    return (p < w ? 1.0f : -1.0f) + blep(p, dt) - blep(q, dt) - (2.0f * w - 1.0f);
}

static inline float osc(int wave, float p, float dt)
{
    switch (wave) {
    case 0:
        return 2.0f * p - 1.0f - blep(p, dt);
    case 1:
        return pulse_at(p, dt, 0.5f);
    case 2:
        return pulse_at(p, dt, 0.25f);
    default: {
        const float t = 4.0f * p - 1.0f;
        return t > 1.0f ? 2.0f - t : t;
    }
    }
}

static inline float wrap1(float p)
{
    return p >= 1.0f ? p - 1.0f : p;
}

/* The voices follow the notes found. A note gone releases its voice; a new note takes a free voice, else the
   quietest releasing one, else the oldest */
static MF_FN void allocate(struct state *s, int pick)
{
    const uint8_t *act = s->det.active;
    for (int i = 0; i < VOICES; i++) {
        struct voice *v = &s->v[i];
        if (v->gate && !act[v->note - MF_LO])
            v->gate = 0;
        if (v->gate && pick)
            v->fenv = 1.0f;                     /* picked again: the filter's envelope again */
    }
    for (int c = 0; c < MF_NC; c++) {
        if (!act[c])
            continue;
        const int note = MF_LO + c;
        int got = -1;
        for (int i = 0; i < VOICES; i++)
            if (s->v[i].note == note)
                got = i;                        /* sounding, or releasing: it takes it again */
        if (got >= 0 && s->v[got].gate)
            continue;
        if (got < 0) {
            float best = 2.0f;
            for (int i = 0; i < VOICES; i++)
                if (!s->v[i].gate && s->v[i].env < best) {
                    best = s->v[i].env;
                    got = i;
                }
        }
        if (got < 0) {
            uint32_t oldest = 0xffffffffu;
            for (int i = 0; i < VOICES; i++)
                if (s->v[i].age < oldest) {
                    oldest = s->v[i].age;
                    got = i;
                }
        }
        struct voice *v = &s->v[got];
        v->note = note;
        v->gate = 1;
        v->fenv = 1.0f;
        v->age = s->blocks;
    }
}

/* the voices' level, from the input's (fast up, slow down) through Sustain: a compressor towards REF, up to
   +24 dB, gated under FLOOR */
static MF_FN float notes_level(struct state *s, const float *x, int n, float sustain)
{
    float p = 0.0f;
    for (int f = 0; f < n; f++)
        p += x[f] * x[f];
    p /= (float)n;
    s->lvp += (p > s->lvp ? s->ca_lv : s->cr_lv) * (p - s->lvp);
    const float lvl = root(s->lvp), sus = wvfx_clamp(sustain, 0.0f, 1.0f);
    float G = wvfx_exp2(-sus * wvfx_log2((lvl > FLOOR ? lvl : FLOOR) * (1.0f / REF)));
    G = G > GMAX ? GMAX : G;
    if (lvl < FLOOR) {
        const float u = lvl * (1.0f / FLOOR);
        G *= u * u;
    }
    return lvl * G * NOTE_GAIN;
}

/* one voice over a control step of m samples into buf: its oscillators (the wave a constant: one loop each),
   the envelope, the level */
static inline __attribute__((always_inline)) void voice_step(struct voice *v, const int wave, float *buf, int m,
                                                             float dt1, float dt2, float dts, int two, float mix,
                                                             float sub, float norm, float att, float rel, float *amp,
                                                             float da)
{
    float ph = v->ph, ph2 = v->ph2, phs = v->phs, env = v->env, a = *amp;
    const int gate = v->gate;
    for (int f = 0; f < m; f++) {
        float o = osc(wave, ph, dt1);
        ph = wrap1(ph + dt1);
        if (two) {
            o += osc(wave, ph2, dt2);
            ph2 = wrap1(ph2 + dt2);
        }
        o *= mix;
        if (sub > 0.0f)
            o += sub * pulse_at(phs, dts, 0.5f);
        phs = wrap1(phs + dts);
        env = gate ? env + att * (1.0f - env) : env * rel;
        a += da;
        buf[f] = o * norm * env * a;
    }
    v->ph = ph;
    v->ph2 = ph2;
    v->phs = phs;
    v->env = env;
    *amp = a;
}

/* the voices into y (n samples) */
static MF_FN void notes_run(struct state *s, const float *k, float amp1, float *y, int n)
{
    const int wave = (int)wvfx_clamp(k[K_WAVE] + 0.5f, 0.0f, (float)(WAVES - 1));
    const float sub = wvfx_clamp(k[K_SUB] * 0.01f, 0.0f, 1.0f), det = wvfx_clamp(k[K_DETUNE], 0.0f, 50.0f);
    const float cut = wvfx_clamp(k[K_CUTOFF], 0.0f, 100.0f) * 0.075f;
    const float env_oct = wvfx_clamp(k[K_ENV], 0.0f, 100.0f) * 0.06f;
    const float res = wvfx_clamp(k[K_RESO], 0.0f, 100.0f) * 0.039f;
    const float dec = wvfx_coef(wvfx_clamp(k[K_DECAY], 10.0f, 2000.0f), MODFX_FS / SUB);
    const float att = k[K_ATTACK] > 0.0f ? 1.0f - wvfx_coef(k[K_ATTACK], MODFX_FS) : 1.0f;
    const float rel = wvfx_coef(wvfx_clamp(k[K_RELEASE], 10.0f, 2000.0f), MODFX_FS);
    const int two = det > 0.0f;
    const float r1 = two ? wvfx_exp2(-det * (0.5f / 1200.0f)) : 1.0f, r2 = 1.0f / r1;
    const float mix = two ? 0.5f : 1.0f, norm = 1.0f / (1.0f + sub);
    const float a0 = s->amp, da = (amp1 - a0) / (float)n;
    for (int f = 0; f < n; f++)
        y[f] = 0.0f;
    for (int i = 0; i < VOICES; i++) {
        struct voice *v = &s->v[i];
        if (v->note < 0 || (!v->gate && v->env < 1e-4f)) {
            v->env = 0.0f;
            continue;
        }
        const float hz = mf_hz(v->note);
        const float dt1 = hz * r1 * (1.0f / MODFX_FS), dt2 = hz * r2 * (1.0f / MODFX_FS), dts = 0.5f * hz / MODFX_FS;
        float amp = a0;
        for (int c0 = 0; c0 < n; c0 += SUB) {
            const int m = n - c0 < SUB ? n - c0 : SUB;
            float buf[SUB];
            v->fenv *= dec;
            switch (wave) {
            case 0:
                voice_step(v, 0, buf, m, dt1, dt2, dts, two, mix, sub, norm, att, rel, &amp, da);
                break;
            case 1:
                voice_step(v, 1, buf, m, dt1, dt2, dts, two, mix, sub, norm, att, rel, &amp, da);
                break;
            case 2:
                voice_step(v, 2, buf, m, dt1, dt2, dts, two, mix, sub, norm, att, rel, &amp, da);
                break;
            default:
                voice_step(v, 3, buf, m, dt1, dt2, dts, two, mix, sub, norm, att, rel, &amp, da);
                break;
            }
            float G1, inv1;
            ladder_coef(cut, env_oct, v->fenv, res, &G1, &inv1);
            ladder_run(&v->lad, buf, m, G1, inv1, res);
            for (int f = 0; f < m; f++)
                y[c0 + f] += buf[f];
        }
    }
    s->amp = amp1;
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
        s->live = 0;
        return;
    }
    if (!s->live)
        start(s);
    float x[MV_BLOCK], y[MV_BLOCK];
    for (int f = 0; f < n; f++)
        x[f] = 0.5f * (p[2 * f] + p[2 * f + 1]);
    const int pick = picked(s, x, n);
    s->blocks++;
    /* the partials: the detector takes them every other block; the frames' work is split over the two */
    mn_feed(&s->an, x);
    if (s->det.phase == 0) {
        mn_tiers(&s->an, 2, MN_TIERS);
        s->np = mn_partials(&s->an, s->pm, s->pa);
    } else {
        mn_tiers(&s->an, 0, 2);
    }
    int open, kill;
    mf_gate_step(&s->gate, s->fast, wvfx_db(wvfx_clamp(k[K_GATE], -90.0f, -30.0f)), &open, &kill);
    mf_step(&s->det, s->pm, s->pa, s->np, pick, open, kill);
    allocate(s, pick);
    notes_run(s, k, notes_level(s, x, n, k[K_SUSTAIN] * 0.01f), y, n);
    /* out: the signal and the synth, the level, the bypass fade */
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
        const float g = 1.0f - o + o * dry * lv, w = o * lv * y[f];
        p[2 * f] = p[2 * f] * g + w;
        p[2 * f + 1] = p[2 * f + 1] * g + w;
    }
    s->dry = td;
    s->lv = tl;
    s->on = o;
}

const struct wvfx_desc poly_synth_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_FX, 12),
    .menu = WVFX_FX,
    .nparams = sizeof params / sizeof params[0],
    .name = "Poly Synth",
    .category = "Pitch",
    .params = params,
    .state_size = sizeof(struct state),
    .buffer_size = 0,
    .init = init,
    .process = process,
    .poll = 0,
};
