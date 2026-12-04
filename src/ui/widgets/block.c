#include "ui/widgets/block.h"
#include "ui/theme.h"

void block_create(struct block *b, lv_obj_t *parent, int x, int y, int w, int h)
{
    b->box = theme_box(parent, x, y, w, h, C_SURFACE);
    lv_obj_set_style_radius(b->box, 6, 0);
    lv_obj_set_style_border_width(b->box, 1, 0);
    lv_obj_set_style_border_color(b->box, rgb(C_BORDER_OFF), 0);
    lv_obj_set_style_outline_width(b->box, 0, 0);
    lv_obj_set_style_outline_pad(b->box, 2, 0);
    lv_obj_set_style_outline_color(b->box, rgb(C_ACCENT), 0);
    b->led = theme_box(b->box, 0, 2, 14, 2, C_BORDER_OFF);
    lv_obj_set_style_radius(b->led, 1, 0);
    lv_obj_align(b->led, LV_ALIGN_TOP_MID, 0, 2);
    b->text = theme_label(b->box, &font_tag_12, C_OFF, 1);
    lv_obj_align(b->text, LV_ALIGN_CENTER, 0, 2);
}

void block_set(struct block *b, const char *text, uint32_t bg, uint32_t border, uint32_t fg, int ring)
{
    theme_set_text(b->text, text);
    lv_obj_align(b->text, LV_ALIGN_CENTER, 0, 2);
    theme_set_bg(b->box, bg);
    theme_set_border(b->box, border);
    theme_set_color(b->text, fg);
    int want = ring ? 2 : 0;
    if (lv_obj_get_style_outline_width(b->box, 0) != want)
        lv_obj_set_style_outline_width(b->box, want, 0);
}

void block_set_effect(struct block *b, const char *text, int menu, int on, int ring)
{
    uint32_t c = menu >= 0 ? theme_menu_color(menu) : C_NEUTRAL_ON;
    uint32_t dim = menu >= 0 ? theme_menu_dim(menu) : C_RAISED;
    lv_obj_clear_flag(b->led, LV_OBJ_FLAG_HIDDEN);
    lv_obj_align(b->led, LV_ALIGN_TOP_MID, 0, 2);
    if (on) {
        lv_obj_set_style_border_width(b->box, 2, 0);
        theme_set_bg(b->led, c);
        block_set(b, text, dim, c, C_TEXT, ring);
    } else {
        lv_obj_set_style_border_width(b->box, 1, 0);
        theme_set_bg(b->led, C_TRACK);
        block_set(b, text, C_SURFACE, C_BORDER_OFF, C_OFF, ring);
    }
}

void block_set_empty(struct block *b, int ring)
{
    lv_obj_add_flag(b->led, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_border_width(b->box, 1, 0);
    block_set(b, "+", C_BG, C_LINE, C_DIM, ring);
}
