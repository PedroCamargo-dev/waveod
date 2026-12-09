#include "ui/widgets/dock.h"
#include "ui/theme.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

#define CARD_H   (UI_DOCK_H - 8)
#define CARD_W   ((UI_W - 2 * UI_GUTTER - (DOCK_CELLS - 1) * UI_GAP) / DOCK_CELLS)
#define PAD_X    10
#define INNER_W  (CARD_W - 2 * PAD_X)
#define LABEL_Y  5
#define VALUE_Y  17
#define BAR_H    3
#define BAR_Y    (CARD_H - 6 - BAR_H)
#define TAG_ROOM 34                 /* "DRV", "LOOP" and a gap */
#define TAG_GAP  6                  /* dock_set_source: between the name and its measured tag, */
#define NAME_MIN 40                 /* and what the name keeps at least */

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;                             /* as it is: no redraw */
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

void dock_create(struct dock *d, lv_obj_t *parent)
{
    dock_create_at(d, parent, UI_H - UI_DOCK_H);
}

void dock_create_at(struct dock *d, lv_obj_t *parent, int y)
{
    for (int i = 0; i < DOCK_CELLS; i++) {
        struct dock_cell *c = &d->cell[i];
        c->box = theme_box(parent, UI_GUTTER + i * (CARD_W + UI_GAP), y, CARD_W, CARD_H, C_SURFACE);
        lv_obj_set_style_radius(c->box, R_CARD, 0);
        c->label = theme_label(c->box, &font_label_12, C_SECOND, 0);
        lv_obj_set_pos(c->label, PAD_X, LABEL_Y);
        theme_one_line(c->label, INNER_W);
        c->tag = theme_label(c->box, &font_label_12, C_SECOND, 0);
        lv_obj_align(c->tag, LV_ALIGN_TOP_RIGHT, -PAD_X, LABEL_Y);      /* stays aligned as its text changes */
        c->value = theme_label(c->box, &font_value_20, C_PRIMARY, 0);
        lv_obj_set_pos(c->value, PAD_X, VALUE_Y);
        lv_obj_set_width(c->value, INNER_W);
        lv_label_set_long_mode(c->value, LV_LABEL_LONG_CLIP);
        c->track = theme_box(c->box, PAD_X, BAR_Y, INNER_W, BAR_H, C_RAISED);
        c->fill = theme_box(c->track, 0, 0, 0, BAR_H, C_ACCENT);
        c->hold = theme_box(c->box, R_CARD, CARD_H - 3, CARD_W - 2 * R_CARD, 2, C_BG);
        lv_obj_set_style_bg_opa(c->hold, LV_OPA_TRANSP, 0);
        c->ring = 0;
    }
}

void dock_ringed(struct dock *d)
{
    for (int i = 0; i < DOCK_CELLS; i++) {
        struct dock_cell *c = &d->cell[i];
        c->ring = theme_box(c->box, 0, 0, CARD_W, CARD_H, C_BG);
        lv_obj_set_style_bg_opa(c->ring, LV_OPA_TRANSP, 0);
        lv_obj_set_style_radius(c->ring, R_CARD, 0);
        lv_obj_set_style_border_width(c->ring, 2, 0);
        lv_obj_set_style_border_color(c->ring, rgb(C_PRIMARY), 0);
        lv_obj_add_flag(c->ring, LV_OBJ_FLAG_HIDDEN);
    }
}

void dock_ring(struct dock *d, int i, int on)
{
    if (d->cell[i].ring)
        show(d->cell[i].ring, on);
}

static void set_tag(struct dock *d, int i, const char *label, const char *tag, uint32_t tag_color, const char *value,
                    float frac, uint32_t tint, int quiet, int tag_room)
{
    struct dock_cell *c = &d->cell[i];
    theme_set_bg(c->box, C_SURFACE);
    theme_set_text(c->label, label);
    /* no tag: the name has the whole width (LVGL leaves a value that is the same alone) */
    lv_obj_set_width(c->label, tag[0] ? INNER_W - tag_room : INNER_W);
    theme_set_text(c->tag, tag);
    theme_set_color(c->tag, quiet ? C_QUIET : tag_color);
    theme_set_text(c->value, value);
    theme_set_color(c->label, quiet ? C_QUIET : C_SECOND);
    theme_set_color(c->value, quiet ? C_QUIET : C_PRIMARY);
    show(c->track, frac >= 0);
    if (frac < 0)
        return;
    if (frac > 1)
        frac = 1;
    lv_obj_set_width(c->fill, (int)(frac * (float)INNER_W + 0.5f));
    theme_set_bg(c->fill, quiet ? C_QUIET : tint);
}

void dock_set_tag(struct dock *d, int i, const char *label, const char *tag, uint32_t tag_color, const char *value,
                  float frac, uint32_t tint, int quiet)
{
    set_tag(d, i, label, tag, tag_color, value, frac, tint, quiet, TAG_ROOM);
}

void dock_set_source(struct dock *d, int i, const char *label, const char *tag, uint32_t tag_color, const char *value,
                     float frac, uint32_t tint, int quiet)
{
    int w = lv_text_get_width(tag, (uint32_t)strlen(tag), &font_label_12, 0) + TAG_GAP;
    set_tag(d, i, label, tag, tag_color, value, frac, tint, quiet, w > INNER_W - NAME_MIN ? INNER_W - NAME_MIN : w);
}

void dock_set(struct dock *d, int i, const char *label, const char *tag, const char *value, float frac,
              uint32_t tint, int quiet)
{
    dock_set_tag(d, i, label, tag, tint, value, frac, tint, quiet);
}

void dock_empty(struct dock *d, int i)
{
    struct dock_cell *c = &d->cell[i];
    theme_set_bg(c->box, C_SUNK);
    theme_set_text(c->label, "");
    theme_set_text(c->tag, "");
    theme_set_text(c->value, "");
    show(c->track, 0);
}
