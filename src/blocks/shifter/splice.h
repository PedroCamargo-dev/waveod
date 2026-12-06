/*
 * The splice pitch shifter (docs/pitch_pedal.md): one read head whose delay d moves 1 - r per sample, so its pitch
 * is exactly r. When d runs out of its range it jumps by T samples, T chosen where the signal repeats: the best
 * normalised cross-correlation of the last L samples of the old and the new path. The jump is crossfaded over
 * F = T / 2 (64 .. 256) with a raised cosine. It jumps by whole periods of what is playing, so both paths are in
 * phase and nothing combs (the fixed two-tap heads of shift.h comb and warble).
 *   - Up (r > 1, the delay shrinks): the smallest good T, the lowest latency; down: the largest.
 *   - Above r = 2 the fade gets shorter (at most 256 / (r - 1), and 0.8 T / (r - 1)), so each jump gains more than
 *     its fade spends and the floor stays low.
 *   - Down, at an attack (sp_take), the head is brought back near the present: the delay may have grown to 25 ms.
 *
 * The search (sp_search) picks on a copy of the input at 1/8 rate (5512 Hz, L / 8), then refines within +-8 on the
 * 1/4 rate copy and within +-4 at full rate. SPLICE_FULL_SEARCH searches every lag at full rate instead (the
 * reference; same picks on tones). What keeps a jump's block cheap:
 *   - The windows are 15-bit integers and the sums exact 64-bit ones (sp_dot16: SMLALD on the M7, two products per
 *     instruction; plain C elsewhere, the same bits).
 *   - The lags are taken from the end the pick prefers, and the first peak of SP_EARLY or more ends the search:
 *     nothing further on can take its place by enough to matter.
 *   - Up, where jumps come one after the other, the 1/8 line's part of a jump runs at the start of the block before
 *     it (sp_run), so that part and the rest never fall in the same block. A jump nothing announced (a note out of
 *     silence, the pedal moving, jumps less than two blocks apart) still searches whole.
 * The jump is T plus the fraction of a sample where the full rate's peak lies between its lags, so the two paths of a
 * fade are in phase to a hundredth of a sample.
 *
 * A block at one ratio takes a short way through the samples where nothing can happen (sp_run).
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
#ifndef SP_EARLY
#define SP_EARLY  0.95f                 /* up: the first peak this good is the pick, and the search ends there */
#endif
#ifndef SP_FRAC
#define SP_FRAC   1                     /* jumps by a fraction of a sample (the pick's peak, interpolated) */
#endif
#ifndef SP_AHEAD
#define SP_AHEAD  1                     /* up: a jump's 1/8 line search runs a block ahead of it */
#endif
#ifndef SP_WORK
#define SP_WORK(units) ((void)0)        /* a harness counts the correlations' work */
#endif
#if defined(__ARM_FEATURE_SIMD32) && __ARM_FEATURE_SIMD32
#include <arm_acle.h>
#define SP_SIMD32 1
#endif
#define SP_NQ    ((SP_THI - SP_TLO) / 8 + 2)
#define SP_NPK   (SP_N / 64u)           /* the line in chunks of 64 samples */
/* a search reaches at most this far back: the largest delay going up (its floor + a jump), a jump, a window; the
   chunks' peaks (sp_bound) hold for the line's last SP_N - 128 samples */
_Static_assert(8 + 256 + 2 * (SP_THI + 8) + SP_L + 16 <= SP_N - 128u, "the line is too short for the search");

struct splice {
    uint32_t n;                         /* index of the newest sample in the lines */
    float d;                            /* delay of the read head */
    float od, op, of, oi;               /* the path faded out: delay, fade position, length (of = 0: none), 1 / of */
    float dwait;                        /* down: the delay a jump waits for (the period is longer), 0 = none */
    float best;                         /* the last search's best correlation */
    float rho;                          /* the correlation at the last search's pick (full rate) */
    float xlast, ef, es;                /* attacks: the last input, fast and slow envelopes */
    uint32_t onhold, onat;              /* attacks: the next allowed, the last one (0: none pending) */
    int pchk;                           /* down: the period check for the next jump is done */
    float z1[2], z2[2];                 /* decimator biquads: full rate -> 1/4 */
    float w1[2], w2[2];                 /* 1/4 -> 1/8 */
    float z8[SP_NZ8];                   /* the 1/8 line */
    float tf;                           /* the last search's pick: its fraction of a sample (-0.5 .. 0.5) */
    int ct;                             /* up: the next jump's 1/8 line pick, searched a block ahead (0: none) */
    uint32_t cm, cn;                    /* when, and for how many samples it holds */
    float cb;                           /* its best correlation */
    float pk[SP_NPK];                   /* the input's peak in each 64 samples of the line */
    float ncc[SP_NQ];                   /* search scratch: the 1/8 line's correlations */
    int16_t qr[SP_L];                   /* a search's windows as 15-bit integers: the reference */
    int16_t qs[SP_L + 16];              /* and the candidates' span */
#ifdef SPLICE_FULL_SEARCH
    float sref[SP_L];                   /* the reference search's windows, unwrapped */
    float sseg[SP_THI + SP_L + 8];
#endif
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
    SP_WORK(13 * len / 2);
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

/* sum a[i] b[i] of 16-bit samples, len a multiple of 4: two products per instruction on the M7 (SMLALD), and exact */
static inline int64_t sp_dot16(const int16_t *a, const int16_t *b, int len)
{
    SP_WORK(3 * len / 2);
#ifdef SP_SIMD32
    int64_t s0 = 0, s1 = 0;
    for (int i = 0; i < len; i += 4) {
        int32_t a0, a1, b0, b1;
        __builtin_memcpy(&a0, a + i, 4);
        __builtin_memcpy(&a1, a + i + 2, 4);
        __builtin_memcpy(&b0, b + i, 4);
        __builtin_memcpy(&b1, b + i + 2, 4);
        s0 = __smlald(a0, b0, s0);
        s1 = __smlald(a1, b1, s1);
    }
    return s0 + s1;
#else
    int64_t s = 0;
    for (int i = 0; i < len; i++)
        s += (int32_t)a[i] * (int32_t)b[i];
    return s;
#endif
}

/* the largest |x| of x[0 .. len), at least pk */
static inline float sp_absmax(const float *x, int len, float pk)
{
    for (int i = 0; i < len; i++) {
        float a = __builtin_fabsf(x[i]);
        pk = a > pk ? a : pk;
    }
    return pk;
}

static inline void sp_q15(int16_t *q, const float *x, int len, float g)
{
    SP_WORK(6 * len);
    for (int i = 0; i < len; i++)
        q[i] = (int16_t)(int32_t)(x[i] * g);
}

/*
 * A ring's [from, from + len) into q as 15-bit integers of the full scale pk, which no sample of the span may
 * exceed (pk = 0: the span's own peak, found first). Returns the full scale. A normalised correlation does not
 * mind the scale, so every window takes the one that keeps its bits.
 */
static float sp_fetch(int16_t *q, const float *ring, uint32_t msk, uint32_t from, int len, float pk)
{
    const uint32_t a = from & msk;
    int n1 = (int)(msk + 1u - a);                   /* up to the ring's end, then from its start */
    if (n1 > len)
        n1 = len;
    if (pk <= 0.0f) {
        SP_WORK(4 * len);
        pk = sp_absmax(ring + a, n1, 0.0f);
        pk = sp_absmax(ring, len - n1, pk);
    }
    const float g = pk > 1e-30f ? 32767.0f / pk : 0.0f;
    sp_q15(q, ring + a, n1, g);
    sp_q15(q + n1, ring, len - n1, g);
    return pk;
}

/* at least the largest |x| of the full-rate line's [from, from + len): the peaks of the 64-sample chunks it touches */
static inline float sp_bound(const struct splice *s, uint32_t from, int len)
{
    const int cnt = (int)(((from & 63u) + (uint32_t)len + 63u) >> 6);
    float pk = 0.0f;
    for (int k = 0; k < cnt; k++) {
        float a = s->pk[((from >> 6) + (uint32_t)k) & (SP_NPK - 1u)];
        pk = a > pk ? a : pk;
    }
    return pk;
}

#ifdef SPLICE_FULL_SEARCH
/*
 * The reference search's NCC, in float: the window of `len` (a multiple of 4) ending (exclusively) at e with the
 * windows ending at e - T (up: the past) or e + T (down) for T = lo .. hi, into out[T - lo]. The ring is unwrapped
 * into the state's scratch first. Returns the reference energy.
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
#endif

/* the value of the peak at ncc[i], interpolated between the lags */
static inline float sp_peak(const float *ncc, int cnt, int i, int interp)
{
    float v = ncc[i];
    if (!interp || i == 0 || i == cnt - 1)
        return v;
    float a = ncc[i - 1], b = ncc[i + 1], den = 2.0f * v - a - b;
    return den > 1e-9f ? v + 0.125f * (b - a) * (b - a) / den : v;
}

/* the pick among ncc[0 .. cnt - 1] (index 0 = T lo): smallest (up) or largest (down) T of the local maxima within
   pick x the best */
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

/* where the peak at v[i] is between its neighbours, -0.5 .. 0.5 of a lag (the parabola through the three) */
static inline float sp_vertex(const float *v, int cnt, int i)
{
    if (i == 0 || i == cnt - 1)
        return 0.0f;
    float a = v[i - 1], b = v[i + 1], den = 2.0f * v[i] - a - b;
    if (den < 1e-9f)
        return 0.0f;
    float x = 0.5f * (b - a) / den;
    return x > 0.5f ? 0.5f : x < -0.5f ? -0.5f : x;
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

/*
 * NCC of the reference qr[0 .. len) with nT windows of qs, one per lag, into out[i], i = 0 the shortest lag: lag
 * i's window is qs[j .. j + len), j = nT - 1 - i (up: a longer lag is further back) or i (down). len = 1 << sh, a
 * multiple of 4; the sums are exact (64 bits) and go to float through 32.
 * `early`: the lags come from the end sp_pick prefers (up the shortest, down the longest) and the scan ends at the
 * first peak of SP_EARLY or more: sp_pick's pick is among the lags taken (no lag further on could beat that peak by
 * much: no correlation is above 1). A clean note's search ends at its period. Returns how many lags it took: out's
 * first that many (up or not early) or last that many.
 */
static int sp_ncc16(const int16_t *qr, const int16_t *qs, int len, int sh, int nT, int up, int early, float *out)
{
    const float er = (float)(int32_t)(sp_dot16(qr, qr, len) >> sh);
    const int rev = early && !up;                   /* from the longest lag */
    int i = rev ? nT - 1 : 0, j = up ? nT - 1 - i : i;
    int64_t ew = sp_dot16(qs + j, qs + j, len);
    for (int k = 0; k < nT; k++) {
        if (k) {
            i += rev ? -1 : 1;
            if (up || rev) {                        /* the window one sample earlier */
                j--;
                ew += (int32_t)qs[j] * qs[j] - (int32_t)qs[j + len] * qs[j + len];
            } else {
                ew += (int32_t)qs[j + len] * qs[j + len] - (int32_t)qs[j] * qs[j];
                j++;
            }
        }
        const float c = (float)(int32_t)(sp_dot16(qr, qs + j, len) >> sh);
        out[i] = c / sp_sqrt((float)(int32_t)(ew >> sh) * er + 1e-20f);
        if (early && k >= 2) {
            const int p = rev ? i + 1 : i - 1;      /* the lag before this one, now with both neighbours */
            if (out[p] >= out[p - 1] && out[p] >= out[p + 1] && sp_peak(out + p - 1, 3, 1, SP_INTERP) >= SP_EARLY)
                return k + 1;
        }
    }
    return nT;
}

/* the jump T that best continues the current path, m the sample playing; 0 = none (down without room). A down
   jump lands at `room` or above. coarse: the pick on the 1/8 line only (8-sample steps), for a period's estimate.
   s->tf is the fraction of a sample to add to T: where the full rate's peak is, between its lags. */
static int sp_search(struct splice *s, uint32_t m, int up, int lo, int hi, int room, int coarse)
{
    int di = (int)(s->d + 0.5f);
    uint32_t e = m - (uint32_t)di;                  /* the reference ends at the read position (exclusive) */
    s->rho = 1.0f;
    s->tf = 0.0f;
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
    s->tf = SP_FRAC ? sp_vertex(tmp, cnt, k) : 0.0f;
    (void)coarse;
    return lo + k;
#else
    int16_t *qr = s->qr, *qs = s->qs;
    /* coarse: the 1/8 line, T = 8 q; only lags whose refine windows (+-8, then +-4) stay inside lo .. hi, so the
       pick is a real peak and not a slope cut off by the range. [e - L, e) ~ z8[.. e >> 3) */
    int qlo = (lo + 12 + 7) / 8, qhi = (hi - 12) / 8;
    if (qhi < qlo)
        qhi = qlo;
    uint32_t r0 = (e >> 3) - (uint32_t)SP_LZ8;
    int nT = qhi - qlo + 1;
    s->best = 0.0f;
    int T = s->ct;
    if (!coarse && up && T && (uint32_t)(m - s->cm) <= s->cn && T >= 8 * qlo && T <= 8 * qhi) {
        s->best = s->cb;                            /* the 1/8 line was searched a block ago (sp_run) */
    } else {
        float u = sp_fetch(qr, s->z8, SP_MZ8, r0, SP_LZ8, 0.0f) * (1.0f / 32767.0f);
        if ((float)(int32_t)(sp_dot16(qr, qr, SP_LZ8) >> 6) * u * u < 1e-9f)    /* silence: mean square < 1e-9 */
            return up ? (lo + hi) / 2 : hi;
        sp_fetch(qs, s->z8, SP_MZ8, up ? r0 - (uint32_t)qhi : r0 + (uint32_t)qlo, nT - 1 + SP_LZ8, 0.0f);
        int cnt = sp_ncc16(qr, qs, SP_LZ8, 6, nT, up, 1, s->ncc), off = up ? 0 : nT - cnt;
        T = (qlo + off + sp_pick(s->ncc + off, cnt, up, SP_INTERP, &s->best)) * 8;
    }
    if (!coarse)
        s->ct = 0;
    if (coarse)
        return T;
    /* the 1/4 line within +-8 (2 lags each side) */
    float f[9];
    int a4 = T / 4 - 2, b4 = T / 4 + 2;
    if (a4 * 4 < lo)
        a4 = (lo + 3) / 4;
    if (b4 * 4 > hi)
        b4 = hi / 4;
    if (b4 >= a4) {
        r0 = (e >> 2) - (uint32_t)SP_LZ;
        nT = b4 - a4 + 1;
        sp_fetch(qr, s->zl, SP_MZ, r0, SP_LZ, 0.0f);
        sp_fetch(qs, s->zl, SP_MZ, up ? r0 - (uint32_t)b4 : r0 + (uint32_t)a4, nT - 1 + SP_LZ, 0.0f);
        sp_ncc16(qr, qs, SP_LZ, 7, nT, up, 0, f);
        T = (a4 + sp_argmax(f, nT)) * 4;
    }
    /* the full rate within +-4; its windows' scale comes from the chunks' peaks (no pass to find it) */
    int flo = T - 4, fhi = T + 4;
    if (flo < lo)
        flo = lo;
    if (fhi > hi)
        fhi = hi;
    if (fhi < flo)
        return T < lo ? lo : T > hi ? hi : T;
    r0 = e - (uint32_t)SP_L;
    nT = fhi - flo + 1;
    const uint32_t from = up ? r0 - (uint32_t)fhi : r0 + (uint32_t)flo;
    sp_fetch(qr, s->line, SP_M, r0, SP_L, sp_bound(s, r0, SP_L));
    sp_fetch(qs, s->line, SP_M, from, nT - 1 + SP_L, sp_bound(s, from, nT - 1 + SP_L));
    sp_ncc16(qr, qs, SP_L, 9, nT, up, 0, f);
    int j = sp_argmax(f, nT);
    s->rho = f[j];
    s->tf = SP_FRAC ? sp_vertex(f, nT, j) : 0.0f;
    return flo + j;
#endif
}

/*
 * n samples into the lines, in one pass with the filters' state in registers: the full-rate line, the decimated
 * ones, the peak of each 64 samples of the line (the scale of the full rate's windows, sp_bound), and the attacks:
 * the fast envelope of the first difference well above its slow one, at full rate (the 1/4 line has lost the highs
 * that mark a pick). The last attack sets onat, its sample index.
 * The lines then run ahead of what plays by up to a block; nothing reads that far back (SP_N's assert).
 */
static void sp_take(struct splice *s, const float *x, int n)
{
    float xlast = s->xlast, ef = s->ef, es = s->es;
    float z10 = s->z1[0], z20 = s->z2[0], z11 = s->z1[1], z21 = s->z2[1];
    float w10 = s->w1[0], w20 = s->w2[0], w11 = s->w1[1], w21 = s->w2[1];
    float *line = s->line, *zl = s->zl, *z8 = s->z8, *pk = s->pk;
    uint32_t m = s->n, onhold = s->onhold, onat = s->onat;
    for (int k = 0; k < n; k++) {
        const float in = x[k], h = __builtin_fabsf(in - xlast), a = __builtin_fabsf(in);
        xlast = in;
        ef += SP_ONF * (h - ef);
        es += SP_ONS * (h - es);
        m++;
        if (ef > SP_ONK * es && ef > SP_ONMIN && (int32_t)(m - onhold) >= 0) {
            onhold = m + SP_ONHOLD;
            onat = m;
        }
        float *p = &pk[(m >> 6) & (SP_NPK - 1u)];
        *p = (m & 63u) && *p > a ? *p : a;          /* a chunk's first sample starts its peak again */
        line[m & SP_M] = in;
        float u = in;
        float v = SP_LPB[0][0] * u + z10;
        z10 = SP_LPB[0][1] * u - SP_LPA[0][0] * v + z20;
        z20 = SP_LPB[0][2] * u - SP_LPA[0][1] * v;
        u = v;
        v = SP_LPB[1][0] * u + z11;
        z11 = SP_LPB[1][1] * u - SP_LPA[1][0] * v + z21;
        z21 = SP_LPB[1][2] * u - SP_LPA[1][1] * v;
        if ((m & 3u) == 3u) {
            v *= SP_LPG;
            zl[(m >> 2) & SP_MZ] = v;
            float w = SP_L8B[0][0] * v + w10;
            w10 = SP_L8B[0][1] * v - SP_L8A[0][0] * w + w20;
            w20 = SP_L8B[0][2] * v - SP_L8A[0][1] * w;
            v = w;
            w = SP_L8B[1][0] * v + w11;
            w11 = SP_L8B[1][1] * v - SP_L8A[1][0] * w + w21;
            w21 = SP_L8B[1][2] * v - SP_L8A[1][1] * w;
            if ((m & 7u) == 7u)
                z8[(m >> 3) & SP_MZ8] = w;          /* z8[k] is the filtered x at 8 k + 7 */
        }
    }
    s->xlast = xlast, s->ef = ef, s->es = es;
    s->z1[0] = z10, s->z2[0] = z20, s->z1[1] = z11, s->z2[1] = z21;
    s->w1[0] = w10, s->w2[0] = w20, s->w1[1] = w11, s->w2[1] = w21;
    s->n = m, s->onhold = onhold, s->onat = onat;
}

/* the shortest jump going up: longer than what the shortest fade spends */
static inline int sp_tlo(float rr)
{
    int lo = SP_TLO;
    if (rr > 1.0f) {
        int l2 = (int)(1.25f * (float)SP_FMIN * (rr - 1.0f) + 0.999f) + 4;
        if (l2 > lo)
            lo = l2;
    }
    return lo;
}

/* bypassed: the lines go on listening, the head rests near the present */
static void sp_feed(struct splice *s, const float *x, int n)
{
    sp_take(s, x, n);
    s->d = (float)(SP_DMIN + 8);
    s->of = 0.0f;
}

/* n samples: x in, r the pitch ratio per sample, y out (y may be x) */
static void sp_run(struct splice *s, const float *x, const float *r, float *y, int n)
{
    const uint32_t m0 = s->n;
    /* a block at one ratio (the pitch at rest) takes the short way through every sample where nothing can happen:
       its limits are the block's, and it reads, fades and moves on */
    int steady = 1;
    for (int k = 1; k < n; k++)
        if (r[k] != r[0])
            steady = 0;
    sp_take(s, x, n);
    /* down, an attack may bring the head back within SP_ONWAIT of it: then every sample goes the long way */
    if (r[0] < 1.0f - 1e-4f && s->onat && (int32_t)(m0 + (uint32_t)n - s->onat) >= 0 &&
        (int32_t)(m0 + 1u - s->onat) < (int32_t)SP_ONWAIT)
        steady = 0;
    const float *line = s->line;
    float d = s->d, rr = 1.0f, sl = 0.0f, fcap = 0.0f, floor_ = 0.0f, cap = 0.0f;
    for (int k = 0; k < n; k++) {
        const uint32_t m = m0 + 1u + (uint32_t)k;
        if (k == 0 || !steady) {
            rr = r[k], sl = 1.0f - rr;
            /* up: the fade is at most fcap, and the floor leaves room for the old path to run (r - 1) fcap closer */
            fcap = (float)SP_FMAX;
            if (rr > 2.0f) {
                fcap = (float)SP_FMAX / (rr - 1.0f);
                if (fcap < (float)SP_FMIN)
                    fcap = (float)SP_FMIN;
            }
            floor_ = (float)(SP_DMIN + 2) + (rr > 1.0f ? (rr - 1.0f) * fcap : 0.0f);
            cap = (sl < 1e-4f && sl > -1e-4f) ? (float)(SP_DMIN + SP_REST) : (float)(SP_DMIN + SP_DCAP);
            if (rr > 1.0f + 1e-4f)
                cap = floor_ + (float)(SP_THI + 8); /* going up the delay comes down by itself: a jump back down
                                                       would undo a long period's jump (a chord's) by a short one */
        }
        if (k == 0 || !steady ||
            (s->of > 0.0f ? d < 2.0f : d < floor_ || d > (s->dwait > 0.0f ? s->dwait : cap))) {
            s->d = d;
            int ev = 0, up = 0;
            if (s->of > 0.0f) {
                if (d < 2.0f)
                    ev = 1, up = 1;                 /* forced: the read would pass the write */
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
                s->oi = 1.0f / (float)SP_ONFADE;
                SP_LOG(m, (int)(d - (float)(SP_DMIN + SP_ONLAND)), 8, d);
                d = (float)(SP_DMIN + SP_ONLAND);
            }
            /* down: the period check (below) at the start of the block before the jump's, so no block runs two
               searches */
            if (k == 0 && !ev && !s->pchk && rr < 1.0f - 1e-4f && s->dwait == 0.0f && d <= cap &&
                d + sl * (float)(2 * n) > cap) {
                int P = sp_search(s, m, 1, SP_TLO, SP_THI, 0, 1);
                int room = P + SP_DMIN + 24;
                s->pchk = 1;
                if (s->best >= SP_WAIT_BEST && (float)room > cap)
                    s->dwait = (float)room;
            }
#if SP_AHEAD
            /* up: the 1/8 line's part of the next block's jump, now, as if the jump were at this block's end (the
               lines hold the block already): the jump's block is left the rest, and no block runs a whole search.
               The jump is when the delay is at the floor and the fade over (the pitch moving: about then). */
            if (k == 0 && !ev && rr > 1.0f + 1e-4f) {
                float kev = (d - floor_) / (rr - 1.0f);
                if (s->of > 0.0f && s->of - s->op > kev)
                    kev = s->of - s->op;
                if (kev >= (float)n && kev < (float)(2 * n) &&
                    !(s->ct && (uint32_t)(m - s->cm) + (uint32_t)kev <= s->cn)) {
                    s->d = floor_;
                    s->ct = sp_search(s, m0 + (uint32_t)n, 1, sp_tlo(rr), SP_THI, 0, 1);
                    s->cm = m0 + (uint32_t)n;
                    s->cn = (uint32_t)(2 * n);
                    s->cb = s->best;
                    if (s->best <= 0.0f)
                        s->ct = 0;                  /* silence: the jump will look again */
                    s->d = d;
                }
            }
#endif
            int checked = s->pchk;
            if (ev)
                s->pchk = 0;
            if (rr >= 1.0f - 1e-4f) {
                s->dwait = 0.0f;
                s->pchk = 0;
            } else if (ev && !up && s->dwait == 0.0f && !checked) {
                /* down: the jump is at most d - DMIN; when what plays repeats over a longer period (a chord: its
                   notes' common period), any shorter jump would put some of its notes out of phase, so wait for the
                   room */
                int P = sp_search(s, m, 1, SP_TLO, SP_THI, 0, 1);
                int room = P + SP_DMIN + 24;        /* + the search's margins (refines +-12, the 8-sample grid) */
                if (s->best >= SP_WAIT_BEST && (float)room > d) {
                    s->dwait = (float)room;
                    ev = 0;
                }
            }
            if (ev) {
                s->dwait = 0.0f;
                int T = sp_search(s, m, up, up ? sp_tlo(rr) : SP_TLO, SP_THI, rr > 1.0f ? (int)floor_ + 1 : SP_DMIN,
                                  0);
                SP_LOG(m, T, up, d);
                if (T > 0) {
                    float F = (float)(T / 2);
                    if (up && rr > 1.0f && F > 0.8f * (float)T / (rr - 1.0f))
                        F = 0.8f * (float)T / (rr - 1.0f);  /* the jump outruns the fade: the next one waits */
                    F = F > fcap ? fcap : F;
                    F = F < (float)SP_FMIN ? (float)SP_FMIN : F;
                    F = (float)(int)F;
                    s->od = d;
                    s->op = 0.0f;
                    s->of = F;
                    s->oi = 1.0f / F;
                    d = up ? d + ((float)T + s->tf) : d - ((float)T + s->tf);
                } else if (up) {
                    d += (float)(SP_THI / 2);
                }
            }
        }
        float v = sp_read(line, m, d < 2.0f ? 2.0f : d);
        if (s->of > 0.0f) {
            float od = s->od;
            float vo = sp_read(line, m, od < 2.0f ? 2.0f : od);
            float w = sp_rc(s->op * s->oi);
            v = vo + w * (v - vo);
            s->od = od + sl;
            s->op += 1.0f;
            if (s->op >= s->of)
                s->of = 0.0f;
        }
        y[k] = v;
        d += sl;
    }
    s->d = d;
}
