#include "ui/widgets/list_col.h"
#include "ui/theme.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;                             /* as it is: no redraw */
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static int card_h(const struct list_col *c)
{
    return 2 * LIST_COL_PAD + c->vis * c->row_h;
}

void list_col_create(struct list_col *c, lv_obj_t *parent, int x, int y, int w, int row_h, int vis, gesture_handler fn)
{
    c->y = (int16_t)y;
    c->row_h = (int16_t)row_h;
    c->vis = (uint8_t)vis;
    c->base = 0;
    c->card = theme_frame(parent, x, y, w, card_h(c), R_CARD, C_OUTLINE);
    gesture_bind(c->card, fn, 0);
    for (int i = 0; i < LIST_COL_MAX; i++) {
        struct list_row *r = &c->rows[i];
        r->box = theme_box(c->card, LIST_COL_PAD, LIST_COL_PAD + i * row_h, w - LIST_COL_PAD - LIST_COL_END, row_h,
                           C_SURFACE);
        lv_obj_set_style_radius(r->box, R_TILE, 0);
        lv_obj_set_style_bg_opa(r->box, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(r->box, LIST_COL_RING, 0);
        lv_obj_set_style_border_color(r->box, rgb(C_PRIMARY), 0);
        lv_obj_set_style_border_opa(r->box, LV_OPA_TRANSP, 0);
        lv_obj_clear_flag(r->box, LV_OBJ_FLAG_CLICKABLE);       /* the card takes the touches */
        r->name = theme_label(r->box, &font_body_16, C_PRIMARY, 0);
        lv_label_set_long_mode(r->name, LV_LABEL_LONG_DOT);
        r->name_set = 0;
        if (i >= vis)
            lv_obj_add_flag(r->box, LV_OBJ_FLAG_HIDDEN);
    }
    c->track = theme_box(c->card, w - 5, LIST_COL_PAD, 2, card_h(c) - 2 * LIST_COL_PAD, C_RAISED);
    lv_obj_set_style_radius(c->track, 1, 0);
    c->thumb = theme_box(c->track, 0, 0, 2, 10, C_QUIET);
    lv_obj_set_style_radius(c->thumb, 1, 0);
    lv_obj_add_flag(c->track, LV_OBJ_FLAG_HIDDEN);
}

void list_col_place(struct list_col *c, int x, int w)
{
    lv_obj_set_pos(c->card, x, c->y);       /* (LVGL leaves a value that is the same alone) */
    lv_obj_set_width(c->card, w);
    for (int i = 0; i < LIST_COL_MAX; i++)
        lv_obj_set_width(c->rows[i].box, w - LIST_COL_PAD - LIST_COL_END);
    lv_obj_set_x(c->track, w - 5);
}

void list_col_rows(struct list_col *c, int vis)
{
    vis = vis < 1 ? 1 : vis > LIST_COL_MAX ? LIST_COL_MAX : vis;
    if (vis == c->vis)
        return;
    c->vis = (uint8_t)vis;
    lv_obj_set_height(c->card, card_h(c));
    lv_obj_set_height(c->track, card_h(c) - 2 * LIST_COL_PAD);
    for (int i = vis; i < LIST_COL_MAX; i++)
        show(c->rows[i].box, 0);
}

void list_col_paint(struct list_col *c, int i, uint32_t bg, int ring)
{
    lv_obj_t *box = c->rows[i].box;
    lv_opa_t opa = bg ? LV_OPA_COVER : LV_OPA_TRANSP;
    if (lv_obj_get_style_bg_opa(box, 0) != opa)
        lv_obj_set_style_bg_opa(box, opa, 0);
    if (bg)
        theme_set_bg(box, bg);
    lv_opa_t ro = ring ? LV_OPA_COVER : LV_OPA_TRANSP;
    if (lv_obj_get_style_border_opa(box, 0) != ro)
        lv_obj_set_style_border_opa(box, ro, 0);
}

uint32_t list_col_hash(const char *t)
{
    uint32_t h = 2166136261u;
    for (; *t; t++)
        h = (h ^ (uint8_t)*t) * 16777619u;
    return h;
}

int list_col_fits(const char *t, int w)
{
    return lv_text_get_width(t, (uint32_t)strlen(t), &font_value_20, 0) <= w;
}

const lv_font_t *list_col_font(int all_fit)
{
    return all_fit ? &font_value_20 : &font_body_16;
}

void list_col_name(struct list_col *c, int i, const lv_font_t *f, int x, int w, const char *text)
{
    struct list_row *r = &c->rows[i];
    if (lv_obj_get_style_text_font(r->name, 0) != f)
        lv_obj_set_style_text_font(r->name, f, 0);
    int lh = lv_font_get_line_height(f);
    lv_obj_set_size(r->name, w < 0 ? 0 : w, lh);
    lv_obj_set_pos(r->name, x, (list_col_in_h(c) - lh) / 2);
    uint32_t h = list_col_hash(text);
    if (h != r->name_set) {
        r->name_set = h;
        lv_label_set_text(r->name, text);
    }
}

void list_col_thumb(struct list_col *c, int top, int total)
{
    int on = total > c->vis;
    show(c->track, on);
    if (!on)
        return;
    int h = card_h(c) - 2 * LIST_COL_PAD, th = h * c->vis / total;
    lv_obj_set_height(c->thumb, th < 8 ? 8 : th);
    lv_obj_set_y(c->thumb, h * top / total);
}

int list_col_row_at(const struct list_col *c, int y)
{
    int r = (y - c->y - LIST_COL_PAD) / c->row_h;
    return r < 0 ? 0 : r >= c->vis ? c->vis - 1 : r;
}

int list_col_touch(struct list_col *c, const struct gesture *g, int *top, int total)
{
    if (g->kind != GESTURE_DRAG) {
        if (g->kind != GESTURE_TAP)
            return -1;
        int i = *top + list_col_row_at(c, g->y);
        return i >= 0 && i < total ? i : -1;
    }
    if (g->first)                           /* the press: where the list was, whatever axis it takes */
        c->base = *top;
    /* a drag scrolls when the finger left the slop vertically, or when its whole travel is mostly vertical:
       a scroll often starts a little sideways, and the gesture layer would have picked horizontal for the
       rest of it (two to one, as a sideways value drag needs the other way) */
    int dx = g->dx < 0 ? -g->dx : g->dx, dy = g->dy < 0 ? -g->dy : g->dy;
    if (!g->vertical && dy <= 2 * dx)
        return -1;
    int t = c->base - g->dy / c->row_h;
    t = t > total - c->vis ? total - c->vis : t;
    *top = t < 0 ? 0 : t;
    return -2;
}

void list_col_clamp(int *top, int rows, int total)
{
    if (*top > total - rows)
        *top = total - rows;
    if (*top < 0)
        *top = 0;
}

void list_col_keep(int *top, int cur, int rows, int total)
{
    if (cur < *top)
        *top = cur;
    if (cur > *top + rows - 1)
        *top = cur - rows + 1;
    list_col_clamp(top, rows, total);
}
