/*
 * The pedal's parameter, in one place (the Presets tab's three bars and every screen that shows a value): the value
 * in amber over a thin line with the filled part, the target under it ("DRV VOLUME"), no card around it. The same
 * metrics everywhere, so the home's bars, the global's foot and the dock cannot drift apart.
 */
#pragma once

#include "lvgl.h"

#define PARAM_BAR_H       54        /* from the value's top to the label's bottom (the home and the global) */
#define PARAM_BAR_H_SMALL 40        /* the dock's, where the screen needs the room */
#define PARAM_VALUE_Y 0
#define PARAM_LINE_Y  27
#define PARAM_LABEL_Y 36
#define PARAM_BAR_H2  2             /* the line's thickness */

struct param_bar {
    lv_obj_t *box;                  /* the touch area (the whole bar) */
    lv_obj_t *value, *label, *track, *fill;
};

/* At x, y, w wide; compact: PARAM_BAR_H_SMALL with 16/14 px type, else PARAM_BAR_H with 20/15. */
void param_bar_create(struct param_bar *b, lv_obj_t *parent, int x, int y, int w, int compact);
/* Value, target (tag + " " + label; tag "" for none), fraction 0..1 (< 0 = no line), the line's colour, quiet. */
void param_bar_set(struct param_bar *b, const char *value, const char *tag, const char *label, float frac,
                   uint32_t tint, int quiet);
