/*
 * The chain as a strip of tiles (the rounded style, ui/theme.h), as the PRESET home shows it: one row of tiles, or
 * the parallel lanes between two marks, or a line per row for rows with ends of their own. Touch: tap a tile = edit
 * that block, hold it = on/off (a bar fills along its bottom).
 */
#pragma once

#include "lvgl.h"
#include "fw/preset_format.h"
#include "ui/widgets/tile.h"

struct ui_ctx;

struct strip {
    lv_obj_t *row;                      /* the tiles' box, UI_W wide; the tiles start at UI_GUTTER */
    struct tile tiles[PRESET_SLOTS];    /* by chain position */
    lv_obj_t *dividers[2];              /* the lanes' marks: split and merge */
};

/* The strip's box at y, h high (the caller sets the height again from strip_refresh). */
void strip_create(struct strip *s, lv_obj_t *parent, int y, int h);

/* Lays the tiles out; returns the height they take. line_h = 0: the home's layout (lanes, rows); else one line of
   tiles that high, in chain order. */
int strip_refresh(struct strip *s, struct ui_ctx *ui, int line_h);
