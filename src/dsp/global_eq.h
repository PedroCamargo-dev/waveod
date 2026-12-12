/*
 * The original's global EQ (FUN_00029634), after the effect chain: low cut, low shelf, four peaking bands,
 * high shelf and high cut in series, each with its own switch, then the level (50 = unity, ramped by 1e-4 per
 * sample). The parameters are the 31 floats of the settings record (fw/globals_format.h, enum eq_param).
 *
 * global_eq_process is the original's, bit for bit (tools/check_dsp.py): coefficients recomputed when a stage's
 * frequency, Q or gain changes, whether the EQ is on or not; the filters and the level only run while it is on, and
 * a change is heard at once.
 *
 * global_eq_run is what the audio engine plays (waveod's): the same stages and arithmetic on the outputs chosen (L,
 * R, the FX send, any of them; the send is one channel, the left of its buffer), with no step when something
 * changes. Every change of the parameters (a profile chosen, a knob turned, the EQ or a stage switched) glides there
 * in GEQ_GLIDE blocks: frequencies on a log scale, Q and gains in a line, the coefficients designed again every
 * block. A stage switched off glides to doing nothing (a shelf or a band to 0 dB, the low cut down to 19 Hz, the
 * high cut up to 20001 Hz) and then stops; one switched on starts from there, its filters empty. The whole EQ off
 * is every stage off and the level at 50: once there it runs no more, and the signal is untouched. An output coming
 * under the EQ, or leaving it, fades from one to the other in GEQ_FADE blocks. Held still, with L and R chosen, it
 * gives global_eq_process's bits.
 */
#pragma once

#include "dsp/biquad.h"
#include "fw/globals_format.h"

#define GEQ_STAGES 8
#define GEQ_FRAMES 64                   /* largest block global_eq_run takes */
#define GEQ_GLIDE  16                   /* blocks a change takes (23 ms) */
#define GEQ_FADE   8                    /* blocks an output takes to come under the EQ or leave it (12 ms) */

/* the outputs, bits: L, R, FX send */
enum { GEQ_OUT_L = 1, GEQ_OUT_R = 2, GEQ_OUT_SEND = 4, GEQ_OUT_ALL = 7 };
#define GEQ_OUTS 3
#define GEQ_OUT_DEFAULT (GEQ_OUT_L | GEQ_OUT_R)

struct global_eq {
    float seen[EQ_PARAMS];          /* parameters the coefficients were computed for */
    int valid;
    struct biquad_coef coef[GEQ_STAGES];
    struct biquad_state state[GEQ_STAGES][GEQ_OUTS];    /* L, R (global_eq_process: those two), FX send */
    float level;                    /* current gain (target = EQ_LEVEL / 100) */
    /* global_eq_run */
    float cur[EQ_PARAMS];           /* where the glide is: what the coefficients are designed for */
    float from[EQ_PARAMS], to[EQ_PARAMS];
    float span[GEQ_STAGES];         /* ln(to / from) of each stage's frequency */
    float wet[GEQ_OUTS];            /* how much of each output is the EQ's (0..1) */
    float dry[GEQ_OUTS][GEQ_FRAMES];
    uint8_t left;                   /* blocks of the glide to go */
    uint8_t lit;                    /* stages that ran in the last block (bit = stage) */
    uint8_t running;                /* 0: the EQ does nothing (off, and got there) */
    uint8_t started;
};

void global_eq_init(struct global_eq *eq);

/* Process `frames` interleaved stereo frames in place (nothing changes while `on` is 0). */
void global_eq_process(struct global_eq *eq, float *io, int frames, const float params[EQ_PARAMS], int on);

/* The engine's EQ: io (L / R, interleaved) and send (the FX send's interleaved buffer, its left channel; may be 0
   when outs has no GEQ_OUT_SEND) in place, on the outputs in `outs` (GEQ_OUT_* bits), up to GEQ_FRAMES frames. */
void global_eq_run(struct global_eq *eq, float *io, float *send, int frames, const float params[EQ_PARAMS], int on,
                   unsigned outs);

/* Magnitude in dB of the stages that are switched on, at `hz` (for drawing the curve). */
float global_eq_response_db(const float params[EQ_PARAMS], float hz);
