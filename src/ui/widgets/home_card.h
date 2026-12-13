/*
 * A card of the homes (STOMP and the scenes' plates): a window in the perforated face (ui/theme.h) with the key's
 * number in a coloured badge at the top left corner and, centred in the card, the block's cell over its name (or
 * the scene's name alone). A bar along the bottom lights while what it switches is on. Pass a NULL tab for a card
 * without a number. The badge takes the key's colour (the LED's, model/control.h); a scene that plays turns the
 * card whole amber, its badge dark.
 */
#pragma once

#include "lvgl.h"

struct home_card {
    lv_obj_t *box;                  /* the card: bind the touches here */
    lv_obj_t *tab, *tab_text;       /* the number's badge at the corner and the number (0: a card without one) */
    lv_obj_t *cell, *name;          /* the cell ("A3") over the name, both centred (cell: 0 without HC_CELL) */
    lv_obj_t *bar;                  /* the bar along the bottom while it is on */
    const lv_font_t *name_font;     /* the name's font, and the width it has (a longer name takes the smaller type) */
    int name_room, w, h;
    int lines;                      /* the name's lines now (1, or 2 when a long name wraps in a tall card) */
    uint32_t colour;                /* the badge's colour (0: the neutral edge) */
    int active;                     /* the card fills the accent: the badge goes dark */
};

/* what a card carries besides the number and the name */
enum home_card_part { HC_CELL = 1, HC_BAR = 2 };

/* `tab`: the number at the corner or 0; `name_font`: the name's font; `parts`: enum home_card_part */
void home_card_create(struct home_card *c, lv_obj_t *parent, const char *tab, int x, int y, int w, int h,
                      const lv_font_t *name_font, unsigned parts);
/* What the card shows: the cell ("" for none), the name, whether what it switches is on; a scene that plays turns
   the card amber (its texts light, its badge dark). */
void home_card_set(struct home_card *c, const char *cell, const char *name, int on, int active);

/* The badge's colour: the key's own (theme_led_colour of its LED colour), a neutral edge when 0. The number takes
   the dark ink on a light colour and the light ink on a dark one. */
void home_card_badge(struct home_card *c, uint32_t colour);

/* Dim the entire card for an empty / unassigned state: badge, texts and border muted. Call after
   home_card_set to override its colours. */
void home_card_dim(struct home_card *c);
