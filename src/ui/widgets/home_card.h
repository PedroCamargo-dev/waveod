/*
 * A card of the homes (PRESET's footswitch homes, STOMP and the scenes' cards): a window in the perforated face
 * (ui/theme.h) with the key's letter big, the block's cell and name at the bottom and a bar along it while what it
 * switches is on. An optional tab at the corner carries a number or tag; pass NULL to omit it. A scene that plays
 * turns whole amber, its letter and name dark.
 */
#pragma once

#include "lvgl.h"

struct home_card {
    lv_obj_t *box;                  /* the card: bind the touches here */
    lv_obj_t *tab, *tab_text;       /* the number at the corner */
    lv_obj_t *letter;               /* A-D, at the top (0: a card without one, BANK - / +) */
    lv_obj_t *sep;                  /* horizontal separator line below the letter */
    lv_obj_t *cell, *name, *state;  /* the cell ("A3"), the name and ON / OFF */
    lv_obj_t *bar;                  /* the bar along the bottom while it is on */
    const lv_font_t *name_font;     /* the name's font, and the width it has (a longer name takes the smaller type) */
    int name_room, w;
};

/* what a full card carries besides the number, the letter and the name */
enum home_card_part { HC_CELL = 1, HC_STATE = 2, HC_BAR = 4 };

/* `tab`: the number at the corner; `letter`: the key's letter or 0; `name_font`: the name's font; `parts`: enum
   home_card_part (a card shorter than 90 px is compact: no cell, state or bar, a smaller letter) */
void home_card_create(struct home_card *c, lv_obj_t *parent, const char *tab, const char *letter, int x, int y, int w,
                      int h, const lv_font_t *name_font, unsigned parts);
/* What it switches: the cell ("" for none), the name, the state's word ("" for none), whether it is on; a scene
   that plays turns the card amber (its letter and name dark). */
void home_card_set(struct home_card *c, const char *cell, const char *name, const char *state, int on, int active);

/* A card whose name is not a short block tag (a function's): the name takes the state's room too ("Tap tempo"). */
void home_card_wide_name(struct home_card *c, int wide);

/* Dim the entire card for empty/unassigned state: letter, name, border all muted to C_QUIET/C_FAINT/C_EDGE.
   Call after home_card_set to override its colours. */
void home_card_dim(struct home_card *c);
