/*
 * A block of the chain as a small rounded tile (the rounded style, ui/theme.h): its category tag in the category's
 * colour on that colour's dark tint while it is on, grey on a sunk ground while it is off.
 */
#pragma once

#include "lvgl.h"

struct tile {
    lv_obj_t *box, *text;
    lv_obj_t *track;                /* where a hold bar grows (gesture_bind_hold): inside the rounded corners */
};

void tile_create(struct tile *t, lv_obj_t *parent);

/* Place and size (the tag and the hold track follow). */
void tile_place(struct tile *t, int x, int y, int w, int h);

void tile_set(struct tile *t, const char *text, int menu, int on);
