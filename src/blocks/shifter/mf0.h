/*
 * The notes a guitar plays, from its partials: Poly Synth's detector (docs/poly_synth.md); researched in pitchlab
 * (mf0.py, mf0_real.py, mf0n_sweep.py, on the user's labelled DIs). The caller finds the partials (shifter/mrn.h:
 * the magnitude peaks of the multi-resolution vocoder's analysis) and gives them to mf_step: MIDI pitch
 * (fractional) and amplitude (compressed: to the power MF_COMP), ascending, MF_MAXP at most.
 *
 *   - notes, per block, up to MF_MAXN: for each candidate E2..E6, its salience is the sum over 16 harmonics of
 *     (f0 + 52) / (h f0 + 320) times the largest partial within 3.5 % of h f0 (Klapuri's weights). The best
 *     candidate is taken and its partials lowered by the smooth envelope of its harmonics (min of each and its
 *     3-harmonic mean), then the next.
 *     - It stops under MF_STOP of the first salience. A candidate +12/19/24/28 semitones from a note taken (its
 *       harmonics) needs MF_HARM, one 1..2 semitones from it MF_NEAR, unless it already sounds.
 *     - The notes taken are checked again from the lowest up, each over what the lower ones leave: an octave
 *       that is only a bass's 2nd harmonic (a weak fundamental) drops out.
 *   - over time, every two blocks (a step): a note found counts up (to MF_OFF), else down; it starts at MF_ON
 *     and ends at 0.
 *     Notes that sound are favoured (salience x (1 + MF_BONUS)) and stay on more (MF_KEEP instead of MF_STOP).
 *     - A pick opens a window of MF_FRESH blocks without that favour (the new chord found afresh), where a new
 *       note needs MF_ON_FRESH counts (the attack's partials are not settled yet); at its end, what it never found
 *       ends.
 * What it measures on the DIs and on synthetic plucks, and how the thresholds were found: docs/poly_synth.md.
 *
 * The caller gives the pick (the Synth's test on the input) each block, and the gate (mf_step's open, kill): a note
 * starts only while open (the input loud enough: noise, a finger sliding on the strings, a pick touching them must
 * not start notes), and every note ends on kill (the input gone quiet).
 *
 * No libc, no statics. Include after sdk/wvfx.h.
 */
#pragma once
#ifdef MF_PROFILE                               /* a profiling build: the parts as functions of their own */
#define MF_FN __attribute__((noinline))
#else
#define MF_FN
#endif

#define MF_LO      40                           /* E2: the lowest candidate (MIDI) */
#define MF_NC      49                           /* .. E6 */
#define MF_H       16                           /* harmonics */
#define MF_MAXP    40                           /* partials */
#define MF_MAXN    6                            /* notes per block */
#define MF_TOL_LO  (-0.61640f)                  /* 12 log2(1 - 0.035): semitones a harmonic may be off */
#define MF_TOL_HI  0.59557f                     /* 12 log2(1 + 0.035) */
/* the thresholds (docs/poly_synth.md; a build may set others before including this): the floor under the loudest
   partial; the amplitudes' compression; a note is taken down to MF_STOP of the first one's salience (lower, and a
   triad gets a note an octave under its root), and one that sounds stays down to MF_KEEP and is favoured */
#ifndef MF_FLOOR
#define MF_FLOOR   0.00562341325f               /* -45 dB (the same notes as -55 on the DIs, fewer partials) */
#endif
#ifndef MF_COMP
#define MF_COMP    0.8f
#endif
#ifndef MF_STOP
#define MF_STOP    0.48f
#endif
#ifndef MF_KEEP
#define MF_KEEP    0.22f
#endif
#ifndef MF_HARM
#define MF_HARM    0.8f
#endif
#ifndef MF_NEAR
#define MF_NEAR    0.7f
#endif
#ifndef MF_RECHECK
#define MF_RECHECK 0.45f
#endif
#ifndef MF_BONUS
#define MF_BONUS   0.75f
#endif
/* a step is two blocks of 64 (2.9 ms): the first finds the partials, the second the notes (the work split) */
#ifndef MF_ON
#define MF_ON      3                            /* steps: 8.7 ms */
#endif
#ifndef MF_ON_FRESH
#define MF_ON_FRESH 5                           /* 14.5 ms */
#endif
#ifndef MF_OFF
#define MF_OFF     6                            /* 17.4 ms */
#endif
#ifndef MF_FRESH
#define MF_FRESH   14                           /* 40.6 ms */
#endif
#define MF_MAXE    1024                         /* (candidate, harmonic) pairs with a partial in reach */
#define MF_PE      32                           /* pairs a partial is in: 16 harmonics, 2 candidates each */

/* a candidate's harmonic and the partials (up to 3) within its tolerance, in their order */
struct mf_ent {
    uint8_t c, h, n;
    uint8_t p[3];
};

struct mf0 {
    int16_t idx[MF_NC][MF_H];                   /* scratch: the pair's entry, -1 = none */
    struct mf_ent ent[MF_MAXE];                 /* scratch */
    float eb[MF_MAXE];                          /* scratch: each pair's largest partial now */
    uint8_t ebp[MF_MAXE];                       /* scratch: which partial that is (255: none) */
    int16_t pent[MF_MAXP][MF_PE];               /* scratch: the pairs each partial is in */
    uint8_t npe[MF_MAXP];
    float w[MF_NC][MF_H];                       /* the harmonic weights */
    int8_t cnt[MF_NC];
    uint8_t active[MF_NC];
    uint8_t seen[MF_NC];                        /* found in the pick's window */
    int fresh;                                  /* steps left of the window */
    int phase;                                  /* 0: find the partials next, 1: the notes */
    int pend;                                   /* a pick since the last step */
    int np, ne;                                 /* the partials found, their pairs (for the next block) */
    float pm[MF_MAXP], pa[MF_MAXP];
};

static inline float mf_hz(int m)
{
    return 440.0f * wvfx_exp2((float)(m - 69) * (1.0f / 12.0f));
}

static void mf_init(struct mf0 *d)
{
    for (int c = 0; c < MF_NC; c++) {
        const float f0 = mf_hz(MF_LO + c);
        for (int h = 0; h < MF_H; h++)
            d->w[c][h] = (f0 + 52.0f) / ((float)(h + 1) * f0 + 320.0f);
        d->cnt[c] = 0;
        d->active[c] = 0;
        d->seen[c] = 0;
    }
    d->fresh = 0;
    d->phase = 0;
    d->pend = 0;
    d->np = d->ne = 0;
}

/* 12 log2 h, h = 1..16 */
static const float MF_SEMI[MF_H] = {
    0.0f, 12.0f, 19.0195500f, 24.0f, 27.8631371f, 31.0195500f, 33.6882590f, 36.0f, 38.0391000f, 39.8631371f,
    41.5148783f, 43.0195500f, 44.4037155f, 45.6882590f, 46.8826871f, 48.0f,
};

/* the pairs (candidate, harmonic) each partial is within the tolerance of: once a block (the partials do not
   move, only their amplitudes go down) */
static MF_FN int mf_pairs(struct mf0 *d, const float *pm, int np)
{
    uint32_t *w32 = (uint32_t *)&d->idx[0][0];
    for (int i = 0; i < MF_NC * MF_H / 2; i++)
        w32[i] = 0xffffffffu;                   /* -1, two at a time */
    int ne = 0;
    for (int p = 0; p < np; p++) {
        d->npe[p] = 0;
        for (int h = 0; h < MF_H; h++) {
            const float mc = pm[p] - MF_SEMI[h] - (float)MF_LO;     /* the candidate (index) whose h-th it is */
            if (mc - MF_TOL_LO <= 0.0f)
                break;                          /* below E2, and lower for the next harmonics */
            if (mc - MF_TOL_HI >= (float)(MF_NC - 1))
                continue;                       /* above E6 */
            /* c with -tol_hi < mc - c < -tol_lo */
            int c0 = (int)(mc - MF_TOL_HI) + 1, c1 = (int)(mc - MF_TOL_LO);
            if (mc - MF_TOL_HI < 0.0f)
                c0 = 0;
            if (c1 >= MF_NC)
                c1 = MF_NC - 1;
            for (int c = c0; c <= c1; c++) {
                const float dd = mc - (float)c;
                if (!(dd > MF_TOL_LO && dd < MF_TOL_HI))
                    continue;
                int e = d->idx[c][h];
                if (e < 0) {
                    if (ne >= MF_MAXE)
                        continue;
                    e = ne++;
                    d->idx[c][h] = (int16_t)e;
                    d->ent[e].c = (uint8_t)c;
                    d->ent[e].h = (uint8_t)h;
                    d->ent[e].n = 0;
                }
                struct mf_ent *en = &d->ent[e];
                if (en->n < 3) {
                    en->p[en->n++] = (uint8_t)p;
                    if (d->npe[p] < MF_PE)
                        d->pent[p][d->npe[p]++] = (int16_t)e;
                }
            }
        }
    }
    return ne;
}

/* the largest partial of an entry (the first of equals) */
static inline float mf_best(const struct mf_ent *en, const float *amp, int *which)
{
    float b = 0.0f;
    int w = -1;
    for (int i = 0; i < en->n; i++)
        if (amp[en->p[i]] > b) {
            b = amp[en->p[i]];
            w = en->p[i];
        }
    *which = w;
    return b;
}

/* candidate c's row: each harmonic's largest partial (best) and which (bi) */
static MF_FN void mf_row(const struct mf0 *d, int c, const float *amp, float *best, int *bi)
{
    for (int h = 0; h < MF_H; h++) {
        const int e = d->idx[c][h];
        best[h] = e < 0 ? 0.0f : mf_best(&d->ent[e], amp, &bi[h]);
        if (e < 0)
            bi[h] = -1;
    }
}

/* the partials of candidate c's harmonics lowered by their smooth envelope */
static MF_FN void mf_cancel(const float *best, const int *bi, float *amp)
{
    for (int h = 0; h < MF_H; h++) {
        if (best[h] <= 0.0f)
            continue;
        const float m = ((h ? best[h - 1] : 0.0f) + best[h] + (h + 1 < MF_H ? best[h + 1] : 0.0f)) * (1.0f / 3.0f);
        const float sm = m < best[h] ? m : best[h];
        const int j = bi[h];
        if (j >= 0)
            amp[j] = amp[j] - sm > 0.0f ? amp[j] - sm : 0.0f;
    }
}

/* the notes in this block's partials (candidate indices into found; returns how many); fav: favour the notes
   that sound */
static MF_FN int mf_frame(struct mf0 *d, int fav, int *found)
{
    const int np = d->np, ne = d->ne;
    const float *pm = d->pm, *amp0 = d->pa;
    float amp[MF_MAXP];
    if (!np)
        return 0;
    for (int p = 0; p < np; p++)
        amp[p] = amp0[p];
    float best[MF_H];
    int bi[MF_H];
    float first = -1.0f;
    int nf = 0;
    /* the salience of every candidate, then kept up to date: a note taken lowers only its row's partials, and
       only the pairs those partials are in change */
    float sal[MF_NC];
    for (int c = 0; c < MF_NC; c++)
        sal[c] = 0.0f;
    for (int e = 0; e < ne; e++) {
        const struct mf_ent *en = &d->ent[e];
        int w;
        d->eb[e] = mf_best(en, amp, &w);
        d->ebp[e] = (uint8_t)(w < 0 ? 255 : w);
        sal[en->c] += d->w[en->c][en->h] * d->eb[e];
    }
    uint8_t taken[MF_NC];
    for (int c = 0; c < MF_NC; c++)
        taken[c] = 0;
    while (nf < MF_MAXN) {
        float top = 0.0f;
        for (int c = 0; c < MF_NC; c++)
            top = sal[c] > top ? sal[c] : top;
        if (first < 0.0f)
            first = top;
        int bc = -1;
        float bs = 0.0f;
        for (int c = 0; c < MF_NC; c++) {
            if (taken[c])
                continue;
            const float sv = fav && d->active[c] ? sal[c] * (1.0f + MF_BONUS) : sal[c];
            if (bc < 0 || sv > bs) {
                bc = c;
                bs = sv;
            }
        }
        const float raw = sal[bc];
        float bar = fav && d->active[bc] ? MF_KEEP : MF_STOP;
        if (!(fav && d->active[bc]))
            for (int i = 0; i < nf; i++) {
                const int dd = bc - found[i];
                if ((dd == 12 || dd == 19 || dd == 24 || dd == 28) && bar < MF_HARM)
                    bar = MF_HARM;
                if ((dd == 1 || dd == 2 || dd == -1 || dd == -2) && bar < MF_NEAR)
                    bar = MF_NEAR;
            }
        if (raw <= 0.0f || raw < bar * first)
            break;
        found[nf++] = bc;
        taken[bc] = 1;
        mf_row(d, bc, amp, best, bi);
        mf_cancel(best, bi, amp);
        for (int h = 0; h < MF_H; h++) {        /* the pairs whose largest partial it lowered */
            const int q = bi[h];
            if (q < 0 || best[h] <= 0.0f)
                continue;
            for (int i = 0; i < d->npe[q]; i++) {
                const int e = d->pent[q][i];
                if (d->ebp[e] != q)
                    continue;                   /* its largest is another partial: unchanged */
                int w;
                const float nb = mf_best(&d->ent[e], amp, &w);
                sal[d->ent[e].c] += d->w[d->ent[e].c][d->ent[e].h] * (nb - d->eb[e]);
                d->eb[e] = nb;
                d->ebp[e] = (uint8_t)(w < 0 ? 255 : w);
            }
        }
    }
    if (nf > 1) {
        /* from the lowest note up, each over what the lower ones leave */
        for (int i = 1; i < nf; i++)                    /* sort by pitch (insertion: at most 6) */
            for (int j = i; j > 0 && found[j] < found[j - 1]; j--) {
                const int t = found[j];
                found[j] = found[j - 1];
                found[j - 1] = t;
            }
        for (int p = 0; p < np; p++)
            amp[p] = amp0[p];
        int kept = 0;
        for (int i = 0; i < nf; i++) {
            const int c = found[i];
            mf_row(d, c, amp, best, bi);
            float sv = 0.0f;
            for (int h = 0; h < MF_H; h++)
                sv += d->w[c][h] * best[h];
            const float bar = fav && d->active[c] ? MF_KEEP : MF_RECHECK;
            if (kept && sv < bar * first)
                continue;
            found[kept++] = c;
            mf_cancel(best, bi, amp);
        }
        nf = kept;
    }
    return nf;
}

/*
 * The gate, from the input's peak follower (the pick test's, 150 ms release) each block:
 *   - open (notes may start): at the Gate or above, and within MF_RANGE of the loudest of late (a hold falling
 *     20 dB a second): a finger or the pick touching the strings while playing is far under the notes played;
 *   - kill (every note ends): MF_HYST under the Gate.
 */
#define MF_RANGE   0.0316227766f                /* -30 dB */
#define MF_HYST    0.199526231f                 /* -14 dB */
#define MF_HOLDC   0.996663f                    /* 20 dB a second, per block of 64 */

struct mf_gate {
    float hold;
};

static inline void mf_gate_step(struct mf_gate *g, float fast, float gate, int *open, int *kill)
{
    g->hold = fast > g->hold * MF_HOLDC ? fast : g->hold * MF_HOLDC;
    *open = fast >= gate && fast >= g->hold * MF_RANGE;
    *kill = fast < gate * MF_HYST;
}

/* a block: the caller's np partials pm, pa of now (they are read in every other block, when d->phase is 0); pick:
   a pick in it. d->active holds the notes sounding after it */
static MF_FN void mf_step(struct mf0 *d, const float *pm, const float *pa, int np, int pick, int open, int kill)
{
    if (kill) {
        for (int c = 0; c < MF_NC; c++) {
            d->cnt[c] = 0;
            d->active[c] = 0;
        }
    }
    d->pend |= pick;
    if (d->phase == 0) {                        /* this block: the partials and their pairs */
        d->np = np;
        for (int i = 0; i < np; i++) {
            d->pm[i] = pm[i];
            d->pa[i] = pa[i];
        }
        d->ne = d->np ? mf_pairs(d, d->pm, d->np) : 0;
        d->phase = 1;
        return;
    }
    d->phase = 0;                               /* this one: the notes in them */
    pick = d->pend;
    d->pend = 0;
    if (pick) {
        d->fresh = MF_FRESH;
        for (int c = 0; c < MF_NC; c++)
            d->seen[c] = 0;
    }
    const int fresh = d->fresh > 0;
    int found[MF_MAXN];
    const int nf = mf_frame(d, !fresh, found);
    uint8_t got[MF_NC];
    for (int c = 0; c < MF_NC; c++)
        got[c] = 0;
    for (int i = 0; i < nf; i++)
        got[found[i]] = 1;
    if (fresh) {
        for (int c = 0; c < MF_NC; c++)
            if (got[c] && d->seen[c] < 255)
                d->seen[c]++;
        if (--d->fresh == 0)
            for (int c = 0; c < MF_NC; c++)
                if (!d->seen[c])
                    d->cnt[c] = 0;                      /* the window never found it: it ends */
    }
    const int on = fresh ? MF_ON_FRESH : MF_ON;
    for (int c = 0; c < MF_NC; c++) {
        d->cnt[c] = got[c] ? (d->cnt[c] + 1 < MF_OFF ? d->cnt[c] + 1 : MF_OFF) : (d->cnt[c] > 0 ? d->cnt[c] - 1 : 0);
        if (d->cnt[c] >= on && open)
            d->active[c] = 1;
        if (d->cnt[c] <= 0)
            d->active[c] = 0;
    }
}
