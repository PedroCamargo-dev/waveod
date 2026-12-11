/*
 * Calibrating an expression pedal (Settings › Expression pedals, or a pedal's Calibrate row), in the rounded style
 * (ui/theme.h), the design's board 10: its range in the original's steps (heel, toe, then the toe switch for pedal 1).
 *
 * Bar: "Calibrate pedal 1", under it that the pedals move nothing while this is open (ui.c reads them only), and at
 * its right Pedal 1 / Pedal 2 (gone during the steps: the pedal cannot change then). Left, a card with the pedal
 * drawn moving as it moves (amber in the heel and toe steps), its toe switch lit while pressed (pedal 1), and where
 * the pedal is now (0..255). Right, what to do: the
 * steps in one line, or the step and what to do in it (or that the pedal 2 jack is set for footswitches), and the
 * button: Start, Next, Save. Under them the pedal's whole travel: the calibrated range, where the pedal is now, the
 * toe switch's threshold. The dock: Heel, Toe, Toe switch on knobs 1-3, the calibration as it is (pedal 2: no toe
 * switch); during the steps the steps' values (done grey, the one being taken live, the ones to come a dash).
 *
 * Nothing changes until the last step: Save writes the range (and the threshold), EXIT before that leaves the
 * calibration as it was. The toe switch threshold is three quarters of the way from the toe to the strongest press;
 * with no press past the toe the old threshold stays (or none, when it falls inside the range).
 *
 * Controls: MENU press = the button, MENU turns = pedal 1 / 2, knobs 1-3 = heel, toe, toe switch (fine adjustment,
 * at once), EXIT or GLOBAL = cancel the steps / back. Touch: the button, Pedal 1 / Pedal 2.
 */
#include "model/globals.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/dock.h"
#include "ui/widgets/top_bar.h"
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define BODY_Y     (UI_TOPBAR_H + 2)
#define ART_W      190
#define ART_H      136
#define COL_X      (UI_GUTTER + ART_W + 10)
#define COL_W      (UI_W - UI_GUTTER - COL_X)
#define BUTTON_H   36
#define BUTTON_Y   (BODY_Y + ART_H - 2 - BUTTON_H)
#define RING       2                        /* the button's white ring: MENU press is the button */
#define TRAVEL_Y   (BODY_Y + ART_H + 10)
#define TRAVEL_W   (UI_W - 2 * UI_GUTTER)
#define TRAVEL_H   10
#define MARK_H     16
#define LH_12      14
#define MIN_SPAN   32                       /* a shorter range is a mistake */
#define TOE_MARGIN 8                        /* a press this far past the toe is the toe switch */
#define C_RANGE    theme_rgb(TR_ACCENT_LOW) /* the calibrated range on the travel: dim amber */

/* the pedal drawn (in the card): its base, the treadle on its pivot, the toe switch on the base under the toe */
#define BASE_X     22
#define BASE_Y     72
#define BASE_W     146
#define BASE_H     12
#define PIVOT_X    31                       /* the treadle's heel end, its middle */
#define PIVOT_Y    70
#define TREAD_L    123
#define TREAD_T    9
#define HEEL_DEG   (-21)                    /* the treadle at the heel (toe up) and at the toe (on the base) */
#define TOE_DEG    (-1)
#define SW_X       124
#define SW_W       20
#define SW_H       4
#define TAG_X      22                       /* Heel and Toe from the card's sides */

enum step { ST_IDLE, ST_HEEL, ST_TOE, ST_SWITCH };

static struct {
    struct dock dock;
    lv_obj_t *art, *base, *tread, *pivot, *toe_sw, *heel_tag, *toe_tag, *now;
    lv_point_precise_t tread_pts[5];
    int deg_drawn;                          /* the treadle's angle and colour drawn (no redraw while the same) */
    uint32_t tread_col;
    lv_obj_t *title, *hint, *button, *button_text;
    lv_obj_t *track, *range, *now_mark, *toe_mark;
    enum step step;
    int lo, hi, peak;                       /* the steps' values */
    int seen;                               /* the pedal's value drawn */
} s SDRAM_BSS;

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static int pedal_now(const struct ui_ctx *ui)
{
    return expression_value(ui->pedals, ui->exp_cal);
}

static int has_switch(const struct ui_ctx *ui)
{
    return ui->exp_cal == 0;                /* EXP 1 only (the original's) */
}

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;                             /* as it is: no redraw */
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

/* ---------------------------------------------------------------- actions */

static void cancel(void)
{
    s.step = ST_IDLE;
}

static void next(struct ui_ctx *ui)
{
    struct globals *g = ui->globals;
    int n = ui->exp_cal, now = pedal_now(ui);
    char text[48];
    switch (s.step) {
    case ST_IDLE:
        s.step = ST_HEEL;
        break;
    case ST_HEEL:
        s.lo = now;
        s.step = ST_TOE;
        break;
    case ST_TOE:
        s.hi = now;
        if (s.hi - s.lo < MIN_SPAN) {
            ui_toast(T(MSG_EXPCAL_SHORT_RANGE));
            s.step = ST_HEEL;
            break;
        }
        if (has_switch(ui)) {
            s.peak = now;
            s.step = ST_SWITCH;
            break;
        }
        g->exp_min[n] = (int16_t)s.lo;
        g->exp_max[n] = (int16_t)s.hi;
        lv_snprintf(text, sizeof text, T(MSG_EXPCAL_CALIBRATED), n + 1);
        ui_toast(text);
        s.step = ST_IDLE;
        break;
    case ST_SWITCH:
        g->exp_min[n] = (int16_t)s.lo;
        g->exp_max[n] = (int16_t)s.hi;
        if (s.peak > s.hi + TOE_MARGIN) {
            g->exp_toe[n] = (int16_t)clamp((s.hi + 3 * s.peak) / 4, s.hi + 1, 255);
            lv_snprintf(text, sizeof text, T(MSG_EXPCAL_CALIBRATED), n + 1);
        } else {
            if (g->exp_toe[n] <= s.hi)
                g->exp_toe[n] = 255;        /* inside the range it would press itself: none */
            lv_snprintf(text, sizeof text, T(MSG_EXPCAL_CALIBRATED_NO_SWITCH), n + 1);
        }
        ui_toast(text);
        s.step = ST_IDLE;
        break;
    }
    ui->rev++;
}

static void pick(struct ui_ctx *ui, int n)
{
    if (s.step != ST_IDLE || n == ui->exp_cal)
        return;
    ui->exp_cal = n;
    s.seen = -1;
    ui->rev++;
}

static void fine(struct ui_ctx *ui, int knob, int d)
{
    struct globals *g = ui->globals;
    int n = ui->exp_cal;
    if (s.step != ST_IDLE)
        return;
    if (knob == 0)
        g->exp_min[n] = (int16_t)clamp(g->exp_min[n] + d, 0, g->exp_max[n] - 1);
    else if (knob == 1)
        g->exp_max[n] = (int16_t)clamp(g->exp_max[n] + d, g->exp_min[n] + 1, 255);
    else if (has_switch(ui))
        g->exp_toe[n] = (int16_t)clamp(g->exp_toe[n] + d, g->exp_max[n] < 255 ? g->exp_max[n] + 1 : 255,
                                       255);        /* 255 = none */
    ui->rev++;
}

/* ---------------------------------------------------------------- touch */

static void on_pedal(int i)
{
    pick(ui_context(), i);
}

static void on_button(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        next(ui);
}

/* ---------------------------------------------------------------- drawing */

static lv_obj_t *outline(lv_obj_t *parent, const lv_point_precise_t *pts, int n, uint32_t colour)
{
    lv_obj_t *l = lv_line_create(parent);
    lv_obj_set_pos(l, 0, 0);
    lv_obj_set_style_line_width(l, 2, 0);
    lv_obj_set_style_line_color(l, rgb(colour), 0);
    lv_obj_set_style_line_rounded(l, 1, 0);
    lv_line_set_points(l, pts, (uint32_t)n);
    return l;
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    /* the pedal: the base, the toe switch in it under the toe, the treadle (refresh tilts it) */
    static const lv_point_precise_t base[5] = {
        { BASE_X, BASE_Y }, { BASE_X + BASE_W, BASE_Y }, { BASE_X + BASE_W, BASE_Y + BASE_H },
        { BASE_X, BASE_Y + BASE_H }, { BASE_X, BASE_Y },
    };
    s.art = theme_box(root, UI_GUTTER, BODY_Y, ART_W, ART_H, C_SUNK);
    lv_obj_set_style_radius(s.art, R_CARD, 0);
    s.base = outline(s.art, base, 5, C_QUIET);
    s.toe_sw = theme_box(s.art, SW_X, BASE_Y + (BASE_H - SW_H) / 2, SW_W, SW_H, C_RAISED);
    s.tread = outline(s.art, s.tread_pts, 5, C_PRIMARY);
    s.tread_col = C_PRIMARY;
    s.deg_drawn = 1000;                     /* none yet */
    s.pivot = theme_box(s.art, PIVOT_X - 3, PIVOT_Y - 3, 7, 7, C_QUIET);
    lv_obj_set_style_radius(s.pivot, LV_RADIUS_CIRCLE, 0);
    s.heel_tag = theme_label(s.art, &font_label_14, C_SECOND, 0);
    lv_obj_align(s.heel_tag, LV_ALIGN_BOTTOM_LEFT, TAG_X, -2);
    s.toe_tag = theme_label(s.art, &font_label_14, C_SECOND, 0);
    lv_obj_align(s.toe_tag, LV_ALIGN_BOTTOM_RIGHT, -TAG_X, -2);
    s.now = theme_label(s.art, &font_value_20, C_PRIMARY, 0);
    lv_obj_align(s.now, LV_ALIGN_BOTTOM_MID, 0, 0);

    /* what to do, and the button */
    s.title = theme_label(root, &font_body_16, C_PRIMARY, 0);
    lv_obj_set_pos(s.title, COL_X, BODY_Y + 2);
    lv_obj_set_width(s.title, COL_W);
    lv_label_set_long_mode(s.title, LV_LABEL_LONG_WRAP);
    s.hint = theme_label(root, &font_label_14, C_SECOND, 0);
    lv_obj_set_x(s.hint, COL_X);
    lv_obj_set_width(s.hint, COL_W);
    lv_label_set_long_mode(s.hint, LV_LABEL_LONG_WRAP);
    s.button = theme_box(root, COL_X, BUTTON_Y, COL_W, BUTTON_H, C_ACCENT);
    lv_obj_set_style_radius(s.button, R_CARD, 0);
    lv_obj_set_style_border_width(s.button, RING, 0);
    lv_obj_set_style_border_color(s.button, rgb(C_PRIMARY), 0);
    gesture_bind(s.button, on_button, 0);
    s.button_text = theme_label(s.button, &font_body_16, C_PRIMARY, 0);
    theme_one_line(s.button_text, COL_W - 2 * R_CARD);
    lv_obj_set_style_text_align(s.button_text, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(s.button_text);

    /* the travel */
    s.track = theme_box(root, UI_GUTTER, TRAVEL_Y, TRAVEL_W, TRAVEL_H, C_SURFACE);
    lv_obj_set_style_radius(s.track, TRAVEL_H / 2, 0);
    s.range = theme_box(s.track, 0, 0, 0, TRAVEL_H, C_RANGE);
    lv_obj_set_style_radius(s.range, TRAVEL_H / 2, 0);
    s.toe_mark = theme_box(root, UI_GUTTER, TRAVEL_Y - 3, 2, MARK_H, C_CLIP);
    s.now_mark = theme_box(root, UI_GUTTER, TRAVEL_Y - 3, 3, MARK_H, C_PRIMARY);
    lv_obj_set_style_radius(s.now_mark, 1, 0);

    dock_create(&s.dock, root);
}

static void enter(struct ui_ctx *ui)
{
    (void)ui;
    s.step = ST_IDLE;
    s.seen = -1;
}

static void leave(struct ui_ctx *ui)
{
    cancel();
    if (globals_save(ui->globals, &ui->rig->src))
        ui_toast(T(MSG_EXPCAL_SAVE_FAILED));
}

static void tick(struct ui_ctx *ui)
{
    int now = pedal_now(ui);
    if (s.step == ST_SWITCH && now > s.peak)
        s.peak = now;
    if (now != s.seen)
        ui->rev++;
}

/* the treadle at pos (0 = heel, 1 = toe), redrawn only when its angle or colour changes */
static void draw_treadle(float pos, uint32_t colour)
{
    int deg = HEEL_DEG + (int)((float)(TOE_DEG - HEEL_DEG) * pos + 0.5f);
    if (deg != s.deg_drawn) {
        s.deg_drawn = deg;
        int32_t c = lv_trigo_sin((int16_t)(deg + 90)), sn = lv_trigo_sin((int16_t)deg);     /* x 32767 */
        int32_t ux = TREAD_L * c / LV_TRIGO_SIN_MAX, uy = TREAD_L * sn / LV_TRIGO_SIN_MAX;
        int32_t nx = TREAD_T * sn / LV_TRIGO_SIN_MAX / 2, ny = -TREAD_T * c / LV_TRIGO_SIN_MAX / 2;  /* half, up */
        s.tread_pts[0] = (lv_point_precise_t){ PIVOT_X + nx, PIVOT_Y + ny };
        s.tread_pts[1] = (lv_point_precise_t){ PIVOT_X + ux + nx, PIVOT_Y + uy + ny };
        s.tread_pts[2] = (lv_point_precise_t){ PIVOT_X + ux - nx, PIVOT_Y + uy - ny };
        s.tread_pts[3] = (lv_point_precise_t){ PIVOT_X - nx, PIVOT_Y - ny };
        s.tread_pts[4] = s.tread_pts[0];
        lv_line_set_points(s.tread, s.tread_pts, 5);
    }
    if (colour != s.tread_col) {
        s.tread_col = colour;
        lv_obj_set_style_line_color(s.tread, rgb(colour), 0);
    }
}

static void place(lv_obj_t *mark, int v, int w)
{
    lv_obj_set_x(mark, UI_GUTTER + clamp(v, 0, 255) * (TRAVEL_W - w) / 255);
}

static void bar_refresh(struct ui_ctx *ui)
{
    static char title[48] SDRAM_BSS, names[2][16] SDRAM_BSS;
    static const char *pedals[2] SDRAM_BSS;
    lv_snprintf(title, sizeof title, T(MSG_EXPCAL_BAR), ui->exp_cal + 1);
    top_bar_sub_note(title, T(MSG_EXPCAL_NOTE));
    if (s.step != ST_IDLE)                  /* the pedal cannot change during the steps */
        return;
    for (int i = 0; i < 2; i++) {
        lv_snprintf(names[i], sizeof names[i], T(MSG_SETTINGS_EXP_PEDAL), i + 1);
        pedals[i] = names[i];
    }
    top_bar_segments(pedals, 2, ui->exp_cal, on_pedal);
}

/* the dock: the calibration (knobs 1-3 fine-tune it), or during the steps the steps' values */
static void dock_refresh(struct ui_ctx *ui, int now, int pressed)
{
    static const uint16_t names[3] = { MSG_EXPCAL_CARD_HEEL, MSG_EXPCAL_CARD_TOE, MSG_EXPCAL_CARD_SWITCH };
    const struct globals *g = ui->globals;
    int n = ui->exp_cal;
    for (int i = 0; i < 3; i++) {
        if (i == 2 && !has_switch(ui)) {
            dock_empty(&s.dock, i);
            continue;
        }
        char v[12];
        const char *tag = "";
        uint32_t tint = i == 2 ? C_CLIP : C_ACCENT, tag_col = tint;
        int val, quiet = 0;
        if (s.step == ST_IDLE) {
            val = i == 0 ? g->exp_min[n] : i == 1 ? g->exp_max[n] : g->exp_toe[n];
            if (i == 2 && pressed)
                tag = T(MSG_EXPCAL_PRESSED);
        } else if ((int)s.step == ST_HEEL + i) {    /* the step being taken: live */
            val = i < 2 ? now : s.peak;
            tag = T(i == 2 && pressed ? MSG_EXPCAL_PRESSED : MSG_EXPCAL_NOW_TAG);
            tag_col = i == 2 && pressed ? C_CLIP : C_ACCENT_INK;
        } else if ((int)s.step > ST_HEEL + i) {     /* done */
            val = i == 0 ? s.lo : s.hi;
            quiet = 1;
        } else {                               /* to come */
            val = -1;
            quiet = 1;
        }
        int none = i == 2 && s.step == ST_IDLE && val > 254;     /* no toe switch threshold */
        float frac = val < 0 || none ? -1.0f : (float)val / 255.0f;
        if (val < 0 || none)
            lv_snprintf(v, sizeof v, "\xE2\x80\x93");
        else
            lv_snprintf(v, sizeof v, "%d", val);
        dock_set_source(&s.dock, i, T(names[i]), tag, tag_col, v, frac, tint, quiet);
    }
}

static void refresh(struct ui_ctx *ui)
{
    const struct globals *g = ui->globals;
    int n = ui->exp_cal, now = pedal_now(ui), sw = has_switch(ui);
    s.seen = now;
    bar_refresh(ui);

    /* the pedal: in the steps against its whole travel, else against the calibration; its toe switch; where it is */
    int lo = s.step == ST_IDLE ? g->exp_min[n] : 0, hi = s.step == ST_IDLE ? g->exp_max[n] : 255;
    float pos = hi > lo ? (float)(clamp(now, lo, hi) - lo) / (float)(hi - lo) : 0.0f;
    draw_treadle(pos, s.step == ST_HEEL || s.step == ST_TOE ? C_ACCENT_INK : C_PRIMARY);
    int pressed = sw && (s.step == ST_SWITCH ? now > s.hi + TOE_MARGIN : s.step == ST_IDLE && now > g->exp_toe[n]);
    show(s.toe_sw, sw);
    theme_set_bg(s.toe_sw, pressed ? C_CLIP : s.step == ST_SWITCH ? C_ACCENT : C_RAISED);
    theme_set_text(s.heel_tag, T(MSG_EXPCAL_CARD_HEEL));
    theme_set_text(s.toe_tag, T(MSG_EXPCAL_CARD_TOE));
    char num[8];
    lv_snprintf(num, sizeof num, "%d", now);
    theme_set_text(s.now, num);

    /* what to do */
    char title[64];
    const char *hint, *button;
    static const uint16_t step_names[3] = { MSG_EXPCAL_CARD_HEEL, MSG_EXPCAL_CARD_TOE, MSG_EXPCAL_CARD_SWITCH };
    if (s.step == ST_IDLE)
        lv_snprintf(title, sizeof title, "%s", T(sw ? MSG_EXPCAL_STEPS3 : MSG_EXPCAL_STEPS2));
    else
        lv_snprintf(title, sizeof title, T(MSG_EXPCAL_STEP), s.step, sw ? 3 : 2, T(step_names[s.step - ST_HEEL]));
    switch (s.step) {
    case ST_HEEL:
        hint = T(MSG_EXPCAL_DO_HEEL);
        button = T(MSG_EXPCAL_GO_NEXT);
        break;
    case ST_TOE:
        hint = T(sw ? MSG_EXPCAL_DO_TOE_SWITCH : MSG_EXPCAL_DO_TOE);
        button = T(sw ? MSG_EXPCAL_GO_NEXT : MSG_EXPCAL_SAVE);
        break;
    case ST_SWITCH:
        hint = T(MSG_EXPCAL_DO_SWITCH);
        button = T(MSG_EXPCAL_SAVE);
        break;
    default:
        hint = T(n == 1 && g->exp2_jack != EXP2_PEDAL ? MSG_EXPCAL_JACK : MSG_EXPCAL_IDLE_HINT);
        button = T(MSG_EXPCAL_START);
        break;
    }
    theme_set_text(s.title, title);
    lv_point_t size;
    lv_text_get_size(&size, title, &font_body_16, 0, 0, COL_W, LV_TEXT_FLAG_NONE);
    lv_obj_set_y(s.hint, BODY_Y + 2 + size.y + 4);
    theme_set_text(s.hint, hint);
    theme_set_text(s.button_text, button);

    /* the travel: range, now, toe switch */
    int a = s.step == ST_IDLE ? g->exp_min[n] : s.step > ST_HEEL ? s.lo : -1;
    int b = s.step == ST_IDLE ? g->exp_max[n] : s.step > ST_TOE ? s.hi : -1;
    if (a >= 0 && b > a) {
        lv_obj_set_x(s.range, a * TRAVEL_W / 255);
        lv_obj_set_width(s.range, (b - a) * TRAVEL_W / 255);
    } else {
        lv_obj_set_width(s.range, 0);
    }
    place(s.now_mark, now, 3);
    int toe = s.step == ST_IDLE ? g->exp_toe[n] : -1;
    show(s.toe_mark, sw && toe >= 0 && toe < 255);
    if (sw && toe >= 0 && toe < 255)
        place(s.toe_mark, toe, 2);

    dock_refresh(ui, now, pressed);
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        pick(ui, ui->exp_cal ^ 1);
        return 1;
    }
    for (int k = ENC_KNOB1; k <= ENC_KNOB3; k++) {
        d = ui_turned(ev, k);
        if (d) {
            fine(ui, k - ENC_KNOB1, d);
            return 1;
        }
    }
    if (ui_pressed(ev, BTN_MENU)) {
        next(ui);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_GLOBAL)) {
        if (s.step != ST_IDLE) {
            cancel();
            ui->rev++;
        } else {
            ui_back();
        }
        return 1;
    }
    return 0;
}

const struct screen screen_exp_cal = { create, enter, refresh, input, leave, tick };
