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
        /* the value over a thin line, the target under it: the dock's and the home's bar, compact */
        c->value = theme_label(c->box, &font_body_16, C_ACCENT, 0);
        lv_obj_set_width(c->value, CARD_W - 2 * PAD);
        lv_obj_set_style_text_align(c->value, LV_TEXT_ALIGN_CENTER, 0);
        theme_one_line(c->value, CARD_W - 2 * PAD);
        lv_obj_set_pos(c->value, PAD, 0);
        c->track = theme_box(c->box, PAD, 19, CARD_W - 2 * PAD, 2, C_OUTLINE);
        c->fill = theme_box(c->track, 0, 0, 0, 2, C_ACCENT);
        c->label = theme_label(c->box, &font_label_14, C_PRIMARY, 0);
        lv_obj_set_width(c->label, CARD_W - 2 * PAD);
        lv_obj_set_style_text_align(c->label, LV_TEXT_ALIGN_CENTER, 0);
        theme_one_line(c->label, CARD_W - 2 * PAD);
        lv_obj_set_pos(c->label, PAD, 22);
        c->tag = theme_label(c->box, &font_label_14, C_SECOND, 0);      /* composed into the label: kept empty */
        lv_obj_set_pos(c->tag, PAD, 22);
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
    if (!label) {
        show(c->label, 0);
        show(c->value, 0);
        show(c->tag, 0);
        show(c->track, 0);
        return;
    }
    show(c->label, 1);
    show(c->value, 1);
    show(c->track, 1);
    theme_set_text(c->tag, "");
    char text[64];
    lv_snprintf(text, sizeof text, "%s%s%s", tag, tag[0] && label[0] ? " " : "", label);   /* "DRV VOLUME" */
    theme_set_text(c->label, text);
    theme_set_text(c->value, value);
}
