/*
 * The tone capture's analysis on the PC: the Welch PSD (dsp/psd.h), the minimum-phase FIR (dsp/minphase.h), and the
 * host program that tools/check_tonecap.py drives for the numpy reference.
 */
#include "dsp/minphase.h"
#include "dsp/psd.h"
#include "test.h"
#include <math.h>
#include <string.h>

#define RATE 44100.0f

static void test_psd(void)
{
    static uint32_t mem[RFFT_MEM_WORDS(PSD_N)];
    static struct psd p;                /* ~37 KB: static, not on the test's stack */
    float out[PSD_BINS];
    CHECK(psd_init(&p, mem, RFFT_MEM_WORDS(PSD_N) - 1) != 0, "refuse less than the FFT's tables");
    CHECK(psd_init(&p, mem, RFFT_MEM_WORDS(PSD_N)) == 0, "psd init");

    static float x[PSD_N * 4];
    for (int i = 0; i < PSD_N * 4; i++)
        x[i] = sinf(2 * 3.14159265f * 441.0f * i / 44100.0f);
    psd_reset(&p);
    CHECK(psd_windows(&p) == 0, "a reset instance has no windows");
    for (int i = 0; i < 4; i++)
        psd_push(&p, x + i * PSD_N, PSD_N);
    psd_power(&p, out);
    int peak = 0;
    for (int i = 1; i < PSD_BINS; i++)
        if (out[i] > out[peak])
            peak = i;
    float hz = peak * 44100.0f / PSD_N;
    CHECK(fabsf(hz - 441.0f) < 2 * 44100.0f / PSD_N, "peak at 441 Hz, got %.1f", hz);
    CHECK(psd_windows(&p) == 7, "50%% overlap: 7 windows from 4 blocks, got %d", psd_windows(&p));

    /* the same samples in ragged blocks: the same windows, the same power (the tail is kept between pushes) */
    static float out2[PSD_BINS];
    psd_reset(&p);
    for (int i = 0; i < PSD_N * 4; i += 100)
        psd_push(&p, x + i, i + 100 <= PSD_N * 4 ? 100 : PSD_N * 4 - i);
    psd_power(&p, out2);
    CHECK(psd_windows(&p) == 7 && memcmp(out, out2, sizeof out) == 0, "ragged pushes: %d windows, same power",
          psd_windows(&p));

    /* silence: no power anywhere (and a half window has not been analysed) */
    psd_reset(&p);
    for (int i = 0; i < PSD_N / 2; i++)
        x[i] = 0.0f;
    psd_push(&p, x, PSD_N / 2);
    CHECK(psd_windows(&p) == 0, "a partial window is not counted");
    psd_power(&p, out);
    int zero = 1;
    for (int i = 0; i < PSD_BINS; i++)
        zero &= out[i] == 0.0f;
    CHECK(zero, "no windows: every bin zero");
}

/* The response of a FIR at `hz`, in dB, evaluated on the n-point spectrum's grid. */
static float fir_db_at(const float *taps, int n_taps, float hz)
{
    double re = 0, im = 0;
    for (int i = 0; i < n_taps; i++) {
        double a = 2.0 * 3.14159265358979 * hz * (double)i / RATE;
        re += taps[i] * cos(a);
        im -= taps[i] * sin(a);
    }
    return (float)(10.0 * log10(re * re + im * im));
}

static void test_minphase(void)
{
    static uint32_t mem[MINPHASE_MEM_WORDS(PSD_BINS)];      /* ~30 KB: static, not on the test's stack */
    static float mag[PSD_BINS], fir[MINPHASE_TAPS];
    for (int i = 0; i < PSD_BINS; i++)
        mag[i] = 1.0f;
    CHECK(minphase_fir(mag, PSD_BINS, fir, MINPHASE_TAPS, mem, MINPHASE_MEM_WORDS(PSD_BINS) - 1) != 0,
          "refuse less than the tables and the two slabs");
    CHECK(minphase_fir(mag, PSD_BINS, fir, MINPHASE_TAPS, mem, MINPHASE_MEM_WORDS(PSD_BINS)) == 0, "minphase");
    CHECK(fabsf(fir[0] - 0.99f) < 1e-3f, "unity at 0, got %.4f", fir[0]);
    float e = 0;
    for (int i = 1; i < MINPHASE_TAPS; i++)
        e += fir[i] * fir[i];
    CHECK(e < 1e-4f, "no tail, energy %.2g", e);

    /* a shelf of +6 dB above 2 kHz, over half an octave: the shape survives the peak normalisation (which sets the
       overall gain, not the curve), and the minimum phase puts the peak of the response at the first tap */
    for (int k = 0; k < PSD_BINS; k++) {
        float hz = (float)k * RATE / (float)PSD_N, oct = 0.0f;
        if (hz > 1.0f) {
            oct = (logf(hz / 2000.0f) + 0.25f) / 0.5f;
            oct = oct < 0 ? 0 : oct > 1 ? 1 : oct;
        }
        mag[k] = expf(6.0f * oct * 0.11512925f);           /* dB -> amplitude: ln(10) / 20 */
    }
    CHECK(minphase_fir(mag, PSD_BINS, fir, MINPHASE_TAPS, mem, MINPHASE_MEM_WORDS(PSD_BINS)) == 0, "shelf");
    int peak = 0;
    for (int i = 1; i < MINPHASE_TAPS; i++)
        if (fabsf(fir[i]) > fabsf(fir[peak]))
            peak = i;
    CHECK(peak == 0, "minimum phase: the peak at the first tap, got %d", peak);
    float lo = fir_db_at(fir, MINPHASE_TAPS, 100.0f), hi = fir_db_at(fir, MINPHASE_TAPS, 10000.0f);
    CHECK(fabsf((hi - lo) - 6.0f) < 0.5f, "+6 dB above 2 kHz: %.2f dB", hi - lo);
}

void test_capture_math(void)
{
    test_psd();
    test_minphase();
}

/*
 * IN: float32 samples. OUT: float32 PSD_BINS, the mean power per bin (the incomplete window at the end of IN is
 * dropped, as the capture's last partial window is). tools/check_tonecap.py --psd generates IN and compares OUT.
 */
int psd_apply(const char *in_path, const char *out_path)
{
    FILE *in = fopen(in_path, "rb"), *out = fopen(out_path, "wb");
    if (!in || !out)
        return 1;
    static uint32_t mem[RFFT_MEM_WORDS(PSD_N)];
    static struct psd p;
    static float chunk[PSD_N], bins[PSD_BINS];
    if (psd_init(&p, mem, RFFT_MEM_WORDS(PSD_N)) != 0)
        return 1;
    size_t n;
    while ((n = fread(chunk, sizeof *chunk, PSD_N, in)) > 0)
        psd_push(&p, chunk, (int)n);
    psd_power(&p, bins);
    int ok = fwrite(bins, sizeof *bins, PSD_BINS, out) == PSD_BINS;
    fclose(in);
    fclose(out);
    return ok ? 0 : 1;
}

/*
 * IN: float32 PSD_BINS, the linear magnitude of bins 0..PSD_N/2. OUT: float32 MINPHASE_TAPS, the minimum-phase FIR
 * with the peak at 0.99. tools/check_tonecap.py --minphase generates IN and compares OUT.
 */
int minphase_apply(const char *in_path, const char *out_path)
{
    FILE *in = fopen(in_path, "rb"), *out = fopen(out_path, "wb");
    if (!in || !out)
        return 1;
    static uint32_t mem[MINPHASE_MEM_WORDS(PSD_BINS)];
    static float mag[PSD_BINS], taps[MINPHASE_TAPS];
    int ok = fread(mag, sizeof *mag, PSD_BINS, in) == PSD_BINS &&
             minphase_fir(mag, PSD_BINS, taps, MINPHASE_TAPS, mem, MINPHASE_MEM_WORDS(PSD_BINS)) == 0 &&
             fwrite(taps, sizeof *taps, MINPHASE_TAPS, out) == MINPHASE_TAPS;
    fclose(in);
    fclose(out);
    return ok ? 0 : 1;
}
