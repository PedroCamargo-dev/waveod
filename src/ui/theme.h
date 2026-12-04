/*
 * Visual language of WaveOD MOD v1.0 with 5 selectable themes (GLOBAL › TELA › TEMA):
 *   0 = BLUE-DARK (Deep graphite + cyan/amber)
 *   1 = VIVO      (Pure black + charcoal + cyan-blue/orange)
 *   2 = CONTRASTE (High contrast pitch black + vivid yellow/cyan)
 *   3 = SNOW      (Crisp white/light surface + high-contrast dark ink & rich colours)
 *   4 = COLORFULL (Ultra-vivid neon ultraviolet + magenta/cyan/lime)
 */
#pragma once

#include "lvgl.h"

enum ui_theme {
    THEME_BLUE_DARK = 0,
    THEME_VIVO      = 1,
    THEME_CONTRAST  = 2,
    THEME_SNOW      = 3,
    THEME_COLORFULL = 4,
    THEME_COUNT     = 5,
};

struct theme_palette {
    uint32_t bg, surface, raised, elevated;
    uint32_t line, track, wire, border_off;
    uint32_t dim, off, label, text, neutral_on;
    uint32_t accent, amber, tuned, clip;
};

extern const struct theme_palette *theme_pal;

void theme_set(int id);
int theme_current(void);
const char *theme_name(int id);

/* Active palette colour tokens */
#define C_BG          (theme_pal->bg)
#define C_SURFACE     (theme_pal->surface)
#define C_RAISED      (theme_pal->raised)
#define C_ELEVATED    (theme_pal->elevated)
#define C_LINE        (theme_pal->line)
#define C_TRACK       (theme_pal->track)
#define C_WIRE        (theme_pal->wire)
#define C_BORDER_OFF  (theme_pal->border_off)
#define C_DIM         (theme_pal->dim)
#define C_OFF         (theme_pal->off)
#define C_LABEL       (theme_pal->label)
#define C_TEXT        (theme_pal->text)
#define C_NEUTRAL_ON  (theme_pal->neutral_on)
#define C_ACCENT      (theme_pal->accent)
#define C_AMBER       (theme_pal->amber)
#define C_TUNED       (theme_pal->tuned)
#define C_CLIP        (theme_pal->clip)

/* layout (480 x 272) */
#define UI_W          480
#define UI_H          272
#define UI_PAD        14            /* side gutter */
#define UI_TOPBAR_H   44            /* meters, then buttons tall enough for a finger (the whole bar takes taps, ~9 mm) */

LV_FONT_DECLARE(font_label_12)
LV_FONT_DECLARE(font_tag_12)
LV_FONT_DECLARE(font_body_14)
LV_FONT_DECLARE(font_value_20)
LV_FONT_DECLARE(font_value_26)
LV_FONT_DECLARE(font_letter_26)
LV_FONT_DECLARE(font_title_40)
LV_FONT_DECLARE(font_hero_76)

static inline lv_color_t rgb(uint32_t c) { return lv_color_hex(c); }

/* Category colour of a menu: bright (block on) and dim (card background). Routing blocks are white. */
uint32_t theme_menu_color(int menu);
uint32_t theme_menu_dim(int menu);
uint32_t theme_led_colour(int led);              /* enum led_colour as a screen colour */

/* A plain rectangle with no padding, border, radius or scrolling. */
lv_obj_t *theme_box(lv_obj_t *parent, int x, int y, int w, int h, uint32_t bg);

/* A label with font, colour and letter spacing. */
lv_obj_t *theme_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, int letter_space);

/* A line icon (ui/images/icons.h, an A8 alpha map) drawn in `color`; set changes source / colour when they differ. */
lv_obj_t *theme_icon(lv_obj_t *parent, const lv_image_dsc_t *icon, uint32_t color);
void theme_set_icon(lv_obj_t *obj, const lv_image_dsc_t *icon, uint32_t color);

/* Set a label's text only when it differs (avoids needless redraws). */
void theme_set_text(lv_obj_t *label, const char *text);
void theme_set_color(lv_obj_t *obj, uint32_t color);    /* text colour */
void theme_set_bg(lv_obj_t *obj, uint32_t color);
void theme_set_border(lv_obj_t *obj, uint32_t color);
