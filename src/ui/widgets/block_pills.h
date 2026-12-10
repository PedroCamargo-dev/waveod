/*
 * A block's pills (the rounded style, ui/theme.h), as the chain screen's bar and the edit screen show them, PILLS_H
 * high on one line: On / Off (a power icon and the word; on, it takes the block's colour, and while a scene is
 * edited it names that scene, "C2"), the effect (its colour, its name, ›) and the page of three parameters ("2/3 ›",
 * only when there is more than one). The caller binds the touches to the pills' objects and places what else stands
 * on the line.
 */
#pragma once

#include "lvgl.h"

#define PILLS_H   32
#define PILLS_GAP 8

struct rig;

struct block_pills {
    lv_obj_t *power, *power_icon, *power_text, *power_scene;
    lv_obj_t *model, *model_dot, *model_name, *model_caret;
    lv_obj_t *page, *page_text, *page_caret;
    uint32_t model_set;             /* a hash of the name last given (a cut one has the dots in the label's text) */
};

/* The three pills on parent's line y (hidden until shown). */
void block_pills_create(struct block_pills *b, lv_obj_t *parent, int y);

/* All three to line y (the edit screen moves them up with the spectrum). */
void block_pills_y(struct block_pills *b, int y);

void block_pills_show(struct block_pills *b, int power, int model);

/* On / Off of block `slot` at x, in `color` while it is on; returns its width. */
int block_pills_power(struct block_pills *b, const struct rig *r, int slot, uint32_t color, int x);

/* The effect at x: its name cut to `room` px; `color` for the dot while the block is on. */
void block_pills_model(struct block_pills *b, const char *name, int on, uint32_t color, int x, int room);

/* The page button ending at `right` when pages > 1 (else hidden); returns what it leaves (its left edge less the
   gap, or `right`). */
int block_pills_page(struct block_pills *b, int page, int pages, int right);

/* The room the effect's pill takes besides its name. */
#define PILLS_MODEL_FIXED (11 + 8 + 6 + 6 + 12 + 7)
