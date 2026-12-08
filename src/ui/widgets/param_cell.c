#include "ui/widgets/param_cell.h"
#include "ui/theme.h"
#include "ui/sdram_code.h"

#define VALUE_GAP  3           /* value -> bar */
#define BAR_H      8           /* the bar is a pill: 1 px outline + fill */
#define BAR_EDGE   1
#define LABEL_GAP  5           /* bar -> name */

/* the outline is a dimmed fill: the design's track reads as an amber hairline */
static uint32_t dim(uint32_t c)
{
    uint32_t r = ((c >> 16) & 0xFF) * 42 / 100, g = ((c >> 8) & 0xFF) * 42 / 100, b = (c & 0xFF) * 42 / 100;
    return (r << 16) | (g << 8) | b;
}

void param_cell_create(struct param_cell *c, lv_obj_t *parent, int x, int y, int w, int h,
                       const lv_font_t *value_font, int pad)
{
    c->box = theme_box(parent, x, y, w, h, C_BG);
    lv_obj_set_style_bg_opa(c->box, LV_OPA_TRANSP, 0);
    int vh = lv_font_get_line_height(value_font);
    int lh = lv_font_get_line_height(&font_label_12);
    int vgap = VALUE_GAP, lgap = LABEL_GAP, total = vh + vgap + BAR_H + lgap + lh;
    if (total > h - 2) {                    /* a short strip (52 px): give the two gaps back */
        int need = total - (h - 2), cut = need < lgap ? need : lgap;
        lgap -= cut;
        need -= cut;
        if (need > 0)
            vgap -= need < vgap ? need : vgap;
        total = vh + vgap + BAR_H + lgap + lh;
    }
    int top = (h - total) / 2;
    if (top < 1)                            /* a 52 px row (models screen) just fits */
        top = 1;
    if (pad >= 0) {
        c->pad = pad;
    } else {
        c->pad = w / 7;                     /* fit the cell: bounded for narrow cells */
        if (c->pad < 12)
            c->pad = 12;
        if (c->pad > 24)
            c->pad = 24;
    }
    c->bar_w = w - 2 * c->pad;
    c->label_y = top + vh + vgap + BAR_H + lgap;

    /* value on top, centred in the cell */
    c->value = theme_label(c->box, value_font, C_ACCENT, 0);
    lv_obj_set_pos(c->value, c->pad, top);
    lv_obj_set_width(c->value, c->bar_w);
    lv_obj_set_style_text_align(c->value, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(c->value, LV_LABEL_LONG_CLIP);

    /* the bar: a rounded outline in the fill's colour, the fill drawn inside it */
    c->track = theme_box(c->box, c->pad, top + vh + vgap, c->bar_w, BAR_H, C_BG);
    lv_obj_set_style_bg_opa(c->track, LV_OPA_TRANSP, 0);      /* the panel shows through the empty part */
    lv_obj_set_style_radius(c->track, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(c->track, BAR_EDGE, 0);
    lv_obj_set_style_border_opa(c->track, LV_OPA_COVER, 0);
    lv_obj_set_style_border_side(c->track, LV_BORDER_SIDE_FULL, 0);
    lv_obj_set_style_border_color(c->track, rgb(dim(C_ACCENT)), 0);
    c->fill = theme_box(c->track, BAR_EDGE, BAR_EDGE, 0, BAR_H - 2 * BAR_EDGE, C_ACCENT);
    lv_obj_set_style_radius(c->fill, LV_RADIUS_CIRCLE, 0);

    /* the tag and the name, one centred line under the bar */
    c->source = theme_label(c->box, &font_label_12, C_OFF, 0);
    c->label = theme_label(c->box, &font_label_12, C_LABEL, 0);
    lv_label_set_long_mode(c->source, LV_LABEL_LONG_CLIP);
    lv_label_set_long_mode(c->label, LV_LABEL_LONG_CLIP);
    lv_obj_set_pos(c->source, c->pad, c->label_y);
    lv_obj_set_pos(c->label, c->pad, c->label_y);
}

void param_cell_set(struct param_cell *c, const char *label, const char *source, const char *value,
                    float frac, uint32_t label_color, uint32_t value_color, uint32_t fill_color)
{
    theme_set_text(c->label, label);
    theme_set_text(c->source, source);
    theme_set_color(c->label, label_color);
    theme_set_color(c->source, label_color);  /* the caller re-colours it when the tag is a link/scene */
    theme_set_text(c->value, value);
    theme_set_color(c->value, value_color);

    /* "A3-DRV Volume": the tag and the name centred as one group (the tag first, dimmer) */
    int space = source[0] && label[0] ? 6 : 0;
    int wsrc = source[0] ? (int)lv_text_get_width(source, lv_strlen(source), &font_label_12, 0) : 0;
    int start = (c->bar_w - wsrc - space -
                 (label[0] ? (int)lv_text_get_width(label, lv_strlen(label), &font_label_12, 0) : 0)) / 2;
    if (start < 0)
        start = 0;
    lv_obj_set_pos(c->source, c->pad + start, c->label_y);
    lv_obj_set_width(c->source, wsrc);
    lv_obj_set_pos(c->label, c->pad + start + wsrc + space, c->label_y);
    lv_obj_set_width(c->label, c->bar_w - start - wsrc - space);

    lv_obj_set_style_border_color(c->track, rgb(dim(fill_color)), 0);
    if (frac < 0) {
        lv_obj_add_flag(c->track, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_clear_flag(c->track, LV_OBJ_FLAG_HIDDEN);
    if (frac > 1)
        frac = 1;
    int inner = c->bar_w - 2 * BAR_EDGE;
    int w = (int)(frac * (float)inner + 0.5f);
    if (lv_obj_get_width(c->fill) != w)
        lv_obj_set_width(c->fill, w);
    theme_set_bg(c->fill, fill_color);
}
