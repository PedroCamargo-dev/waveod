/*
 * The virtual mic of waveod's Cab / IR engine (engine/cabir.h): where a mic in front of the speaker would be,
 * applied to an IR captured at one place.
 *
 * The curves (cabmic_tables.c, tools/gen_cabmic.py) are how the response changes when the mic moves, measured
 * on banks of real cab IR captures (how well they predict real captures: docs/cab.md): 4 positions from the dust
 * cap to the edge of the cone, 6 distances from the grille outwards, on axis and 45 degrees. A factory IR is
 * taken to be captured at the second position and the second distance, on axis. Two parts:
 *   trend  the median change over 46 cabs, 1/6-octave bands: what every cab does (the highs falling above ~1 kHz
 *          towards the edge of the cone, the dips of the bounce between mic and baffle further out);
 *   beta   how much of the IR's own fine detail stays: that detail (its 1/24-octave response minus its 1-octave
 *          one) belongs to the place it was captured at, and about half of it goes when the mic moves far.
 *
 * Knobs (in the slot's knob array, free in the original's Cab / IR entries; 0 = the IR as captured, so older
 * presets sound as before):
 *   POSITION  -100 (centre of the dust cap) .. 0 .. +100 (edge of the cone)
 *   DISTANCE  -100 (on the grille) .. 0 .. +100 (far)
 *   ANGLE     0 .. 45 degrees
 *   TYPE      0 = the mic the IR was captured with, 1.. = cabmic_type_names[TYPE - 1]
 * The change is turned into a minimum-phase filter (real cepstrum, 2048 points) and convolved into the IR.
 *
 * A mic type is that mic's response against the median of the 12 (the mic of a factory IR is not known;
 * the factory IRs look like that median, not like any one mic: docs/cab.md), and with a type the
 * position / distance / angle curves are that mic's own.
 *
 * A second mic (B, engine/cabir.h) has the same four settings in other knob words (CABMIC_KNOB_B_*): knob words
 * 12-14 are zero in every preset of the original's, 0 / 2 / 3 / 4 / 7 hold other effects' values in some, which the
 * preset loader clears while mic B is off (model/rig.c).
 */
#pragma once

#include <stdint.h>

#define CABMIC_BANDS        57                  /* 1/6 octaves, 25 Hz .. 16 kHz */
#define CABMIC_DB(v)        ((float)(v) * 0.01f)        /* a trend table's int16 */
#define CABMIC_BETA(v)      ((float)(v) * 0.0001f)      /* a beta table's int16 */
#define CABMIC_POSITIONS    4
#define CABMIC_DISTANCES    6
#define CABMIC_REF          1                   /* position / distance step of a factory IR */
#define CABMIC_TYPES        5                   /* mic types besides the captured one (tools/gen_cabmic.py --mics) */
#define CABMIC_PARAMS       4                   /* knobs of one virtual mic */

enum { CABMIC_KNOB_POSITION = 8, CABMIC_KNOB_DISTANCE = 9, CABMIC_KNOB_ANGLE = 10, CABMIC_KNOB_TYPE = 11 };
enum { CABMIC_KNOB_B_POSITION = 14, CABMIC_KNOB_B_DISTANCE = 0, CABMIC_KNOB_B_ANGLE = 2, CABMIC_KNOB_B_TYPE = 3 };

/* one mic's settings, as the knobs hold them */
struct cabmic_mic {
    float position, distance, angle, type;
};

/* mic A (b = 0) or B (b = 1) of the knobs */
void cabmic_of(const float *knobs, int b, struct cabmic_mic *m);

extern const float cabmic_bands[CABMIC_BANDS];
extern const int16_t cabmic_position[CABMIC_POSITIONS][CABMIC_BANDS];
extern const int16_t cabmic_distance[CABMIC_DISTANCES][CABMIC_BANDS];
extern const int16_t cabmic_angle[2][CABMIC_BANDS];
extern const int16_t cabmic_beta_position[CABMIC_POSITIONS][CABMIC_BANDS];
extern const int16_t cabmic_beta_distance[CABMIC_DISTANCES][CABMIC_BANDS];
extern const int16_t cabmic_beta_angle[2][CABMIC_BANDS];
extern const char *const cabmic_type_names[CABMIC_TYPES];
extern const int16_t cabmic_type_curve[CABMIC_TYPES][CABMIC_BANDS];
extern const int16_t cabmic_type_position[CABMIC_TYPES][CABMIC_POSITIONS][CABMIC_BANDS];
extern const int16_t cabmic_type_distance[CABMIC_TYPES][CABMIC_DISTANCES][CABMIC_BANDS];
extern const int16_t cabmic_type_angle[CABMIC_TYPES][2][CABMIC_BANDS];

/* The mic type of the knobs (mic A): 0 = as captured, 1..CABMIC_TYPES; of a TYPE knob's value. */
int cabmic_type(const float *knobs);
int cabmic_type_of(float knob);

/* The step (0..steps - 1, fractional) a POSITION / DISTANCE knob stands for, and the knob of a step. */
float cabmic_step(float knob, int steps);
float cabmic_knob(float step, int steps);

/* 1 when the knobs (mic A) / a mic leave the IR as it is */
int cabmic_neutral(const float *knobs);
int cabmic_mic_neutral(const struct cabmic_mic *m);

/* The change the knobs (mic A) / a mic make, dB per band (relative to the IR as captured): the trend, what every
   cab does (what the MIC screen and the Studio draw). */
void cabmic_curve(const float *knobs, float db[CABMIC_BANDS]);
void cabmic_mic_curve(const struct cabmic_mic *m, float db[CABMIC_BANDS]);

/* How much of the IR's own fine detail a mic keeps, per band (0 = all of it, -1 = none; 0 at the captured place). */
void cabmic_mic_beta(const struct cabmic_mic *m, float beta[CABMIC_BANDS]);

/* The change at frequency hz (the bands interpolated on a log scale), dB. */
float cabmic_db_at(const float db[CABMIC_BANDS], float hz);

/* The IR (n int32, 24-bit) with the change applied (the trend only), as floats of the same scale (x 2^-23
   applied): out gets `n` samples. Main loop only (shared scratch). */
void cabmic_apply(const int32_t *ir, int n, const float db[CABMIC_BANDS], float *out);

/* The same with the IR's own detail scaled by beta too (0 = no beta: the trend only), the result also `delay`
   samples later (fractional, 0 .. 128: a phase ramp on the spectrum) and times `gain`, added into `out`
   (add = 1) or written (add = 0). */
void cabmic_apply_into(const int32_t *ir, int n, const float db[CABMIC_BANDS], const float *beta, float delay,
                       float gain, int add, float *out);
