/*
 * The jacks' own volumes and what the MASTER knob turns (Settings › Input and output › Volumes, scr_volumes.c;
 * settings.io_vol / master_out).
 *
 * FX RETURN and the outputs have a volume 0..100 on the MASTER knob's curve, (v / 100)^2: 100 is the jack as it
 * comes (the original's levels, bit for bit), 50 is -12 dB, 0 silence. The return is scaled where it is read, before
 * anything else; the outputs (OUT L, OUT R, FX SEND) on their way to the converters, after MASTER. They act whatever
 * the routing: with the plain modes the FX loop jacks are an FX Loop block's, with rows of their own ("expanded": a
 * row from the FX return, a row into the FX send) they are inputs and outputs like the others. INPUT and AUX IN have
 * no volume here: the screen's cards for them set the global Input level and AUX level (struct globals).
 *
 * MASTER turns L and R together at the knob's level alone, as on the original (MASTER_LR_SAME, "L = R", the
 * default: the same level on both, their volumes kept on the screen for MASTER_LR); or L and R together, each at
 * its own volume (MASTER_LR, "L + R": the knob keeps the ratio between them);
 * or one output alone (MASTER_L, MASTER_R, MASTER_SEND), whose volume is then the knob's only, while the other two
 * follow only their volume on the screen. A change of what MASTER turns moves no output's level:
 *   - an output leaving the knob takes the level it had as its volume on the screen;
 *   - the outputs coming under it keep their level too: the knob is held at the level they had (for L and R
 *     together, the louder of the two, the other's volume then the ratio between them) until it is turned past
 *     that point (or within 2 % of it), when it takes over. Until then the outputs stay where they were.
 *   - the exceptions, where L and R cannot both keep their level: to L = R the knob is held at the quieter of the
 *     two (the louder comes down to it, nothing gets louder); from L = R back to L + R the volumes kept come back,
 *     the louder at the knob's level and the other at its ratio to it.
 * The hold is a setting (settings.master_hold, whole percents, stored with the others): after a power cycle the knob
 * is still held at that level, unless it already stands there, so no output comes back louder than it was. From the
 * start (settings_apply, before the knob is first read) the engine plays the held level; the first reading says
 * from which side the knob has to reach it.
 */
#pragma once

#include "model/settings.h"

/* The settings' volumes, MASTER's outputs and MASTER's level (held, or where the knob was last read) to the audio
   engine, in one update (settings_apply). */
void io_volume_apply(const struct settings *s);

/* The MASTER knob where it is now (0..1, from the main loop): to the engine, or held (above). 1 = the hold ended
   here (s->master_hold cleared: the caller stores the settings), else 0. */
int io_volume_knob(struct settings *s, float master);

/* MASTER turns `out` (enum master_out) from now on; s's volumes and hold change as above so that no output jumps.
   1 = changed. */
int io_volume_target(struct settings *s, int out);

/* The knob is held (it turns nothing until it reaches *at, 0..100). */
int io_volume_held(const struct settings *s, int *at);

/* What output `jack` (JACK_OUT_L..) is at now, 0..100 on the volumes' curve: its volume, or for the output MASTER
   turns alone, the knob's level. */
int io_volume_level(const struct settings *s, int jack);

/* MASTER turns this output (alone or with the other main output). */
int io_volume_on_knob(const struct settings *s, int jack);

/* MASTER turns this output at the knob's level only (alone, or L = R): its volume on the screen does nothing. */
int io_volume_knob_only(const struct settings *s, int jack);
