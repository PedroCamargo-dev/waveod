#include "ui/widgets/tile.h"
#include "ui/theme.h"
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

#define TRACK_H 2

void tile_create(struct tile *t, lv_obj_t *parent)
{
    t->box = theme_box(parent, 0, 0, 30, 26, C_SUNK);
    lv_obj_set_style_radius(t->box, R_TILE, 0);
    t->text = theme_label(t->box, &font_tag_12, C_QUIET, 0);
    lv_obj_center(t->text);
    t->track = theme_box(t->box, R_TILE, 0, 1, TRACK_H, C_BG);
    lv_obj_set_style_bg_opa(t->track, LV_OPA_TRANSP, 0);
}

void tile_place(struct tile *t, int x, int y, int w, int h)
{
    lv_obj_set_pos(t->box, x, y);                   /* (LVGL leaves a value that is the same alone) */
    lv_obj_set_size(t->box, w, h);
    int inset = w > 3 * R_TILE ? R_TILE : w / 4;    /* a narrow tile: its corners are smaller */
    lv_obj_set_pos(t->track, inset, h - TRACK_H - 2);
    lv_obj_set_width(t->track, w - 2 * inset);
}

void tile_set(struct tile *t, const char *text, int menu, int on)
{
    theme_set_text(t->text, text);
    lv_obj_center(t->text);
    theme_set_bg(t->box, on ? theme_menu_dim(menu) : C_SUNK);
    theme_set_color(t->text, on ? theme_menu_color(menu) : C_QUIET);
}
