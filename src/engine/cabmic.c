#include "engine/cabmic.h"
#include "dsp/fmath.h"
#include "dsp/rfft.h"
#include "platform/sdram.h"
#include <string.h>

#define N           2048                        /* FFT of the filter design and the convolution */
#define FS          44100.0f
#define IR_SCALE    1.1920928955078125e-07f
#define LN10_20     0.11512925f                 /* ln(10) / 20: dB -> natural log of the magnitude */
#define FADE        64                          /* samples faded out at the end of the new IR */
#define MAX_DB      18.0f

static struct rfft fft;
static uint32_t fft_mem[RFFT_MEM_WORDS(N)] SDRAM_BSS;
static float a[N + 2] SDRAM_BSS, b[N + 2] SDRAM_BSS, c[N + 2] SDRAM_BSS;
static int ready;

float cabmic_step(float knob, int steps)
{
    /* -100 -> 0, 0 -> the step of the IR as captured, +100 -> the last step */
    const float ref = CABMIC_REF;
    float s = knob < 0 ? ref + knob / 100.0f * ref : ref + knob / 100.0f * ((float)steps - 1.0f - ref);
    return s < 0 ? 0 : s > (float)(steps - 1) ? (float)(steps - 1) : s;
}

float cabmic_knob(float step, int steps)
{
    const float ref = CABMIC_REF;
    float k = step < ref ? (step - ref) / ref * 100.0f : (step - ref) / ((float)steps - 1.0f - ref) * 100.0f;
    return k < -100.0f ? -100.0f : k > 100.0f ? 100.0f : k;
}

/* a table's row at a fractional step, in its int16 units */
static float row_at(const int16_t (*rows)[CABMIC_BANDS], int steps, float s, int band)
{
    int i = (int)s;
    if (i >= steps - 1)
        return (float)rows[steps - 1][band];
    float t = s - (float)i;
    return (float)rows[i][band] * (1.0f - t) + (float)rows[i + 1][band] * t;
}

void cabmic_of(const float *knobs, int b, struct cabmic_mic *m)
{
    m->position = knobs[b ? CABMIC_KNOB_B_POSITION : CABMIC_KNOB_POSITION];
    m->distance = knobs[b ? CABMIC_KNOB_B_DISTANCE : CABMIC_KNOB_DISTANCE];
    m->angle = knobs[b ? CABMIC_KNOB_B_ANGLE : CABMIC_KNOB_ANGLE];
    m->type = knobs[b ? CABMIC_KNOB_B_TYPE : CABMIC_KNOB_TYPE];
}

int cabmic_type_of(float t)
{
    int i = t > 0.0f ? (int)(t + 0.5f) : 0;
    return i > CABMIC_TYPES ? 0 : i;
}

int cabmic_type(const float *knobs)
{
    return cabmic_type_of(knobs[CABMIC_KNOB_TYPE]);
}

int cabmic_mic_neutral(const struct cabmic_mic *m)
{
    return m->position == 0.0f && m->distance == 0.0f && m->angle == 0.0f && cabmic_type_of(m->type) == 0;
}

int cabmic_neutral(const float *knobs)
{
    struct cabmic_mic m;
    cabmic_of(knobs, 0, &m);
    return cabmic_mic_neutral(&m);
}

void cabmic_curve(const float *knobs, float db[CABMIC_BANDS])
{
    struct cabmic_mic m;
    cabmic_of(knobs, 0, &m);
    cabmic_mic_curve(&m, db);
}

void cabmic_mic_curve(const struct cabmic_mic *m, float db[CABMIC_BANDS])
{
    float sp = cabmic_step(m->position, CABMIC_POSITIONS);
    float sd = cabmic_step(m->distance, CABMIC_DISTANCES);
    float an = m->angle / 45.0f;
    an = an < 0 ? 0 : an > 1 ? 1 : an;
    int t = cabmic_type_of(m->type);
    const int16_t (*pos)[CABMIC_BANDS] = t ? cabmic_type_position[t - 1] : cabmic_position;
    const int16_t (*dist)[CABMIC_BANDS] = t ? cabmic_type_distance[t - 1] : cabmic_distance;
    const int16_t (*ang)[CABMIC_BANDS] = t ? cabmic_type_angle[t - 1] : cabmic_angle;
    for (int k = 0; k < CABMIC_BANDS; k++) {
        float v = CABMIC_DB(row_at(pos, CABMIC_POSITIONS, sp, k) - (float)pos[CABMIC_REF][k] +
                            row_at(dist, CABMIC_DISTANCES, sd, k) - (float)dist[CABMIC_REF][k] +
                            an * (float)ang[1][k] + (t ? (float)cabmic_type_curve[t - 1][k] : 0.0f));
        db[k] = v < -MAX_DB ? -MAX_DB : v > MAX_DB ? MAX_DB : v;
    }
}

void cabmic_mic_beta(const struct cabmic_mic *m, float beta[CABMIC_BANDS])
{
    float sp = cabmic_step(m->position, CABMIC_POSITIONS);
    float sd = cabmic_step(m->distance, CABMIC_DISTANCES);
    float an = m->angle / 45.0f;
    an = an < 0 ? 0 : an > 1 ? 1 : an;
    for (int k = 0; k < CABMIC_BANDS; k++) {
        float v = CABMIC_BETA(row_at(cabmic_beta_position, CABMIC_POSITIONS, sp, k) +
                              row_at(cabmic_beta_distance, CABMIC_DISTANCES, sd, k) +
                              an * (float)cabmic_beta_angle[1][k]);
        beta[k] = v < -1.0f ? -1.0f : v > 0.5f ? 0.5f : v;     /* moves add up: never more than all the detail */
    }
}

float cabmic_db_at(const float db[CABMIC_BANDS], float hz)
{
    if (hz <= cabmic_bands[0])
        return db[0];
    if (hz >= cabmic_bands[CABMIC_BANDS - 1])
        return db[CABMIC_BANDS - 1];
    /* the bands are a sixth of an octave apart: position = 6 log2(hz / 25) */
    float pos = 6.0f * logf(hz / cabmic_bands[0]) * 1.44269504f;
    int i = (int)pos;
    if (i >= CABMIC_BANDS - 1)
        return db[CABMIC_BANDS - 1];
    float t = pos - (float)i;
    return db[i] * (1.0f - t) + db[i + 1] * t;
}

void cabmic_apply(const int32_t *ir, int n, const float db[CABMIC_BANDS], float *out)
{
    cabmic_apply_into(ir, n, db, 0, 0.0f, 1.0f, 0, out);
}

/* the mean of v[] (dB per bin) over bins k / w .. k * w, from its prefix sums p[] (p[0] = 0, p[i + 1] = p[i] +
   v[i]): the IR's response smoothed over 2 log2(w) octaves, as the analysis did it (mic_axes2.py smooth_bins) */
static float smooth_at(const float *p, int k, float w)
{
    int lo = (int)((float)k / w + 0.5f), hi = (int)((float)k * w + 0.5f);
    lo = lo > N / 2 ? N / 2 : lo;
    hi = hi > N / 2 ? N / 2 : hi < lo ? lo : hi;
    return (p[hi + 1] - p[lo]) / (float)(hi - lo + 1);
}

/* the IR's fine detail per bin, into d[0 .. N/2]: its dB smoothed over 1/24 octave minus over 1 octave (uses c as
   scratch: the prefix sums) */
static void ir_detail(const int32_t *ir, int n, float *d)
{
    for (int i = 0; i < N; i++)
        c[i] = i < n ? (float)ir[i] * IR_SCALE : 0.0f;
    rfft_forward(&fft, c, a);
    c[0] = 0.0f;
    for (int k = 0; k <= N / 2; k++) {
        float re = a[2 * k], im = a[2 * k + 1], pw = re * re + im * im;
        c[k + 1] = c[k] + 4.34294482f * logf(pw > 1e-20f ? pw : 1e-20f);     /* 10 log10 */
    }
    for (int k = 0; k <= N / 2; k++)
        d[k] = smooth_at(c, k, 1.01454533f) - smooth_at(c, k, 1.41421356f);    /* 2^(1/48), 2^(1/2) */
}

void cabmic_apply_into(const int32_t *ir, int n, const float db[CABMIC_BANDS], const float *beta, float delay,
                       float gain, int add, float *out)
{
    if (!ready) {
        rfft_init(&fft, N, fft_mem);
        ready = 1;
    }
    if (n > N / 2)
        n = N / 2;
    /* the IR's own detail, kept by beta (b holds it until the filter is designed) */
    if (beta && ir)
        ir_detail(ir, n, b);
    /* log magnitude of the change on the FFT bins (a real, even spectrum) -> real cepstrum */
    for (int k = 0; k <= N / 2; k++) {
        float hz = (float)k * FS / (float)N, v = cabmic_db_at(db, hz);
        if (beta && ir)
            v += cabmic_db_at(beta, hz) * b[k];
        v = v < -MAX_DB ? -MAX_DB : v > MAX_DB ? MAX_DB : v;
        a[2 * k] = v * LN10_20;
        a[2 * k + 1] = 0.0f;
    }
    rfft_inverse(&fft, a, b);
    /* fold onto positive quefrencies: the minimum-phase filter with that magnitude */
    for (int i = 1; i < N / 2; i++)
        b[i] *= 2.0f;
    for (int i = N / 2 + 1; i < N; i++)
        b[i] = 0.0f;
    rfft_forward(&fft, b, a);
    for (int k = 0; k <= N / 2; k++) {
        float m = expf(a[2 * k]), ph = a[2 * k + 1];
        a[2 * k] = m * cosf(ph);
        a[2 * k + 1] = m * sinf(ph);
    }
    /* the IR through it */
    for (int i = 0; i < N; i++)
        c[i] = i < n && ir ? (float)ir[i] * IR_SCALE : 0.0f;
    rfft_forward(&fft, c, b);
    delay = delay < 0.0f ? 0.0f : delay > 128.0f ? 128.0f : delay;
    for (int k = 0; k <= N / 2; k++) {
        float xr = b[2 * k], xi = b[2 * k + 1], hr = a[2 * k], hi = a[2 * k + 1];
        if (delay > 0.0f) {                     /* e^(-j w delay): later by `delay` samples (the IR's room is 2048) */
            float turns = (float)k / (float)N * delay;
            turns -= (float)(int)turns;
            float w = -6.28318531f * turns, cr = cosf(w), ci = sinf(w);
            float r = hr * cr - hi * ci;
            hi = hr * ci + hi * cr;
            hr = r;
        }
        b[2 * k] = xr * hr - xi * hi;
        b[2 * k + 1] = xr * hi + xi * hr;
    }
    rfft_inverse(&fft, b, c);
    for (int i = 0; i < n; i++) {
        float g = gain;
        if (i >= n - FADE)
            g *= 0.5f + 0.5f * cosf(3.14159265f * (float)(i - (n - FADE)) / (float)FADE);
        out[i] = add ? out[i] + c[i] * g : c[i] * g;
    }
}
