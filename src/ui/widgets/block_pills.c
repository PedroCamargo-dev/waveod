#include "ui/widgets/block_pills.h"
#include "model/rig.h"
#include "ui/i18n.h"
#include "ui/images/icons.h"
#include "ui/theme.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

#define PAD      11                 /* a pill's text from its ends */
#define LH_12    14                 /* the labels' line as laid out (font_label_14's own: 16) */
#define LH_14    17                 /* the body text's (font_body_16's own: 18) */
#define ICON_W   14                 /* the power icon */
#define DOT      8                  /* the effect's colour before its name */
#define CARET    12

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;                             /* as it is: no redraw */
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static int text_w(const char *t, const lv_font_t *f)
{
    return lv_text_get_width(t, (uint32_t)strlen(t), f, 0);
}

static lv_obj_t *pill(lv_obj_t *parent, int y)
{
    lv_obj_t *o = theme_box(parent, 0, y, PILLS_H, PILLS_H, C_SURFACE);
    lv_obj_set_style_radius(o, R_ROUND, 0);
    lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
    return o;
}

void block_pills_create(struct block_pills *b, lv_obj_t *parent, int y)
{
    b->power = pill(parent, y);
    b->power_icon = theme_icon(b->power, &icon_power, C_SECOND);
    lv_obj_set_pos(b->power_icon, PAD, (PILLS_H - ICON_W) / 2);
    b->power_text = theme_label(b->power, &font_body_16, C_SECOND, 0);
    lv_obj_set_pos(b->power_text, PAD + ICON_W + 6, (PILLS_H - LH_14) / 2);
    b->power_scene = theme_label(b->power, &font_label_14, C_ACCENT_INK, 0);   /* "C2": the switch goes to that scene */
    b->model = pill(parent, y);
    b->model_dot = theme_box(b->model, PAD, (PILLS_H - DOT) / 2, DOT, DOT, C_QUIET);
    lv_obj_set_style_radius(b->model_dot, R_TILE, 0);
    b->model_name = theme_label(b->model, &font_body_16, C_PRIMARY, 0);
    theme_one_line(b->model_name, 40);
    lv_obj_set_pos(b->model_name, PAD + DOT + 6, (PILLS_H - LH_14) / 2);
    b->model_caret = theme_icon(b->model, &icon_next_12, C_SECOND);
    b->page = pill(parent, y);
    b->page_text = theme_label(b->page, &font_body_16, C_PRIMARY, 0);
    lv_obj_set_pos(b->page_text, PAD, (PILLS_H - LH_14) / 2);
    b->page_caret = theme_icon(b->page, &icon_next_12, C_SECOND);
    b->model_set = 0;
}

void block_pills_y(struct block_pills *b, int y)
{
    lv_obj_set_y(b->power, y);                      /* (LVGL leaves a value that is the same alone) */
    lv_obj_set_y(b->model, y);
    lv_obj_set_y(b->page, y);
}

void block_pills_show(struct block_pills *b, int power, int model)
{
    show(b->power, power);
    show(b->model, model);
}

int block_pills_power(struct block_pills *b, const struct rig *r, int slot, uint32_t color, int x)
{
    char sc[4] = "";
    int on = r->preset.slot[slot].on;
    uint32_t fg = on ? C_PRIMARY : C_SECOND;
    /* On / Off, and the scene it goes to while one is edited */
    const char *word = T(on ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF);
    if (rig_scene_editing(r))
        sc[0] = 'C', sc[1] = (char)('1' + rig_scene_active(r) % SCENE_COUNT);
    int ww = text_w(word, &font_body_16), pw = PAD + ICON_W + 6 + ww + PAD;
    show(b->power_scene, sc[0] != 0);
    if (sc[0]) {
        theme_set_text(b->power_scene, sc);
        lv_obj_set_pos(b->power_scene, pw - PAD + 6, (PILLS_H - LH_12) / 2);
        theme_set_color(b->power_scene, C_ACCENT_INK);
        pw += 6 + text_w(sc, &font_label_14);
    }
    lv_obj_set_x(b->power, x);
    lv_obj_set_width(b->power, pw);
    theme_set_bg(b->power, on ? color : C_SURFACE);
    theme_set_icon(b->power_icon, &icon_power, fg);
    theme_set_text(b->power_text, word);
    theme_set_color(b->power_text, on ? C_PRIMARY : C_SECOND);
    return pw;
}

void block_pills_model(struct block_pills *b, const char *name, int on, uint32_t color, int x, int room)
{
    int nw = text_w(name, &font_body_16);
    nw = nw > room ? room : nw;
    nw = nw < 0 ? 0 : nw;
    lv_obj_set_x(b->model, x);
    lv_obj_set_width(b->model, PILLS_MODEL_FIXED + nw);
    theme_set_bg(b->model_dot, on ? color : C_QUIET);
    uint32_t h = 2166136261u;               /* set when it differs from the one last given (FNV-1a) */
    for (const char *t = name; *t; t++)
        h = (h ^ (uint8_t)*t) * 16777619u;
    if (h != b->model_set) {
        b->model_set = h;
        lv_label_set_text(b->model_name, name);
    }
    lv_obj_set_width(b->model_name, nw);
    lv_obj_set_pos(b->model_caret, PAD + DOT + 6 + nw + 6, (PILLS_H - CARET) / 2);
}

int block_pills_page(struct block_pills *b, int page, int pages, int right)
{
    show(b->page, pages > 1);
    if (pages <= 1)
        return right;
    char t[12];
    lv_snprintf(t, sizeof t, "%d/%d", page + 1, pages);
    int tw = text_w(t, &font_body_16), w = PAD + tw + 2 + CARET + 7, x = right - w;
    lv_obj_set_x(b->page, x);
    lv_obj_set_width(b->page, w);
    theme_set_text(b->page_text, t);
    lv_obj_set_pos(b->page_caret, PAD + tw + 2, (PILLS_H - CARET) / 2);
    return x - PILLS_GAP;
}
