/*
 * Settings > Tone Capture: the cabinet / impulse-response wizard. The other capture modes are visible, but only
 * CAB is offered until their engines arrive. The flow is mode, wiring, level, capture, result and save; a separate
 * loopback page measures and stores the SEND > RETURN calibration. Saving a result writes a user IR and rebuilds
 * the catalog, exactly as the editor's IR store does.
 *
 * Controls: MENU press = the amber button, MENU turns = the user IR slot on the save page, SAVE = save there,
 * A = edit its name, EXIT or GLOBAL = back (a running take is cancelled first). The name page has the same touch
 * keyboard and encoder controls as the preset name screen. Touch: the CAB card, the buttons, the slot and name.
 */
#include "engine/capture.h"
#include "fw/ir_store.h"
#include "model/rig.h"
#include "platform/audio.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/top_bar.h"
#include "dsp/fmath.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

/* the magnitude of a tap (the firmware has no C library; latency.c's fabs_) */
static inline float fabs_f(float v) { return v < 0 ? -v : v; }

#define BODY_Y       (UI_TOPBAR_H + 2)
#define TEXT_X       UI_GUTTER
#define TEXT_W       (UI_W - 2 * UI_GUTTER)
#define BUTTON_Y     222
#define BUTTON_H     38
#define BUTTON_W     224
#define PRIMARY_X    (UI_W - UI_GUTTER - BUTTON_W)
#define CARD_W       225
#define CARD_H       78
#define METER_H      22
#define GRAPH_Y      68
#define GRAPH_W      TEXT_W
#define GRAPH_H      96
#define GRAPH_POINTS 113
#define CAP_NAME_MAX     IR_NAME_LEN

#define FIELD_Y      BODY_Y
#define FIELD_H      36
#define FIELD_PAD    12
#define CARET_H      20
#define KEY_GAP      4
#define KEYS_X       UI_GUTTER
#define KEYS_Y       (FIELD_Y + FIELD_H + KEY_GAP)
#define KEY_H        32
#define PITCH_Y      (KEY_H + KEY_GAP)
#define KEY_W        ((UI_W - 2 * UI_GUTTER - 9 * KEY_GAP) / 10)
#define PITCH_X      (KEY_W + KEY_GAP)

enum page { P_MODE, P_WIRING, P_LEVEL, P_CAPTURE, P_RESULT, P_SAVE, P_CAL, P_NAME };
enum { K_CHARS = 40, K_SHIFT = K_CHARS, K_SPACE, K_BACK, K_OK, K_COUNT };

static const char *const letters[4] = { "1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM.'/" };
static const struct { int key, units; } bottom[] = { { K_SHIFT, 2 }, { K_SPACE, 4 }, { K_BACK, 2 }, { K_OK, 2 } };

static struct {
    lv_obj_t *title, *hint, *warning_box, *warning;
    lv_obj_t *cards[4], *card_title[4], *card_sub[4];
    lv_obj_t *primary, *primary_text, *secondary, *secondary_text;
    lv_obj_t *meter, *meter_fill, *meter_text, *progress, *progress_fill, *progress_text;
    lv_obj_t *graph, *graph_line, *graph_stats;
    lv_point_precise_t graph_points[GRAPH_POINTS];
    lv_obj_t *slot_box, *slot_text, *slot_sub, *name_box, *name_text, *name_sub, *save_hint;
    lv_obj_t *field, *field_text, *caret, *count;
    lv_obj_t *keys[K_COUNT], *labels[K_COUNT];
    float ir[CAP_IR_TAPS];
    char name[CAP_NAME_MAX + 1];
    enum page page;
    int slot, selected, lower;
    int calibrating, error, confirm, graph_ready;
    float return_peak;
    uint8_t seen_phase, seen_progress;
    float seen_peak;
} s SDRAM_BSS;

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static void set_page(struct ui_ctx *ui, enum page page)
{
    s.page = page;
    if (page != P_SAVE)
        s.confirm = 0;
    ui->rev++;
}

static char key_char(int k)
{
    char c = letters[k / 10][k % 10];
    return s.lower && c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
}

static void type_key(int k)
{
    size_t len = strlen(s.name);
    if (k < K_CHARS || k == K_SPACE) {
        if ((int)len < CAP_NAME_MAX && !(k == K_SPACE && len == 0)) {
            s.name[len] = k == K_SPACE ? ' ' : key_char(k);
            s.name[len + 1] = 0;
        }
    } else if (k == K_BACK) {
        if (len)
            s.name[len - 1] = 0;
    } else if (k == K_SHIFT) {
        s.lower = !s.lower;
    }
    s.confirm = 0;
}

static void name_press(struct ui_ctx *ui, int k)
{
    if (k == K_OK) {
        set_page(ui, P_SAVE);
        return;
    }
    type_key(k);
    ui->rev++;
}

static void decimal(char *out, unsigned size, float v)
{
    int neg = v < 0, n = (int)((neg ? -v : v) * 10.0f + 0.5f);
    lv_snprintf(out, size, "%s%d.%d", neg ? "-" : "", n / 10, n % 10);
}

static int slot_occupied(char name[IR_FS_NAME_LEN + 1])
{
    return ir_fs_name(0, s.slot, name) == 0 && name[0];
}

static void start_take(struct ui_ctx *ui, int calibration)
{
    capture_cancel();                       /* a READY result releases its looper scratch before the next take */
    s.return_peak = 0;
    s.error = 0;
    s.confirm = 0;
    s.calibrating = calibration;
    int err = calibration ? capture_calibrate() : capture_begin(CAP_CAB, -1);
    if (err) {
        s.calibrating = 0;
        s.error = 1;                        /* the looper holds the shared scratch: the one refusal a player meets */
        set_page(ui, calibration ? P_CAL : P_LEVEL);
        return;
    }
    s.seen_phase = CAP_IDLE;
    set_page(ui, calibration ? P_CAL : P_CAPTURE);
}

static void save_ir(struct ui_ctx *ui)
{
    size_t len = strlen(s.name);
    while (len && s.name[len - 1] == ' ')
        s.name[--len] = 0;
    if (!len) {
        ui_toast(T(MSG_CAPTURE_SCR_NAME_REQUIRED));
        return;
    }
    char old[IR_FS_NAME_LEN + 1];
    int occupied = slot_occupied(old);
    if (occupied && !s.confirm) {
        s.confirm = 1;
        ui->rev++;
        return;
    }
    if (capture_ir_to_slot(s.slot, s.name) != 0) {
        ui_toast(T(MSG_CAPTURE_SCR_SAVE_FAILED));
        return;
    }
    rig_rebuild(ui->rig);                   /* the new user IR joins the IR menu, as in editor/media_msgs.c */
    char text[64];
    lv_snprintf(text, sizeof text, T(MSG_CAPTURE_SCR_SAVED), s.slot + 1);
    ui_toast(text);
    s.confirm = 0;
    set_page(ui, P_RESULT);
}

static void save_calibration(struct ui_ctx *ui)
{
    if (capture_cal_save() != 0) {
        ui_toast(T(MSG_CAPTURE_SCR_CAL_SAVE_FAILED));
        return;
    }
    capture_apply_calibration(1);
    capture_cancel();
    s.calibrating = 0;
    ui_toast(T(MSG_CAPTURE_SCR_CAL_SAVED));
    set_page(ui, P_MODE);
}

static void primary(struct ui_ctx *ui)
{
    struct capture_info info;
    capture_get(&info);
    switch (s.page) {
    case P_MODE:    set_page(ui, P_WIRING); break;
    case P_WIRING:  set_page(ui, P_LEVEL); break;
    case P_LEVEL:   start_take(ui, 0); break;
    case P_CAPTURE:
        if (info.phase == CAP_RUN || info.phase == CAP_ANALYZE) {
            capture_cancel();
            set_page(ui, P_LEVEL);
        } else {
            start_take(ui, 0);
        }
        break;
    case P_RESULT:  set_page(ui, P_SAVE); break;
    case P_SAVE:    save_ir(ui); break;
    case P_CAL:
        if (s.calibrating && info.phase == CAP_READY)
            save_calibration(ui);               /* a cabinet take's result is not a calibration: see refresh() */
        else if (info.phase == CAP_RUN || info.phase == CAP_ANALYZE) {
            capture_cancel();
            s.calibrating = 0;
            ui->rev++;
        } else {
            start_take(ui, 1);
        }
        break;
    default: break;
    }
}

static void secondary(struct ui_ctx *ui)
{
    if (s.page == P_MODE || s.page == P_WIRING) {
        capture_cancel();                       /* a finished take is not this page's: drop it rather than show it */
        s.calibrating = 0;
        s.return_peak = 0;                      /* the last level was another rig's: the loopback is not measured yet */
        set_page(ui, P_CAL);
    } else if (s.page == P_RESULT) {
        start_take(ui, 0);
    } else if (s.page == P_CAL) {
        capture_cancel();
        s.calibrating = 0;
        set_page(ui, P_MODE);
    }
}

static void back(struct ui_ctx *ui)
{
    switch (s.page) {
    case P_NAME:    set_page(ui, P_SAVE); return;
    case P_WIRING:  set_page(ui, P_MODE); return;
    case P_LEVEL:   set_page(ui, P_WIRING); return;
    case P_CAPTURE: capture_cancel(); set_page(ui, P_LEVEL); return;
    case P_RESULT:  set_page(ui, P_LEVEL); return;
    case P_SAVE:    set_page(ui, P_RESULT); return;
    case P_CAL:     capture_cancel(); s.calibrating = 0; set_page(ui, P_MODE); return;
    default:        ui_back(); return;       /* leave() cancels and releases the capture scratch */
    }
}

/* ---------------------------------------------------------------- touch */

static void on_primary(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        primary(ui);
}

static void on_secondary(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        secondary(ui);
}

static void on_cab(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        set_page(ui, P_WIRING);
}

static void on_slot(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP) {
        s.slot = (s.slot + 1) % IR_USER_COUNT;
        s.confirm = 0;
        ui->rev++;
    }
}

static void on_name(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP) {
        s.selected = K_OK;
        set_page(ui, P_NAME);
    }
}

static void on_key(struct ui_ctx *ui, const struct gesture *g)
{
    s.selected = g->tag;
    if (g->kind == GESTURE_TAP) {
        name_press(ui, g->tag);
    } else if (g->kind == GESTURE_LONG && g->tag == K_BACK) {
        s.name[0] = 0;
        s.confirm = 0;
        ui->rev++;
    }
}

/* ---------------------------------------------------------------- drawing */

static lv_obj_t *button(lv_obj_t *root, int x, gesture_handler fn, lv_obj_t **text)
{
    lv_obj_t *b = theme_box(root, x, BUTTON_Y, BUTTON_W, BUTTON_H, C_ACCENT);
    lv_obj_set_style_radius(b, R_CARD, 0);
    gesture_bind(b, fn, 0);
    *text = theme_label(b, &font_body_16, C_BG, 0);
    theme_one_line(*text, BUTTON_W - 20);
    lv_obj_set_style_text_align(*text, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(*text);
    return b;
}

static lv_obj_t *key_box(lv_obj_t *root, int k, int x, int y, int w)
{
    int ok = k == K_OK;
    lv_obj_t *b = theme_box(root, x, y, w, KEY_H, ok ? C_ACCENT : k < K_CHARS ? C_RAISED : C_SURFACE);
    lv_obj_set_style_radius(b, R_TILE, 0);
    lv_obj_set_style_bg_color(b, rgb(ok ? C_PRIMARY : C_EDGE), LV_STATE_PRESSED);
    lv_obj_set_style_outline_color(b, rgb(C_PRIMARY), 0);
    lv_obj_set_style_outline_pad(b, 0, 0);
    s.labels[k] = theme_label(b, k < K_CHARS ? &font_value_20 : &font_body_16, C_PRIMARY, 0);   /* as scr_name.c's */
    lv_obj_center(s.labels[k]);
    gesture_bind(b, on_key, k);
    return b;
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    s.title = theme_label(root, &font_body_16, C_PRIMARY, 0);
    lv_obj_set_pos(s.title, TEXT_X, BODY_Y);
    theme_one_line(s.title, TEXT_W);
    s.hint = theme_label(root, &font_label_14, C_SECOND, 0);
    lv_obj_set_pos(s.hint, TEXT_X, BODY_Y + 26);
    lv_obj_set_size(s.hint, TEXT_W, 86);
    lv_label_set_long_mode(s.hint, LV_LABEL_LONG_WRAP);

    for (int i = 0; i < 4; i++) {
        int x = UI_GUTTER + (i % 2) * (CARD_W + UI_GAP), y = BODY_Y + (i / 2) * (CARD_H + UI_GAP);
        s.cards[i] = theme_box(root, x, y, CARD_W, CARD_H, i == 3 ? C_ACCENT_BG : C_SURFACE);
        lv_obj_set_style_radius(s.cards[i], R_CARD, 0);
        if (i == 3)
            gesture_bind(s.cards[i], on_cab, i);
        /* the active one's title in the cobalt lightened: TR_ACCENT is a fill, too dark to read on its own bg */
        s.card_title[i] = theme_label(s.cards[i], &font_body_16, i == 3 ? C_ACCENT_INK : C_QUIET, 0);
        lv_obj_set_pos(s.card_title[i], 10, 9);
        lv_obj_set_size(s.card_title[i], CARD_W - 20, 40);
        lv_label_set_long_mode(s.card_title[i], LV_LABEL_LONG_WRAP);
        s.card_sub[i] = theme_label(s.cards[i], &font_label_14, i == 3 ? C_SECOND : C_QUIET, 0);
        lv_obj_set_pos(s.card_sub[i], 10, CARD_H - 23);
        theme_one_line(s.card_sub[i], CARD_W - 20);
    }

    s.warning_box = theme_box(root, TEXT_X, 169, TEXT_W, 41, theme_rgb(TR_PROBLEM_BG));
    lv_obj_set_style_radius(s.warning_box, R_CARD, 0);
    s.warning = theme_label(s.warning_box, &font_label_14, theme_rgb(TR_PROBLEM), 0);
    lv_obj_set_pos(s.warning, 10, 4);
    lv_obj_set_size(s.warning, TEXT_W - 20, 33);
    lv_label_set_long_mode(s.warning, LV_LABEL_LONG_WRAP);

    s.meter = theme_box(root, TEXT_X, 132, TEXT_W, METER_H, C_SURFACE);
    lv_obj_set_style_radius(s.meter, R_TILE, 0);
    s.meter_fill = theme_box(s.meter, 0, 0, 0, METER_H, C_ACCENT);
    lv_obj_set_style_radius(s.meter_fill, R_TILE, 0);
    s.meter_text = theme_label(s.meter, &font_body_16, C_PRIMARY, 0);
    lv_obj_center(s.meter_text);
    s.progress = theme_box(root, TEXT_X, 169, TEXT_W, 8, C_SURFACE);
    lv_obj_set_style_radius(s.progress, R_TILE, 0);
    s.progress_fill = theme_box(s.progress, 0, 0, 0, 8, C_ACCENT);
    lv_obj_set_style_radius(s.progress_fill, R_TILE, 0);
    s.progress_text = theme_label(root, &font_value_20, C_PRIMARY, 0);
    lv_obj_set_pos(s.progress_text, TEXT_X, 184);
    theme_one_line(s.progress_text, TEXT_W);

    s.graph = theme_box(root, TEXT_X, GRAPH_Y, GRAPH_W, GRAPH_H, C_SUNK);
    lv_obj_set_style_radius(s.graph, R_CARD, 0);
    s.graph_line = lv_line_create(s.graph);
    lv_obj_set_style_line_width(s.graph_line, 2, 0);
    lv_obj_set_style_line_color(s.graph_line, rgb(C_ACCENT), 0);
    lv_obj_set_style_line_rounded(s.graph_line, 1, 0);
    lv_line_set_points(s.graph_line, s.graph_points, GRAPH_POINTS);
    s.graph_stats = theme_label(root, &font_label_14, C_SECOND, 0);
    lv_obj_set_pos(s.graph_stats, TEXT_X, 171);
    lv_obj_set_size(s.graph_stats, TEXT_W, 42);
    lv_label_set_long_mode(s.graph_stats, LV_LABEL_LONG_WRAP);

    s.slot_box = theme_box(root, TEXT_X, BODY_Y, TEXT_W, 44, C_SURFACE);
    lv_obj_set_style_radius(s.slot_box, R_CARD, 0);
    gesture_bind(s.slot_box, on_slot, 0);
    s.slot_text = theme_label(s.slot_box, &font_body_16, C_PRIMARY, 0);
    lv_obj_set_pos(s.slot_text, 10, 3);
    s.slot_sub = theme_label(s.slot_box, &font_label_14, C_SECOND, 0);
    lv_obj_set_pos(s.slot_sub, 10, 23);
    theme_one_line(s.slot_sub, TEXT_W - 20);
    s.name_box = theme_box(root, TEXT_X, 98, TEXT_W, 44, C_SURFACE);
    lv_obj_set_style_radius(s.name_box, R_CARD, 0);
    gesture_bind(s.name_box, on_name, 0);
    s.name_text = theme_label(s.name_box, &font_value_20, C_PRIMARY, 0);
    lv_obj_set_pos(s.name_text, 10, 1);
    theme_one_line(s.name_text, TEXT_W - 20);
    s.name_sub = theme_label(s.name_box, &font_label_14, C_SECOND, 0);
    lv_obj_set_pos(s.name_sub, 10, 25);
    theme_one_line(s.name_sub, TEXT_W - 20);
    s.save_hint = theme_label(root, &font_label_14, C_SECOND, 0);
    lv_obj_set_pos(s.save_hint, TEXT_X, 151);
    lv_obj_set_size(s.save_hint, TEXT_W, 60);
    lv_label_set_long_mode(s.save_hint, LV_LABEL_LONG_WRAP);

    s.primary = button(root, PRIMARY_X, on_primary, &s.primary_text);
    lv_obj_set_style_border_width(s.primary, 2, 0);
    lv_obj_set_style_border_color(s.primary, rgb(C_PRIMARY), 0);
    s.secondary = button(root, UI_GUTTER, on_secondary, &s.secondary_text);
    theme_set_bg(s.secondary, C_SURFACE);
    theme_set_color(s.secondary_text, C_PRIMARY);

    s.field = theme_frame(root, UI_GUTTER, FIELD_Y, TEXT_W, FIELD_H, R_CARD, C_OUTLINE);   /* as scr_name.c's */
    lv_obj_set_style_radius(s.field, R_CARD, 0);
    s.field_text = theme_label(s.field, &font_value_20, C_PRIMARY, 0);
    theme_one_line(s.field_text, 1);
    lv_obj_align(s.field_text, LV_ALIGN_LEFT_MID, FIELD_PAD, 0);
    s.caret = theme_box(s.field, FIELD_PAD, (FIELD_H - CARET_H) / 2, 2, CARET_H, C_ACCENT);
    s.count = theme_label(s.field, &font_label_14, C_SECOND, 0);
    for (int k = 0; k < K_CHARS; k++)
        s.keys[k] = key_box(root, k, KEYS_X + (k % 10) * PITCH_X, KEYS_Y + (k / 10) * PITCH_Y, KEY_W);
    int x = KEYS_X;
    for (unsigned i = 0; i < sizeof bottom / sizeof bottom[0]; i++) {
        int w = bottom[i].units * PITCH_X - KEY_GAP;
        s.keys[bottom[i].key] = key_box(root, bottom[i].key, x, KEYS_Y + 4 * PITCH_Y, w);
        x += bottom[i].units * PITCH_X;
    }
}

static void enter(struct ui_ctx *ui)
{
    (void)ui;
    capture_cancel();
    capture_apply_calibration(1);            /* no stored calibration: the engine proceeds uncorrected */
    s.page = P_MODE;
    s.slot = 0;
    char old[IR_FS_NAME_LEN + 1];
    while (s.slot < IR_USER_COUNT - 1 && slot_occupied(old))
        s.slot++;
    lv_snprintf(s.name, sizeof s.name, "CAPTURE");
    s.selected = K_OK;
    s.lower = 0;
    s.calibrating = s.error = s.confirm = s.graph_ready = 0;
    s.return_peak = 0;
    s.seen_phase = CAP_IDLE;
    s.seen_progress = 0;
    s.seen_peak = -1.0f;
}

static void leave(struct ui_ctx *ui)
{
    (void)ui;
    capture_cancel();
    s.page = P_MODE;
    s.calibrating = s.error = s.confirm = 0;
}

static void load_graph(void)
{
    int direct = -1;
    float peak = 0;
    if (capture_result_ir(s.ir, CAP_IR_TAPS, &direct) == 0) {
        for (int i = 0; i < CAP_IR_TAPS; i++) {
            float a = fabs_f(s.ir[i]);
            if (a > peak)
                peak = a;
        }
    } else {
        memset(s.ir, 0, sizeof s.ir);
    }
    if (peak < 1e-6f)
        peak = 1.0f;
    for (int p = 0; p < GRAPH_POINTS; p++) {
        int from = p * CAP_IR_TAPS / GRAPH_POINTS;
        int to = (p + 1) * CAP_IR_TAPS / GRAPH_POINTS;
        float v = 0;
        for (int i = from; i < to; i++)
            if (fabs_f(s.ir[i]) > fabs_f(v))
                v = s.ir[i];
        s.graph_points[p].x = p * (GRAPH_W - 4) / (GRAPH_POINTS - 1) + 2;
        s.graph_points[p].y = GRAPH_H / 2 - (int)(v * (GRAPH_H / 2 - 5) / peak);
    }
    lv_line_set_points(s.graph_line, s.graph_points, GRAPH_POINTS);
    s.graph_ready = 1;
}

static void tick(struct ui_ctx *ui)
{
    capture_poll();
    struct capture_info info;
    capture_get(&info);
    if (info.phase == CAP_RUN || info.phase == CAP_ANALYZE || info.phase == CAP_READY || info.phase == CAP_FAIL)
        s.return_peak = info.ret_peak;
    if (info.phase != s.seen_phase) {
        if (!s.calibrating && info.phase == CAP_READY && s.page == P_CAPTURE) {
            s.page = P_RESULT;
            s.graph_ready = 0;
        }
        ui->rev++;
    }
    float moved = info.ret_peak - s.seen_peak;
    if (info.progress != s.seen_progress || moved > 0.002f || moved < -0.002f)
        ui->rev++;
    s.seen_phase = info.phase;
    s.seen_progress = info.progress;
    s.seen_peak = info.ret_peak;
}

static void visibility(void)
{
    int mode = s.page == P_MODE, name = s.page == P_NAME, save = s.page == P_SAVE;
    struct capture_info info;
    capture_get(&info);
    int running = info.phase == CAP_RUN || info.phase == CAP_ANALYZE;   /* the bar and the percentage have a take */
    show(s.title, !mode && !name && !save);
    show(s.hint, s.page == P_WIRING || s.page == P_LEVEL || s.page == P_CAPTURE || s.page == P_CAL);
    for (int i = 0; i < 4; i++)
        show(s.cards[i], mode);
    show(s.warning_box, s.page == P_WIRING || s.page == P_LEVEL);
    show(s.meter, s.page == P_LEVEL || s.page == P_CAPTURE || s.page == P_CAL);
    show(s.progress, running);
    show(s.progress_text, running);
    show(s.graph, s.page == P_RESULT);
    show(s.graph_stats, s.page == P_RESULT);
    show(s.slot_box, s.page == P_SAVE);
    show(s.name_box, s.page == P_SAVE);
    show(s.save_hint, s.page == P_SAVE);
    show(s.primary, !name);
    show(s.secondary, s.page == P_MODE || s.page == P_WIRING || s.page == P_RESULT || s.page == P_CAL);
    show(s.field, name);
    for (int k = 0; k < K_COUNT; k++)
        show(s.keys[k], name);
}

static void refresh_meter(const struct capture_info *info)
{
    float peak = s.return_peak;
    int w = peak > 0 ? (int)(top_bar_meter_pos(peak) * TEXT_W + 0.5f) : 0;
    lv_obj_set_width(s.meter_fill, w);
    theme_set_bg(s.meter_fill, info->clipped || peak >= 1.0f ? C_CLIP : C_ACCENT);
    char text[64], db[16];
    if (peak > 1e-6f) {
        decimal(db, sizeof db, 8.685889638f * logf(peak));
        lv_snprintf(text, sizeof text, T(MSG_CAPTURE_SCR_LEVEL_DB), db);
    } else {
        lv_snprintf(text, sizeof text, "%s", T(MSG_CAPTURE_SCR_LEVEL_EMPTY));
    }
    theme_set_text(s.meter_text, text);
}

static void refresh_name(void)
{
    char count[32];
    size_t len = strlen(s.name);
    lv_snprintf(count, sizeof count, T(MSG_NAME_COUNT), (int)len, CAP_NAME_MAX);
    theme_set_text(s.count, count);
    lv_obj_align(s.count, LV_ALIGN_RIGHT_MID, -FIELD_PAD, 0);
    lv_obj_update_layout(s.count);
    int room = TEXT_W - 2 * FIELD_PAD - lv_obj_get_width(s.count) - 12;
    int w = lv_text_get_width(s.name, (uint32_t)len, &font_value_20, 0);
    w = w > room ? room : w;
    theme_set_text(s.field_text, s.name);
    lv_obj_set_width(s.field_text, w > 0 ? w : 1);
    lv_obj_set_x(s.caret, FIELD_PAD + (len ? w + 2 : 0));
    theme_set_bg(s.caret, (int)len < CAP_NAME_MAX ? C_ACCENT : C_QUIET);
    for (int k = 0; k < K_CHARS; k++) {
        char c[2] = { key_char(k), 0 };
        theme_set_text(s.labels[k], c);
        lv_obj_center(s.labels[k]);
    }
    theme_set_text(s.labels[K_SHIFT], s.lower ? "ABC" : "abc");
    theme_set_text(s.labels[K_SPACE], T(MSG_NAME_KEY_SPACE));
    theme_set_text(s.labels[K_BACK], T(MSG_NAME_KEY_DELETE));
    theme_set_text(s.labels[K_OK], T(MSG_NAME_KEY_DONE));
    for (int k = K_SHIFT; k <= K_OK; k++)
        lv_obj_center(s.labels[k]);
    for (int k = 0; k < K_COUNT; k++)
        if (lv_obj_get_style_outline_width(s.keys[k], 0) != (k == s.selected ? 2 : 0))
            lv_obj_set_style_outline_width(s.keys[k], k == s.selected ? 2 : 0, 0);
}

static void refresh(struct ui_ctx *ui)
{
    (void)ui;
    visibility();
    static const uint16_t notes[] = {
        [P_MODE] = MSG_CAPTURE_SCR_PAGE_MODE, [P_WIRING] = MSG_CAPTURE_SCR_PAGE_WIRING,
        [P_LEVEL] = MSG_CAPTURE_SCR_PAGE_LEVEL, [P_CAPTURE] = MSG_CAPTURE_SCR_PAGE_CAPTURE,
        [P_RESULT] = MSG_CAPTURE_SCR_PAGE_RESULT, [P_SAVE] = MSG_CAPTURE_SCR_PAGE_SAVE,
        [P_CAL] = MSG_CAPTURE_SCR_PAGE_CAL, [P_NAME] = MSG_CAPTURE_SCR_PAGE_NAME,
    };
    top_bar_sub_note(T(MSG_CAPTURE_SCR_TITLE), T(notes[s.page]));
    if (s.page == P_NAME) {
        refresh_name();
        return;
    }

    struct capture_info info;
    capture_get(&info);
    const char *title = "", *hint = "", *primary_text = "", *secondary_text = "";
    uint32_t hint_col = C_SECOND;
    switch (s.page) {
    case P_MODE:
        primary_text = T(MSG_CAPTURE_SCR_CONTINUE);
        secondary_text = T(MSG_CAPTURE_SCR_CALIBRATE);
        break;
    case P_WIRING:
        title = T(MSG_CAPTURE_SCR_WIRING_TITLE);
        hint = T(MSG_CAPTURE_SCR_WIRING_CAB);
        primary_text = T(MSG_CAPTURE_SCR_NEXT_LEVEL);
        secondary_text = T(MSG_CAPTURE_SCR_CALIBRATE);
        break;
    case P_LEVEL:
        title = T(MSG_CAPTURE_SCR_LEVEL_TITLE);
        hint = T(s.error ? MSG_CAPTURE_SCR_LOOPER_BUSY : MSG_CAPTURE_SCR_LEVEL_HINT);
        hint_col = s.error ? C_CLIP : C_SECOND;
        primary_text = T(MSG_CAPTURE_SCR_MEASURE);
        break;
    case P_CAPTURE:
        title = T(info.phase == CAP_FAIL ? MSG_CAPTURE_SCR_FAILED : MSG_CAPTURE_SCR_CAPTURING);
        hint = T(info.phase == CAP_FAIL ? (info.clipped ? MSG_CAPTURE_SCR_FAILED_CLIP : MSG_CAPTURE_SCR_FAILED_GENERIC)
                                        : MSG_CAPTURE_SCR_CAPTURE_HINT);
        hint_col = info.phase == CAP_FAIL ? C_CLIP : C_SECOND;
        primary_text = T(info.phase == CAP_FAIL ? MSG_CAPTURE_SCR_RETRY : MSG_CAPTURE_SCR_CANCEL);
        break;
    case P_RESULT: {
        title = T(MSG_CAPTURE_SCR_RESULT_TITLE);
        primary_text = T(MSG_CAPTURE_SCR_SAVE_IR);
        secondary_text = T(MSG_CAPTURE_SCR_NEW_CAPTURE);
        if (!s.graph_ready)
            load_graph();
        static char curve[96] SDRAM_BSS;
        char stats[160], peak[16], lag[16];
        int ms10 = CAP_IR_TAPS * 10000 / AUDIO_RATE;
        lv_snprintf(curve, sizeof curve, T(MSG_CAPTURE_SCR_RESULT_CURVE), CAP_IR_TAPS, ms10 / 10, ms10 % 10);
        title = curve;
        decimal(peak, sizeof peak, info.level_db);
        int lag10 = (info.peak >= 0 ? info.peak : 0) * 10000 / AUDIO_RATE;
        lv_snprintf(lag, sizeof lag, "%d.%d", lag10 / 10, lag10 % 10);
        lv_snprintf(stats, sizeof stats, T(MSG_CAPTURE_SCR_RESULT_STATS), peak, info.peak, lag);
        theme_set_text(s.graph_stats, stats);
        break;
    }
    case P_SAVE: {
        char old[IR_FS_NAME_LEN + 1], slot[48], sub[96];
        int occupied = slot_occupied(old);
        lv_snprintf(slot, sizeof slot, T(MSG_CAPTURE_SCR_SLOT), s.slot + 1, IR_USER_COUNT);
        if (occupied)
            lv_snprintf(sub, sizeof sub, T(MSG_CAPTURE_SCR_SLOT_REPLACE), old);
        else
            lv_snprintf(sub, sizeof sub, "%s", T(MSG_CAPTURE_SCR_SLOT_EMPTY));
        theme_set_text(s.slot_text, slot);
        theme_set_text(s.slot_sub, sub);
        theme_set_text(s.name_text, s.name);
        theme_set_text(s.name_sub, T(MSG_CAPTURE_SCR_NAME_HINT));
        hint = T(s.confirm ? MSG_CAPTURE_SCR_OVERWRITE_CONFIRM : occupied ? MSG_CAPTURE_SCR_OVERWRITE_WARNING
                                                                         : MSG_CAPTURE_SCR_SAVE_HINT);
        theme_set_text(s.save_hint, hint);
        theme_set_color(s.save_hint, occupied ? C_ACCENT_INK : C_SECOND);
        primary_text = T(s.confirm ? MSG_CAPTURE_SCR_CONFIRM_REPLACE : occupied ? MSG_CAPTURE_SCR_REPLACE
                                                                               : MSG_CAPTURE_SCR_SAVE_IR);
        break;
    }
    case P_CAL:
        title = T(MSG_CAPTURE_SCR_CAL_TITLE);
        if (s.calibrating && info.phase == CAP_READY) {
            hint = T(MSG_CAPTURE_SCR_CAL_READY);
            primary_text = T(MSG_CAPTURE_SCR_CAL_SAVE);
        } else if (info.phase == CAP_FAIL) {
            hint = T(info.clipped ? MSG_CAPTURE_SCR_FAILED_CLIP : MSG_CAPTURE_SCR_FAILED_GENERIC);
            hint_col = C_CLIP;
            primary_text = T(MSG_CAPTURE_SCR_RETRY);
        } else if (info.phase == CAP_RUN || info.phase == CAP_ANALYZE) {
            hint = T(MSG_CAPTURE_SCR_CAPTURE_HINT);
            primary_text = T(MSG_CAPTURE_SCR_CANCEL);
        } else {
            hint = T(s.error ? MSG_CAPTURE_SCR_LOOPER_BUSY : MSG_CAPTURE_SCR_CAL_HINT);
            hint_col = s.error ? C_CLIP : C_SECOND;
            primary_text = T(MSG_CAPTURE_SCR_CAL_START);
        }
        secondary_text = T(MSG_CAPTURE_SCR_BACK);
        break;
    default: break;
    }
    theme_set_text(s.title, title);
    theme_set_text(s.hint, hint);
    theme_set_color(s.hint, hint_col);
    theme_set_text(s.primary_text, primary_text);
    theme_set_text(s.secondary_text, secondary_text);
    theme_set_bg(s.primary, s.page == P_CAPTURE && info.phase != CAP_FAIL ? C_SURFACE : C_ACCENT);
    theme_set_color(s.primary_text, s.page == P_CAPTURE && info.phase != CAP_FAIL ? C_PRIMARY : C_BG);

    if (s.page == P_MODE) {
        static const uint16_t mode_names[4] = { MSG_CAPTURE_SCR_MODE_GUITAR, MSG_CAPTURE_SCR_MODE_STOMP,
                                                MSG_CAPTURE_SCR_MODE_AMP, MSG_CAPTURE_SCR_MODE_CAB };
        for (int i = 0; i < 4; i++) {
            theme_set_text(s.card_title[i], T(mode_names[i]));
            theme_set_text(s.card_sub[i], T(i == 3 ? MSG_CAPTURE_SCR_MODE_CAB_SUB : MSG_CAPTURE_SCR_SOON));
        }
    }
    if (s.page == P_WIRING) {
        theme_set_text(s.warning, T(MSG_CAPTURE_SCR_SAFETY));
        lv_obj_set_y(s.warning_box, 169);
    } else if (s.page == P_LEVEL) {
        theme_set_text(s.warning, T(info.clipped || s.return_peak >= 1.0f ? MSG_CAPTURE_SCR_LEVEL_CLIP
                                                                         : MSG_CAPTURE_SCR_LEVEL_OK));
        lv_obj_set_y(s.warning_box, 169);
    }
    if (s.page == P_LEVEL || s.page == P_CAPTURE || s.page == P_CAL)
        refresh_meter(&info);
    if (s.page == P_CAPTURE || s.page == P_CAL) {
        lv_obj_set_width(s.progress_fill, TEXT_W * info.progress / 100);
        char progress[64];
        if (info.phase == CAP_ANALYZE)
            lv_snprintf(progress, sizeof progress, "%s", T(MSG_CAPTURE_SCR_ANALYZING));
        else
            lv_snprintf(progress, sizeof progress, T(MSG_CAPTURE_SCR_PROGRESS), info.progress);
        theme_set_text(s.progress_text, progress);
    }
}

/* the key below / above in the encoder order: rows of 10, then the bottom row */
static int row_move(int k, int d)
{
    if (k >= K_CHARS) {
        int col = k == K_SHIFT ? 0 : k == K_SPACE ? 3 : k == K_BACK ? 6 : 8;
        return d < 0 ? 30 + col : k;
    }
    int to = k + 10 * d;
    if (to < 0)
        return k;
    if (to >= K_CHARS) {
        int col = k % 10;
        return col < 2 ? K_SHIFT : col < 6 ? K_SPACE : col < 8 ? K_BACK : K_OK;
    }
    return to;
}

static int name_input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        s.selected = ((s.selected + d) % K_COUNT + K_COUNT) % K_COUNT;
        ui->rev++;
        return 1;
    }
    d = ui_turned(ev, ENC_KNOB1);
    if (d) {
        for (int i = 0; i < (d < 0 ? -d : d); i++)
            s.selected = row_move(s.selected, d < 0 ? -1 : 1);
        ui->rev++;
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        name_press(ui, s.selected);
        return 1;
    }
    if (ui_pressed(ev, BTN_SAVE)) {
        set_page(ui, P_SAVE);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_GLOBAL)) {
        set_page(ui, P_SAVE);
        return 1;
    }
    return 1;
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    if (s.page == P_NAME)
        return name_input(ui, ev);
    if (s.page == P_SAVE) {
        int d = ui_turned(ev, ENC_MENU);
        if (!d)
            d = ui_turned(ev, ENC_KNOB1);
        if (d) {
            s.slot = (s.slot + d) % IR_USER_COUNT;
            if (s.slot < 0)
                s.slot += IR_USER_COUNT;
            s.confirm = 0;
            ui->rev++;
            return 1;
        }
        if (ui_pressed(ev, BTN_FS_A)) {
            s.selected = K_OK;
            set_page(ui, P_NAME);
            return 1;
        }
        if (ui_pressed(ev, BTN_SAVE)) {
            save_ir(ui);
            return 1;
        }
    }
    if (ui_pressed(ev, BTN_MENU)) {
        primary(ui);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_GLOBAL)) {
        back(ui);
        return 1;
    }
    return 1;                               /* no footswitch, preset save, drum or links while a take owns the audio */
}

const struct screen screen_capture = { create, enter, refresh, input, leave, tick };
