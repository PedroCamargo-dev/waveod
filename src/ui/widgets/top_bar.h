/*
 * The bar at the top of every screen, one set of objects on the top layer shared by all screens: a row of buttons a
 * finger's height with a ladder of LED segments at each end (IN on the left; OUT L, OUT R and the DSP load on the
 * right). Main screens: ≡ (the MENU screen), the footswitch mode (tap = a chooser of PRESET / STOMP / CENAS), the
 * preset (number, name, BPM / VOL), the scene (C1..C4: on the chain tab, and on the others while the scenes are in
 * play) and SAVE; the other screens: "‹", the screen's title and, on the block screens, the scene.
 *
 * Touch: ≡ = MENU, the mode = the chooser (a mode = its tab), the preset: swipe = next / previous, tap = the presets
 * list; BPM / VOL = tempo and volume on the chain screen (again = back to the block); the scene: tap = the scene
 * menu (a scene = play and edit it, COPIAR PARA, RENOMEAR, DESFAZER), swipe = previous / next scene; SAVE (lit while
 * the preset has unsaved changes) = the SAVE button, "‹" = the EXIT button.
 */
#pragma once

#include "ui/ui_internal.h"

void top_bar_init(void);
void top_bar_retheme(void);            /* after theme_set + theme_recolour: what goes by name */

/* Main screens (PRESET, STOMP, CENAS, CHAIN, TUNER): ≡, the mode (framed when `active` is its tab), the preset. */
void top_bar_tabs(enum screen_id active);

/* After top_bar_tabs: BPM / VOL lit (the chain screen is showing tempo and volume). */
void top_bar_tempo(int lit);

/* Other screens: back button and title, like "EDIT · PÓS". */
void top_bar_sub(const char *title);

/* The same with a line of small grey text under the title (what the screen is about, a hint); the title moves up
   over it. note 0 or "" = no second line (top_bar_sub). */
void top_bar_sub_note(const char *title, const char *note);
/* The same with the note in a colour of its own (a problem's: amber). */
void top_bar_sub_note_col(const char *title, const char *note, uint32_t col);

/* After top_bar_sub: the scene button at the right end (the screens that edit a block). */
void top_bar_scene(void);

/* After top_bar_sub: a button at the right end switching between a screen's two views (CONTROLES: the cards and the
   list); it draws the other one (a list while the cards show, cards while the list does); a tap calls fn. */
void top_bar_view(int list, void (*fn)(void));

/* After top_bar_sub: the three footswitch modes as buttons left of the view button, `shown` (0..2, enum fs_mode)
   framed; the icon of the one the footswitches play now is amber. A tap calls fn with its mode. */
void top_bar_modes(int shown, void (*fn)(int mode));

/* After top_bar_sub: the numbers 1..n (4 at most) as segments at the right end, `shown` (0..n-1) chosen, those in
   `quiet` (bit i) grey (the modulators: 1-4, the ones off grey). A tap calls fn with its index. */
void top_bar_numbers(int n, int shown, unsigned quiet, void (*fn)(int i));

/* After top_bar_sub: a switch at the right end, its name and its state ("Follow the preset tempo  Off"), amber while
   on; a tap calls fn. */
void top_bar_switch(const char *label, const char *value, int on, void (*fn)(void));

/* The segments, the pills and the state below stand at the right end in the order they are asked for: each one
   after the first goes left of the one before (a key's links: its state, then the modes as segments). */

/* After top_bar_sub: a row of words at the right end as segments ("Page 1", "Page 2"), `shown` chosen; a tap calls fn
   with its index. */
void top_bar_segments(const char *const *texts, int n, int shown, void (*fn)(int i));
/* The width top_bar_segments gives those texts. */
int top_bar_segments_width(const char *const *texts, int n);

/* After top_bar_sub: up to three pills at the right end, the first at the left. A pill: its words, an icon or 0 (with
   one the words are 16 px, else 14), and its look: quiet (grey words), plain (white) or lit (amber). A tap calls fn
   with its index and held 0; the first pill also takes a hold (its bar fills), held 1. */
enum top_pill_look { TOP_PILL_QUIET, TOP_PILL_PLAIN, TOP_PILL_LIT };
struct top_pill {
    const char *text;
    const lv_image_dsc_t *icon;
    int look;                       /* enum top_pill_look */
};
void top_bar_pills(const struct top_pill *p, int n, void (*fn)(int i, int held));

/* After top_bar_sub: a state at the right end, grey words after a dot of colour `dot` (0 = no dot); no button
   ("Blues OD is on"). */
void top_bar_status(const char *text, uint32_t dot);
/* The same, `shorter` in its place when `text` would leave less than `keep` px between the title and it (for what is
   asked for after it). */
void top_bar_status_or(const char *text, const char *shorter, uint32_t dot, int keep);

/* The mode chooser and the scene menu: MENU turns / press pick, EXIT closes (or leaves COPIAR PARA); 1 = consumed.
   Closed on a screen change. */
int top_bar_input(const struct input_event *ev);
void top_bar_close(void);

/* Once per loop, after the screen's refresh and before drawing: on the other screens, the scene, the view button,
   the modes and the numbers the refresh did not ask for again go, and the title takes the width they leave. */
void top_bar_commit(void);

/* Peaks since the last call, 0..1 of full scale (IN, OUT L, OUT R and the preset's RMS), the slowest audio block
   (ms) and the effects' memory in % (pools_percent; the MENU screen shows it); call at a steady rate (ballistics
   are per call). */
void top_bar_meters(float in, float out_l, float out_r, float preset, float block_ms, int mem_percent);

/* The DSP load in %, for the MENU screen's numbers (the bar shows it as a ladder). */
int top_bar_dsp_percent(float block_ms);

/* The meters' scale: 0..1 for a peak, on the bar's dB scale. A screen that shows a level of its own uses this so
   its bar reads like the meters above it (the capture screen's RETURN level). */
float top_bar_meter_pos(float peak);
