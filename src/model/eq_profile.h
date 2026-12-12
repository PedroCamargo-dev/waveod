/*
 * The global EQ's profiles: EQ_PROFILES (10) EQs kept side by side, one playing. The one playing is the EQ of the
 * settings (globals.eq / eq_on, record 0, which the original firmware shares): the EQ screen and the Studio edit it,
 * and it is written to its profile with record 0 (globals_save calls eq_profile_sync). Choosing another profile (the
 * EQ screen, the Studio, a footswitch or MIDI function, a preset that names one) first writes the playing one if it
 * changed since, then puts the other in the settings' EQ: the audio engine glides there (dsp/global_eq.h), and
 * record 0 follows after the usual pause (globals_touch). Which one plays is waveod's setting (settings.eq_profile).
 *
 * Each profile is a record of waveod's store (fw/wv_store.h, WVS_MAP keys WVS_EQ_PROFILES..+9):
 *   u8 version (1), u8 EQ on, u8 name length, char name[EQ_PROFILE_NAME], u8 0, f32 eq[31] (enum eq_param)
 * A profile never stored has the factory EQ (flat, on) and the name "EQ n"; the one playing then is the settings'
 * EQ, so the EQ of a pedal from before the profiles becomes profile 1.
 *
 * A preset can name a profile (preset.eq_profile, -1 = none: the one playing stays): loading it plays that one.
 */
#pragma once

#include "fw/globals_format.h"
#include "model/settings.h"

#define EQ_PROFILE_NAME 12

/* The settings the profiles live in; the profile chosen there goes into g (when stored) and plays. Before this
   every call below does nothing. */
void eq_profile_init(struct globals *g, struct settings *s, struct preset_source *src);

int eq_profile_active(void);

/* Profile i's name (stored, or "EQ i + 1"), out with room for EQ_PROFILE_NAME + 1. */
void eq_profile_name(int i, char *out);

/* Profile i's EQ: the settings' for the one playing, else as stored (or the factory EQ). */
void eq_profile_get(int i, float eq[EQ_PARAMS], uint8_t *on);

/* Profile i plays from now on (the one playing written first when it changed). 1 = changed, 0 = it was playing
   already (or i is not a profile), -1 = the playing one could not be written (nothing changed). */
int eq_profile_select(int i);

/* The next / previous profile (d = +1 / -1), round. As eq_profile_select. */
int eq_profile_step(int d);

/* A preset loaded names profile p (-1 = none). */
void eq_profile_follow(int p);

/* Profile i's name. 0 = stored. */
int eq_profile_rename(int i, const char *name);

/* The EQ playing now copied into profile `to` (its name kept); the one playing stays. 0 = stored. */
int eq_profile_copy(int to);

/* The playing profile's record written when the settings' EQ differs from it (globals_save). 0 = stored or nothing
   to do. */
int eq_profile_sync(void);

/* Counts changes of the profile playing, their names and contents (screens redraw when it moves). */
uint32_t eq_profile_generation(void);
