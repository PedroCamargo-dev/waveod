#include "ui/widgets/card_row.h"
#include "ui/theme.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

#define CARD_W   ((UI_W - 2 * UI_GUTTER - 2 * UI_GAP) / 3)
#define PAD      10
#define LH_12    14                 /* the labels' line as laid out (font_label_14's own: 16) */
#define TAG_GAP  6

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;                             /* as it is: no redraw */
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

void card_row_create(struct card_row *r, lv_obj_t *parent, int y, gesture_handler fn)
{
    for (int i = 0; i < 3; i++) {
        struct card_row_cell *c = &r->cell[i];
        c->box = theme_box(parent, UI_GUTTER + i * (CARD_W + UI_GAP), y, CARD_W, CARD_ROW_H, C_SUNK);
        lv_obj_set_style_bg_opa(c->box, LV_OPA_TRANSP, 0);        /* the face shows through */
        lv_obj_set_style_radius(c->box, R_TILE, 0);
        gesture_bind(c->box, fn, i);
        c->label = theme_label(c->box, &font_label_14, C_SECOND, 0);
        theme_one_line(c->label, CARD_W - 2 * PAD);
        lv_obj_set_pos(c->label, PAD, 3);
        c->tag = theme_label(c->box, &font_label_14, C_ACCENT_INK, 0);
        lv_obj_align(c->tag, LV_ALIGN_TOP_RIGHT, -PAD, 3);
        c->value = theme_label(c->box, &font_body_16, C_PRIMARY, 0);
        theme_one_line(c->value, CARD_W - 2 * PAD);
        lv_obj_set_pos(c->value, PAD, 3 + LH_12);
    }
}

void card_row_show(struct card_row *r, int on)
{
    for (int i = 0; i < 3; i++)
        show(r->cell[i].box, on);
}

void card_row_set(struct card_row *r, int i, const char *label, const char *tag, const char *value)
{
    struct card_row_cell *c = &r->cell[i];
    int has = label != 0;
    show(c->label, has);
    show(c->value, has);
    show(c->tag, has);
    if (!has)
        return;
    theme_set_text(c->tag, tag);
    int tw = tag[0] ? lv_text_get_width(tag, (uint32_t)strlen(tag), &font_label_14, 0) + TAG_GAP : 0;
    lv_obj_set_width(c->label, CARD_W - 2 * PAD - tw);
    theme_set_text(c->label, label);
    theme_set_text(c->value, value);
}
