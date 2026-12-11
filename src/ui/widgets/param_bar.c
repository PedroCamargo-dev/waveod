#include "ui/widgets/param_bar.h"
#include "ui/theme.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

void param_bar_create(struct param_bar *b, lv_obj_t *parent, int x, int y, int w, int compact)
{
    const lv_font_t *vf = compact ? &font_body_16 : &font_value_20;
    const lv_font_t *lf = compact ? &font_label_14 : &font_tag_15;
    int vh = lv_font_get_line_height(vf), line = compact ? 21 : PARAM_LINE_Y;
    b->box = theme_box(parent, x, y, w, compact ? PARAM_BAR_H_SMALL : PARAM_BAR_H, C_BG);
    lv_obj_set_style_bg_opa(b->box, LV_OPA_TRANSP, 0);
    b->value = theme_label(b->box, vf, C_ACCENT_INK, 0);
    lv_obj_set_width(b->value, w);
    lv_obj_set_style_text_align(b->value, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(b->value, LV_LABEL_LONG_DOT);
    lv_obj_set_size(b->value, w, vh);
    lv_obj_set_pos(b->value, 0, 0);
    b->track = theme_box(b->box, 0, line, w, PARAM_BAR_H2, C_OUTLINE);
    b->fill = theme_box(b->track, 0, 0, 0, PARAM_BAR_H2, C_ACCENT);
    b->label = theme_label(b->box, lf, C_PRIMARY, 0);
    lv_obj_set_width(b->label, w);
    lv_obj_set_style_text_align(b->label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(b->label, LV_LABEL_LONG_DOT);
    lv_obj_set_size(b->label, w, lv_font_get_line_height(lf));
    lv_obj_set_pos(b->label, 0, line + 3);              /* 3 px under the line, as the home's */
}

void param_bar_set(struct param_bar *b, const char *value, const char *tag, const char *label, float frac,
                   uint32_t tint, int quiet)
{
    theme_set_text(b->value, value);
    char text[64];
    lv_snprintf(text, sizeof text, "%s%s%s", tag, tag[0] && label[0] ? " " : "", label);
    theme_set_text(b->label, text);
    theme_set_color(b->value, quiet ? C_QUIET : C_ACCENT_INK);
    theme_set_color(b->label, quiet ? C_QUIET : C_PRIMARY);
    if (frac < 0) {
        lv_obj_add_flag(b->track, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_clear_flag(b->track, LV_OBJ_FLAG_HIDDEN);
    int w = (int)((frac > 1 ? 1 : frac) * (float)lv_obj_get_width(b->track) + 0.5f);
    lv_obj_set_width(b->fill, w);
    theme_set_bg(b->fill, quiet ? C_QUIET : tint);
}
