/*
 * A row of three small sunk cards (the rounded style, ui/theme.h) over the knob dock: the next row of settings (the
 * edit screen's next row of parameters, an ADSR's next settings). A card: the name and, at its right, what moves it
 * (amber), the value under them.
 */
#pragma once

#include "ui/gesture.h"

#define CARD_ROW_H 38

struct card_row_cell {
    lv_obj_t *box;                  /* bind the touches here */
    lv_obj_t *label, *tag, *value;
};

struct card_row {
    struct card_row_cell cell[3];
};

/* Across the rounded style's gutters at y; a touch on card i calls fn with tag i. */
void card_row_create(struct card_row *r, lv_obj_t *parent, int y, gesture_handler fn);

/* The cards shown or not. */
void card_row_show(struct card_row *r, int on);

/* Card i: name, tag ("" = none) and value; label 0 = an empty card. */
void card_row_set(struct card_row *r, int i, const char *label, const char *tag, const char *value);
