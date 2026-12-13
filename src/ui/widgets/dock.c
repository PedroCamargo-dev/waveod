#include "ui/widgets/dock.h"
#include "ui/images/icons.h"
#include "ui/theme.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

/* The three cards across [x0, x0 + avail]. */
static void dock_layout(struct dock *d, lv_obj_t *parent, int y, int x0, int avail)
{
    int cw = (avail - (DOCK_CELLS - 1) * UI_GAP) / DOCK_CELLS;
    d->card_w = cw;
    for (int i = 0; i < DOCK_CELLS; i++) {
        struct dock_cell *c = &d->cell[i];
        c->box = theme_box(parent, x0 + i * (cw + UI_GAP), y, cw, PARAM_BAR_H_SMALL, C_BG);
        lv_obj_set_style_bg_opa(c->box, LV_OPA_TRANSP, 0);
        param_bar_create(&c->bar, c->box, 0, 0, cw, 1);
        show(c->bar.track, 0);
        c->ring = 0;
    }
}

void dock_create(struct dock *d, lv_obj_t *parent)
{
    dock_create_at(d, parent, UI_H - UI_DOCK_H + 4);
}

void dock_create_at(struct dock *d, lv_obj_t *parent, int y)
{
    dock_layout(d, parent, y, UI_GUTTER, UI_W - 2 * UI_GUTTER);
}

void dock_create_inset(struct dock *d, lv_obj_t *parent, int y, int inset)
{
    dock_layout(d, parent, y, inset, UI_W - 2 * inset);
}

void dock_ringed(struct dock *d)
{
    for (int i = 0; i < DOCK_CELLS; i++) {
        struct dock_cell *c = &d->cell[i];
        c->ring = theme_box(c->box, -4, -4, d->card_w + 8, PARAM_BAR_H_SMALL + 8, C_BG);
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

/* ---------------------------------------------------------------- the pager */

void dock_pager_create(struct dock_pager *p, lv_obj_t *parent, int y, gesture_handler fn)
{
    p->left = theme_box(parent, 0, y, DOCK_ARROW_W, PARAM_BAR_H_SMALL, C_BG);
    lv_obj_set_style_bg_opa(p->left, LV_OPA_TRANSP, 0);
    gesture_bind(p->left, fn, -1);
    p->left_icon = theme_icon(p->left, &icon_prev_16, C_QUIET);
    lv_obj_center(p->left_icon);

    p->right = theme_box(parent, UI_W - DOCK_ARROW_W, y, DOCK_ARROW_W, PARAM_BAR_H_SMALL, C_BG);
    lv_obj_set_style_bg_opa(p->right, LV_OPA_TRANSP, 0);
    gesture_bind(p->right, fn, 1);
    p->right_icon = theme_icon(p->right, &icon_next_16, C_QUIET);
    lv_obj_center(p->right_icon);
}

void dock_pager_refresh(struct dock_pager *p, int page, int pages)
{
    theme_set_icon(p->left_icon, &icon_prev_16, page > 0 ? C_SECOND : C_QUIET);
    theme_set_icon(p->right_icon, &icon_next_16, page < pages - 1 ? C_SECOND : C_QUIET);
}

void dock_pager_show(struct dock_pager *p, int on)
{
    show(p->left, on);
    show(p->right, on);
}
