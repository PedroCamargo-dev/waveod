/*
 * A sheet (the rounded style, ui/theme.h): an overlay rising from the bottom over the dimmed screen, on the top layer,
 * with a grabber, a header (its title, and Close or another word on the right, ringed under the MENU knob's cursor)
 * and its owner's cards under it. Taps on the dim (outside the sheet) and on Close go to the owner's handler with
 * the tag it gave; the owner reads the controls and closes it. A card's 2 px border is its own ground, white under
 * the cursor. The top bar's mode chooser and scene menu, the key screen's choices.
 */
#pragma once

#include "ui/ui_internal.h"

#define SHEET_PAD     UI_GUTTER
#define SHEET_HEAD_Y  10
#define SHEET_HEAD_H  36
#define SHEET_BODY_Y  (SHEET_HEAD_Y + SHEET_HEAD_H)   /* the cards from here */
#define SHEET_BOTTOM  10                              /* under the last card */
#define SHEET_RING    2

struct sheet {
    lv_obj_t *dim, *box, *title, *end, *end_text;
};

/* Made once (the top layer outlives the screens), hidden; fn gets taps outside it and on Close with tag `outside`. */
void sheet_create(struct sheet *sh, gesture_handler fn, int outside);
/* h px tall; its title, and the word at the right (Close, Cancel, Done), ringed under the cursor. */
void sheet_set(struct sheet *sh, int h, const char *title, const char *end, int ring);
int sheet_shown(const struct sheet *sh);
void sheet_open(struct sheet *sh);
void sheet_close(struct sheet *sh);
/* A card of a sheet: its ground, and its border the same (or the cursor's white ring). */
lv_obj_t *sheet_card(lv_obj_t *parent, int x, int y, int w, int h, int radius);
void sheet_card_paint(lv_obj_t *b, uint32_t bg, int ring);
