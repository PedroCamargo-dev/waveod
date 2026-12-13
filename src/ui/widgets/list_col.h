/*
 * A list column (the rounded style, ui/theme.h): rows on a card, a few of them in view, scrolled by the finger, with
 * a thin scroll mark at the card's right edge while there are more rows than show (the browser's category, type and
 * model columns, the drum machine's styles and rhythms). A row has a ground (the chosen one in its colour), the MENU
 * cursor's white ring and a name on one line; the caller places the name and adds what else a row carries as
 * children of its box.
 */
#pragma once

#include "ui/gesture.h"

#define LIST_COL_MAX  6             /* row objects of a column: the most rows one shows */
#define LIST_COL_PAD  3             /* the rows inside the card */
#define LIST_COL_RING 2             /* a row's border (the cursor's ring): its content starts this far in */
#define LIST_COL_END  7             /* a row's right end from its card's: the scroll mark between */

struct list_row {
    lv_obj_t *box, *name;
    uint32_t name_set;              /* a hash of the text last given (a cut one holds the dots, not the text) */
};

struct list_col {
    lv_obj_t *card, *track, *thumb;
    struct list_row rows[LIST_COL_MAX];
    int16_t y, row_h;
    uint8_t vis;                    /* rows in view */
    int base;                       /* the first row shown when a drag started */
};

/* The card at x, y, w wide, `vis` rows of row_h in view; its touches go to fn (list_col_touch reads them). */
void list_col_create(struct list_col *c, lv_obj_t *parent, int x, int y, int w, int row_h, int vis, gesture_handler fn);

/* Move or widen it (the rows follow). */
void list_col_place(struct list_col *c, int x, int w);

/* Rows in view (1..LIST_COL_MAX): the card's height follows. */
void list_col_rows(struct list_col *c, int vis);

/* A row's height inside its ring, where its content is centred. */
static inline int list_col_in_h(const struct list_col *c) { return c->row_h - 2 * LIST_COL_RING; }

/* Row i's ground (bg 0 = none) and the cursor's ring. */
void list_col_paint(struct list_col *c, int i, uint32_t bg, int ring);

/* Row i's name: its font, its box (w wide from x, centred in the row) and its text, set only when it is not the
   one set last. */
void list_col_name(struct list_col *c, int i, const lv_font_t *f, int x, int w, const char *text);

/* The scroll mark for the first row shown and the rows there are (hidden when they all show). */
void list_col_thumb(struct list_col *c, int top, int total);

/* A touch on the card: a tap returns the row under the finger (top + its place; -1 past the end), a drag
   scrolls *top and returns -2 (vertically, or mostly so: a scroll that starts a little sideways still
   scrolls), anything else -1. */
int list_col_touch(struct list_col *c, const struct gesture *g, int *top, int total);

/* The row in view (0..vis-1) at display y. */
int list_col_row_at(const struct list_col *c, int y);

/* The first row shown kept inside the list, or moved so that row cur shows. */
void list_col_clamp(int *top, int rows, int total);
void list_col_keep(int *top, int cur, int rows, int total);

/* FNV-1a of a text: the guards of labels that may end in "...". */
uint32_t list_col_hash(const char *t);

/* The names' size, one per column (a set): 20 px when every name of the set fits its room, else 14. A caller
   measures each name with list_col_fits (1 = it fits w at 20 px) when the set changes, never on every refresh, and
   takes list_col_font of the result. */
int list_col_fits(const char *t, int w);
const lv_font_t *list_col_font(int all_fit);
