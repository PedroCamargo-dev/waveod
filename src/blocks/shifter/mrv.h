/*
 * The multi-resolution vocoder (docs/poly_shift.md): a chord shifter made of short FFT frames.
 *
 * The input goes down a pyramid of half-band filters to five rates, 44100 / 2 .. / 32, one tier per octave of the
 * input: a tier at the rate R takes what lies below 0.2 R (the lowest: everything below; the highest: up to
 * 9 kHz). Every tier does the same thing at its own rate, on frames of 256 samples:
 *
 *   - Analysis: the newest 256 samples under a window that rises slowly over most of the frame and falls over its
 *     last M samples only. The long rise is what tells close partials apart (186 ms of memory in the lowest
 *     tier); it costs no delay, since it looks at the past.
 *   - The peaks of the spectrum, each with the bins around it up to the lowest point towards its neighbours, ten
 *     bins at most (its region). A peak's frequency comes from its bin's turn since the last frame. A tier works
 *     on the peaks of its own band; one it holds stays with it up to two semitones above the band's top (a third
 *     of a semitone below its bottom), so a bent note or one with vibrato at an edge does not change tiers. One
 *     that goes further is handed to the neighbour tier in step: the tier that takes it sets its angle so that
 *     its output goes on where the other's is, and the two outputs cross at the same moment (mv_render).
 *   - Each region is moved as a whole by (r - 1) x its peak's frequency, a whole number of bins, and turned by an
 *     angle that grows by (r - 1) x the peak's turn per frame. The bins of a region keep their phases relative
 *     to each other, so a partial keeps its shape and its beats. The angle belongs to the region of the input
 *     the peak is in and goes on with it from frame to frame; a region that just appeared (its peak rose by 9 dB
 *     in one frame) starts at zero, so an attack keeps its partials in step.
 *   - Synthesis: the inverse FFT, of which only the last 2M samples are used, under a window that makes
 *     analysis x synthesis a Hann window of 2M; frames every M / 2 add up to the signal. The tier's delay is 2M.
 *
 * Several voices (MV_VOICES) can be made of one analysis, each with its ratio and its level: a voice is one more
 * copy of every region into the same output bins, with its own angle, so the voices share the synthesis.
 *
 * A caller may ask for a gain per partial (MV_PGAIN): a level per input bin follows each peak's magnitude from frame
 * to frame at the caller's paces up and down, and the region goes out at that level over its own (a swell, a
 * hold), times a roll-off by the partial's frequency. Poly Organ's Attack, Release and Tone.
 *
 * The tiers' outputs go up the same pyramid. A tier whose shifted band would pass the half of its rate (shifts
 * above an octave; the highest tier for any shift up) uses an inverse FFT of twice the size and comes out one rate
 * higher (`mul` 2). With MV_MUL4 the tiers below the highest can also use one of four times the size (`mul` 4: copies
 * at up to eight times a partial's frequency).
 *
 * The cost is spread over the blocks: the highest tier has a frame every block; the others have one every 2 to 8
 * blocks and do it in two halves, the analysis at the end of one block and the synthesis at the start of the next
 * (no delay added: the output is not due before). The tables the frames read (roots of unity, windows) are copied
 * into the state: a module's constants sit in SDRAM, several times slower to read.
 *
 * Nothing is synthesised from estimates: the output is the input's own spectrum, moved and turned, and the
 * inverse transform of that. Tables: mrv_tab.h (tools/gen_mrv.py). Blocks of 64 frames.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "mrv_tab.h"

#define MV_TIERS  5
#ifndef MV_VOICES
#define MV_VOICES 1                             /* shifts made of one analysis, each with its ratio and its level */
#endif
#ifndef MV_CH
#define MV_CH     1                             /* outputs it can make: 2 = left and right, a voice's level in each */
#endif
#define MV_ENVN   46                            /* MV_FORMANT: the bands of the spectral envelope, six to the octave */
#ifndef MV_ENVW_HZ
#define MV_ENVW_HZ  200.0f                      /* half the window the envelope is averaged over: this, */
#define MV_ENVW_REL 0.16f                       /* or this much of the frequency, whichever is more */
#endif
#define MV_ENV0   42.412f                       /* and where they start, Hz: MV_EDGE 2^(-16/6), so the tiers' edges
                                                   are band edges */
#define MV_BLOCK  64                            /* frames per call */
#define MV_K      (MV_N / 2 + 1)                /* bins of a frame */
#define MV_KS     66                            /* bins the tiers below the highest keep: their octave and the margin */
#define MV_FAST   1                             /* tiers with a frame every block; the others split theirs in two */
#define MV_PEAKS  48                            /* peaks a frame may hold */
#define MV_BUSY   24                            /* with more than these, only the stronger ones stay peaks */
#define MV_FLOOR  4e-7f                         /* a peak's least power (a partial at about -100 dBFS) */
#define MV_REL    1e-7f                         /* and relative to the frame's largest: -70 dB */
#ifndef MV_BIRTH
#define MV_BIRTH  8.0f                          /* a peak this many times its bin's last power starts afresh */
#endif
#define MV_EDGE   269.3f                        /* the lowest tier's top, Hz: between C4 and C#4; x2 per tier */
#define MV_TOP    9000.0f                       /* the highest tier's top, Hz */
#ifndef MV_HOLD
#define MV_HOLD   0.13f                         /* a partial stays with its tier this far past the band's top: two
                                                   semitones, a whole-step bend does not change tiers (the tier
                                                   below has the finer bins, nothing is lost by staying) */
#endif
#define MV_HOLD_MIN 0.02f                       /* and this far below the band's bottom: 34 cents, the notes next to an
                                                   edge are 50 away. No further: the tier below tells close partials
                                                   apart better. Also the least above, when a shift leaves no room */
#ifndef MV_REACH
#define MV_REACH  10                            /* a region goes this many bins from its peak at most */
#endif
#define MV_MARGIN (MV_REACH + 2)                /* bins looked at beyond a tier's band: a peak there keeps its skirt */
#ifdef MV_MUL4                                  /* a tier's output at up to four times its rate (mv_config) */
#define MV_MULMAX 4
#define MV_QN     128                           /* samples a frame finishes at most: the second tier's hop x 4 */
#else
#define MV_MULMAX 2
#define MV_QN     64
#endif

struct mv_tier {
    float ring[MV_N];                           /* the newest samples at the tier's rate, the oldest first */
    float *xp, *xc;                             /* the last frame's bins and this frame's (they change places) */
    float *psi[MV_VOICES];                      /* a region's angle by input bin, in turns, per voice */
    uint8_t own[MV_K];                          /* the peaks this tier holds, each with a bin either side (the last
                                                   frame's): 1, or 2 = offered to the tier below */
    float *acc[MV_CH];                          /* the overlap-add of the frames' tails */
    float q[MV_CH][MV_QN];                      /* what the last frame finished: the output until the next */
    float dn[2 * MV_HB], up[MV_CH][2 * MV_HB];  /* the half-bands' states: into this tier's rate, out of it */
    float wa[MV_N];                             /* the analysis window, here in fast memory */
    float *ws;                                  /* the synthesis window */
    float flo, fhi;                             /* the band, in bins */
    int a0, a1;                                 /* bins looked at */
    int nk;                                     /* bins kept (xp, xc, psi) */
    int cap;                                    /* samples the overlap and the synthesis window hold */
    int top;                                    /* output bins end here */
    int M, H;                                   /* the fall, the hop (samples at the tier's rate) */
    int per;                                    /* samples per block */
    int mul;                                    /* 1, or 2 (4 with MV_MUL4): the output at that many times the tier's
                                                   rate */
    int fill;                                   /* new samples since the last frame */
    int qpos;
    int pend;                                   /* a slow tier: a frame's bins (xc) wait for the next block (2: for
                                                   the one after it, mv_run) */
    uint32_t tf;                                /* when that frame was taken (struct mv's now) */
    float hz;                                   /* Hz per bin */
    float tps;                                  /* turns per frame of one bin of output frequency */
    int dm;                                     /* from a frame's end to its centre going out, frames */
#ifdef MV_PGAIN
    float *env;                                 /* a partial's level after its swell and fall, by input bin (the bins'
                                                   own scale) */
    float ea, er;                               /* how far it moves towards the partial's level in a frame, up and
                                                   down: the caller's (1, 1 after mv_config: no swell, no hold) */
#endif
#ifdef MV_FORMANT
    float fa;                                   /* the envelope's smoothing, per frame */
    float pn;                                   /* a bin's power -> a partial's squared amplitude (the window's sum) */
    uint8_t fj, fn, fk[17];                     /* its bands of the envelope: the first, how many, their first bins
                                                   (and where the last ends) */
#endif
};

/* A partial on its way from one tier to its neighbour (below). */
struct mv_hand {
    float f;                                    /* its frequency, Hz */
    float psi[MV_VOICES];                       /* its region's angles in the tier that has (had) it, at time t */
    float ref;                                  /* the partial's phase in that tier's frame (mv_refphase), turns */
    uint32_t t;                                 /* a frame's centre, as it goes out (frames) */
    uint32_t tx;                                /* up: when the tier below let it go; down: when it took it */
    uint32_t born;
    int state;                                  /* 0 = free, MV_UP, MV_DOWN, MV_TAKEN */
#ifdef MV_PGAIN
    float pg;                                   /* its gain from the swell and fall there */
#endif
};

#define MV_HANDS 4                              /* partials on their way through one edge at a time */
#define MV_HAND_LIFE 4410u                      /* a hand-over nobody finished is forgotten after 0.1 s */
enum { MV_UP = 1, MV_DOWN, MV_TAKEN };

struct mv {
    struct mv_tier t[MV_TIERS];
    float up0[MV_CH][2 * MV_HB];                /* the last half-band, up to the full rate */
    float z[2 * MV_MULMAX * MV_N];              /* scratch: the frame, then the inverse FFT's points */
    float Y[MV_CH][2 * (MV_MULMAX * MV_N / 2 + 1)];     /* a frame's output bins */
    int ylo, yhi;                               /* those the last frame left (zero elsewhere) */
    float P[MV_K];                              /* their power */
    float tw[1024];                             /* MV_TW, here in fast memory */
    uint32_t now;                               /* frames so far, at the end of the block being made */
    int want[MV_TIERS];                         /* the output rates asked for (mv_set_mul), taken at the next block */
    struct mv_hand hand[MV_TIERS - 1][MV_HANDS];    /* [i]: between tier i and tier i + 1 */
    unsigned char ord[128 + 256];               /* MV_ORD128, MV_ORD256 */
    /* the tiers' arrays: the highest tier keeps every bin, the others their octave; the two highest have the long
       overlap (fall 64, or twice the rate), the others at most 128 samples of it */
    float xb[2][2 * MV_K], xs[MV_TIERS - 1][2][2 * MV_KS];
    float pb[MV_VOICES][MV_K], ps[MV_TIERS - 1][MV_VOICES][MV_KS];
    float ab[2][MV_CH][MV_MULMAX * 2 * 64], as[MV_TIERS - 2][MV_CH][MV_MULMAX * 64];
    float wb[2][MV_MULMAX * 2 * 64], wm[MV_TIERS - 2][MV_MULMAX * 64];
    int nch;                                    /* the outputs being made, 1 .. MV_CH (mv_set_channels) */
#if MV_CH > 1
    int share;                                  /* the outputs are one synthesis at the levels cg[]: the caller sets
                                                   it, block by block, while every voice that sounds sits at the same
                                                   place between them (g: the voices' levels, MV_VOICES of them). A
                                                   frame's inverse transform then serves all the outputs. */
    float cg[MV_CH];
#endif
#ifdef MV_FORMANT
    int formant;                                /* the correction is on */
    float fb2[MV_ENVN];                         /* the bands' power, smoothed over 30 ms */
    float fe2[MV_ENVN + 1];                     /* the envelope (squared): the bands' mean over max(400 Hz, 0.32 f) */
    float ffl;                                  /* its floor: silence does not steer */
    uint8_t fwl[MV_ENVN], fwh[MV_ENVN];         /* that window, in bands */
    float flr[MV_VOICES];                       /* a voice's ratio, in bands */
    float fnum[MV_VOICES], fden[MV_VOICES];     /* a voice's power with and without the correction */
    float fnorm[MV_VOICES];                     /* the gain that keeps its level (the correction shapes, not scales) */
#endif
    int hold;                                   /* the tier whose frames go out a block later (mv_config); 0: none */
    int held;                                   /* what it finished in this block waits in qn */
    float qn[MV_CH][64];                        /* its q from the next block on */
#ifdef MV_PGAIN
    float eb[MV_K], es[MV_TIERS - 1][MV_KS];    /* the tiers' env */
    float ift;                                  /* 1 / the frequency above which a partial's level rolls off (4th
                                                   order); 0: none. The caller's. */
#endif
#ifdef MV_MUL4
    float tw4[2 * 257];                         /* MV_TW4, MV_ORD512: here in fast memory */
    uint16_t ord4[512];
#endif
};

/* ---------------------------------------------------------------- small maths */

/* floats copied and cleared word by word (a module's memcpy goes byte by byte, and the compiler would turn a plain
   loop back into a call of it: the empty asm keeps the loop). Copies that overlap go towards lower addresses. */
static inline void mv_copy(float *d, const float *s, int n)
{
    int i = 0;
    for (; i + 4 <= n; i += 4) {
        const float a = s[i], b = s[i + 1], c = s[i + 2], e = s[i + 3];
        d[i] = a;
        d[i + 1] = b;
        d[i + 2] = c;
        d[i + 3] = e;
        __asm__ volatile("");
    }
    for (; i < n; i++) {
        d[i] = s[i];
        __asm__ volatile("");
    }
}

static inline void mv_zero(float *d, int n)
{
    int i = 0;
    for (; i + 4 <= n; i += 4) {
        d[i] = d[i + 1] = d[i + 2] = d[i + 3] = 0.0f;
        __asm__ volatile("");
    }
    for (; i < n; i++) {
        d[i] = 0.0f;
        __asm__ volatile("");
    }
}

#if defined(MV_FORMANT) || defined(MV_PGAIN)
static inline float mv_sqrt(float x)
{
#if defined(__ARM_FP)
    float y;
    __asm__("vsqrt.f32 %0, %1" : "=t"(y) : "t"(x));
    return y;
#else
    return __builtin_sqrtf(x);
#endif
}
#endif

#ifdef MV_FORMANT
/* log2 x, x > 0 (error ~1e-5) */
static inline float mv_log2(float x)
{
    union { float f; uint32_t u; } v = { x };
    const int e = (int)((v.u >> 23) & 0xff) - 127;
    v.u = (v.u & 0x007fffffu) | 0x3f800000u;
    const float a = (v.f - 1.0f) / (v.f + 1.0f), a2 = a * a;
    return (float)e + 2.88539008f * a * (1.0f + a2 * (0.33333333f + a2 * (0.2f + a2 * 0.14285714f)));
}
#endif

/* atan(t), |t| <= 1 (error < 2e-5 rad) */
static inline float mv_atan1(float t)
{
    const float s = t * t;
    return t * (0.99997726f + s * (-0.33262347f + s * (0.19354346f + s * (-0.11643287f + s * (0.05265332f +
           s * -0.01172120f)))));
}

/* the angle of (x, y) in turns, -0.5 .. 0.5 */
static inline float mv_turns(float y, float x)
{
    const float ax = x < 0.0f ? -x : x, ay = y < 0.0f ? -y : y;
    float a;
    if (ax >= ay)
        a = ax > 0.0f ? mv_atan1(ay / ax) : 0.0f;
    else
        a = 1.57079633f - mv_atan1(ax / ay);
    if (x < 0.0f)
        a = 3.14159265f - a;
    return (y < 0.0f ? -a : a) * 0.159154943f;
}

/* e^(j 2 pi t), t in turns 0 .. 1: the table, a line between its entries */
static inline void mv_cis(const float *MV_TW, float t, float *c, float *s)
{
    const float p = t * 512.0f;
    int i = (int)p;
    const float f = p - (float)i;
    i &= 511;
    const float *a = MV_TW + 2 * i, *b = MV_TW + 2 * ((i + 1) & 511);
    *c = a[0] + f * (b[0] - a[0]);
    *s = -(a[1] + f * (b[1] - a[1]));
}

/* ---------------------------------------------------------------- the half-band, down and up */

static inline float mv_ap(float c, float x, float *st)
{
    const float y = c * (x - st[1]) + st[0];
    st[0] = x;
    st[1] = y;
    return y;
}

/* 2n samples -> n */
static inline void mv_down(float *st, const float *x, float *y, int n)
{
    for (int i = 0; i < n; i++) {
        float a = x[2 * i + 1], b = x[2 * i];
        for (int c = 0; c < MV_HB; c += 2) {
            a = mv_ap(MV_HBC[c], a, st + 2 * c);
            b = mv_ap(MV_HBC[c + 1], b, st + 2 * c + 2);
        }
        y[i] = 0.5f * (a + b);
    }
}

/* n samples -> 2n */
static inline void mv_up(float *st, const float *x, float *y, int n)
{
    for (int i = 0; i < n; i++) {
        float a = x[i], b = x[i];
        for (int c = 0; c < MV_HB; c += 2) {
            a = mv_ap(MV_HBC[c], a, st + 2 * c);
            b = mv_ap(MV_HBC[c + 1], b, st + 2 * c + 2);
        }
        y[2 * i] = a;
        y[2 * i + 1] = b;
    }
}

/* ---------------------------------------------------------------- the FFT: n = 128 or 256 complex points */

/* forward, in place: radix 2 once when log2 n is odd, then radix 4; bin k is left at MV_ORDn[k] */
static void mv_fft(const float *MV_TW, float *x, int n)
{
    int L = n;
    if (n == 128) {
        for (int j = 0; j < 64; j++) {
            float *p = x + 2 * j, *q = p + 128;
            const float wr = MV_TW[8 * j], wi = MV_TW[8 * j + 1];
            const float dr = p[0] - q[0], di = p[1] - q[1];
            p[0] += q[0];
            p[1] += q[1];
            q[0] = dr * wr - di * wi;
            q[1] = dr * wi + di * wr;
        }
        L = 64;
    }
    for (; L > 4; L >>= 2) {
        const int q = L >> 2, st = 512 / L;
        for (int j = 0; j < q; j++) {
            const float *w1 = MV_TW + 2 * st * j, *w2 = MV_TW + 4 * st * j, *w3 = MV_TW + 6 * st * j;
            const float w1r = w1[0], w1i = w1[1], w2r = w2[0], w2i = w2[1], w3r = w3[0], w3i = w3[1];
            for (int b = j; b < n; b += L) {
                float *p0 = x + 2 * b, *p1 = p0 + 2 * q, *p2 = p1 + 2 * q, *p3 = p2 + 2 * q;
                const float t0r = p0[0] + p2[0], t0i = p0[1] + p2[1], t1r = p0[0] - p2[0], t1i = p0[1] - p2[1];
                const float t2r = p1[0] + p3[0], t2i = p1[1] + p3[1], t3r = p1[0] - p3[0], t3i = p1[1] - p3[1];
                p0[0] = t0r + t2r;
                p0[1] = t0i + t2i;
                const float ar = t0r - t2r, ai = t0i - t2i;
                p1[0] = ar * w2r - ai * w2i;
                p1[1] = ar * w2i + ai * w2r;
                const float br = t1r + t3i, bi = t1i - t3r;
                p2[0] = br * w1r - bi * w1i;
                p2[1] = br * w1i + bi * w1r;
                const float cr = t1r - t3i, ci = t1i + t3r;
                p3[0] = cr * w3r - ci * w3i;
                p3[1] = cr * w3i + ci * w3r;
            }
        }
    }
    for (int b = 0; b < n; b += 4) {
        float *p = x + 2 * b;
        const float t0r = p[0] + p[4], t0i = p[1] + p[5], t1r = p[0] - p[4], t1i = p[1] - p[5];
        const float t2r = p[2] + p[6], t2i = p[3] + p[7], t3r = p[2] - p[6], t3i = p[3] - p[7];
        p[0] = t0r + t2r;
        p[1] = t0i + t2i;
        p[2] = t0r - t2r;
        p[3] = t0i - t2i;
        p[4] = t1r + t3i;
        p[5] = t1i - t3r;
        p[6] = t1r - t3i;
        p[7] = t1i + t3r;
    }
}

/* inverse, in place: bin k taken from MV_ORDn[k], the points in order and n times too large */
static void mv_ifft(const float *MV_TW, float *x, int n)
{
    for (int b = 0; b < n; b += 4) {
        float *p = x + 2 * b;
        const float t0r = p[0] + p[2], t0i = p[1] + p[3], t2r = p[0] - p[2], t2i = p[1] - p[3];
        const float t1r = p[4] + p[6], t1i = p[5] + p[7], t3r = p[7] - p[5], t3i = p[4] - p[6];
        p[0] = t0r + t1r;
        p[1] = t0i + t1i;
        p[4] = t0r - t1r;
        p[5] = t0i - t1i;
        p[2] = t2r + t3r;
        p[3] = t2i + t3i;
        p[6] = t2r - t3r;
        p[7] = t2i - t3i;
    }
#ifdef MV_MUL4
    const int top = n == 128 ? 64 : n == 512 ? 256 : n;
#else
    const int top = n == 128 ? 64 : n;
#endif
    for (int L = 16; L <= top; L <<= 2) {
        const int q = L >> 2, st = 512 / L;
        for (int j = 0; j < q; j++) {
            const float *w1 = MV_TW + 2 * st * j, *w2 = MV_TW + 4 * st * j, *w3 = MV_TW + 6 * st * j;
            const float w1r = w1[0], w1i = -w1[1], w2r = w2[0], w2i = -w2[1], w3r = w3[0], w3i = -w3[1];
            for (int b = j; b < n; b += L) {
                float *p0 = x + 2 * b, *p1 = p0 + 2 * q, *p2 = p1 + 2 * q, *p3 = p2 + 2 * q;
                const float br = p1[0] * w2r - p1[1] * w2i, bi = p1[0] * w2i + p1[1] * w2r;
                const float cr = p2[0] * w1r - p2[1] * w1i, ci = p2[0] * w1i + p2[1] * w1r;
                const float dr = p3[0] * w3r - p3[1] * w3i, di = p3[0] * w3i + p3[1] * w3r;
                const float t0r = p0[0] + br, t0i = p0[1] + bi, t2r = p0[0] - br, t2i = p0[1] - bi;
                const float t1r = cr + dr, t1i = ci + di, t3r = di - ci, t3i = cr - dr;
                p0[0] = t0r + t1r;
                p0[1] = t0i + t1i;
                p2[0] = t0r - t1r;
                p2[1] = t0i - t1i;
                p1[0] = t2r + t3r;
                p1[1] = t2i + t3i;
                p3[0] = t2r - t3r;
                p3[1] = t2i - t3i;
            }
        }
    }
    if (n == 128)
        for (int j = 0; j < 64; j++) {
            float *p = x + 2 * j, *q = p + 128;
            const float wr = MV_TW[8 * j], wi = -MV_TW[8 * j + 1];
            const float vr = q[0] * wr - q[1] * wi, vi = q[0] * wi + q[1] * wr;
            q[0] = p[0] - vr;
            q[1] = p[1] - vi;
            p[0] += vr;
            p[1] += vi;
        }
#ifdef MV_MUL4
    if (n == 512)
        for (int j = 0; j < 256; j++) {
            float *p = x + 2 * j, *q = p + 512;
            const float wr = MV_TW[2 * j], wi = -MV_TW[2 * j + 1];
            const float vr = q[0] * wr - q[1] * wi, vi = q[0] * wi + q[1] * wr;
            q[0] = p[0] - vr;
            q[1] = p[1] - vi;
            p[0] += vr;
            p[1] += vi;
        }
#endif
}

/* the bins of 256 real samples from the forward FFT of their 128 pairs: those from 1 up to `hi` (at most 127) */
static void mv_bins(const float *MV_TW, const unsigned char *o, const float *z, float *X, int hi)
{
    X[0] = X[1] = 0.0f;                         /* no DC */
    if (hi <= 64) {                             /* the tiers that keep MV_KS bins: nothing is written past bin 64 */
        for (int k = 1; k <= hi; k++) {
            const float *a = z + 2 * o[k], *b = z + 2 * o[128 - k];
            const float er = 0.5f * (a[0] + b[0]), ei = 0.5f * (a[1] - b[1]);
            const float dr = 0.5f * (a[0] - b[0]), di = 0.5f * (a[1] + b[1]);
            const float wr = MV_TW[4 * k], wi = MV_TW[4 * k + 1];
            X[2 * k] = er + (wr * di + wi * dr);
            X[2 * k + 1] = ei + (wi * di - wr * dr);
        }
        return;
    }
    for (int k = 1; k <= 64; k++) {
        const float *a = z + 2 * o[k], *b = z + 2 * o[128 - k];
        const float er = 0.5f * (a[0] + b[0]), ei = 0.5f * (a[1] - b[1]);
        const float dr = 0.5f * (a[0] - b[0]), di = 0.5f * (a[1] + b[1]);
        const float wr = MV_TW[4 * k], wi = MV_TW[4 * k + 1];
        const float pr = wr * di + wi * dr, pi = wi * di - wr * dr;
        X[2 * k] = er + pr;
        X[2 * k + 1] = ei + pi;
        X[2 * (128 - k)] = er - pr;
        X[2 * (128 - k) + 1] = pi - ei;
    }
}

/* the bins 0 .. n of 2n real samples -> the n points the inverse FFT takes (n = 128 or 256) */
static void mv_unbins(const float *MV_TW, const unsigned char *o, const float *Y, float *z, int n)
{
    const int st = 256 / n;                     /* e^(j 2 pi k / 2n) from the table of 512 */
    z[2 * o[0]] = 0.0f;                         /* no DC, nothing at half the rate */
    z[2 * o[0] + 1] = 0.0f;
    for (int k = 1; k <= n / 2; k++) {
        const float *a = Y + 2 * k, *b = Y + 2 * (n - k);
        const float er = 0.5f * (a[0] + b[0]), ei = 0.5f * (a[1] - b[1]);
        const float dr = 0.5f * (a[0] - b[0]), di = 0.5f * (a[1] + b[1]);
        const float wr = MV_TW[2 * st * k], wi = -MV_TW[2 * st * k + 1];
        const float pr = dr * wr - di * wi, pi = dr * wi + di * wr;
        float *u = z + 2 * o[k], *v = z + 2 * o[n - k];
        u[0] = er - pi;
        u[1] = ei + pr;
        v[0] = er + pi;
        v[1] = pr - ei;
    }
}

#ifdef MV_MUL4
/* the same for n = 512 (1024 real samples): tw4 = e^(-j 2 pi k / 1024), the order in 16 bits */
static void mv_unbins4(const float *tw4, const uint16_t *o, const float *Y, float *z)
{
    const int n = 512;
    z[2 * o[0]] = 0.0f;
    z[2 * o[0] + 1] = 0.0f;
    for (int k = 1; k <= n / 2; k++) {
        const float *a = Y + 2 * k, *b = Y + 2 * (n - k);
        const float er = 0.5f * (a[0] + b[0]), ei = 0.5f * (a[1] - b[1]);
        const float dr = 0.5f * (a[0] - b[0]), di = 0.5f * (a[1] + b[1]);
        const float wr = tw4[2 * k], wi = -tw4[2 * k + 1];
        const float pr = dr * wr - di * wi, pi = dr * wi + di * wr;
        float *u = z + 2 * o[k], *v = z + 2 * o[n - k];
        u[0] = er - pi;
        u[1] = ei + pr;
        v[0] = er + pi;
        v[1] = pr - ei;
    }
}
#endif

/* ---------------------------------------------------------------- a tier's frame */

/* The phase of a region's partial at the frame's sample 0 (the synthesis window's centre), in turns: the sum of the
   region's bins is that sample of it. A peak bin's own phase would not do: across a peak it turns with the bin's
   distance from the partial, by an amount that is the window's. */
static float mv_refphase(const float *X, int lo, int hi)
{
    float sr = 0.0f, si = 0.0f;
    for (int k = lo; k < hi; k++) {
        sr += X[2 * k];
        si += X[2 * k + 1];
    }
    return mv_turns(si, sr);
}

/* The phase the pyramid's half-bands add to a tier's output on its way up to the full rate, in turns. fo: the
   output's frequency in the tier's bins. One table for every stage (MV_HBP: the half-band's phase by frequency),
   read at the frequency against each stage's own rate. */
static float mv_chain(const struct mv *m, const struct mv_tier *t, float fo)
{
#ifdef MV_MUL4
    int ns = (int)(t - m->t) + 1 - (t->mul >> 1);
#else
    int ns = (int)(t - m->t) + 1 - (t->mul == 2);
#endif
    float x = fo * (256.0f / (float)(MV_N * t->mul)), ph = 0.0f;       /* fo / (2 N mul) of the first stage's rate, x 512 */
    for (; ns > 0; ns--, x *= 0.5f) {
        const int i = x < 127.0f ? (int)x : 127;
        ph += MV_HBP[i] + (x - (float)i) * (MV_HBP[i + 1] - MV_HBP[i]);
    }
    return ph;
}

static inline float mv_frac(float x)
{
    x -= (float)(int)x;
    return x < 0.0f ? x + 1.0f : x;
}

/* the hand-over of the partial at f among an edge's, in one of the states of `mask` */
static struct mv_hand *mv_hand_find(struct mv_hand *h, float f, int mask, uint32_t now)
{
    for (int i = 0; i < MV_HANDS; i++) {
        if (!h[i].state)
            continue;
        if (now - h[i].born > MV_HAND_LIFE) {
            h[i].state = 0;
            continue;
        }
        const float d = f - h[i].f;
        if ((mask >> h[i].state & 1) && d < 0.03f * f && d > -0.03f * f)
            return &h[i];
    }
    return 0;
}

static struct mv_hand *mv_hand_new(struct mv_hand *h, uint32_t now)
{
    struct mv_hand *o = h;
    for (int i = 0; i < MV_HANDS; i++) {
        if (!h[i].state) {
            o = &h[i];
            break;
        }
        if (now - h[i].born > now - o->born)
            o = &h[i];
    }
    o->born = now;
    return o;
}

/* hooks of the test harness (pitchlab c/mrv_dll.c): a hand-over's steps, a frame's phase prediction */
#ifndef MV_EV
#define MV_EV(i) ((void)0)
#endif
#ifndef MV_PHASE
#define MV_PHASE(tier, time, fb, gam, psi) ((void)0)
#endif

#ifdef MV_FORMANT
/* the envelope (squared) at u bands from the first band's centre */
static inline float mv_env_at(const struct mv *m, float u)
{
    u = u < 0.0f ? 0.0f : u > (float)(MV_ENVN - 1) ? (float)(MV_ENVN - 1) : u;
    const int i = (int)u;
    return m->fe2[i] + (u - (float)i) * (m->fe2[i + 1] - m->fe2[i]);
}
#endif

static void mv_synth(struct mv *m, struct mv_tier *t, int any);

/* a frame's first half: the newest 256 samples under the window -> their bins (t->xc) */
static void mv_spectrum(struct mv *m, struct mv_tier *t)
{
    float *z = m->z;
    const int M = t->M, n0 = MV_N - M;
    /* the frame under its window, turned so that the synthesis window's centre is its sample 0 */
    for (int n = 0; n < n0; n++)
        z[n + M] = t->ring[n] * t->wa[n];
    for (int n = n0; n < MV_N; n++)
        z[n - n0] = t->ring[n] * t->wa[n];
    mv_fft(m->tw, z, 128);
    mv_bins(m->tw, m->ord, z, t->xc, t->a1 + 1);
    t->tf = m->now;
}

/* a frame's second half: its peaks, their regions moved and turned into the output bins, once per voice (its ratio
   r[v], its level g[c MV_VOICES + v] in output c; a voice at 0 is not made), and the synthesis */
static void mv_render(struct mv *m, struct mv_tier *t, const float *r, const float *g)
{
    float *X = t->xc, *P = m->P;
    const int a0 = t->a0, a1 = t->a1;
    float big = 0.0f;
    for (int k = a0 - 1; k <= a1 + 1; k++) {
        P[k] = X[2 * k] * X[2 * k] + X[2 * k + 1] * X[2 * k + 1];
        if (P[k] > big)
            big = P[k];
    }
    /* the peaks. A frame full of them (the noise of a pick) keeps the stronger ones: 12 dB more asked each time;
       the others go with their neighbour's region. That bounds a frame's work. */
    float thr = big * MV_REL > MV_FLOOR ? big * MV_REL : MV_FLOOR;
    int pk[MV_PEAKS], np;
    for (;;) {
        np = 0;
        for (int k = a0; k <= a1 && np < MV_PEAKS; k++)
            if (P[k] > thr && P[k] > P[k - 1] && P[k] >= P[k + 1])
                pk[np++] = k;
        if (np <= MV_BUSY)
            break;
        thr *= 16.0f;
    }
    const int ny = t->mul * (MV_N / 2);         /* the output's bins */
    int any = 0;
    const int ti = (int)(t - m->t);
    const struct mv_tier *below = ti + 1 < MV_TIERS ? t + 1 : 0, *above = ti ? t - 1 : 0;
    uint8_t own[MV_K];
    for (int k = a0 - 1; k <= a1 + 1; k++) {
        own[k] = 0;
        __asm__ volatile("");
    }
#if MV_CH > 1
    const int nch = m->share ? 1 : m->nch;      /* the spectra this frame makes */
#else
    const int nch = m->nch;
#endif
    for (int c = 0; c < MV_CH; c++)
        mv_zero(m->Y[c] + 2 * m->ylo, 2 * (m->yhi - m->ylo));       /* the last frame's bins */
    int ylo = ny, yhi = 0;
    float gs[MV_VOICES];                        /* a voice's level, the outputs' together */
    for (int v = 0; v < MV_VOICES; v++) {
        gs[v] = g[v];
        for (int c = 1; c < nch; c++)
            gs[v] += g[c * MV_VOICES + v];
    }
#ifdef MV_FORMANT
    if (m->formant)                             /* this tier's bands of the envelope: their power, smoothed */
        for (int b = 0; b < t->fn; b++) {
            float pw = 0.0f;
            for (int k = t->fk[b]; k < t->fk[b + 1]; k++)
                pw += P[k];
            m->fb2[t->fj + b] += t->fa * (pw * t->pn - m->fb2[t->fj + b]);
        }
#endif
    /* how far past the band's top a partial stays: shifted, it must still be under 0.43 of the output's rate, where
       the pyramid's filter leaves its image 37 dB down (an octave up: 1.65 semitones) */
    float rtop = 1.0f;                          /* the largest ratio that sounds */
    for (int v = 0; v < MV_VOICES; v++)
        if (gs[v] > 0.0f && r[v] > rtop)
            rtop = r[v];
    float hup = 0.43f * (float)(2 * ny) / (rtop * t->fhi) - 1.0f;
    hup = hup > MV_HOLD ? MV_HOLD : hup < MV_HOLD_MIN ? MV_HOLD_MIN : hup;
    /* the hand-overs through this tier's two edges, when there are any (seldom: a peak's look costs nothing then) */
    struct mv_hand *const eu = above ? m->hand[ti - 1] : 0, *const el = below ? m->hand[ti] : 0;
    struct mv_hand *hu = 0, *hl = 0;
    if (eu && (eu[0].state | eu[1].state | eu[2].state | eu[3].state))
        hu = eu;
    if (el && (el[0].state | el[1].state | el[2].state | el[3].state))
        hl = el;
#ifdef MV_PGAIN
    uint8_t cov[MV_K];                          /* bins in a region this tier plays */
    for (int k = a0 - 1; k <= a1 + 1; k++) {
        cov[k] = 0;
        __asm__ volatile("");
    }
#endif
    if (np) {
        int lo = a0;
        for (int i = 0; i < np; i++) {
            const int p = pk[i];
            int hi = a1 + 1;                    /* the region ends at the lowest bin before the next peak */
            if (i + 1 < np) {
                hi = p + 1;
                for (int k = p + 2; k <= pk[i + 1]; k++)
                    if (P[k] < P[hi])
                        hi = k;
            }
            /* the peak's turn since the last frame, around its bin's own p H / N */
            const float *xp = t->xp + 2 * p;
            const float pp = xp[0] * xp[0] + xp[1] * xp[1];
            const int born = P[p] > MV_BIRTH * pp;
            float dt = 0.0f;
            if (!born) {
                const float cr = X[2 * p] * xp[0] + X[2 * p + 1] * xp[1];
                const float ci = X[2 * p + 1] * xp[0] - X[2 * p] * xp[1];
                const float *w = m->tw + 2 * ((2 * p * t->H) & 511);
                dt = mv_turns(cr * w[1] + ci * w[0], cr * w[0] - ci * w[1]);
            }
            const float adv = (float)(p * t->H) * (1.0f / MV_N) + dt;       /* turns per frame */
            const float fb = adv * (float)MV_N / (float)t->H;               /* its frequency, in bins */
            int lo0 = lo;
            lo = hi;
            if (lo0 < p - MV_REACH)             /* beyond that it is some other partial's skirt */
                lo0 = p - MV_REACH;
            if (hi > p + MV_REACH + 1)
                hi = p + MV_REACH + 1;
            /* Whose partial it is: the tier whose band holds it. One this tier held stays with it well past the
               band's top (and a little below its bottom), and one the neighbour still holds is left to it: a bent
               note, or one with vibrato at an edge, does not change tiers.
               When it does go further, it is handed over in step. The phase of a tier's output of the partial is
               known: mv_refphase + the region's angle + mv_chain, at the time the frame's centre goes out. The tier
               that takes it works both out (the other's from what it left in the hand-over, the pyramid's part only
               now: it is the costly one) and sets its angle to go on where the other's output is. And since the two
               tiers' delays differ, the one with the shorter delay (the higher tier) waits before it takes a
               partial from below, and goes on a while after the tier below took one from it: the two outputs
               cross at the same moment. */
            const float fhz = fb * t->hz;
            const uint32_t tout = t->tf + (uint32_t)t->dm;
            struct mv_hand *h, *tail = 0;
            const struct mv_tier *from = 0;     /* the tier a hand-over comes from */
            int have = 0;                       /* the angles come from a hand-over */
            float psi[MV_VOICES];
            const int held = t->own[p];
            if (held) {
                if (fb >= t->fhi * (1.0f + hup)) {
                    if (eu) {                   /* past the top: let go; the tier above takes it from here */
                        h = mv_hand_new(hu = eu, m->now);
                        h->state = MV_UP;
                        h->f = fhz;
                        for (int v = 0; v < MV_VOICES; v++)
                            h->psi[v] = mv_frac(t->psi[v][p] + (r[v] - 1.0f) * adv);
                        h->ref = mv_refphase(X, lo0, hi);
                        h->t = h->tx = tout;
#ifdef MV_PGAIN
                        h->pg = t->env[p] / (mv_sqrt(P[p]) + 1e-20f);
                        h->pg = h->pg > 4.0f ? 4.0f : h->pg;
#endif
                        MV_EV(0);
                    }
                    continue;
                }
                if (el && (held == 2 || fb < t->flo * (1.0f - MV_HOLD_MIN))) {
                    h = hl ? mv_hand_find(hl, fhz, 1 << MV_DOWN | 1 << MV_TAKEN, m->now) : 0;
                    if (!h) {
                        if (fb < t->flo * (1.0f - MV_HOLD_MIN)) {
                            if (held == 2)
                                continue;       /* offered, and the tier below did not take it in time */
                            tail = mv_hand_new(hl = el, m->now);    /* below the bottom: offer it */
                            tail->state = MV_DOWN;
                            MV_EV(5);
                        }
                    } else if (h->state == MV_TAKEN && (int32_t)(tout - h->tx) >= 0) {
                        h->state = 0;           /* the tier below has it, and its output of it has begun */
                        MV_EV(7);
                        continue;
                    } else if (h->state == MV_DOWN && fb >= t->flo) {
                        h->state = 0;           /* it came back before the tier below took it */
                    } else {
                        tail = h;
                    }
                }
            } else {
                h = hu ? mv_hand_find(hu, fhz, 1 << MV_UP, m->now) : 0;
                if (h) {                        /* one this tier let go, not taken yet */
                    if (fb < t->fhi * (1.0f + MV_HOLD_MIN)) {
                        for (int v = 0; v < MV_VOICES; v++)     /* it came back: go on with it */
                            psi[v] = mv_frac(h->psi[v] + (r[v] - 1.0f) * adv);
                        have = 1;
                        h->state = 0;
                        MV_EV(2);
                    } else {                    /* follow it, so that the tier above matches a fresh phase */
                        h->f = fhz;
                        for (int v = 0; v < MV_VOICES; v++)
                            h->psi[v] = mv_frac(h->psi[v] + (r[v] - 1.0f) * adv);
                        h->ref = mv_refphase(X, lo0, hi);
                        h->t = tout;
                        MV_EV(1);
                        continue;
                    }
                }
                if (!have) {
                    /* a new partial: in its band only (past the top it only keeps what it held: a note that
                       starts there belongs to the tier above, whose frames follow a vibrato twice as fast) */
                    if (fb < t->flo || fb >= t->fhi)
                        continue;
                    if (below) {                /* the tier below plays it (wherever in the band: the two tiers'
                                                   frequencies of a moving partial differ). Before the hand-overs:
                                                   they are found by frequency, and this may be the neighbour of
                                                   the partial that was let go. */
                        const int k = (int)(2.0f * fb + 0.5f);
                        if (k >= 1 && k < MV_K - 1 && (below->own[k - 1] | below->own[k] | below->own[k + 1]))
                            continue;
                    }
                    h = hl ? mv_hand_find(hl, fhz, 1 << MV_UP, m->now) : 0;
                    if (h) {                    /* the tier below let it go */
                        if ((int32_t)(tout - h->tx) < 0) {
                            MV_EV(4);
                            continue;           /* not yet: its output of it is still to come */
                        }
                        have = 1;
                        from = below;
                        h->state = 0;
                        MV_EV(3);
                    }
                }
                if (!have) {
                    /* the tier above: what it plays is its own, unless it offers it (its flags say which: a
                       hand-over is found by frequency, and this may be the offered partial's neighbour) */
                    const int k = above ? (int)(0.5f * fb + 0.5f) : 0;      /* (0: a peak under the first bin) */
                    const int theirs = k >= 1 ? above->own[k - 1] | above->own[k] | above->own[k + 1] : 0;
                    const int offered = k >= 1 && (above->own[k] == 2 || (!above->own[k] &&
                                                   (above->own[k - 1] == 2 || above->own[k + 1] == 2)));
                    h = hu && offered ? mv_hand_find(hu, fhz, 1 << MV_DOWN | 1 << MV_TAKEN, m->now) : 0;
                    if (h) {                    /* the tier above offers it */
                        have = 1;
                        from = above;
                        if (h->state == MV_DOWN)
                            MV_EV(6);
                        h->state = MV_TAKEN;
                        h->tx = tout;
                    } else if (theirs) {
                        continue;
                    }
                }
                if (from) {                     /* the angles that put this tier's output where the other's is: the
                                                   other's phase at its frame's time, brought to this frame's */
                    const float ref = mv_refphase(X, lo0, hi), dt2 = (float)(int32_t)(tout - h->t);
                    for (int v = 0; v < MV_VOICES; v++)
                        psi[v] = mv_frac(h->ref + h->psi[v] + mv_chain(m, from, r[v] * fhz / from->hz) +
                                         r[v] * fb * t->tps * dt2 - ref - mv_chain(m, t, r[v] * fb));
                }
            }
            own[p - 1] = own[p] = own[p + 1] = tail ? 2 : 1;
            if (!have)
                for (int v = 0; v < MV_VOICES; v++)
                    psi[v] = mv_frac((born ? 0.0f : t->psi[v][p]) + (r[v] - 1.0f) * adv);
            if (tail) {                         /* what the tier below matches when it takes it */
                tail->f = fhz;
                for (int v = 0; v < MV_VOICES; v++)
                    tail->psi[v] = psi[v];
                tail->ref = mv_refphase(X, lo0, hi);
                tail->t = tout;
            }
            MV_PHASE(ti, tout, fb, mv_refphase(X, lo0, hi) + psi[0] + mv_chain(m, t, r[0] * fb), psi[0]);
#ifdef MV_FORMANT
            const float eu = m->formant ? 6.0f * mv_log2(fhz * (1.0f / MV_ENV0)) - 0.5f : 0.0f;
#endif
#ifdef MV_PGAIN
            /* The partial's gain: its level swells in and falls at the caller's paces (env follows the peak's
               magnitude; +12 dB at most while it holds a level the string has left), then the roll-off by its
               frequency. One taken from a neighbour tier goes on at the gain it had there. */
            float pg;
            {
                const float mg = mv_sqrt(P[p]);
                float e = have ? h->pg * mg : t->env[p];
                e += (mg > e ? t->ea : t->er) * (mg - e);
                for (int k = lo0; k < hi; k++) {
                    t->env[k] = e;
                    cov[k] = 1;
                }
                pg = e / (mg + 1e-20f);
                pg = pg > 4.0f ? 4.0f : pg;
                if (tail)
                    tail->pg = pg;
                const float q = fhz * m->ift, q2 = q * q;
                pg /= mv_sqrt(1.0f + q2 * q2);
            }
#endif
            for (int v = 0; v < MV_VOICES; v++) {
                if (!(gs[v] > 0.0f))
                    continue;
                const float rv = r[v], sf = (rv - 1.0f) * fb;
                const int sh = (int)(sf + (sf < 0.0f ? -0.5f : 0.5f));
                if (p + sh < 1 || p + sh >= t->top)
                    continue;
                for (int k = lo0; k < hi; k++)  /* a region this voice does not play keeps its old angle */
                    t->psi[v][k] = psi[v];
                float c, s;
                mv_cis(m->tw, psi[v], &c, &s);
#ifdef MV_PGAIN
                c *= pg;
                s *= pg;
#endif
#ifdef MV_FORMANT
                if (m->formant) {               /* the envelope where the partial lands over where it was */
                    float e = (mv_env_at(m, eu + m->flr[v]) + m->ffl) / (mv_env_at(m, eu) + m->ffl);
                    e = e < 0.0625f ? 0.0625f : e > 16.0f ? 16.0f : e;
                    m->fnum[v] += P[p] * t->pn * e;
                    m->fden[v] += P[p] * t->pn;
                    e = mv_sqrt(e) * m->fnorm[v];
                    c *= e;
                    s *= e;
                }
#endif
                int k0 = lo0, k1 = hi;
                if (rv < 1.0f) {                /* a squeezed spectrum: the regions squeezed too, to a half at most
                                                   (a narrower one loses the level its skirt carries) */
                    const float q = rv > 0.5f ? rv : 0.5f;
                    k0 = p - (int)((float)(p - lo0) * q);
                    k1 = p + (int)((float)(hi - p) * q + 0.999f);
                }
                if (k0 + sh < 1)
                    k0 = 1 - sh;
                if (k1 + sh > t->top)
                    k1 = t->top - sh;
                if (k1 <= k0)
                    continue;
                for (int ch = 0; ch < nch; ch++) {
                    const float gc = g[ch * MV_VOICES + v];
                    if (!(gc > 0.0f))
                        continue;
                    const float cc = c * gc, sc = s * gc;
                    float *Y = m->Y[ch];
                    for (int k = k0; k < k1; k++) {
                        const float xr = X[2 * k], xi = X[2 * k + 1];
                        Y[2 * (k + sh)] += xr * cc - xi * sc;
                        Y[2 * (k + sh) + 1] += xr * sc + xi * cc;
                    }
                }
                if (k0 + sh < ylo)
                    ylo = k0 + sh;
                if (k1 + sh > yhi)
                    yhi = k1 + sh;
                any = 1;
            }
        }
    }
#ifdef MV_PGAIN
    for (int k = a0 - 1; k <= a1 + 1; k++)       /* where this tier plays nothing the level falls */
        if (!cov[k])
            t->env[k] *= 1.0f - t->er;
#endif
    m->ylo = any ? ylo : 0;
    m->yhi = any ? yhi : 0;
    for (int k = a0 - 1; k <= a1 + 1; k++) {
        t->own[k] = own[k];
        __asm__ volatile("");
    }
    t->xc = t->xp;                              /* this frame's bins are the last frame's from now on */
    t->xp = X;
    mv_synth(m, t, any);
}

/* a frame's output bins (ny of them) -> its 2 ny samples, ny times too large */
#ifdef MV_MUL4
static void mv_inverse(struct mv *m, const float *Y, float *z, int ny)
{
    if (ny == 512)
        mv_unbins4(m->tw4, m->ord4, Y, z);
    else
        mv_unbins(m->tw, ny == 128 ? m->ord : m->ord + 128, Y, z, ny);
    mv_ifft(m->tw, z, ny);
}
#define MV_INVERSE(m, Y, z, ny) mv_inverse(m, Y, z, ny)
#else
#define MV_INVERSE(m, Y, z, ny) \
    (mv_unbins((m)->tw, (ny) == 128 ? (m)->ord : (m)->ord + 128, Y, z, ny), mv_ifft((m)->tw, z, ny))
#endif

/* the tail of the inverse FFT onto the overlap; what is complete goes out */
static void mv_synth(struct mv *m, struct mv_tier *t, int any)
{
    float *z = m->z;
    const int ny = t->mul * (MV_N / 2);
    const int ns = 2 * t->M * t->mul, nh = t->H * t->mul;
    const int hold = m->hold && t == m->t + m->hold && t->pend != 2;    /* (2: it waited already, mv_run) */
    for (int c = 0; c < m->nch; c++) {
        float *acc = t->acc[c];
        const int half = ns / 2, wrap = 2 * ny - half;
#if MV_CH > 1
        if (any && m->share && m->nch > 1) {    /* one inverse transform, each output at its level */
            if (c == 0) {
                MV_INVERSE(m, m->Y[0], z, ny);
            }
            const float gc = m->cg[c];
            for (int i = 0; i < half; i++)
                acc[i] += z[wrap + i] * t->ws[i] * gc;
            for (int i = half; i < ns; i++)
                acc[i] += z[i - half] * t->ws[i] * gc;
        } else
#endif
        if (any) {
            MV_INVERSE(m, m->Y[c], z, ny);
            for (int i = 0; i < half; i++)
                acc[i] += z[wrap + i] * t->ws[i];
            for (int i = half; i < ns; i++)
                acc[i] += z[i - half] * t->ws[i];
        }
        mv_copy(hold ? m->qn[c] : t->q[c], acc, nh);
        mv_copy(acc, acc + nh, ns - nh);
        mv_zero(acc + ns - nh, nh);
    }
    if (hold)
        m->held = 1;
    else
        t->qpos = 0;
}

/* ---------------------------------------------------------------- the engine */

/* The tables the frames read, into the state. Once, before mv_config. */
static void mv_tables(struct mv *m)
{
    mv_copy(m->tw, MV_TW, 1024);
    for (int i = 0; i < 128; i++)
        m->ord[i] = MV_ORD128[i];
    for (int i = 0; i < 256; i++)
        m->ord[128 + i] = MV_ORD256[i];
#ifdef MV_MUL4
    mv_copy(m->tw4, MV_TW4, 2 * 257);
    for (int i = 0; i < 512; i++)
        m->ord4[i] = MV_ORD512[i];
#endif
}

/* Silence: everything that moves starts afresh (what a block does when it is switched on again; a few thousand
   words, done in the audio interrupt). */
static void mv_reset(struct mv *m)
{
    for (int i = 0; i < MV_TIERS; i++) {
        struct mv_tier *t = &m->t[i];
        mv_zero(t->ring, MV_N);
        mv_zero(t->xp, 2 * t->nk);
        mv_zero(t->xc, 2 * t->nk);
        for (int v = 0; v < MV_VOICES; v++)
            mv_zero(t->psi[v], t->nk);
        for (int c = 0; c < MV_CH; c++)
            mv_zero(t->acc[c], t->cap);
        mv_zero(t->q[0], MV_CH * MV_QN);
        mv_zero(t->dn, 2 * MV_HB);
        mv_zero(t->up[0], MV_CH * 2 * MV_HB);
        for (int k = 0; k < MV_K; k++) {
            t->own[k] = 0;
            __asm__ volatile("");
        }
        t->pend = 0;
        t->qpos = 0;
#ifdef MV_PGAIN
        mv_zero(t->env, t->nk);
#endif
        /* the slow tiers' frames on different blocks: tier 2's between tier 1's, and tier 3's with them when it
           also comes every other block (the shortest fall); the lowest's two blocks on, or one where tier 3
           holds (mv_config: its second half then has the block tier 3 leaves free) */
        t->fill = i == 2 || (i == 3 && t->H == 2 * t->per) ? t->per % t->H
                  : i == MV_TIERS - 1 ? t->H - (m->hold == 3 ? 1 : 2) * t->per : 0;
    }
    mv_zero(m->qn[0], MV_CH * 64);
    m->held = 0;
    mv_zero(m->up0[0], MV_CH * 2 * MV_HB);
    for (int c = 0; c < MV_CH; c++)
        mv_zero(m->Y[c] + 2 * m->ylo, 2 * (m->yhi - m->ylo));
    m->ylo = m->yhi = 0;
    m->now = 0;
#ifdef MV_FORMANT
    mv_zero(m->fb2, MV_ENVN);
    mv_zero(m->fe2, MV_ENVN + 1);
    m->ffl = 1e-20f;
    for (int v = 0; v < MV_VOICES; v++) {
        m->fnum[v] = m->fden[v] = 0.0f;
        m->fnorm[v] = 1.0f;
        m->flr[v] = 0.0f;
    }
#endif
    for (int i = 0; i < MV_TIERS - 1; i++)
        for (int k = 0; k < MV_HANDS; k++)
            m->hand[i][k].state = 0;
}

/* the window pair of a fall M: the analysis window and the synthesis one at the tier's rate x mul */
#ifdef MV_MUL4
#define MV_WSEL(M) (mul == 4 ? MV_WS##M##Q : mul == 2 ? MV_WS##M##X : MV_WS##M)
#else
#define MV_WSEL(M) (mul == 2 ? MV_WS##M##X : MV_WS##M)
#endif
static int mv_windows(int M, int mul, const float **wa, const float **ws)
{
    switch (M) {
    case 16: *wa = MV_WA16; *ws = MV_WSEL(16); return 0;
    case 24: *wa = MV_WA24; *ws = MV_WSEL(24); return 0;
    case 32: *wa = MV_WA32; *ws = MV_WSEL(32); return 0;
    case 48: *wa = MV_WA48; *ws = MV_WSEL(48); return 0;
    case 64: *wa = MV_WA64; *ws = MV_WSEL(64); return 0;
    }
    return -1;
}

/* Other output rates (mul[t], as in mv_config) while it plays: mv_run takes them at its next block (with MV_MUL4
   one step a block: from 1 to 4 takes two). */
static void mv_set_mul(struct mv *m, const int *mul)
{
    for (int i = 0; i < MV_TIERS; i++)
        m->want[i] = mul[i];
}

/* A tier's output at another rate, without a break: the frames' overlap and what is queued are brought to the new
   rate (twice: a line between the samples; half: every other one), the analysis goes on as it is. */
static void mv_remul(struct mv *m, struct mv_tier *t, int mul)
{
    const int ns = 2 * t->M * t->mul, nh = t->H * t->mul;
    const float *wa, *ws;
    if (mul == t->mul || t->H * mul > MV_QN || 2 * t->M * mul > t->cap || mv_windows(t->M, mul, &wa, &ws))
        return;
#ifdef MV_MUL4
    if (t->per * mul > MV_BLOCK)
        return;
    const int up = mul > t->mul;                /* (one step: twice or half the rate it has) */
#else
    const int up = mul == 2;
#endif
    for (int c = 0; c < MV_CH; c++) {
        float *acc = t->acc[c], *q = t->q[c], *qn = m->held && t == m->t + m->hold ? m->qn[c] : 0;    /* in time: q, qn, acc */
        if (up) {
            float next = acc[0];
            for (int i = ns - 1; i >= 0; i--) {
                const float a = acc[i], b = i + 1 < ns ? acc[i + 1] : 0.0f;
                acc[2 * i] = a;
                acc[2 * i + 1] = 0.5f * (a + b);
            }
            if (qn) {
                const float after = next;
                next = qn[0];
                for (int i = nh - 1; i >= 0; i--) {
                    const float a = qn[i], b = i + 1 < nh ? qn[i + 1] : after;
                    qn[2 * i] = a;
                    qn[2 * i + 1] = 0.5f * (a + b);
                }
            }
            for (int i = nh - 1; i >= 0; i--) {
                const float a = q[i], b = i + 1 < nh ? q[i + 1] : next;
                q[2 * i] = a;
                q[2 * i + 1] = 0.5f * (a + b);
            }
        } else {
            for (int i = 0; i < ns / 2; i++)
                acc[i] = acc[2 * i];
            mv_zero(acc + ns / 2, ns / 2);
            for (int i = 0; i < nh / 2; i++)
                q[i] = q[2 * i];
            if (qn)
                for (int i = 0; i < nh / 2; i++)
                    qn[i] = qn[2 * i];
        }
    }
    t->qpos = up ? t->qpos * 2 : t->qpos / 2;
    t->mul = mul;
    mv_copy(t->ws, ws, 2 * t->M * mul);
    t->top = mul * (MV_N / 2) * 9 / 10;
}

#if MV_CH > 1
/* One output or two, while it plays. The second starts as a copy of the first (they were the same until now); ask
   for one again only once the two have been the same for longer than the engine's delay. */
static void mv_set_channels(struct mv *m, int n)
{
    if (n == m->nch)
        return;
    if (n == 2)
        for (int i = 0; i < MV_TIERS; i++) {
            struct mv_tier *t = &m->t[i];
            mv_copy(t->acc[1], t->acc[0], t->cap);
            mv_copy(t->q[1], t->q[0], MV_QN);
            mv_copy(t->up[1], t->up[0], 2 * MV_HB);
        }
    if (n == 2) {
        mv_copy(m->up0[1], m->up0[0], 2 * MV_HB);
        mv_copy(m->qn[1], m->qn[0], 64);
    }
    m->nch = n;
}
#endif

/* The set-up, then silence. fall[t]: the fall M of tier t (0 = the highest), one of mrv_tab.h's; mul[t]: 1, or 2 =
   the tier's output at twice its rate (its shifted band would not fit: tier 0 for any shift up, the others above an
   octave up); with MV_MUL4 also 4 for the tiers below the highest (an inverse FFT of 1024: up to eight times a
   partial's frequency). Returns 0, or -1 for a fall the tables or the blocks do not allow. It copies the windows from the
   module's constants: more than a block's usual work, for a knob that is not turned while playing. */
static int mv_config(struct mv *m, const int *fall, const int *mul)
{
    /* The two lowest tiers' second halves are the heaviest of the slow tiers' work, and where tier 3's frames come
       every third block one block in three is free of them. One tier's output then waits a block (hold: 64
       samples more of delay in its octave), so that the lowest's second half need not share a block with tier 3's:
       - the lowest's frames every so many of tier 3's (the middle falls): its second half always has tier 3's
         free block (mv_reset). That alone would put the two tiers' frames out of step as they go out, and a
         partial that passes from one to the other keeps its level best when a frame of each goes out at the same
         moment: so tier 3 is the one that holds.
       - otherwise (the longest fall: every 8 blocks against every 3) the two meet now and then: the lowest holds,
         and its second half waits a block whenever tier 3's is due (mv_run); what it finishes then goes out at
         once, at the same delay as ever. */
    const int p3 = fall[3] / 2 / (MV_BLOCK >> 4), p4 = fall[MV_TIERS - 1] / 2 / (MV_BLOCK >> MV_TIERS);
    m->hold = p3 < 3 ? 0 : p4 % p3 == 0 ? 3 : MV_TIERS - 1;
    for (int i = 0; i < MV_TIERS; i++) {
        struct mv_tier *t = &m->t[i];
        const float bin = 44100.0f / (float)(2 << i) / (float)MV_N;         /* Hz per bin */
        const float edge = MV_EDGE * (float)(1 << (MV_TIERS - 1 - i));       /* the band's top */
        t->M = fall[i];
        t->H = t->M / 2;
        t->per = MV_BLOCK >> (i + 1);
        t->mul = mul[i];
        const float *wa, *ws;
        if (mv_windows(t->M, t->mul, &wa, &ws))
            return -1;
        m->want[i] = t->mul;
        /* its arrays */
        t->nk = i ? MV_KS : MV_K;
        t->xp = i ? m->xs[i - 1][0] : m->xb[0];
        t->xc = i ? m->xs[i - 1][1] : m->xb[1];
        for (int v = 0; v < MV_VOICES; v++)
            t->psi[v] = i ? m->ps[i - 1][v] : m->pb[v];
#ifdef MV_PGAIN
        t->env = i ? m->es[i - 1] : m->eb;
        t->ea = t->er = 1.0f;
#endif
        t->cap = i < 2 ? MV_MULMAX * 2 * 64 : MV_MULMAX * 64;
        for (int c = 0; c < MV_CH; c++)
            t->acc[c] = i < 2 ? m->ab[i][c] : m->as[i - 2][c];
        t->ws = i < 2 ? m->wb[i] : m->wm[i - 2];
        if (t->H % t->per || t->H * t->mul > MV_QN || 2 * t->M * t->mul > t->cap)
            return -1;
#ifdef MV_MUL4
        if (t->per * t->mul > MV_BLOCK)
            return -1;                          /* (above the full rate: the highest tier at four times its own) */
#endif
        mv_copy(t->wa, wa, MV_N);
        mv_copy(t->ws, ws, 2 * t->M * t->mul);
        t->fhi = (i == 0 ? MV_TOP : edge) / bin;
        t->flo = i == MV_TIERS - 1 ? 0.0f : 0.5f * edge / bin;
        t->a0 = (int)t->flo - MV_MARGIN;
        if (t->a0 < 1)
            t->a0 = 1;
        t->a1 = (int)t->fhi + 1 + MV_MARGIN;
        if (t->a1 > t->nk - 3)
            t->a1 = t->nk - 3;
        t->top = t->mul * (MV_N / 2) * 9 / 10;
        t->hz = bin;
        t->tps = 1.0f / (float)(MV_N * (2 << i));
        t->dm = (2 << i) * t->M + (m->hold && i == m->hold ? MV_BLOCK : 0);
#ifdef MV_FORMANT
        {   /* its bands of the envelope (six to the octave from MV_ENV0: the lowest tier has 16, the highest 12) */
            float w0 = 0.0f, e = MV_ENV0;
            for (int k = 0; k < MV_N; k++)
                w0 += t->wa[k];
            t->pn = 4.0f / (w0 * w0);
            const float x = (float)(t->H * (2 << i)) * (1.0f / (44100.0f * 0.03f));
            t->fa = x - 0.5f * x * x + x * x * x * (1.0f / 6.0f);       /* 1 - e^-x: 30 ms */
            t->fj = (uint8_t)(i == MV_TIERS - 1 ? 0 : 16 + 6 * (MV_TIERS - 2 - i));
            t->fn = (uint8_t)(i == MV_TIERS - 1 ? 16 : i == 0 ? 12 : 6);
            for (int j = 0; j < t->fj; j++)
                e *= 1.12246205f;
            for (int b = 0; b <= t->fn; b++, e *= 1.12246205f)
                t->fk[b] = (uint8_t)(e / bin + 0.5f);
        }
#endif
    }
    m->nch = 1;
#if MV_CH > 1
    m->share = 0;
    for (int c = 0; c < MV_CH; c++)
        m->cg[c] = 1.0f;
#endif
    mv_zero(m->Y[0], MV_CH * 2 * (MV_MULMAX * MV_N / 2 + 1));
    m->ylo = m->yhi = 0;
#ifdef MV_FORMANT
    {   /* a band's window of the envelope: the bands whose centres lie within max(200 Hz, 0.16 f) of its own */
        float fc[MV_ENVN], e = MV_ENV0 * 1.05946309f;
        for (int j = 0; j < MV_ENVN; j++, e *= 1.12246205f)
            fc[j] = e;
        for (int j = 0; j < MV_ENVN; j++) {
            const float hw = MV_ENVW_REL * fc[j] > MV_ENVW_HZ ? MV_ENVW_REL * fc[j] : MV_ENVW_HZ;
            int a = j, b = j;
            while (a > 0 && fc[a - 1] >= fc[j] - hw)
                a--;
            while (b < MV_ENVN - 1 && fc[b + 1] <= fc[j] + hw)
                b++;
            m->fwl[j] = (uint8_t)a;
            m->fwh[j] = (uint8_t)b;
        }
    }
#endif
    mv_reset(m);
    return 0;
}

/* one block: x (64 frames) shifted -> y (64 frames per output, one output after the other). r: each voice's ratio
   in this block (MV_VOICES of them); g: its level in each output (MV_VOICES per output; a voice at level 0 is not
   made). */
static void mv_run(struct mv *m, const float *x, const float *r, const float *g, float *y)
{
    float d[MV_BLOCK], u[MV_BLOCK], o[MV_CH][MV_TIERS][MV_BLOCK];
    const int nch = m->nch;
    m->now += MV_BLOCK;
    const float *in = x;
#ifdef MV_FORMANT
    if (m->formant) {                           /* the envelope of this block, each voice's place in it and its gain */
        float cum[MV_ENVN + 1], mx = 0.0f;
        cum[0] = 0.0f;
        for (int j = 0; j < MV_ENVN; j++)
            cum[j + 1] = cum[j] + m->fb2[j];
        for (int j = 0; j < MV_ENVN; j++) {
            m->fe2[j] = (cum[m->fwh[j] + 1] - cum[m->fwl[j]]) / (float)(m->fwh[j] - m->fwl[j] + 1);
            if (m->fe2[j] > mx)
                mx = m->fe2[j];
        }
        m->fe2[MV_ENVN] = m->fe2[MV_ENVN - 1];
        m->ffl = mx * 1e-6f + 1e-20f;           /* 60 dB under the envelope's top */
        for (int v = 0; v < MV_VOICES; v++) {
            m->flr[v] = 6.0f * mv_log2(r[v]);
            float n2 = (m->fden[v] + 1e-20f) / (m->fnum[v] + 1e-20f);
            n2 = n2 < 0.25f ? 0.25f : n2 > 4.0f ? 4.0f : n2;
            m->fnorm[v] = mv_sqrt(n2);
            m->fnum[v] *= 0.99f;                /* over some 150 ms */
            m->fden[v] *= 0.99f;
        }
    }
#endif
    if (m->held) {                              /* what the tier that holds finished in the last block goes out
                                                   from this one on */
        struct mv_tier *t = &m->t[m->hold];
        for (int c = 0; c < nch; c++)
            mv_copy(t->q[c], m->qn[c], t->H * t->mul);
        t->qpos = 0;
        m->held = 0;
    }
    const int due3 = m->t[3].pend;
    for (int i = MV_FAST; i < MV_TIERS; i++) {  /* the slow tiers' frames of the last block: their second half */
        struct mv_tier *t = &m->t[i];
        if (!t->pend)
            continue;
        if (i == MV_TIERS - 1 && i == m->hold && due3 && t->pend == 1) {
            t->pend = 2;                        /* the lowest's, with tier 3's due: in the next block */
            continue;
        }
        mv_render(m, t, r, g);
        t->pend = 0;
    }
    for (int i = 0; i < MV_TIERS; i++)
        if (m->want[i] != m->t[i].mul)
#ifdef MV_MUL4
            mv_remul(m, &m->t[i], m->want[i] > m->t[i].mul ? m->t[i].mul * 2 : m->t[i].mul / 2);    /* a step a block */
#else
            mv_remul(m, &m->t[i], m->want[i]);
#endif
    for (int i = 0; i < MV_TIERS; i++) {
        struct mv_tier *t = &m->t[i];
        const int per = t->per, nq = per * t->mul;
        mv_down(t->dn, in, d, per);
        in = d;
        for (int c = 0; c < nch; c++)
            mv_copy(o[c][i], t->q[c] + t->qpos, nq);
        t->qpos += nq;
        mv_copy(t->ring + MV_N - t->H + t->fill, d, per);
        t->fill += per;
        if (t->fill == t->H) {
            mv_spectrum(m, t);
            if (i < MV_FAST)
                mv_render(m, t, r, g);
            else
                t->pend = 1;
            mv_copy(t->ring, t->ring + t->H, MV_N - t->H);
            t->fill = 0;
        }
    }
    /* up the pyramid: the node at tier i's rate holds tier i (mul 1), tier i + 1 (mul 2) and tier i + 2 (mul 4),
       plus what is below */
    for (int c = 0; c < nch; c++) {
        int n = m->t[MV_TIERS - 1].per;
        float *a = u, *b = d;
        if (m->t[MV_TIERS - 1].mul == 1)
            mv_copy(a, o[c][MV_TIERS - 1], n);
        else
            mv_zero(a, n);
        for (int i = MV_TIERS - 1; i >= 0; i--) {
            struct mv_tier *t = &m->t[i];
            float *st = i ? m->t[i - 1].up[c] : m->up0[c];
            if (!i)
                b = y + c * MV_BLOCK;
            mv_up(st, a, b, n);                 /* tier i's rate -> twice it */
            n *= 2;
            if (t->mul == 2)
                for (int k = 0; k < n; k++)
                    b[k] += o[c][i][k];
#ifdef MV_MUL4
            if (i + 1 < MV_TIERS && m->t[i + 1].mul == 4)
                for (int k = 0; k < n; k++)
                    b[k] += o[c][i + 1][k];
#endif
            if (i && m->t[i - 1].mul == 1)
                for (int k = 0; k < n; k++)
                    b[k] += o[c][i - 1][k];
            float *sw = a;
            a = b;
            b = sw;
        }
    }
}
