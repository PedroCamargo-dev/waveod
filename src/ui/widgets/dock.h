/*
 * The dock (the rounded style, ui/theme.h): what knobs 1-3 turn, as three cards along the bottom of the screen in
 * the knobs' order. A card: the name and, at its right, where it belongs (a block's category tag), the value, and
 * a thin bar for the position in its range.
 */
#pragma once

#include "lvgl.h"

#define DOCK_CELLS 3

struct dock_cell {
    lv_obj_t *box;                  /* the card: bind the touches here */
    lv_obj_t *label, *tag, *value, *track, *fill;
    lv_obj_t *hold;                 /* where a hold bar grows (gesture_bind_hold): under the value's bar, inside
                                       the rounded corners */
    lv_obj_t *ring;                 /* the MENU knob's cursor (dock_ring); 0 unless dock_ringed */
    uint32_t label_set, value_set;  /* dock_set_fit: hashes of the texts last given (a cut one holds the dots) */
};

struct dock {
    struct dock_cell cell[DOCK_CELLS];
};

/* Along the bottom UI_DOCK_H of parent. */
void dock_create(struct dock *d, lv_obj_t *parent);
/* The same UI_DOCK_H band from y (the looper: above its footswitch cards). */
void dock_create_at(struct dock *d, lv_obj_t *parent, int y);

/* Card i: tag "" = none; frac 0..1, < 0 = no bar; tint = the colour of the tag and the bar (a category's, amber).
   quiet: a knob that turns nothing, or follows something else (the texts go grey). */
void dock_set(struct dock *d, int i, const char *label, const char *tag, const char *value, float frac,
              uint32_t tint, int quiet);

/* The same with the tag in a colour of its own (the chain screen's amber "Scene" over a category's bar). */
void dock_set_tag(struct dock *d, int i, const char *label, const char *tag, uint32_t tag_color, const char *value,
                  float frac, uint32_t tint, int quiet);

/* The same with a tag of any length (what moves a parameter: "EXP 1A", "MIDI CC 80 +"): the name gets what the tag,
   measured, leaves (40 px at least). */
void dock_set_source(struct dock *d, int i, const char *label, const char *tag, uint32_t tag_color, const char *value,
                     float frac, uint32_t tint, int quiet);

/* The same for long texts (the settings): a value too wide for its 20 px drops to 16 on the same baseline, and a name
   or a value still too wide ends in "..."; no tag. A dock set this way is set this way only. */
void dock_set_fit(struct dock *d, int i, const char *label, const char *value, float frac, uint32_t tint, int quiet);

/* Card i turns nothing: a sunk card with nothing on it (dock_set brings it back). */
void dock_empty(struct dock *d, int i);

/* A screen whose MENU cursor goes over the cards: after dock_create, the rings (hidden). dock_ring shows card i's,
   a white ring over its edge (nothing on the card moves). */
void dock_ringed(struct dock *d);
void dock_ring(struct dock *d, int i, int on);
