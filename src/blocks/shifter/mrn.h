/*
 * The partials of what a guitar plays, for the note detector (shifter/mf0.h): Poly Synth's
 * front end (docs/poly_synth.md). The input goes down the half-band pyramid of the multi-resolution vocoder
 * (shifter/mrv.h: five rates, 44100 / 2 .. / 32, a tier per octave of the input), and each tier takes a frame of
 * its newest samples under a window (mrn_tab.h, tools/gen_mrn.py), 256 points of FFT, every step of the detector
 * (two blocks). From a frame only the magnitudes are used:
 *
 *   - a peak is a bin above both its neighbours, in the tier's own octave (and 1.5 % past its edges);
 *   - its frequency is the top of the parabola through the three log magnitudes;
 *   - its amplitude comes from the power of its five bins (the window's main lobe: the same for a partial on a bin
 *     and between two).
 * A partial at an edge is seen by both tiers: two peaks within 2 % of each other from neighbour tiers are one, the
 * stronger. What is left above the floor (MF_FLOOR under the loudest) goes to the detector, the strongest MF_MAXP
 * of them, in ascending order.
 *
 * No phases, no frequency from a bin's turn, nothing kept from frame to frame but the samples. The work is split
 * over the detector's two blocks: mn_tiers(m, 2, 5) then mn_partials in the block where it takes the partials,
 * mn_tiers(m, 0, 2) in the other one (the two highest tiers' frames are then one block old).
 *
 * Include after sdk/wvfx.h and mf0.h (its MF_FLOOR, MF_COMP, MF_MAXP). No libc, no statics. Blocks of 64 frames.
 */
#pragma once

#include "mrv.h"                                /* the pyramid's half-band, the FFT, the tiers' edges */
#include "mrn_tab.h"

#define MN_TIERS  MV_TIERS
#define MN_TOP    5000.0f                       /* the highest partial looked for, Hz */
#define MN_LOW    50.0f                         /* the lowest */
#define MN_OVER   0.015f                        /* a tier looks this far past its octave's edges */
#define MN_SAME   0.02f                         /* two tiers' peaks this close are one partial */
#define MN_PK     24                            /* peaks a tier may hold */
#define MN_QUIET  1e-12f                        /* a peak's least power (bins) */

struct mn {
    float ring[MN_TIERS][MV_N];                 /* the newest samples at each tier's rate, a circle */
    int pos[MN_TIERS];                          /* where the next sample goes */
    float dn[MN_TIERS][2 * MV_HB];              /* the half-bands' states */
    float win[MN_WINS];                         /* MN_WIN, MV_TW and MV_ORD128, here in fast memory (a module's */
    float tw[1024];                             /* constants are several times slower to read) */
    unsigned char ord[128];
    float z[MV_N], P[MV_N / 2 + 1];             /* scratch: a frame, its bins' power */
    float pf[MN_TIERS][MN_PK], pe[MN_TIERS][MN_PK];     /* each tier's peaks: Hz, squared amplitude */
    int pn[MN_TIERS];
};

static void mn_init(struct mn *m)
{
    mv_copy(m->win, MN_WIN, MN_WINS);
    mv_copy(m->tw, MV_TW, 1024);
    for (int i = 0; i < 128; i++)
        m->ord[i] = MV_ORD128[i];
}

/* silence */
static void mn_reset(struct mn *m)
{
    for (int i = 0; i < MN_TIERS; i++) {
        mv_zero(m->ring[i], MV_N);
        mv_zero(m->dn[i], 2 * MV_HB);
        m->pos[i] = 0;
        m->pn[i] = 0;
    }
}

/* a block of 64 into the tiers' rings */
static void mn_feed(struct mn *m, const float *x)
{
    float d[MV_BLOCK];
    const float *in = x;
    for (int i = 0; i < MN_TIERS; i++) {
        const int per = MV_BLOCK >> (i + 1);
        mv_down(m->dn[i], in, d, per);
        in = d;
        float *r = m->ring[i];
        int p = m->pos[i];
        for (int n = 0; n < per; n++) {
            r[p] = d[n];
            p = (p + 1) & (MV_N - 1);
        }
        m->pos[i] = p;
    }
}

/* log2 x, x > 0 (error ~1e-5) */
static inline float mn_log2(float x)
{
    union { float f; uint32_t u; } v = { x };
    const int e = (int)((v.u >> 23) & 0xff) - 127;
    v.u = (v.u & 0x007fffffu) | 0x3f800000u;
    const float a = (v.f - 1.0f) / (v.f + 1.0f), a2 = a * a;
    return (float)e + 2.88539008f * a * (1.0f + a2 * (0.33333333f + a2 * (0.2f + a2 * 0.14285714f)));
}

/* the peaks of tier i's frame now */
static void mn_tier(struct mn *m, int i)
{
    float *z = m->z, *P = m->P;
    const int L = MN_LEN[i], n0 = MV_N - L;
    const float *w = m->win + MN_AT[i], *r = m->ring[i];
    int p = (m->pos[i] - L) & (MV_N - 1);
    mv_zero(z, n0);
    for (int n = 0; n < L; n++) {
        z[n0 + n] = r[p] * w[n];
        p = (p + 1) & (MV_N - 1);
    }
    mv_fft(m->tw, z, 128);
    const float bin = 44100.0f / (float)(2 << i) / (float)MV_N;
    const float edge = MV_EDGE * (float)(1 << (MN_TIERS - 1 - i));
    const float hi = (i == 0 ? MN_TOP : edge) * (1.0f + MN_OVER);
    const float lo = (i == MN_TIERS - 1 ? MN_LOW : 0.5f * edge) * (1.0f - MN_OVER);
    int k0 = (int)(lo / bin), k1 = (int)(hi / bin) + 1;
    k0 = k0 < 3 ? 3 : k0;
    k1 = k1 > 124 ? 124 : k1;
    /* the power of the bins looked at, and two either side: bin k of 256 real samples from the FFT of their 128
       pairs (mrv.h mv_bins) */
    for (int k = k0 - 2; k <= k1 + 2; k++) {
        const float *a = z + 2 * m->ord[k], *b = z + 2 * m->ord[128 - k];
        const float er = 0.5f * (a[0] + b[0]), ei = 0.5f * (a[1] - b[1]);
        const float dr = 0.5f * (a[0] - b[0]), di = 0.5f * (a[1] + b[1]);
        const float wr = m->tw[4 * k], wi = m->tw[4 * k + 1];
        const float xr = er + (wr * di + wi * dr), xi = ei + (wi * di - wr * dr);
        P[k] = xr * xr + xi * xi;
    }
    const float norm = MN_NORM[i];
    int np = 0;
    for (int k = k0; k <= k1 && np < MN_PK; k++) {
        if (!(P[k] > P[k - 1] && P[k] >= P[k + 1]) || P[k] < MN_QUIET)
            continue;
        const float a = mn_log2(P[k - 1] + 1e-30f), b = mn_log2(P[k]), c = mn_log2(P[k + 1] + 1e-30f);
        const float den = a - 2.0f * b + c;
        const float fk = ((float)k + (den < 0.0f ? 0.5f * (a - c) / den : 0.0f)) * bin;
        if (fk < lo || fk >= hi)
            continue;
        m->pf[i][np] = fk;
        m->pe[i][np] = (P[k - 2] + P[k - 1] + P[k] + P[k + 1] + P[k + 2]) * norm;
        np++;
    }
    m->pn[i] = np;
}

/* the frames of the tiers from .. to - 1 */
static void mn_tiers(struct mn *m, int from, int to)
{
    for (int i = from; i < to; i++)
        mn_tier(m, i);
}

/* The partials for the detector, from the tiers' peaks as they are: MIDI pitch (fractional) and amplitude
   (compressed: mf0.h's MF_COMP), ascending; returns how many (MF_MAXP at most). */
static int mn_partials(struct mn *m, float *pm, float *pa)
{
    float f[MN_TIERS * MN_PK], e[MN_TIERS * MN_PK];
    int np = 0;
    float top = 0.0f;
    for (int i = MN_TIERS - 1; i >= 0; i--) {   /* from the lowest tier up */
        const int first = np;
        for (int j = 0; j < m->pn[i]; j++) {
            const float fk = m->pf[i][j], pw = m->pe[i][j];
            /* the same partial from the tier below (near the edge between them): the stronger stays */
            int dup = -1;
            for (int q = first - 1; q >= 0 && q >= first - 3; q--)
                if (fk > f[q] * (1.0f - MN_SAME) && fk < f[q] * (1.0f + MN_SAME))
                    dup = q;
            if (dup >= 0) {
                if (pw > e[dup]) {
                    f[dup] = fk;
                    e[dup] = pw;
                    if (pw > top)
                        top = pw;
                }
                continue;
            }
            f[np] = fk;
            e[np] = pw;
            np++;
            if (pw > top)
                top = pw;
        }
    }
    if (top < MN_QUIET)
        return 0;
    float fl = top * (MF_FLOOR * MF_FLOOR);
    for (;;) {                                  /* more than the detector takes: the stronger ones (3 dB a time) */
        int c = 0;
        for (int j = 0; j < np; j++)
            c += e[j] > fl;
        if (c <= MF_MAXP)
            break;
        fl *= 2.0f;
    }
    int n = 0;
    for (int j = 0; j < np; j++) {
        if (e[j] <= fl)
            continue;
        pm[n] = 69.0f + 12.0f * mn_log2(f[j] * (1.0f / 440.0f));
        pa[n] = wvfx_exp2(MF_COMP * 0.5f * mn_log2(e[j]));
        n++;
    }
    return n;
}
