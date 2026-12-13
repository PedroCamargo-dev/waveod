/*
 * waveod's modulators at work (fw/preset_format.h struct preset_mods; docs/modulators.md): in the audio interrupt,
 * once per block before the chain, each modulator's value 0..1 is worked out and the parameter links that follow
 * it (routes, compiled from the control table in the main loop: model/modulation.c) write their knob words, so
 * the movement is exact to the block whatever the main loop is doing.
 *
 * A route writes off + (on - off) x curve(value), held to its parameter's range, stepped when the parameter has
 * few steps (switches, types). The main loop owns everything else: it hands over a new set (the modulators and
 * their routes) with mods_set, which takes effect at the next block.
 */
#pragma once

#include "engine/chain.h"
#include "fw/preset_format.h"

#define MOD_ROUTES 32

struct mod_route {
    uint8_t mod;                        /* 0..MOD_COUNT-1 */
    uint8_t slot, knob;
    uint8_t curve;                      /* enum control_curve */
    float off, on;                      /* the values at 0 and at 1 */
    float min, max;                     /* the parameter's range */
    float step;                         /* > 0: the values are rounded to it (a parameter with few steps) */
};

/* The modulators and routes from the next block on (copied). n = 0: nothing moves. */
void mods_set(const struct preset_mods *mods, const struct mod_route *routes, int n);

/* Start every modulator again from its start (a preset was loaded). */
void mods_restart(void);

/* Interrupt: one block. `in` = the guitar at the chain's input (interleaved stereo, for ENV and the picks), beat_ms
   the tempo. */
void mods_run(struct chain *c, const float *in, int frames, uint32_t beat_ms);

/* The value of modulator i now, 0..1 (for the screens). */
float mods_value(int i);

/* Where modulator i is (for the screens' drawings): 0..1 of its LFO cycle or SEQ step, and the cycles / steps
   done since it started. */
float mods_phase(int i);
uint32_t mods_cycle(int i);

/*
 * The ADSRs' triggers (main loop; CA_MOD links, model/control.c). A modulator's gate is open while any key holds
 * it; a tap is a press with no release to follow (a press link, the toe switch). The interrupt takes them at the
 * next block, in order: the gate goes over as a count of its edges (odd = open), so a press and a release inside
 * one block are both seen.
 *   mods_key     key (a control key) down / up on modulator `mod`
 *   mods_key_up  key let go: whatever it held (also after a change of preset or mode lost the link)
 *   mods_tap     a tap on modulator `mod`
 *   mods_active  whether modulator i's ADSR is playing (not at rest), for the LEDs
 */
void mods_key(int mod, int key, int down);
void mods_key_up(int key);
void mods_tap(int mod);
int mods_active(int i);
int mods_stage(int i);                  /* enum mod_stage of modulator i's ADSR (the drawings) */
float mods_pick_db(int i);              /* the peak of the last pick modulator i heard, dB (-127: none yet) */

float mods_level_db(int i);             /* the input's level as modulator i's pick detector follows it, dB */

/*
 * The pick detector (an ADSR in PICK mode, PICK): a block whose peak reaches the threshold (an ADSR's `thresh`,
 * PICK's `soft` - PICK_FLOOR_DB) and is 6 dB over the input's level followed so far (5 ms up, 80 ms down) is a pick,
 * at most one per 30 ms. PICK takes the loudest block in the pick's first 8 ms.
 */
#define PICK_RISE    2.0f               /* a pick's block over the level followed (6 dB) */
#define PICK_GUARD_MS 30
#define PICK_WINDOW_MS 8

/* An ADSR stage's bend at x 0..1 (its curve c, -100..100), as the engine plays it: 0 at 0, 1 at 1. */
float mod_bend(int c, float x);

/* One modulator's next value, for the tests: the state of one modulator advanced by `frames`. An ADSR takes its
   trigger from `edges` / `taps`, which the caller moves on (mods_run from mods_key / mods_tap). */
enum mod_stage { MST_IDLE, MST_ATTACK, MST_DECAY, MST_SUSTAIN, MST_RELEASE };
struct mod_state {
    float phase;                        /* 0..1 of an LFO cycle or a SEQ step */
    uint32_t cycle;                     /* cycles / steps done */
    float from, to;                     /* random: the last and the next value */
    float env;                          /* ENV: the level followed */
    float value;
    uint32_t seed;
    /* ADSR */
    uint8_t edges, taps;                /* the trigger: gate edges (odd = open) and taps so far */
    uint8_t edges_seen, taps_seen;      /* ... those already played */
    uint8_t stage;                      /* enum mod_stage */
    uint8_t shot;                       /* plays through to the release on its own (SHOT, a tap) */
    uint8_t open;                       /* the gate as this modulator holds it (HOLD, LATCH) */
    float start;                        /* the value the stage started from (PICK: the slide's) */
    float t;                            /* samples into the stage */
    /* the pick detector (ADSR in PICK mode, PICK) */
    float slow;                         /* the input's level, followed in 5 ms up, 80 ms down */
    uint32_t since;                     /* samples since the last pick */
    float peak;                         /* PICK: the loudest block since the pick, while `since` < its window */
    float target;                       /* PICK: the value of the last pick */
    float pick_db;                      /* the last pick's peak, dB (the screens) */
};
void mod_reset(struct mod_state *s, const struct preset_mod *m);
float mod_step(struct mod_state *s, const struct preset_mod *m, const float *in, int frames, uint32_t beat_ms);
