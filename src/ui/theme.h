/*
 * Visual language of the UI, from the "Display Multiefeitos" design (claude.ai/design): solid colours only,
 * filled rectangles and 1-2 px lines, one type family (Barlow Semi Condensed) in a few sizes, tabular
 * numbers. The design is drawn for 800 x 480; this panel is 480 x 272, so sizes are scaled by about 0.6.
 */
#pragma once

#include "lvgl.h"

/* The palette: a colour is a role, and the theme chosen (Settings › Display › Theme, settings.theme) gives each role
   its value. THEME_DARK is the design's own; the values beside the roles are its. C_* reads the table, so it is not
   a constant: a static table of colours keeps roles (enum theme_role) and reads theme_rgb. */
enum theme_id { THEME_DARK, THEME_MIDNIGHT, THEME_CARBON, THEME_LIGHT, THEME_COUNT };

enum theme_role {
    TR_BG,          /* 0x0A0A09 the ground */
    TR_LINE,        /* 0x1F1E1C */
    TR_OFF,         /* 0x5E5C57 */
    TR_TEXT,        /* 0xEDEBE6 */
    TR_ACCENT,      /* 0x0047AB what is active: the cobalt, filled; text or icons on a fill of it are white */
    TR_ACCENT_INK,  /* 0x5B8DEF the same cobalt lightened: text, icons and thin lines on the dark ground */
    TR_TUNED,       /* 0x75DF8F green: in tune, meter below -15 dB */
    TR_CLIP,        /* 0xFB5855 red: meter top segments */
    TR_SURFACE,     /* 0x1C1C1E cards, pills, round buttons */
    TR_SUNK,        /* 0x141415 a block that is off */
    TR_RAISED,      /* 0x2C2C2E tracks, marks on a surface */
    TR_PRIMARY,     /* 0xF5F5F7 text */
    TR_SECOND,      /* 0xA1A1A6 labels, units */
    TR_QUIET,       /* 0x7C7C82 what is off or empty */
    TR_ACCENT_BG,   /* 0x33270F behind accent text: the active one of a set */
    TR_WARN,        /* 0xF2AF48 amber that means "careful" whatever the accent: meters, the looper's overdub, LEDs */
    TR_EDGE,        /* 0x48484A wires, ticks, dashed frames, a key under the finger */
    TR_PICKED,      /* 0x3A3A3C the chosen one of a row of pills, an off switch's track, the toast */
    TR_DEEP,        /* 0x232325 grid lines, the speaker's cap */
    TR_MID,         /* 0x8E8E93 */
    TR_FAINT,       /* 0x636366 */
    TR_NOTE,        /* 0xC7C7CC a note's text */
    TR_PROBLEM_BG,  /* 0x2B210E a problem's card */
    TR_PROBLEM,     /* 0xD9B77A and its text */
    TR_ACCENT_DIM,  /* 0x93692C the accent half way to the ground */
    TR_ACCENT_LOW,  /* 0x5C4520 the accent dim on a surface */
    TR_ON_FILL,     /* 0x1A1204 an icon on a green / amber button */
    TR_OUTLINE,     /* 0x2E2D2A the hairline of a card that is a window in the face */
    TR_COUNT
};

extern const uint32_t *theme_now;           /* the chosen theme's values, by role */
#define theme_rgb(role) (theme_now[role])

#define C_BG          theme_rgb(TR_BG)
#define C_LINE        theme_rgb(TR_LINE)
#define C_OFF         theme_rgb(TR_OFF)
#define C_TEXT        theme_rgb(TR_TEXT)
#define C_ACCENT      theme_rgb(TR_ACCENT)
#define C_ACCENT_INK  theme_rgb(TR_ACCENT_INK)
#define C_TUNED       theme_rgb(TR_TUNED)
#define C_CLIP        theme_rgb(TR_CLIP)

/* The rounded style, on every screen: filled shapes on the ground, no frames. What can be touched is a surface;
   the accent is what is active; the category colours are theme_menu_color / theme_menu_dim. */
#define C_SURFACE     theme_rgb(TR_SURFACE)
#define C_SUNK        theme_rgb(TR_SUNK)
#define C_RAISED      theme_rgb(TR_RAISED)
#define C_PRIMARY     theme_rgb(TR_PRIMARY)
#define C_SECOND      theme_rgb(TR_SECOND)
#define C_QUIET       theme_rgb(TR_QUIET)
#define C_ACCENT_BG   theme_rgb(TR_ACCENT_BG)
#define C_WARN        theme_rgb(TR_WARN)
#define C_EDGE        theme_rgb(TR_EDGE)
#define C_PICKED_BG   theme_rgb(TR_PICKED)
#define C_DEEP        theme_rgb(TR_DEEP)
#define C_MID         theme_rgb(TR_MID)
#define C_FAINT       theme_rgb(TR_FAINT)
#define C_OUTLINE     theme_rgb(TR_OUTLINE)

/* The theme from now on (out of range: THEME_DARK). Objects made before keep their colours: theme_recolour gives
   an object and its children the new theme's value wherever they hold the old one's (ui.c, for the top layer; the
   screens are built again). */
void theme_set(int theme);
int theme_current(void);
void theme_recolour(lv_obj_t *obj, int from);

/* layout (480 x 272) */
#define UI_W          480
#define UI_H          272
#define UI_GUTTER     12            /* the rounded style's side gutter */
#define UI_GAP        6             /* and the gap between its cards */
#define UI_TOPBAR_H   44            /* meters, then buttons tall enough for a finger (the whole bar takes taps, ~9 mm) */
#define UI_DOCK_H     48            /* the three knobs' values along the bottom (widgets/dock.h) */

/* corner radii: three only (the renderer keeps a few circles ready, lv_conf.h's LV_DRAW_SW_CIRCLE_CACHE_SIZE) */
#define R_TILE        8             /* small tiles */
#define R_CARD        12            /* cards and the footswitch pills */
#define R_ROUND       16            /* the top bar's 32 px buttons: circles and pills */

LV_FONT_DECLARE(font_label_14)
LV_FONT_DECLARE(font_tag_15)
LV_FONT_DECLARE(font_body_16)
LV_FONT_DECLARE(font_value_20)
LV_FONT_DECLARE(font_value_26)
LV_FONT_DECLARE(font_letter_26)
LV_FONT_DECLARE(font_title_40)
LV_FONT_DECLARE(font_hero_76)
LV_FONT_DECLARE(font_letter_44)             /* the homes' big key letters, A-D */
LV_FONT_DECLARE(font_stencil_30)            /* the preset's number, stencil, in the homes' corner */
LV_FONT_DECLARE(font_stencil_76)            /* and over the preset tab, big */

static inline lv_color_t rgb(uint32_t c) { return lv_color_hex(c); }

/* Category colour of a menu: bright (block on) and dim (card background), for the theme. Routing blocks are white. */
uint32_t theme_menu_color(int menu);
uint32_t theme_menu_dim(int menu);
uint32_t theme_led_colour(int led);              /* enum led_colour as a screen colour */

/* A plain rectangle with no padding, border, radius or scrolling. */
lv_obj_t *theme_box(lv_obj_t *parent, int x, int y, int w, int h, uint32_t bg);

/* The perforated face: the ground with a dot every 8 px, tiled over the whole of `root` (the homes' backdrop).
   Cards over it are transparent (theme_frame), so one grid crosses the screen. */
void theme_face(lv_obj_t *root);

/* A card that is a window in the face: no fill, a one px line and the radius (R_CARD or R_ROUND). */
lv_obj_t *theme_frame(lv_obj_t *parent, int x, int y, int w, int h, int radius, uint32_t line);

/* A label with font, colour and letter spacing. */
lv_obj_t *theme_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, int letter_space);

/* The label kept to one line w wide: a text too long for it ends in "..." (without a height of its own a label
   with dots wraps instead). */
void theme_one_line(lv_obj_t *label, int w);

/* A line icon (ui/images/icons.h, an A8 alpha map) drawn in `color`; set changes source / colour when they differ. */
lv_obj_t *theme_icon(lv_obj_t *parent, const lv_image_dsc_t *icon, uint32_t color);
void theme_set_icon(lv_obj_t *obj, const lv_image_dsc_t *icon, uint32_t color);

/* Set a label's text only when it differs (avoids needless redraws). */
void theme_set_text(lv_obj_t *label, const char *text);
void theme_set_color(lv_obj_t *obj, uint32_t color);    /* text colour */
void theme_set_bg(lv_obj_t *obj, uint32_t color);
void theme_set_border(lv_obj_t *obj, uint32_t color);
