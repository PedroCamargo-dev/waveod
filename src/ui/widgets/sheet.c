#include "ui/widgets/sheet.h"
#include "ui/theme.h"
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

#define END_PAD    10               /* Close: the text in a pill (a ring when the cursor is there) */
#define END_R      6                /* its pill's right edge from the screen's */
#define C_GRAB     C_EDGE  
#define LH_14      17               /* the body text's line as laid out (font_body_16's own: 18) */

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;                             /* as it is: no redraw */
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

void sheet_create(struct sheet *sh, gesture_handler fn, int outside)
{
    sh->dim = theme_box(lv_layer_top(), 0, 0, UI_W, UI_H, 0x000000);
    lv_obj_set_style_bg_opa(sh->dim, LV_OPA_60, 0);
    gesture_bind(sh->dim, fn, outside);
    /* rounded on top only: its bottom corners are below the screen; taps on it fall through to the dim. Its height
       and place: sheet_set */
    sh->box = theme_box(sh->dim, 0, UI_H, UI_W, UI_H, C_SURFACE);
    lv_obj_set_style_radius(sh->box, R_ROUND, 0);
    lv_obj_t *grab = theme_box(sh->box, (UI_W - 36) / 2, 6, 36, 4, C_GRAB);
    lv_obj_set_style_radius(grab, R_TILE, 0);
    sh->title = theme_label(sh->box, &font_body_16, C_PRIMARY, 0);
    lv_obj_set_pos(sh->title, SHEET_PAD + 2, SHEET_HEAD_Y + (SHEET_HEAD_H - LH_14) / 2);
    sh->end = theme_box(sh->box, 0, SHEET_HEAD_Y + 2, 40, SHEET_HEAD_H - 4, C_SURFACE);
    lv_obj_set_style_radius(sh->end, R_ROUND, 0);
    lv_obj_set_style_border_width(sh->end, SHEET_RING, 0);
    lv_obj_set_style_border_color(sh->end, rgb(C_SURFACE), 0);
    gesture_bind(sh->end, fn, outside);
    sh->end_text = theme_label(sh->end, &font_body_16, C_ACCENT_INK, 0);
    show(sh->dim, 0);
}

void sheet_set(struct sheet *sh, int h, const char *title, const char *end, int ring)
{
    lv_obj_set_y(sh->box, UI_H - h);
    theme_set_text(sh->title, title);
    theme_set_text(sh->end_text, end);
    lv_obj_update_layout(sh->end_text);
    int w = lv_obj_get_width(sh->end_text) + 2 * END_PAD;
    lv_obj_set_width(sh->end, w);
    lv_obj_set_x(sh->end, UI_W - END_R - w);
    lv_obj_center(sh->end_text);
    theme_set_border(sh->end, ring ? C_PRIMARY : C_SURFACE);
    /* the title takes what Close leaves */
    lv_obj_set_width(sh->title, UI_W - END_R - w - 8 - (SHEET_PAD + 2));
}

int sheet_shown(const struct sheet *sh)
{
    return sh->dim && !lv_obj_has_flag(sh->dim, LV_OBJ_FLAG_HIDDEN);
}

void sheet_open(struct sheet *sh)
{
    show(sh->dim, 1);
    lv_obj_move_foreground(sh->dim);
}

void sheet_close(struct sheet *sh)
{
    if (sh->dim)
        show(sh->dim, 0);
}

lv_obj_t *sheet_card(lv_obj_t *parent, int x, int y, int w, int h, int radius)
{
    lv_obj_t *b = theme_box(parent, x, y, w, h, C_RAISED);
    lv_obj_set_style_radius(b, radius, 0);
    lv_obj_set_style_border_width(b, SHEET_RING, 0);
    lv_obj_set_style_border_color(b, rgb(C_RAISED), 0);
    return b;
}

void sheet_card_paint(lv_obj_t *b, uint32_t bg, int ring)
{
    theme_set_bg(b, bg);
    theme_set_border(b, ring ? C_PRIMARY : bg);
}
