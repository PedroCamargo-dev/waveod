#include "dsp/polytune.h"
#include "dsp/pitch.h"
#include <string.h>

#define MIN_FRAMES  12                          /* readings a string needs (0.14 s) */
#define MIN_SHARE   0.5f                        /* of its last frames, those with a reading */
#define FLOOR2      1e-8f                       /* a peak's least squared amplitude (-80 dBFS: a DI's strings ring
                                                   at -45 .. -65, and the spread test keeps noise out) */
/* Where a partial is read: under 250 Hz at 689 Hz (bins of 2.7 Hz; its pyramid passes up to 275 Hz), under 520 Hz at
   1378 Hz (5.4 Hz; up to 551 Hz), the others at 2756 Hz (10.8 Hz). The lowest rate is there for the low E: its second
   partial (165 Hz) is 18 Hz from the D's fundamental, 3.3 bins at 1378 Hz, and a D twice as strong then pulled
   its reading by 3 cents (nothing from 3.7 bins on); at 689 Hz they are 6.7 bins apart. */
#define TIER2_TOP   250.0f
#define TIER1_TOP   520.0f
#define REL2        1e-3f                       /* and against the loudest string's (-30 dB) */
#define PEAK_SHARE  0.05f                       /* a peak counts from this much of the largest near the string */
#define SPREAD      1.0087f                     /* the middle half of a string's readings lies within 15 cents: a
                                                   string's does (1 to 4 cents on a DI), noise's turns land anywhere
                                                   within a bin or two of the peak (20 cents and more) */

static const int MIDI[POLYTUNE_STRINGS] = { 40, 45, 50, 55, 59, 64 };

/* The partial each string is read by: the second. Measured on a DI of a guitar (docs/architecture.md):
     - the wound strings' fundamentals sit 3 to 6 cents under their next partials, which are what the one-note
       tuner's period follows: by the fundamentals the strum read the low E 5.7 cents under the note view, by the
       second partials every string within 1.2;
     - the low strings' harmonics that land on the B and the high E are weaker an octave up (the low E's sixth on
       the B's second against its third on the B's first): on synthetic strums the pull on those two went from 2.5
       cents of median error (10 in a tenth of the strums) to 0.1 and 0.3 (1.3 and 1.6).
   (A build may try others: POLYTUNE_PART_TRY, pitchlab polytune_parts.py.) */
#ifdef POLYTUNE_PART_TRY
static const unsigned char PART[POLYTUNE_STRINGS] = { POLYTUNE_PART_TRY };
#else
static const unsigned char PART[POLYTUNE_STRINGS] = { 2, 2, 2, 2, 2, 2 };
#endif
/* the pyramid's half-band (shifter/mrv_tab.h MV_HBC, tools/gen_mrv.py: two paths of all-passes in z^2, stopband
   -70 dB, the transition a tenth of the high rate) */
static const float HBC[4] = { 0.0798664262f, 0.283829345f, 0.545323651f, 0.834411891f };

static inline float ap(float c, float x, float *st)
{
    const float y = c * (x - st[1]) + st[0];
    st[0] = x;
    st[1] = y;
    return y;
}

/* 2n samples -> n */
static void down(float *st, const float *x, float *y, int n)
{
    for (int i = 0; i < n; i++) {
        float a = x[2 * i + 1], b = x[2 * i];
        a = ap(HBC[0], a, st);
        b = ap(HBC[1], b, st + 2);
        a = ap(HBC[2], a, st + 4);
        b = ap(HBC[3], b, st + 6);
        y[i] = 0.5f * (a + b);
    }
}

/* atan(t), |t| <= 1 (error < 2e-5 rad) */
static inline float atan1(float t)
{
    const float s = t * t;
    return t * (0.99997726f + s * (-0.33262347f + s * (0.19354346f + s * (-0.11643287f + s * (0.05265332f +
           s * -0.01172120f)))));
}

/* the angle of (x, y) in turns, -0.5 .. 0.5 */
static float turns(float y, float x)
{
    const float ax = x < 0.0f ? -x : x, ay = y < 0.0f ? -y : y;
    float a;
    if (ax >= ay)
        a = ax > 0.0f ? atan1(ay / ax) : 0.0f;
    else
        a = 1.57079633f - atan1(ax / ay);
    if (x < 0.0f)
        a = 3.14159265f - a;
    return (y < 0.0f ? -a : a) * 0.159154943f;
}

void polytune_reset(struct polytune *p)
{
    memset(p->hb, 0, sizeof p->hb);
    memset(p->ring, 0, sizeof p->ring);
    memset(p->prev, 0, sizeof p->prev);
    memset(p->hz, 0, sizeof p->hz);
    memset(p->amp2, 0, sizeof p->amp2);
    memset(p->amp_hist, 0, sizeof p->amp_hist);
    p->nin = 0;
    for (int t = 0; t < POLYTUNE_TIERS; t++)
        p->pos[t] = p->fill[t] = p->frames[t] = 0;
    p->at = 0;
}

void polytune_init(struct polytune *p, float a4)
{
    static const float SEMI[12] = {             /* 2^(k / 12) */
        1.0f, 1.05946309f, 1.12246205f, 1.18920712f, 1.25992105f, 1.33483985f, 1.41421356f, 1.49830708f, 1.58740105f,
        1.68179283f, 1.78179744f, 1.88774863f,
    };
    for (int s = 0; s < POLYTUNE_STRINGS; s++) {
        const int d = MIDI[s] - 69 + 36;        /* semitones above A1 */
        p->nominal[s] = a4 * 0.125f * SEMI[d % 12] * (float)(1 << (d / 12));
        const float fp = p->nominal[s] * (float)PART[s];
        p->tier[s] = fp < TIER2_TOP ? 2 : fp < TIER1_TOP ? 1 : 0;
    }
    rfft_init(&p->fft, POLYTUNE_N, p->fft_mem);
    /* Hann from the FFT's own roots: ws[2k] = cos(2 pi k / n), k < n / 2 */
    for (int k = 0; k < POLYTUNE_N; k++) {
        const int j = k < POLYTUNE_N / 2 ? k : POLYTUNE_N - k;
        const float c = j < POLYTUNE_N / 2 ? p->fft.ws[2 * j] : -1.0f;
        p->hann[k] = 0.5f - 0.5f * c;
    }
    polytune_reset(p);
}

/* a frame of tier t (0: 2756 Hz; 1: 1378 Hz; 2: 689 Hz): the reading of each string whose partial is read there */
static void frame(struct polytune *p, int t)
{
    float x[POLYTUNE_N], X[POLYTUNE_N + 2], P[POLYTUNE_N / 2 + 1];
    const float fs = POLYTUNE_RATE / (float)(8 << t), bin = fs / (float)POLYTUNE_N;
    const int H = 32 >> t;                      /* 256 input samples at this rate */
    int q = p->pos[t];
    for (int n = 0; n < POLYTUNE_N; n++) {
        x[n] = p->ring[t][q] * p->hann[n];
        q = (q + 1) & (POLYTUNE_N - 1);
    }
    rfft_forward(&p->fft, x, X);
    for (int k = 0; k <= POLYTUNE_N / 2; k++)
        P[k] = X[2 * k] * X[2 * k] + X[2 * k + 1] * X[2 * k + 1];
    const int have_prev = p->frames[t] > 0;
    for (int s = 0; s < POLYTUNE_STRINGS; s++) {
        if (p->tier[s] != t)
            continue;
        const float part = (float)PART[s], nominal = p->nominal[s] * part;
        const float kn = nominal / bin;
        int k0 = (int)(kn * 0.943874f), k1 = (int)(kn * 1.059463f) + 1;         /* a semitone either side */
        k0 = k0 < 2 ? 2 : k0;
        float top = 0.0f;
        for (int k = k0; k <= k1; k++)
            top = P[k] > top ? P[k] : top;
        int best = -1;
        float bd = 1e9f;
        for (int k = k0; k <= k1; k++) {        /* the peak nearest the nominal pitch */
            if (!(P[k] > P[k - 1] && P[k] >= P[k + 1]) || P[k] < PEAK_SHARE * top)
                continue;
            const float d = (float)k > kn ? (float)k - kn : kn - (float)k;
            if (d < bd) {
                bd = d;
                best = k;
            }
        }
        float hz = 0.0f, a2 = 0.0f;
        if (best >= 0) {
            /* its amplitude: the power of the main lobe's five bins (Hann: sum of squares 3 n / 8) */
            a2 = (P[best - 2] + P[best - 1] + P[best] + P[best + 1] + P[best + 2]) *
                 (4.0f / ((float)POLYTUNE_N * 0.375f * (float)POLYTUNE_N));
            if (have_prev && a2 > FLOOR2) {
                /* the bin's turn since the last frame, around its own best H / n */
                const float *a = X + 2 * best, *b = p->prev[t] + 2 * best;
                const float cr = a[0] * b[0] + a[1] * b[1], ci = a[1] * b[0] - a[0] * b[1];
                const float own = (float)(best * H) * (1.0f / POLYTUNE_N);
                float d = turns(ci, cr) - (own - (float)(int)own);
                d -= (float)(int)(d + (d < 0.0f ? -0.5f : 0.5f));           /* -0.5 .. 0.5 */
                hz = (own + d) * fs / (float)H;
                if (hz < nominal * 0.9632f || hz > nominal * 1.0383f)
                    hz = 0.0f;                  /* over 65 cents away: not this string's (the low E's fifth
                                                   partial is 86 cents above the G's second) */
                hz /= part;                     /* the string's pitch by this partial */
            }
        }
        p->hz[s][p->at] = hz;
        p->amp2[s] = a2;
        p->amp_hist[s][p->at] = a2;
    }
    memcpy(p->prev[t], X, sizeof X);
    p->frames[t]++;
}

/* a sample at tier t's rate into its ring; returns the sample before it (the next stage takes them in pairs) */
static inline float push(struct polytune *p, int t, float v)
{
    const float before = p->ring[t][(p->pos[t] - 1) & (POLYTUNE_N - 1)];
    p->ring[t][p->pos[t]] = v;
    p->pos[t] = (p->pos[t] + 1) & (POLYTUNE_N - 1);
    p->fill[t]++;
    return before;
}

int polytune_feed(struct polytune *p, const float *x, int n)
{
    int done = 0;
    for (int i = 0; i < n; i++) {
        /* 8 input samples at a time: 1 at 2756 Hz, every other time 1 at 1378 Hz, every fourth 1 at 689 Hz */
        p->in[p->nin++] = x[i];
        if (p->nin < 8)
            continue;
        p->nin = 0;
        float a[4], b[2], c, d, e;
        down(p->hb[0], p->in, a, 4);
        down(p->hb[1], a, b, 2);
        down(p->hb[2], b, &c, 1);
        float pair[2] = { push(p, 0, c), c };
        if (!(p->fill[0] & 1)) {
            down(p->hb[3], pair, &d, 1);
            pair[0] = push(p, 1, d);
            pair[1] = d;
            if (!(p->fill[1] & 1)) {
                down(p->hb[4], pair, &e, 1);
                push(p, 2, e);
            }
        }
        if (p->fill[0] % 32)
            continue;
        for (int t = 0; t < POLYTUNE_TIERS; t++)        /* a frame of each tier every 256 input samples (11.6 ms) */
            frame(p, t);
        p->at = (p->at + 1) % POLYTUNE_HIST;
        done++;
    }
    return done;
}

int polytune_get(const struct polytune *p, struct polytune_string out[POLYTUNE_STRINGS])
{
    /* The gate reads the median of the string's last amplitudes, not the current frame's: on a plain string
       that sits near REL2 below the wound ones, one weak frame would otherwise light and clear its column
       every few frames (a blink). */
    float amp[POLYTUNE_STRINGS];
    for (int s = 0; s < POLYTUNE_STRINGS; s++) {
        float a[POLYTUNE_HIST];
        int n = 0;
        for (int i = 0; i < POLYTUNE_HIST; i++)
            if (p->amp_hist[s][i] > 0.0f) {      /* into a, sorted */
                float x = p->amp_hist[s][i];
                int j = n++;
                for (; j > 0 && a[j - 1] > x; j--)
                    a[j] = a[j - 1];
                a[j] = x;
            }
        amp[s] = n ? a[n / 2] : 0.0f;
    }
    float loud = 0.0f;
    for (int s = 0; s < POLYTUNE_STRINGS; s++)
        loud = amp[s] > loud ? amp[s] : loud;
    int low = 0;
    for (int s = 0; s < POLYTUNE_STRINGS; s++) {
        float v[POLYTUNE_HIST];
        int n = 0;
        for (int i = 0; i < POLYTUNE_HIST; i++)
            if (p->hz[s][i] > 0.0f) {           /* into v, sorted */
                float h = p->hz[s][i];
                int j = n++;
                for (; j > 0 && v[j - 1] > h; j--)
                    v[j] = v[j - 1];
                v[j] = h;
            }
        const int seen = p->frames[0] < POLYTUNE_HIST ? p->frames[0] : POLYTUNE_HIST;
        out[s].level = 0.0f;
        out[s].valid = n >= MIN_FRAMES && (float)n >= MIN_SHARE * (float)seen && amp[s] > FLOOR2 &&
                       amp[s] > REL2 * loud && v[(3 * n) / 4] < SPREAD * v[n / 4];
        out[s].hz = n ? v[n / 2] : 0.0f;
        out[s].cents = n ? 1200.0f * pitch_log2(out[s].hz / p->nominal[s]) : 0.0f;
        if (out[s].valid && s < 4)
            low++;
        /* amplitude: a square root without libm, two Newton steps from a guess by the exponent */
        if (p->amp2[s] > 0.0f) {
            union { float f; uint32_t u; } g = { p->amp2[s] };
            g.u = (g.u >> 1) + 0x1fbd1df5u;
            g.f = 0.5f * (g.f + p->amp2[s] / g.f);
            out[s].level = 0.5f * (g.f + p->amp2[s] / g.f);
        }
    }
    return low;
}
