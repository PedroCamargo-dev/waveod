/*
 * Welch power spectral density of a signal, for the tone capture's analysis: windows of PSD_N samples through a Hann
 * window with 50% overlap, a real FFT of each, and the mean of |X|^2 per bin over the windows.
 *
 * Main-loop code (not the audio interrupt): the caller owns the instance and the FFT's tables, as dsp/rfft.h's
 * callers do; there is no allocation and no static state. The signal is pushed in blocks as it arrives, so a capture
 * of any length is analysed without buffering it whole.
 */
#pragma once

#include "dsp/rfft.h"

#define PSD_N    2048                       /* points: 21.5 Hz bins at 44.1 kHz, a 46 ms window */
#define PSD_BINS (PSD_N / 2 + 1)

struct psd {
    struct rfft fft;                        /* the tables in the caller's mem */
    float win[PSD_N];                       /* Hann */
    float buf[PSD_N];                       /* the raw samples of the window being filled */
    float x[PSD_N];                         /* buf through win */
    float re[PSD_N + 2];                    /* the spectrum of x */
    float acc[PSD_BINS];                    /* the sum of |X|^2 over the complete windows */
    int fill;                               /* samples in buf: PSD_N processes a window */
    int windows;                            /* complete windows so far (the mean's denominator) */
};

/* Set up on `mem` (RFFT_MEM_WORDS(PSD_N) words, the caller's), then reset. 0, or -1 on bad arguments. */
int psd_init(struct psd *p, const uint32_t *mem, int mem_words);

/* Forget the signal: no windows and the accumulators at zero (the tables and the window stay). */
void psd_reset(struct psd *p);

/* Add `frames` samples. Once PSD_N are gathered the window is analysed and its second half kept as the next
   window's start (50% overlap); whichever samples do not complete a window stay for the next call. */
void psd_push(struct psd *p, const float *x, int frames);

/* The mean power per bin, out[PSD_BINS] (all zero before the first complete window). The scale is the windowed
   FFT's: a sine of amplitude A reads A^2 sum(w)^2 / 4 at its bin, not A^2. */
void psd_power(const struct psd *p, float *out);

/* The complete windows so far (psd_power's denominator). */
int psd_windows(const struct psd *p);
