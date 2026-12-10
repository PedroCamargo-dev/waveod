/*
 * Pedal settings (waveod's own, see fw/settings_record.h): display brightness, tuner reference and output,
 * touch marker, the screen the pedal boots on. Loaded at start-up, applied at once when changed,
 * written to the flash on settings_save.
 */
#pragma once

#include "fw/presets.h"
#include <stdint.h>

struct settings {
    uint8_t brightness;                     /* 10..100 % */
    uint16_t a4;                            /* 430..450 Hz */
    uint8_t tuner_mute;                     /* output silenced while tuning */
    uint8_t touch_cursor;                   /* marker under the finger */
    uint8_t scene_mode;                     /* the footswitches start in scene mode (else globals fs_group) */
    uint8_t cab_original;                   /* Cab / User IR on the original's engine instead of waveod's (A / B) */
    uint8_t spill;                          /* spillover: index of settings_spill_ms (0 = off) */
    uint8_t tuner_view;                     /* the tuner's view: TUNER_NEEDLE, TUNER_STROBE or TUNER_POLY */
    uint8_t scene_manual;                   /* KNOBS NA CENA: MANUAL (else AUTO: a parameter turned while the scenes
                                               are in play becomes a scene parameter; rig.scene_auto) */
    uint8_t drum_user;                      /* the drum machine plays MEUS RITMOS place drum_user - 1 (0 = the bank's
                                               pattern, chosen in the globals shared with the original) */
    uint8_t language;                       /* the screens' language: ui/i18n.h enum i18n_lang (0 = English) */
    uint8_t ctl_list;                       /* CONTROLES opens as the list of keys (else the cards) */
    uint8_t cpu_clock;                      /* index of settings_cpu_mhz: 0 = 600 MHz, else an overclock */
    uint8_t scene_view;                     /* the scenes tab: 0 the cards, 1 the chain over the scene keys, 2 the same with
                                               BANK - / + over C / D (SETTINGS_SCENE_VIEWS) */
    uint8_t theme;                          /* the screens' colours: ui/theme.h enum theme_id (0 = Dark) */
    uint8_t home_page;                      /* the screen the pedal boots on (enum settings_home) */
};

/* GLOBAL > DISPLAY > START PAGE: the screen the pedal boots on (ui_home_page in ui.c turns it into a screen).
   LAST is the behavior without the setting: the footswitch mode it was left in. */
enum settings_home {
    SETTINGS_HOME_LAST = 0,                 /* scene_mode / globals fs_group, as before */
    SETTINGS_HOME_PRESET,
    SETTINGS_HOME_STOMP,
    SETTINGS_HOME_SCENES,
    SETTINGS_HOME_CHOICES,
};

/* The page the pedal boots on, LAST resolved: the mode it was left in (last_scene = settings.scene_mode,
   last_stomp = globals.fs_group == FS_STOMP). Always a concrete page, never LAST. */
static inline int settings_home_page(const struct settings *s, int last_scene, int last_stomp)
{
    if (s->home_page == SETTINGS_HOME_PRESET || s->home_page == SETTINGS_HOME_STOMP ||
        s->home_page == SETTINGS_HOME_SCENES)
        return s->home_page;
    return last_scene ? SETTINGS_HOME_SCENES : last_stomp ? SETTINGS_HOME_STOMP : SETTINGS_HOME_PRESET;
}

#define TUNER_NEEDLE 0                  /* one note: the needle */
#define TUNER_STROBE 1                  /* one note: the strobe */
#define TUNER_POLY   2                  /* the six strings together */
#define SETTINGS_TUNER_VIEWS 3

#define SETTINGS_LANGUAGES 32                /* stored indices kept (ui/i18n_msgs.h has how many exist) */
#define SETTINGS_SPILL_CHOICES 5
extern const uint16_t settings_spill_ms[SETTINGS_SPILL_CHOICES];     /* 0 (off), 2, 5, 10, 20 s */

#define SETTINGS_CPU_CHOICES 5
#define SETTINGS_SCENE_VIEWS 3
#define SETTINGS_THEMES 4
extern const uint16_t settings_cpu_mhz[SETTINGS_CPU_CHOICES];        /* 600, 696, 720, 792, 816 */

void settings_load(struct settings *s, const struct preset_source *src);
void settings_apply(const struct settings *s);

/* The CPU overclock (cpu_clock) is left at 600 MHz by settings_apply until this, once the watchdogs are armed
   (a hang with it on then resets the pedal, which starts again at 600 MHz: app/recovery.c). */
void settings_start_clock(const struct settings *s);

/* counts settings_apply calls (the UI redraws, and sets what it owns, when it moves) */
uint32_t settings_generation(void);

/* Write when different from what is stored. 0 = stored (or nothing to do). Mutes the audio briefly. */
int settings_save(const struct settings *s, struct preset_source *src);

/* Changed outside the settings screen: settings_poll writes it after a pause. */
void settings_touch(void);
void settings_poll(const struct settings *s, struct preset_source *src);
