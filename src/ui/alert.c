#include "ui/alert.h"
#include "ui/i18n.h"
#include "ui/images/icons.h"
#include "ui/theme.h"
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

/*
 * The box is 280 px wide in the middle of the screen, as tall as its text; a text too tall for that (a crash
 * report in a long language) widens it to the screen's width less the gutters. A note: grey, the title and the text
 * centred, OK in amber under a line. A problem: an amber ground and ring, the warning sign before the title, the
 * text to the left, OK on an amber pill. OK is drawn only: a tap anywhere answers it.
 */
#define BOX_W      280
#define WIDE_W     (UI_W - 2 * UI_GUTTER)
#define MAX_H      (UI_H - 2 * UI_GUTTER)
#define RING       2                /* the problem's ring; a note's is its own ground */
#define PAD_X      16               /* inside the ring */
#define PAD_T      14
#define PAD_B      12
#define TITLE_GAP  5
#define LINE_SP    2                /* between the text's lines */
#define LH_14      17               /* the body text's line as laid out (font_body_16's own: 18) */
#define ICON       16
#define ICON_GAP   6
#define ROW_H      44               /* a note's OK, under the line */
#define PILL_H     30               /* a problem's OK */
#define C_TEXT_NOTE    theme_rgb(TR_NOTE)
#define C_LINE_NOTE    C_EDGE  
#define C_PROBLEM_BG   theme_rgb(TR_PROBLEM_BG)
#define C_TEXT_PROBLEM theme_rgb(TR_PROBLEM)

static lv_obj_t *veil, *box, *icon, *title, *text, *line, *ok, *ok_text;

static void hide(void)
{
    lv_obj_add_flag(veil, LV_OBJ_FLAG_HIDDEN);
}

static void tapped(lv_event_t *e)
{
    (void)e;
    hide();
}

static void show(lv_obj_t *o, int on)
{
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static void create(void)
{
    /* the veil dims the screen and takes the touches meant for the screen below */
    veil = theme_box(lv_layer_top(), 0, 0, UI_W, UI_H, 0x000000);
    lv_obj_set_style_bg_opa(veil, LV_OPA_60, 0);
    lv_obj_add_flag(veil, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(veil, tapped, LV_EVENT_CLICKED, 0);

    box = theme_box(veil, 0, 0, BOX_W, 100, C_RAISED);
    lv_obj_set_style_radius(box, R_CARD, 0);
    lv_obj_set_style_border_width(box, RING, 0);
    icon = theme_icon(box, &icon_warn_16, C_ACCENT);
    title = theme_label(box, &font_body_16, C_PRIMARY, 0);
    lv_label_set_long_mode(title, LV_LABEL_LONG_WRAP);
    text = theme_label(box, &font_label_14, C_TEXT_NOTE, 0);
    lv_label_set_long_mode(text, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_line_space(text, LINE_SP, 0);
    line = theme_box(box, 0, 0, BOX_W, 1, C_LINE_NOTE);
    ok = theme_box(box, 0, 0, BOX_W, ROW_H, C_ACCENT);
    lv_obj_set_style_radius(ok, R_ROUND, 0);
    ok_text = theme_label(ok, &font_body_16, C_ACCENT, 0);
}

/* the height of `s` in `font` on lines w wide */
static int text_h(const char *s, const lv_font_t *font, int line_sp, int w)
{
    lv_point_t sz;
    lv_text_get_size(&sz, s, font, 0, line_sp, w, LV_TEXT_FLAG_NONE);
    return sz.y;
}

/* the box's height when it is w wide (the ring included) */
static int box_h(int problem, int w)
{
    int in = w - 2 * RING - 2 * PAD_X;
    int th = text_h(lv_label_get_text(title), &font_body_16, 0, problem ? in - ICON - ICON_GAP : in);
    int h = PAD_T + th + TITLE_GAP + text_h(lv_label_get_text(text), &font_label_14, LINE_SP, in) + PAD_B;
    return 2 * RING + h + (problem ? PILL_H + PAD_B : 1 + ROW_H);
}

static void place(int problem, int w, int h)
{
    int in = w - 2 * RING - 2 * PAD_X;
    lv_obj_set_size(box, w, h);
    lv_obj_center(box);
    int tx = PAD_X + (problem ? ICON + ICON_GAP : 0);
    lv_obj_set_pos(icon, PAD_X, PAD_T + (LH_14 - ICON) / 2);
    lv_obj_set_pos(title, tx, PAD_T);
    lv_obj_set_width(title, in - (tx - PAD_X));
    lv_obj_update_layout(title);
    lv_obj_set_pos(text, PAD_X, PAD_T + lv_obj_get_height(title) + TITLE_GAP);
    lv_obj_set_width(text, in);
    int bottom = h - 2 * RING;
    if (problem) {
        lv_obj_set_pos(ok, PAD_X, bottom - PAD_B - PILL_H);
        lv_obj_set_size(ok, in, PILL_H);
    } else {
        lv_obj_set_pos(line, 0, bottom - ROW_H - 1);
        lv_obj_set_width(line, w - 2 * RING);
        lv_obj_set_pos(ok, 0, bottom - ROW_H);
        lv_obj_set_size(ok, w - 2 * RING, ROW_H);
    }
    lv_obj_center(ok_text);
}

void alert_show(enum alert_kind kind, const char *t, const char *body)
{
    int problem = kind == ALERT_PROBLEM;
    if (!veil)
        create();
    theme_set_text(title, t);
    theme_set_text(text, body);
    theme_set_text(ok_text, T(MSG_SYS_ALERT_OK));   /* here: the language may have changed since create() */
    lv_text_align_t align = problem ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_CENTER;
    lv_obj_set_style_text_align(title, align, 0);
    lv_obj_set_style_text_align(text, align, 0);
    theme_set_bg(box, problem ? C_PROBLEM_BG : C_RAISED);
    theme_set_border(box, problem ? C_ACCENT : C_RAISED);
    theme_set_color(text, problem ? C_TEXT_PROBLEM : C_TEXT_NOTE);
    lv_obj_set_style_bg_opa(ok, problem ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    theme_set_color(ok_text, problem ? C_BG : C_ACCENT);
    show(icon, problem);
    show(line, !problem);
    int w = BOX_W, h;
    while ((h = box_h(problem, w)) > MAX_H && w < WIDE_W)
        w = WIDE_W;                         /* too tall: as wide as the screen allows */
    place(problem, w, h);
    lv_obj_clear_flag(veil, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(veil);
}

void alert_keep_on_top(void)
{
    if (alert_shown())
        lv_obj_move_foreground(veil);
}

int alert_shown(void)
{
    return veil && !lv_obj_has_flag(veil, LV_OBJ_FLAG_HIDDEN);
}

int alert_input(const struct input_event *ev)
{
    static int closer = -1;                 /* the button that closed the alert, until it is released */
    if (!alert_shown()) {
        if (closer < 0 || ev->id != closer || (ev->type != IN_HOLD && ev->type != IN_RELEASE))
            return 0;
        if (ev->type == IN_RELEASE)
            closer = -1;
        return 1;
    }
    if (ev->type == IN_PRESS) {
        hide();
        closer = ev->id;
    }
    return 1;
}
