/*
 * The six open strings read together, for the tuner's strummed view (docs/controls.md, 04 Tuner).
 *
 * The method is the analysis half of the multi-resolution vocoder (docs/poly_shift.md): the input goes down a
 * pyramid of half-band filters to three rates (44100 / 16, / 32 and / 64) where a frame of 256 samples tells the
 * strings' partials apart, a frame every 11.6 ms under a Hann window (a tuner can wait: the vocoder's short-fall
 * window is for its delay), a 256-point FFT. Each string is read by its second partial: the peak nearest twice its
 * nominal pitch within a semitone, its frequency from the bin's turn since the last frame (halved), kept when within
 * 65 cents. A string's reading is the median of its last frames.
 *
 * Why the second partial, and what it gives: polytune.c, docs/architecture.md. In short: on a guitar's DI the strum
 * reads every string within about a cent of the one-note tuner (dsp/pitch.h), all six ringing; the low strings'
 * harmonics that land on the B and the high E pull them by a few tenths of a cent. Those same harmonics light the
 * B and the high E when only low strings are played (a level test did not tell them from the strings).
 *
 * Pure: no clock, no engine; the caller feeds samples and reads. No libm.
 */
#pragma once

#include <stdint.h>

#include "dsp/rfft.h"

#define POLYTUNE_STRINGS 6                      /* E2 A2 D3 G3 B3 E4 */
#define POLYTUNE_RATE    22050.0f               /* the input's rate (the tuner's feed: pairs of 44.1 kHz averaged) */
#define POLYTUNE_N       256                    /* samples of a frame, at a tier's rate */
#define POLYTUNE_HIST    64                     /* frames a reading is the median of (0.74 s) */
#define POLYTUNE_STAGES  5                      /* half-bands: 22050 -> 689 Hz */
#define POLYTUNE_TIERS   3                      /* the rates frames are taken at: 2756, 1378 and 689 Hz */

struct polytune_string {
    int valid;                                  /* the string sounds and has a reading */
    float cents;                                /* against its nominal pitch, -65 .. +65 */
    float hz;
    float level;                                /* its second partial's amplitude (linear, the input's scale) */
};

struct polytune {
    float nominal[POLYTUNE_STRINGS];            /* Hz */
    int tier[POLYTUNE_STRINGS];                 /* where each string's partial is read: 0 at 2756 Hz, 1 at 1378,
                                                   2 at 689 */
    float hb[POLYTUNE_STAGES][8];               /* the half-bands' states */
    float in[8];                                /* input waiting for its eight */
    int nin;
    float ring[POLYTUNE_TIERS][POLYTUNE_N];     /* each tier's newest samples, a circle */
    int pos[POLYTUNE_TIERS], fill[POLYTUNE_TIERS], frames[POLYTUNE_TIERS];
    float prev[POLYTUNE_TIERS][POLYTUNE_N + 2]; /* the last frame's bins */
    float hann[POLYTUNE_N];
    struct rfft fft;
    uint32_t fft_mem[RFFT_MEM_WORDS(POLYTUNE_N)];
    float hz[POLYTUNE_STRINGS][POLYTUNE_HIST];  /* each string's last readings (0: none in that frame) */
    float amp2[POLYTUNE_STRINGS];               /* its peak's squared amplitude in the last frame */
    float amp_hist[POLYTUNE_STRINGS][POLYTUNE_HIST];    /* and its last frames', for a gate that does not
                                                           blink with a momentary dip */
    int at;                                     /* where the next frame's readings go */
};

/* a4: the reference (Hz). Silence, no history. */
void polytune_init(struct polytune *p, float a4);

/* The history forgotten (the input had a gap: the bins' turns across it mean nothing). */
void polytune_reset(struct polytune *p);

/* n samples at POLYTUNE_RATE, any n. Returns the frames analysed (0 or more: one every 256 samples). */
int polytune_feed(struct polytune *p, const float *x, int n);

/* Each string's reading now; returns how many of the four lower strings sound (what they are read by is no other
   string's harmonic, so they tell a strum from one string: a lone low E also lights B and the high E). */
int polytune_get(const struct polytune *p, struct polytune_string out[POLYTUNE_STRINGS]);
