/*
 * Monophonic pitch detection for the tuner: YIN (de Cheveigné & Kawahara, 2002) on a window of the input.
 * pitch_detect is the guitar's: the input decimated to 22.05 kHz, 52 Hz (below a drop-A low string) to 1.1 kHz.
 * pitch_detect_cfg takes the rate, the window and the range of periods: the tuner's long analysis (model/tuner.c),
 * beside pitch_detect on every note, runs it at 11.025 kHz down to 25 Hz (a five-string bass's low B).
 */
#pragma once

#define PITCH_RATE   22050.0f
#define PITCH_N      1024                   /* samples analysed per estimate (46 ms) */

struct pitch_result {
    float hz;                               /* 0 = no pitch */
    float clarity;                          /* 1 - YIN aperiodicity, 0..1 */
    float level;                            /* RMS of the window */
};

/* What one analysis covers. The window is x[0 .. window + tau_max]: n = window + tau_max + 1 samples at least.
   A period is looked for from tau_min to tau_max samples (rate / tau_max is the lowest pitch). */
struct pitch_cfg {
    float rate;                             /* Hz */
    int n;                                  /* samples analysed (the level is their RMS) */
    int window;                             /* the integration window, about the longest period or more */
    int tau_min, tau_max;
};

#define PITCH_TAU_LIMIT 448                 /* the largest tau_max a pitch_cfg may have */

/* Analyse PITCH_N samples at PITCH_RATE (oldest first), the guitar's range. */
void pitch_detect(const float *x, struct pitch_result *out);

/* Analyse c->n samples (oldest first). */
void pitch_detect_cfg(const float *x, const struct pitch_cfg *c, struct pitch_result *out);

/* log2 for positive x, accurate to well under 0.01 cent (no libm on the pedal). */
float pitch_log2(float x);
