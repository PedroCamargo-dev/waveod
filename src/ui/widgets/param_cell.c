#include "ui/widgets/param_cell.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include <string.h>

#define CARD_MARGIN 3
#define CARD_PAD    7
#define SW_W        28
#define SW_H        16
#define SW_KNOB     12

enum { PC_ARC = 0, PC_SWITCH = 1, PC_SELECT = 2 };

/* Detect boolean ON / OFF values (English + localized) so SYNC, TRAIL, BRIGHT, EQ, etc. get a tactile switch */
static int parse_on_off(const char *s)
{
    if (!s || !s[0])
        return -1;
    if (strcmp(s, "ON") == 0 || strcmp(s, "On") == 0 || strcmp(s, T(MSG_COMMON_ON)) == 0)
        return 1;
    if (strcmp(s, "OFF") == 0 || strcmp(s, "Off") == 0 || strcmp(s, T(MSG_COMMON_OFF)) == 0)
        return 0;
    return -1;
}

static void apply_layout(struct param_cell *c, int mode)
{
    int cw = c->card_w, ch = c->card_h;
    int vh20 = lv_font_get_line_height(&font_value_20);
    int cy = c->val_y20 + vh20 / 2;
    c->mode = mode;

    /* Header row: label always spans full card width on the exact same top_y line */
    lv_obj_set_align(c->label, LV_ALIGN_TOP_LEFT);
    lv_obj_set_style_text_align(c->label, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_pos(c->label, CARD_PAD, c->top_y);
    lv_obj_set_width(c->label, cw - 2 * CARD_PAD);
    lv_obj_align(c->source, LV_ALIGN_TOP_RIGHT, -CARD_PAD, c->top_y);

    if (mode == PC_ARC) {
        int arc_sz = ch >= 60 ? 32 : ch >= 55 ? 30 : ch >= 48 ? 26 : 24;
        int tx = CARD_PAD + arc_sz + 7;
        int tw = cw - tx - CARD_PAD;
        if (tw < 20)
            tw = 20;

        lv_obj_clear_flag(c->arc, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(c->sw_bg, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(c->track, LV_OBJ_FLAG_HIDDEN);

        lv_obj_set_size(c->arc, arc_sz, arc_sz);
        lv_obj_set_pos(c->arc, CARD_PAD, cy - arc_sz / 2);

        lv_obj_set_align(c->value, LV_ALIGN_TOP_LEFT);
        lv_obj_set_style_text_align(c->value, LV_TEXT_ALIGN_LEFT, 0);
        lv_obj_set_pos(c->value, tx, c->val_y20);
        lv_obj_set_width(c->value, tw);
    } else if (mode == PC_SWITCH) {
        int tx = CARD_PAD + SW_W + 8;
        int tw = cw - tx - CARD_PAD;
        if (tw < 20)
            tw = 20;

        lv_obj_add_flag(c->arc, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(c->sw_bg, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(c->track, LV_OBJ_FLAG_HIDDEN);

        lv_obj_set_pos(c->sw_bg, CARD_PAD, cy - SW_H / 2);

        lv_obj_set_align(c->value, LV_ALIGN_TOP_LEFT);
        lv_obj_set_style_text_align(c->value, LV_TEXT_ALIGN_LEFT, 0);
        lv_obj_set_pos(c->value, tx, c->val_y20);
        lv_obj_set_width(c->value, tw);
    } else {
        int tw = cw - 2 * CARD_PAD;
        if (tw < 20)
            tw = 20;

        lv_obj_add_flag(c->arc, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(c->sw_bg, LV_OBJ_FLAG_HIDDEN);

        lv_obj_set_align(c->value, LV_ALIGN_TOP_LEFT);
        lv_obj_set_style_text_align(c->value, LV_TEXT_ALIGN_LEFT, 0);
        lv_obj_set_pos(c->value, CARD_PAD, c->val_y20);
        lv_obj_set_width(c->value, tw);
    }
}

void param_cell_create(struct param_cell *c, lv_obj_t *parent, int x, int y, int w, int h,
                       const lv_font_t *value_font, int divider)
{
    (void)divider;
    (void)value_font;
    c->box = theme_box(parent, x, y, w, h, C_BG);
    lv_obj_set_style_bg_opa(c->box, LV_OPA_TRANSP, 0);
    c->divider = 0;

    int cw = w - 2 * CARD_MARGIN;
    int ch = h - 2 * CARD_MARGIN;
    if (cw < 40)
        cw = w;
    if (ch < 38)
        ch = h;
    c->card_w = cw;
    c->card_h = ch;
    c->bar_w = cw - 2 * CARD_PAD;
    c->mode = -1;

    /* Shared vertical rhythm: full-width header label on top, rotary/switch + value aligned below */
    int lh = lv_font_get_line_height(&font_label_12);
    int vh20 = lv_font_get_line_height(&font_value_20);
    int vh14 = lv_font_get_line_height(&font_body_14);
    int top = ch >= 60 ? 6 : ch >= 52 ? 5 : 4;
    int ctrl_top = top + lh + (ch >= 58 ? 2 : 1);
    int ctrl_bot = ch - 3;
    int cy = (ctrl_top + ctrl_bot) / 2;
    c->top_y = top;
    c->val_y20 = cy - vh20 / 2;
    if (c->val_y20 + vh20 > ch - 2)
        c->val_y20 = ch - 2 - vh20;
    c->val_y14 = cy - vh14 / 2 + 1;
    if (c->val_y14 + vh14 > ch - 2)
        c->val_y14 = ch - 2 - vh14;

    c->card = theme_box(c->box, (w - cw) / 2, (h - ch) / 2, cw, ch, C_SURFACE);
    lv_obj_set_style_radius(c->card, 7, 0);
    lv_obj_set_style_border_width(c->card, 1, 0);
    lv_obj_set_style_border_color(c->card, rgb(C_LINE), 0);

    /* Rotary Arc for continuous parameters */
    c->arc = lv_arc_create(c->card);
    lv_obj_clear_flag(c->arc, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_arc_set_bg_angles(c->arc, 135, 45);
    lv_arc_set_range(c->arc, 0, 1000);
    lv_arc_set_value(c->arc, 0);
    lv_obj_set_style_arc_width(c->arc, 3, LV_PART_MAIN);
    lv_obj_set_style_arc_width(c->arc, 3, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(c->arc, true, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(c->arc, true, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(c->arc, rgb(C_TRACK), LV_PART_MAIN);
    lv_obj_set_style_arc_color(c->arc, rgb(C_ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(c->arc, rgb(C_TEXT), LV_PART_KNOB);
    lv_obj_set_style_bg_opa(c->arc, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_radius(c->arc, LV_RADIUS_CIRCLE, LV_PART_KNOB);
    lv_obj_set_style_pad_all(c->arc, 1, LV_PART_KNOB);

    /* Tactile LED Toggle Pill for ON / OFF switches (SYNC, TRAIL, etc.) */
    c->sw_bg = theme_box(c->card, CARD_PAD, cy - SW_H / 2, SW_W, SW_H, C_TRACK);
    lv_obj_set_style_radius(c->sw_bg, SW_H / 2, 0);
    lv_obj_set_style_border_width(c->sw_bg, 1, 0);
    lv_obj_set_style_border_color(c->sw_bg, rgb(C_BORDER_OFF), 0);
    c->sw_knob = theme_box(c->sw_bg, 2, (SW_H - SW_KNOB) / 2, SW_KNOB, SW_KNOB, C_OFF);
    lv_obj_set_style_radius(c->sw_knob, LV_RADIUS_CIRCLE, 0);
    lv_obj_add_flag(c->sw_bg, LV_OBJ_FLAG_HIDDEN);

    /* Subtle bottom bar for selector/enum mode */
    c->track = theme_box(c->card, CARD_PAD, ch - 4, c->bar_w, 2, C_TRACK);
    lv_obj_set_style_radius(c->track, 1, 0);
    c->fill = theme_box(c->track, 0, 0, c->bar_w, 2, C_LINE);
    lv_obj_set_style_radius(c->fill, 1, 0);
    lv_obj_add_flag(c->track, LV_OBJ_FLAG_HIDDEN);

    c->label = theme_label(c->card, &font_label_12, C_LABEL, 0);
    lv_label_set_long_mode(c->label, LV_LABEL_LONG_DOT);

    c->source = theme_label(c->card, &font_label_12, C_ACCENT, 0);

    c->value = theme_label(c->card, &font_value_20, C_TEXT, 0);
    lv_label_set_long_mode(c->value, LV_LABEL_LONG_DOT);
    lv_obj_set_style_translate_y(c->value, 0, 0);

    apply_layout(c, PC_ARC);
}

void param_cell_set(struct param_cell *c, const char *label, const char *source, const char *value,
                    float frac, uint32_t label_color, uint32_t value_color, uint32_t fill_color)
{
    int empty = !label[0] && !value[0];
    int sw_state = (!empty && (frac < 0.0f || frac <= 0.001f || frac >= 0.999f)) ? parse_on_off(value) : -1;
    int show_arc = !empty && sw_state < 0 && frac >= 0.0f;
    int want = sw_state >= 0 ? PC_SWITCH : (show_arc ? PC_ARC : PC_SELECT);

    if (c->mode != want)
        apply_layout(c, want);

    int tx = CARD_PAD;
    if (want == PC_ARC)
        tx = CARD_PAD + lv_obj_get_width(c->arc) + 7;
    else if (want == PC_SWITCH)
        tx = CARD_PAD + SW_W + 8;
    int tw = c->card_w - tx - CARD_PAD;
    if (tw < 20)
        tw = 20;

    /* Label always gets full card width (minus CENA / EXP source tag when present) */
    int full_w = c->card_w - 2 * CARD_PAD;
    int lw = source[0] ? full_w - 34 : full_w;
    if (lw < 20)
        lw = 20;
    if (lv_obj_get_width(c->label) != lw)
        lv_obj_set_width(c->label, lw);

    /* Adaptive value font: use 20px when it fits comfortably in both width & height, else 14px on same baseline */
    size_t vlen = strlen(value);
    int w20 = (int)lv_text_get_width(value, (uint32_t)vlen, &font_value_20, 0);
    int use_small = (c->card_h < 48) || (w20 > tw);
    const lv_font_t *vf = use_small ? &font_body_14 : &font_value_20;
    int vy = use_small ? c->val_y14 : c->val_y20;
    if (lv_obj_get_style_text_font(c->value, 0) != vf)
        lv_obj_set_style_text_font(c->value, vf, 0);
    if (lv_obj_get_y(c->value) != vy)
        lv_obj_set_y(c->value, vy);
    if (lv_obj_get_width(c->value) != tw)
        lv_obj_set_width(c->value, tw);

    theme_set_text(c->label, label);
    theme_set_text(c->source, source);
    theme_set_text(c->value, value);
    theme_set_color(c->label, label_color);

    theme_set_bg(c->card, empty ? C_BG : C_SURFACE);
    theme_set_border(c->card, empty ? C_BG : C_LINE);

    if (empty) {
        lv_obj_add_flag(c->arc, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(c->sw_bg, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(c->track, LV_OBJ_FLAG_HIDDEN);
        theme_set_color(c->value, value_color);
        return;
    }

    if (want == PC_SWITCH) {
        int muted = (label_color == C_DIM || label_color == C_OFF);
        theme_set_bg(c->sw_bg, sw_state ? (muted ? C_RAISED : fill_color) : C_BG);
        theme_set_border(c->sw_bg, sw_state ? fill_color : C_BORDER_OFF);
        theme_set_bg(c->sw_knob, sw_state ? (muted ? C_TEXT : C_BG) : C_OFF);
        lv_obj_set_x(c->sw_knob, sw_state ? (SW_W - SW_KNOB - 3) : 2);
        theme_set_color(c->value, sw_state ? (muted ? value_color : fill_color) : C_OFF);
        return;
    }

    theme_set_color(c->value, value_color);

    if (want == PC_SELECT) {
        lv_obj_clear_flag(c->track, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_width(c->fill, c->bar_w);
        theme_set_bg(c->fill, value_color == C_ACCENT ? C_ACCENT : C_LINE);
        return;
    }

    /* PC_ARC */
    if (frac > 1.0f)
        frac = 1.0f;
    int val = (int)(frac * 1000.0f + 0.5f);
    if (lv_arc_get_value(c->arc) != val)
        lv_arc_set_value(c->arc, val);
    if (lv_color_to_u32(lv_obj_get_style_arc_color(c->arc, LV_PART_INDICATOR)) != lv_color_to_u32(rgb(fill_color)))
        lv_obj_set_style_arc_color(c->arc, rgb(fill_color), LV_PART_INDICATOR);
    uint32_t dot = (label_color == C_DIM || label_color == C_OFF) ? C_OFF : C_TEXT;
    if (lv_color_to_u32(lv_obj_get_style_bg_color(c->arc, LV_PART_KNOB)) != lv_color_to_u32(rgb(dot)))
        lv_obj_set_style_bg_color(c->arc, rgb(dot), LV_PART_KNOB);
}
