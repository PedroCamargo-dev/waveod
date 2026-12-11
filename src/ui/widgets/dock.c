#include "ui/widgets/dock.h"
#include "ui/theme.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

/* The dock is the home's parameter bar, compact: the value in cobalt over a thin line, the target under it. */
#define CARD_W   ((UI_W - 2 * UI_GUTTER - (DOCK_CELLS - 1) * UI_GAP) / DOCK_CELLS)

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

void dock_create(struct dock *d, lv_obj_t *parent)
{
    dock_create_at(d, parent, UI_H - UI_DOCK_H + 4);
}

void dock_create_at(struct dock *d, lv_obj_t *parent, int y)
{
    for (int i = 0; i < DOCK_CELLS; i++) {
        struct dock_cell *c = &d->cell[i];
        c->box = theme_box(parent, UI_GUTTER + i * (CARD_W + UI_GAP), y, CARD_W, PARAM_BAR_H_SMALL, C_BG);
        lv_obj_set_style_bg_opa(c->box, LV_OPA_TRANSP, 0);
        param_bar_create(&c->bar, c->box, 0, 0, CARD_W, 1);
        show(c->bar.track, 0);
        c->ring = 0;
    }
}

void dock_ringed(struct dock *d)
{
    for (int i = 0; i < DOCK_CELLS; i++) {
        struct dock_cell *c = &d->cell[i];
        c->ring = theme_box(c->box, -4, -4, CARD_W + 8, PARAM_BAR_H_SMALL + 8, C_BG);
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

void dock_set_tag(struct dock *d, int i, const char *label, const char *tag, uint32_t tag_color, const char *value,
                  float frac, uint32_t tint, int quiet)
{
    (void)tag_color;
    (void)tint;
    param_bar_set(&d->cell[i].bar, value, tag, label, frac, C_ACCENT, quiet);
}

void dock_set_source(struct dock *d, int i, const char *label, const char *tag, uint32_t tag_color, const char *value,
                     float frac, uint32_t tint, int quiet)
{
    dock_set_tag(d, i, label, tag, tag_color, value, frac, tint, quiet);
}

void dock_set(struct dock *d, int i, const char *label, const char *tag, const char *value, float frac,
              uint32_t tint, int quiet)
{
    dock_set_tag(d, i, label, tag, tint, value, frac, tint, quiet);
}

void dock_empty(struct dock *d, int i)
{
    param_bar_set(&d->cell[i].bar, "", "", "", -1, C_ACCENT, 1);
}

void dock_set_fit(struct dock *d, int i, const char *label, const char *value, float frac, uint32_t tint, int quiet)
{
    (void)tint;
    param_bar_set(&d->cell[i].bar, value, "", label, frac, C_ACCENT, quiet);
}
