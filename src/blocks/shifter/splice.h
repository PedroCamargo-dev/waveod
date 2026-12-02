/*
 * The splice pitch shifter (docs/pitch_pedal.md): one read head whose delay d moves 1 - r per sample, so its pitch
 * is exactly r. When d runs out of its range it jumps by T samples, T chosen where the signal repeats: the best
 * normalised cross-correlation of the last L samples of the old and the new path. The jump is crossfaded over
 * F = T / 2 (64 .. 256) with a raised cosine. It jumps by whole periods of what is playing, so both paths are in
 * phase and nothing combs (the fixed two-tap heads of shift.h comb and warble).
 *   - Up (r > 1, the delay shrinks): the smallest good T, the lowest latency; down: the largest.
 *   - Above r = 2 the fade gets shorter (at most 256 / (r - 1), and 0.8 T / (r - 1)), so each jump gains more than
 *     its fade spends and the floor stays low.
 *   - Down, at an attack (sp_onsets), the head is brought back near the present: the delay may have grown to 25 ms.
 *
 * The search runs on a 4x decimated copy of the input (11025 Hz, L / 4) and is refined at full rate within +-4
 * samples of the pick. SPLICE_FULL_SEARCH searches at full rate instead (the reference; same picks on tones).
 *
 * Mono, 44.1 kHz, float. No libc, no statics: the state is the struct, the lines are the caller's.
 */
#pragma once

#include <stdint.h>

#define SP_N      4096u                 /* full-rate line, power of 2 */
#define SP_M      (SP_N - 1u)
#define SP_NZ     1024u                 /* the line at 1/4 rate (11025 Hz) */
#define SP_MZ     (SP_NZ - 1u)
#define SP_NZ8    512u                  /* the line at 1/8 rate (5512 Hz) */
#define SP_MZ8    (SP_NZ8 - 1u)
#define SP_DEC    4
#define SP_L      512                   /* correlation length, full rate */
#define SP_LZ     (SP_L / 4)
#define SP_LZ8    (SP_L / 8)
#define SP_TLO    32
#define SP_THI    1100
#define SP_FMAX   256
#define SP_FMIN   64
#define SP_DMIN   4
#define SP_DCAP   600
#define SP_REST   48                    /* largest delay at rest (r = 1) */
#define SP_PICK   0.9f
/* attacks (down: the head is brought to them) */
#define SP_ONF    0.087f                /* fast envelope, ~0.26 ms */
#define SP_ONS    0.00227f              /* slow, ~10 ms */
#define SP_ONK    6.0f                  /* an attack: fast > ONK x slow */
#define SP_ONMIN  2e-5f                 /* and above this (~-70 dBFS of first difference) */
#define SP_ONHOLD 2205u                 /* at most one per 50 ms */
#define SP_ONWAIT 441u                  /* the reset waits up to 10 ms for a running fade */
#define SP_ONLAND 48                    /* where it lands: covers the detector's lag */
#define SP_ONFADE 96
#ifndef SP_LOG
#define SP_LOG(n, T, up, d) ((void)0)
#endif
#ifndef SP_WAIT_BEST
#define SP_WAIT_BEST 0.8f                /* only a clear period makes a down jump wait */
#endif
#ifndef SP_INTERP
#define SP_INTERP 1
#endif
#ifdef SPLICE_FULL_SEARCH
#define SP_SEG    (SP_THI + SP_L + 8)
#else
#define SP_SEG    (SP_L + 16)
#endif
#define SP_NQ    ((SP_THI - SP_TLO) / 8 + 2)

struct splice {
    uint32_t n;                         /* index of the newest sample */
    float d;                            /* delay of the read head */
    float od, op, of;                   /* the path faded out: delay, fade position, length (of = 0: none) */
    float dwait;                        /* down: the delay a jump waits for (the period is longer), 0 = none */
    float best;                         /* the last search's best correlation */
    float rho;                          /* the correlation at the last search's pick (full rate) */
    float xlast, ef, es;                /* attacks: the last input, fast and slow envelopes */
    uint32_t onhold, onat;              /* attacks: the next allowed, the last one (0: none pending) */
    int pchk;                           /* down: the period check for the next jump is done */
    float z1[2], z2[2];                 /* decimator biquads: full rate -> 1/4 */
    float w1[2], w2[2];                 /* 1/4 -> 1/8 */
    float z8[SP_NZ8];                   /* the 1/8 line */
    float ncc[SP_NQ];                   /* search scratch */
    float sref[SP_L];                   /* the reference, unwrapped */
    float sseg[SP_SEG];                 /* the candidates' span, unwrapped */
    float *line;                        /* SP_N floats */
    float *zl;                          /* SP_NZ floats */
};

static inline float sp_sqrt(float x)
{
#if defined(__ARM_FP)
    float y;
    __asm__("vsqrt.f32 %0, %1" : "=t"(y) : "t"(x));
    return y;
#else
    return __builtin_sqrtf(x);
#endif
}

/* 0.5 - 0.5 cos(pi p), p in 0..1, = sin^2(pi p / 2): a 9th-order odd polynomial of the sine (error < 4e-6) */
static inline float sp_rc(float p)
{
    float a = 1.5707963268f * p, a2 = a * a;
    float s = a * (1.0f + a2 * (-0.16666667f + a2 * (0.0083333310f + a2 * (-1.9840874e-4f + a2 * 2.7525562e-6f))));
    return s * s;
}

/* the decimator's anti-alias low pass: 4th-order Butterworth, 3.5 kHz at 44.1 kHz (two biquads, DF2T) */
static const float SP_LPB[2][3] = {
    { 0.00217355f, 0.00434709f, 0.00217355f },
    { 1.0f, 2.0f, 1.0f },
};
static const float SP_LPA[2][2] = {
    { -1.21818795f, 0.38710774f },
    { -1.48471145f, 0.69058867f },
};
static const float SP_LPG = 1.0f;
/* 1/4 -> 1/8: 4th-order Butterworth, 2 kHz at 11025 Hz */
static const float SP_L8B[2][3] = {
    { 0.03418733f, 0.06837466f, 0.03418733f },
    { 1.0f, 2.0f, 1.0f },
};
static const float SP_L8A[2][2] = {
    { -0.45424758f, 0.08731501f },
    { -0.61998023f, 0.48402288f },
};

static inline void sp_init(struct splice *s, float *line, float *zl)
{
    *s = (struct splice){ .d = (float)(SP_DMIN + 8), .line = line, .zl = zl };
    for (uint32_t i = 0; i < SP_N; i++)
        line[i] = 0.0f;
    for (uint32_t i = 0; i < SP_NZ; i++)
        zl[i] = 0.0f;
}

/* 4-point Hermite read of the line at n - d (d >= 2) */
static inline float sp_read(const float *line, uint32_t n, float d)
{
    int di = (int)d;
    float fr = d - (float)di;
    uint32_t i;
    float t;
    if (fr > 0.0f) {
        i = n - (uint32_t)di - 1u;
        t = 1.0f - fr;
    } else {
        i = n - (uint32_t)di;
        t = 0.0f;
    }
    float xm1 = line[(i - 1u) & SP_M], x0 = line[i & SP_M], x1 = line[(i + 1u) & SP_M], x2 = line[(i + 2u) & SP_M];
    float c1 = 0.5f * (x1 - xm1);
    float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * t + c2) * t + c1) * t + x0;
}

/* sum a[i] b[i], len a multiple of 4 */
static inline float sp_dot(const float *a, const float *b, int len)
{
    float s0 = 0.0f, s1 = 0.0f, s2 = 0.0f, s3 = 0.0f;
    for (int i = 0; i < len; i += 4) {
        s0 += a[i] * b[i];
        s1 += a[i + 1] * b[i + 1];
        s2 += a[i + 2] * b[i + 2];
        s3 += a[i + 3] * b[i + 3];
    }
    return (s0 + s1) + (s2 + s3);
}

static inline void sp_copy(float *dst, const float *ring, uint32_t msk, uint32_t from, int len)
{
    for (int i = 0; i < len; i++)
        dst[i] = ring[(from + (uint32_t)i) & msk];
}

/*
 * NCC of the window of `len` (a multiple of 4) ending (exclusively) at e, the reference, with the windows ending at
 * e - T (up: the past) or e + T (down) for T = lo .. hi, into out[T - lo]. The ring is unwrapped into the state's
 * scratch first. Returns the reference energy.
 */
static float sp_ncc(struct splice *s, const float *ring, uint32_t msk, uint32_t e, int len, int lo, int hi, int up,
                    float *out)
{
    uint32_t r0 = e - (uint32_t)len;
    int nT = hi - lo + 1, span = nT - 1 + len;
    float *ref = s->sref, *seg = s->sseg;
    sp_copy(ref, ring, msk, r0, len);
    /* seg[j .. j + len) is the window of T = hi - j (up) or lo + j (down) */
    sp_copy(seg, ring, msk, up ? r0 - (uint32_t)hi : r0 + (uint32_t)lo, span);
    float er = sp_dot(ref, ref, len);
    float ew = sp_dot(seg, seg, len);
    for (int j = 0; j < nT; j++) {
        if (j) {
            float a = seg[j + len - 1], b = seg[j - 1];
            ew += a * a - b * b;
            if (ew < 0.0f)
                ew = 0.0f;
        }
        float v = sp_dot(ref, seg + j, len) / sp_sqrt(ew * er + 1e-20f);
        out[up ? hi - lo - j : j] = v;
    }
    return er;
}

/* the pick among ncc[0 .. cnt - 1] (index 0 = T lo): smallest (up) or largest (down) T of the local maxima within
   pick x the best; -1 = silence */
static inline float sp_peak(const float *ncc, int cnt, int i, int interp)
{
    float v = ncc[i];
    if (!interp || i == 0 || i == cnt - 1)
        return v;
    float a = ncc[i - 1], b = ncc[i + 1], den = 2.0f * v - a - b;
    return den > 1e-9f ? v + 0.125f * (b - a) * (b - a) / den : v;
}

static int sp_pick(const float *ncc, int cnt, int up, int interp, float *bestp)
{
    int bi = 0;
    for (int i = 1; i < cnt; i++)
        if (ncc[i] > ncc[bi])
            bi = i;
    float best = sp_peak(ncc, cnt, bi, interp);
    *bestp = best;
    if (best < 0.2f)
        return bi;
    float th = SP_PICK * best;
    int got = -1;
    for (int i = 1; i < cnt - 1; i++) {             /* the ends are not peaks: the rise may go on past them */
        float v = ncc[i];
        if (v >= ncc[i - 1] && v >= ncc[i + 1] && sp_peak(ncc, cnt, i, interp) >= th) {
            got = i;
            if (up)
                break;
        }
    }
    return got < 0 ? bi : got;
}

/* the best of out[0 .. cnt - 1] */
static inline int sp_argmax(const float *v, int cnt)
{
    int bi = 0;
    for (int i = 1; i < cnt; i++)
        if (v[i] > v[bi])
            bi = i;
    return bi;
}

/* the jump T that best continues the current path; 0 = none (down without room). A down jump lands at `room` or
   above. coarse: the pick on the 1/8 line only (8-sample steps), for a period's estimate. */
static int sp_search(struct splice *s, int up, int lo, int hi, int room, int coarse)
{
    int di = (int)(s->d + 0.5f);
    uint32_t e = s->n - (uint32_t)di;               /* the reference ends at the read position (exclusive) */
    s->rho = 1.0f;
    if (!up) {
        if (hi > di - room)
            hi = di - room;
        if (hi < lo)
            return 0;
    }
#ifdef SPLICE_FULL_SEARCH
    int cnt = hi - lo + 1;
    float tmp[SP_THI + 1];
    float er = sp_ncc(s, s->line, SP_M, e, SP_L, lo, hi, up, tmp);
    s->best = 0.0f;
    if (er < 1e-9f * SP_L)
        return up ? (lo + hi) / 2 : hi;
    int k = sp_pick(tmp, cnt, up, 0, &s->best);
    s->rho = tmp[k];
    (void)coarse;
    return lo + k;
#else
    /* coarse: the 1/8 line, T = 8 q; only lags whose refine windows (+-8, then +-4) stay inside lo .. hi, so the
       pick is a real peak and not a slope cut off by the range */
    int qlo = (lo + 12 + 7) / 8, qhi = (hi - 12) / 8;
    if (qhi < qlo)
        qhi = qlo;
    uint32_t ez = e >> 3;                           /* [e - L, e) ~ z8[.. ez) */
    float er = sp_ncc(s, s->z8, SP_MZ8, ez, SP_LZ8, qlo, qhi, up, s->ncc);
    s->best = 0.0f;
    if (er < 1e-9f * SP_LZ8)
        return up ? (lo + hi) / 2 : hi;
    int k = sp_pick(s->ncc, qhi - qlo + 1, up, SP_INTERP, &s->best);
    int T = (qlo + k) * 8;
    if (coarse) {
        return T;
    }
    /* the 1/4 line within +-8 (2 lags each side), then the full rate within +-4 */
    float f[9];
    int a4 = T / 4 - 2, b4 = T / 4 + 2;
    if (a4 * 4 < lo)
        a4 = (lo + 3) / 4;
    if (b4 * 4 > hi)
        b4 = hi / 4;
    if (b4 >= a4) {
        sp_ncc(s, s->zl, SP_MZ, e >> 2, SP_LZ, a4, b4, up, f);
        T = (a4 + sp_argmax(f, b4 - a4 + 1)) * 4;
    }
    int flo = T - 4, fhi = T + 4;
    if (flo < lo)
        flo = lo;
    if (fhi > hi)
        fhi = hi;
    if (fhi < flo)
        return T < lo ? lo : T > hi ? hi : T;
    sp_ncc(s, s->line, SP_M, e, SP_L, flo, fhi, up, f);
    int j = sp_argmax(f, fhi - flo + 1);
    s->rho = f[j];
    return flo + j;
#endif
}

/* one sample into both lines; returns its index */
static inline uint32_t sp_push(struct splice *s, float in)
{
    uint32_t m = ++s->n;
    s->line[m & SP_M] = in;
    float u = in;
    float v = SP_LPB[0][0] * u + s->z1[0];
    s->z1[0] = SP_LPB[0][1] * u - SP_LPA[0][0] * v + s->z2[0];
    s->z2[0] = SP_LPB[0][2] * u - SP_LPA[0][1] * v;
    u = v;
    v = SP_LPB[1][0] * u + s->z1[1];
    s->z1[1] = SP_LPB[1][1] * u - SP_LPA[1][0] * v + s->z2[1];
    s->z2[1] = SP_LPB[1][2] * u - SP_LPA[1][1] * v;
    if ((m & 3u) == 3u) {
        v *= SP_LPG;
        s->zl[(m >> 2) & SP_MZ] = v;
        float w = SP_L8B[0][0] * v + s->w1[0];
        s->w1[0] = SP_L8B[0][1] * v - SP_L8A[0][0] * w + s->w2[0];
        s->w2[0] = SP_L8B[0][2] * v - SP_L8A[0][1] * w;
        v = w;
        w = SP_L8B[1][0] * v + s->w1[1];
        s->w1[1] = SP_L8B[1][1] * v - SP_L8A[1][0] * w + s->w2[1];
        s->w2[1] = SP_L8B[1][2] * v - SP_L8A[1][1] * w;
        if ((m & 7u) == 7u)
            s->z8[(m >> 3) & SP_MZ8] = w;           /* z8[k] is the filtered x at 8 k + 7 */
    }
    return m;
}

/* the attacks in the n samples about to be pushed: the fast envelope of the first difference well above its slow
   one, at full rate (the 1/4 line has lost the highs that mark a pick). The last one sets onat, its sample index. */
static void sp_onsets(struct splice *s, const float *x, int n)
{
    float xlast = s->xlast, ef = s->ef, es = s->es;
    uint32_t m = s->n;
    for (int k = 0; k < n; k++) {
        float in = x[k], h = __builtin_fabsf(in - xlast);
        xlast = in;
        ef += SP_ONF * (h - ef);
        es += SP_ONS * (h - es);
        m++;
        if (ef > SP_ONK * es && ef > SP_ONMIN && (int32_t)(m - s->onhold) >= 0) {
            s->onhold = m + SP_ONHOLD;
            s->onat = m;
        }
    }
    s->xlast = xlast;
    s->ef = ef;
    s->es = es;
}

/* bypassed: the lines go on listening, the head rests near the present */
static void sp_feed(struct splice *s, const float *x, int n)
{
    sp_onsets(s, x, n);
    for (int k = 0; k < n; k++)
        sp_push(s, x[k]);
    s->d = (float)(SP_DMIN + 8);
    s->of = 0.0f;
}

/* n samples: x in, r the pitch ratio per sample, y out (y may be x) */
static void sp_run(struct splice *s, const float *x, const float *r, float *y, int n)
{
    sp_onsets(s, x, n);
    for (int k = 0; k < n; k++) {
        uint32_t m = sp_push(s, x[k]);
        float rr = r[k], sl = 1.0f - rr;
        /* up: the fade is at most fcap, and the floor leaves room for the old path to run (r - 1) fcap closer */
        float fcap = (float)SP_FMAX;
        if (rr > 2.0f) {
            fcap = (float)SP_FMAX / (rr - 1.0f);
            if (fcap < (float)SP_FMIN)
                fcap = (float)SP_FMIN;
        }
        float floor_ = (float)(SP_DMIN + 2) + (rr > 1.0f ? (rr - 1.0f) * fcap : 0.0f);
        float cap = (sl < 1e-4f && sl > -1e-4f) ? (float)(SP_DMIN + SP_REST) : (float)(SP_DMIN + SP_DCAP);
        if (rr > 1.0f + 1e-4f)
            cap = floor_ + (float)(SP_THI + 8);     /* going up the delay comes down by itself: a jump back down
                                                       would undo a long period's jump (a chord's) by a short one */
        float d = s->d;
        int ev = 0, up = 0;
        if (s->of > 0.0f) {
            if (d < 2.0f)
                ev = 1, up = 1;                     /* forced: the read would pass the write */
        } else if (d < floor_) {
            ev = 1, up = 1;
        } else if (d > (s->dwait > 0.0f ? s->dwait : cap)) {
            ev = 1;
        } else if (s->onat && (int32_t)(m - s->onat) >= 0 && (int32_t)(m - s->onat) < (int32_t)SP_ONWAIT &&
                   rr < 1.0f - 1e-4f &&
                   d > (float)(SP_DMIN + SP_ONLAND + 64)) {
            /* down, at an attack: the head has fallen up to 25 ms behind; bring it to the attack, which nothing
               before it continues anyway (no search: a short fade, masked by the attack) */
            s->onat = 0;
            s->dwait = 0.0f;
            s->pchk = 0;
            s->od = d;
            s->op = 0.0f;
            s->of = (float)SP_ONFADE;
            SP_LOG(m, (int)(d - (float)(SP_DMIN + SP_ONLAND)), 8, d);
            d = (float)(SP_DMIN + SP_ONLAND);
        }
        /* down: the period check (below) at the start of the block before the jump's, so no block runs two
           searches */
        if (k == 0 && !ev && !s->pchk && rr < 1.0f - 1e-4f && s->dwait == 0.0f && d <= cap &&
            d + sl * (float)(2 * n) > cap) {
            int P = sp_search(s, 1, SP_TLO, SP_THI, 0, 1);
            int room = P + SP_DMIN + 24;
            s->pchk = 1;
            if (s->best >= SP_WAIT_BEST && (float)room > cap)
                s->dwait = (float)room;
        }
        int checked = s->pchk;
        if (ev)
            s->pchk = 0;
        if (rr >= 1.0f - 1e-4f) {
            s->dwait = 0.0f;
            s->pchk = 0;
        } else if (ev && !up && s->dwait == 0.0f && !checked) {
            /* down: the jump is at most d - DMIN; when what plays repeats over a longer period (a chord: its notes'
               common period), any shorter jump would put some of its notes out of phase, so wait for the room */
            int P = sp_search(s, 1, SP_TLO, SP_THI, 0, 1);
            int room = P + SP_DMIN + 24;    /* + the search's margins (refines +-12, the 8-sample grid) */
            if (s->best >= SP_WAIT_BEST && (float)room > d) {
                s->dwait = (float)room;
                ev = 0;
            }
        }
        if (ev) {
            s->dwait = 0.0f;
            int lo = SP_TLO;
            if (up && rr > 1.0f) {
                int l2 = (int)(1.25f * (float)SP_FMIN * (rr - 1.0f) + 0.999f) + 4;
                if (l2 > lo)
                    lo = l2;
            }
            int T = sp_search(s, up, lo, SP_THI, rr > 1.0f ? (int)floor_ + 1 : SP_DMIN, 0);
            SP_LOG(m, T, up, d);
            if (T > 0) {
                float F = (float)(T / 2);
                if (up && rr > 1.0f && F > 0.8f * (float)T / (rr - 1.0f))
                    F = 0.8f * (float)T / (rr - 1.0f);      /* the jump outruns the fade: the next one waits */
                F = F > fcap ? fcap : F;
                F = F < (float)SP_FMIN ? (float)SP_FMIN : F;
                F = (float)(int)F;
                s->od = d;
                s->op = 0.0f;
                s->of = F;
                d = up ? d + (float)T : d - (float)T;
            } else if (up) {
                d += (float)(SP_THI / 2);
            }
        }
        float v = sp_read(s->line, m, d < 2.0f ? 2.0f : d);
        if (s->of > 0.0f) {
            float od = s->od;
            float vo = sp_read(s->line, m, od < 2.0f ? 2.0f : od);
            float w = sp_rc(s->op / s->of);
            v = vo + w * (v - vo);
            s->od = od + sl;
            s->op += 1.0f;
            if (s->op >= s->of)
                s->of = 0.0f;
        }
        y[k] = v;
        s->d = d + sl;
    }
}
