/*
 * The dock (the rounded style, ui/theme.h): what knobs 1-3 turn, as three cards along the bottom of the screen in
 * the knobs' order. A card: the name and, at its right, where it belongs (a block's category tag), the value, and
 * a thin bar for the position in its range.
 */
#pragma once

#include "lvgl.h"
#include "ui/gesture.h"
#include "ui/widgets/param_bar.h"

#define DOCK_CELLS 3
#define DOCK_ARROW_W 32             /* the pager's arrows at the ends of the cards */

struct dock_cell {
    lv_obj_t *box;                  /* the area: bind the touches here */
    struct param_bar bar;           /* the parameter: the compact form of the home's bar */
    lv_obj_t *ring;                 /* the MENU knob's cursor (dock_ring); 0 unless dock_ringed */
};

struct dock {
    struct dock_cell cell[DOCK_CELLS];
    int card_w;                     /* the width the cards were laid with */
};

/* Along the bottom UI_DOCK_H of parent. */
void dock_create(struct dock *d, lv_obj_t *parent);
/* The same UI_DOCK_H band from y (the looper: above its footswitch cards). */
void dock_create_at(struct dock *d, lv_obj_t *parent, int y);
/* The same from y, the cards between `inset` and UI_W - inset (the parameter pager's arrows in the gutters). */
void dock_create_inset(struct dock *d, lv_obj_t *parent, int y, int inset);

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

/* The parameter pager: an arrow at each end of the dock cards, the previous at the left and the next at the right.
   Tapping one calls fn with tag -1 / +1. An arrow is dim when there is no page in that direction (and both are
   dim with a single page): the arrows themselves say when the parameters go on. No page numbers. */
struct dock_pager {
    lv_obj_t *left, *right;
    lv_obj_t *left_icon, *right_icon;
};

/* At y (the same y as the dock), the arrows in DOCK_ARROW_W bands at the screen's ends. */
void dock_pager_create(struct dock_pager *p, lv_obj_t *parent, int y, gesture_handler fn);

/* page 0..pages-1: the left arrow lit while there is a page before, the right while there is one after. */
void dock_pager_refresh(struct dock_pager *p, int page, int pages);

/* Show or hide both arrows (a screen whose dock is taken by something else). */
void dock_pager_show(struct dock_pager *p, int on);
