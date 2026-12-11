#include "ui/widgets/dock.h"
#include "ui/theme.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

/* The home's parameter: the value in amber over a thin line, the target under it, as the Presets tab draws its
   three quick knobs. No card: on the face, the line is the cell. */
#define CARD_H   (UI_DOCK_H - 8)
#define CARD_W   ((UI_W - 2 * UI_GUTTER - (DOCK_CELLS - 1) * UI_GAP) / DOCK_CELLS)
#define PAD_X    6
#define INNER_W  (CARD_W - 2 * PAD_X)
#define VALUE_Y  0
#define BAR_H    2
#define BAR_Y    27
#define LABEL_Y  36               /* the shared bar's label line (param_bar.h) */
#define TAG_ROOM 34                 /* "DRV", "LOOP" and a gap */
#define TAG_GAP  6                  /* dock_set_source: between the name and its measured tag, */
#define NAME_MIN 40                 /* and what the name keeps at least */

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;                             /* as it is: no redraw */
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

void dock_create(struct dock *d, lv_obj_t *parent)
{
    dock_create_at(d, parent, UI_H - UI_DOCK_H - 5);      /* the bar's top at 207: the Presets tab's) */
}

void dock_create_at(struct dock *d, lv_obj_t *parent, int y)
{
    for (int i = 0; i < DOCK_CELLS; i++) {
        struct dock_cell *c = &d->cell[i];
        c->box = theme_box(parent, UI_GUTTER + i * (CARD_W + UI_GAP), y, CARD_W, CARD_H, C_BG);
        lv_obj_set_style_bg_opa(c->box, LV_OPA_TRANSP, 0);      /* the face shows: no card around a parameter */
        c->value = theme_label(c->box, &font_value_20, C_ACCENT_INK, 0);
        lv_obj_set_pos(c->value, 0, VALUE_Y);
        lv_obj_set_width(c->value, CARD_W);
        lv_obj_set_style_text_align(c->value, LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_long_mode(c->value, LV_LABEL_LONG_CLIP);
        c->track = theme_box(c->box, PAD_X, BAR_Y, INNER_W, BAR_H, C_OUTLINE);
        c->fill = theme_box(c->track, 0, 0, 0, BAR_H, C_ACCENT);
        c->label = theme_label(c->box, &font_tag_15, C_PRIMARY, 0);
        lv_obj_set_pos(c->label, 0, LABEL_Y);
        lv_obj_set_width(c->label, CARD_W);
        lv_obj_set_style_text_align(c->label, LV_TEXT_ALIGN_CENTER, 0);
        theme_one_line(c->label, CARD_W);
        c->tag = theme_label(c->box, &font_tag_15, C_SECOND, 0);        /* composed into the label: kept empty */
        lv_obj_set_pos(c->tag, 0, LABEL_Y);
        c->hold = theme_box(c->box, 6, CARD_H - 2, CARD_W - 12, 2, C_BG);
        lv_obj_set_style_bg_opa(c->hold, LV_OPA_TRANSP, 0);
        c->ring = 0;
        c->label_set = c->value_set = 0;
    }
}

void dock_ringed(struct dock *d)
{
    for (int i = 0; i < DOCK_CELLS; i++) {
        struct dock_cell *c = &d->cell[i];
        c->ring = theme_box(c->box, 0, 0, CARD_W, CARD_H, C_BG);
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

static void set_tag(struct dock *d, int i, const char *label, const char *tag, uint32_t tag_color, const char *value,
                    float frac, uint32_t tint, int quiet, int tag_room)
{
    struct dock_cell *c = &d->cell[i];
    (void)tag_room;
    char text[64];
    lv_snprintf(text, sizeof text, "%s%s%s", tag, tag[0] && label[0] ? " " : "", label);     /* "DRV VOLUME" */
    theme_set_text(c->label, text);
    theme_set_text(c->tag, "");
    theme_set_text(c->value, value);
    theme_set_color(c->label, quiet ? C_QUIET : C_PRIMARY);
    theme_set_color(c->value, quiet ? C_QUIET : C_ACCENT_INK);
    show(c->track, frac >= 0);
    if (frac < 0)
        return;
    if (frac > 1)
        frac = 1;
    lv_obj_set_width(c->fill, (int)(frac * (float)INNER_W + 0.5f));
    theme_set_bg(c->fill, quiet ? C_QUIET : C_ACCENT);   /* the same line colour as the Presets tab */
    (void)tint;
}

void dock_set_tag(struct dock *d, int i, const char *label, const char *tag, uint32_t tag_color, const char *value,
                  float frac, uint32_t tint, int quiet)
{
    set_tag(d, i, label, tag, tag_color, value, frac, tint, quiet, TAG_ROOM);
}

void dock_set_source(struct dock *d, int i, const char *label, const char *tag, uint32_t tag_color, const char *value,
                     float frac, uint32_t tint, int quiet)
{
    int w = lv_text_get_width(tag, (uint32_t)strlen(tag), &font_label_14, 0) + TAG_GAP;
    set_tag(d, i, label, tag, tag_color, value, frac, tint, quiet, w > INNER_W - NAME_MIN ? INNER_W - NAME_MIN : w);
}

void dock_set(struct dock *d, int i, const char *label, const char *tag, const char *value, float frac,
              uint32_t tint, int quiet)
{
    dock_set_tag(d, i, label, tag, tint, value, frac, tint, quiet);
}

void dock_empty(struct dock *d, int i)
{
    struct dock_cell *c = &d->cell[i];
    theme_set_text(c->label, "");
    theme_set_text(c->tag, "");
    theme_set_text(c->value, "");
    show(c->track, 0);
    c->label_set = c->value_set = 0;
}

/* a label's text when it is not the one given last (FNV-1a): a cut label holds the dots, not the text */
static void kept(lv_obj_t *l, uint32_t *set, const char *text)
{
    uint32_t h = 2166136261u;
    for (const char *t = text; *t; t++)
        h = (h ^ (uint8_t)*t) * 16777619u;
    if (h != *set) {
        *set = h;
        lv_label_set_text(l, text);
    }
}

void dock_set_fit(struct dock *d, int i, const char *label, const char *value, float frac, uint32_t tint, int quiet)
{
    struct dock_cell *c = &d->cell[i];
    const lv_font_t *f = lv_text_get_width(value, (uint32_t)strlen(value), &font_value_20, 0) <= INNER_W
                             ? &font_value_20 : &font_body_16;
    if (lv_obj_get_style_text_font(c->value, 0) != f || lv_label_get_long_mode(c->value) != LV_LABEL_LONG_DOT) {
        int lh = lv_font_get_line_height(f), base = lv_font_get_line_height(&font_value_20) - font_value_20.base_line;
        lv_obj_set_style_text_font(c->value, f, 0);
        lv_label_set_long_mode(c->value, LV_LABEL_LONG_DOT);
        lv_obj_set_height(c->value, lh);
        lv_obj_set_y(c->value, VALUE_Y + base - (lh - f->base_line));     /* on the 20 px value's baseline */
        c->value_set = 0;
    }
    kept(c->label, &c->label_set, label);
    lv_obj_set_width(c->label, CARD_W);
    theme_set_text(c->tag, "");
    kept(c->value, &c->value_set, value);
    theme_set_color(c->label, quiet ? C_QUIET : C_PRIMARY);
    theme_set_color(c->value, quiet ? C_QUIET : C_ACCENT_INK);
    show(c->track, frac >= 0);
    if (frac < 0)
        return;
    lv_obj_set_width(c->fill, (int)((frac > 1 ? 1 : frac) * (float)INNER_W + 0.5f));
    theme_set_bg(c->fill, quiet ? C_QUIET : C_ACCENT);   /* the same line colour as the Presets tab */
    (void)tint;
}
