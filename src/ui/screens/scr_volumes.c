/*
 * Volumes (Settings › Input and output › Volumes), in the rounded style (ui/theme.h): each jack's level and what the
 * MASTER knob turns (model/io_volume.h, settings.io_vol / master_out). Input and Aux in are the global Input level
 * (-20..+20 dB) and AUX level (0..100) of Settings › Input and output, the same settings; FX return and the outputs
 * have a volume of their own, 0..100.
 *
 * Bar: "Volumes", under it the I/O mode (normal, or expanded when a row of the chain starts or ends at a jack of its
 * own) and what MENU does, or in amber at which level the knob is held; at its right MASTER and its outputs as
 * segments: L = R (as the pedal comes: both at the knob's level), L + R (each also at its volume), L, R, Send.
 * Body: two rows of three cards like the knob dock's, Inputs (Input, FX return, Aux in) over Outputs (Out L, Out R,
 * FX send), the selected row ringed; under them two lines on the mode and on what MASTER turns (while it is held, in
 * amber, to which level to turn it: the bar has no room for that). A card shows the level and its bar; "Row 2" on a
 * jack a row of the chain starts or ends at; "× MASTER" on the outputs the knob scales with L + R; with L = R or one
 * output alone those cards are grey and show the knob's level (their knobs turn nothing).
 *
 * Controls: MENU turns = Inputs, Outputs or MASTER (what it turns: the line under the cards lit); MENU press = the
 * next of them, on MASTER its next output; knobs 1-3 = the selected row's volumes (on MASTER knob 1 = its output),
 * EXIT or GLOBAL = back.
 * Touch: tap a card = its row, drag it sideways = its volume, tap a segment = what MASTER turns. Changes are heard at
 * once and stored when the screen is left.
 */
#include "model/globals.h"
#include "model/io_volume.h"
#include "model/route.h"
#include "model/settings.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/dock.h"
#include "ui/widgets/top_bar.h"
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define LABEL_H   20
#define IN_LABEL  (UI_TOPBAR_H + 6)
#define IN_DOCK   (IN_LABEL + LABEL_H)
#define OUT_LABEL (IN_DOCK + UI_DOCK_H)
#define OUT_DOCK  (OUT_LABEL + LABEL_H)
#define INFO_Y    (OUT_DOCK + UI_DOCK_H + 4)
#define INFO_LH   18
#define DRAG_PX   3                         /* finger travel per step of a volume */

static const uint16_t jack_names[SETTINGS_JACKS] = { MSG_VOLUMES_INPUT, MSG_VOLUMES_RETURN, MSG_VOLUMES_AUX,
                                                     MSG_VOLUMES_OUT_L, MSG_VOLUMES_OUT_R, MSG_VOLUMES_SEND };

static struct {
    struct dock dock[2];                    /* inputs, outputs */
    lv_obj_t *label[2], *info[2];
    int row;                                /* MENU's cursor: 0 inputs, 1 outputs, 2 what MASTER turns */
    int drag_start, drag_jack;
    int seen_level, seen_held, seen_at;     /* what tick last saw of the knob */
} s SDRAM_BSS;

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

/* the row of the chain that starts (inputs) or ends (the FX send) at a jack, 0 = none: the expanded I/O */
static int row_at(const struct ui_ctx *ui, int jack)
{
    struct route_ends e[ROUTE_ROWS];
    if (!route_ends(&ui->rig->preset.route, e))
        return 0;
    for (int r = 0; r < route_rows(&ui->rig->preset.route); r++) {
        if ((jack == JACK_RETURN && e[r].src == REND_RTN) || (jack == JACK_AUX && e[r].src == REND_AUX) ||
            (jack == JACK_SEND && e[r].dst == REND_SND))
            return r + 1;
    }
    return 0;
}

static int expanded(const struct ui_ctx *ui)
{
    return row_at(ui, JACK_RETURN) || row_at(ui, JACK_AUX) || row_at(ui, JACK_SEND);
}

/* the output MASTER turns alone, -1 with L + R or L = R */
static int knob_alone(const struct settings *st)
{
    switch (st->master_out) {
    case MASTER_L:    return JACK_OUT_L;
    case MASTER_R:    return JACK_OUT_R;
    case MASTER_SEND: return JACK_SEND;
    default:          return -1;
    }
}

/* what MASTER turns in the order the segments show them (L = R first, the default), and their words */
static const uint8_t target_order[SETTINGS_MASTER_OUTS] = { MASTER_LR_SAME, MASTER_LR, MASTER_L, MASTER_R,
                                                            MASTER_SEND };

static int target_at(const struct settings *st)
{
    for (int i = 0; i < SETTINGS_MASTER_OUTS; i++)
        if (target_order[i] == st->master_out)
            return i;
    return 0;
}

static void change(struct ui_ctx *ui, int jack, int d)
{
    struct settings *st = ui->settings;
    struct globals *g = ui->globals;
    if (!d || io_volume_knob_only(st, jack))  /* the knob's only: the screen does not set it */
        return;
    if (jack == JACK_INPUT || jack == JACK_AUX) {   /* the global Input level and AUX level */
        if (jack == JACK_INPUT)
            g->input_level = (int8_t)clamp(g->input_level + d, -20, 20);
        else
            g->aux_level = (uint8_t)clamp(g->aux_level + d, 0, 100);
        globals_apply(g);
    } else {
        st->io_vol[jack] = (uint8_t)clamp(st->io_vol[jack] + d, 0, 100);
        io_volume_apply(st);
    }
    ui->rev++;
}

#define STOPS 3

static void select_row(struct ui_ctx *ui, int row)
{
    s.row = ((row % STOPS) + STOPS) % STOPS;
    ui->rev++;
}

/* MASTER's next (d > 0) or previous output */
static void step_target(struct ui_ctx *ui, int d)
{
    int n = SETTINGS_MASTER_OUTS, at = target_at(ui->settings);
    if (io_volume_target(ui->settings, target_order[((at + d) % n + n) % n]))
        ui->rev++;
}

/* ---------------------------------------------------------------- touch */

static void on_card(struct ui_ctx *ui, const struct gesture *g)
{
    int jack = g->tag;
    if (g->kind == GESTURE_TAP) {
        select_row(ui, jack >= JACK_OUT_L);
    } else if (g->kind == GESTURE_DRAG && !g->vertical) {
        if (g->first) {
            s.drag_start = 0;
            s.drag_jack = jack;
            if ((jack >= JACK_OUT_L) != s.row)
                select_row(ui, jack >= JACK_OUT_L);
        }
        int steps = g->dx / DRAG_PX;
        if (steps != s.drag_start) {
            change(ui, s.drag_jack, steps - s.drag_start);
            s.drag_start = steps;
        }
    }
}

static void on_target(int i)
{
    struct ui_ctx *ui = ui_context();
    if (i >= 0 && i < SETTINGS_MASTER_OUTS && io_volume_target(ui->settings, target_order[i]))
        ui->rev++;
}

/* ---------------------------------------------------------------- drawing */

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    static const int label_y[2] = { IN_LABEL, OUT_LABEL }, dock_y[2] = { IN_DOCK, OUT_DOCK };
    for (int r = 0; r < 2; r++) {
        s.label[r] = theme_label(root, &font_label_14, C_SECOND, 0);
        lv_obj_set_pos(s.label[r], UI_GUTTER + 2, label_y[r]);
        theme_one_line(s.label[r], UI_W - 2 * UI_GUTTER);
        dock_create_at(&s.dock[r], root, dock_y[r]);
        dock_ringed(&s.dock[r]);
        for (int i = 0; i < DOCK_CELLS; i++)
            gesture_bind(s.dock[r].cell[i].box, on_card, r * 3 + i);
        s.info[r] = theme_label(root, &font_label_14, C_SECOND, 0);
        lv_obj_set_pos(s.info[r], UI_GUTTER + 2, INFO_Y + r * INFO_LH);
        theme_one_line(s.info[r], UI_W - 2 * UI_GUTTER);
    }
    s.drag_jack = -1;
}

static void enter(struct ui_ctx *ui)
{
    (void)ui;
    s.seen_level = -1;
}

static void leave(struct ui_ctx *ui)
{
    int err = settings_save(ui->settings, &ui->rig->src);
    err |= globals_save(ui->globals, &ui->rig->src);     /* Input and Aux in: the global levels */
    if (err)
        ui_toast(T(MSG_SETTINGS_SAVE_FAILED));
}

static void card(struct ui_ctx *ui, int jack)
{
    const struct settings *st = ui->settings;
    const struct globals *g = ui->globals;
    struct dock *d = &s.dock[jack >= JACK_OUT_L];
    int i = jack % 3;
    char value[16], tag[24] = "";
    uint32_t tag_col = C_SECOND;
    int quiet = 0;
    float bar;
    if (jack == JACK_INPUT) {               /* the input level, dB */
        lv_snprintf(value, sizeof value, "%s%d dB", g->input_level > 0 ? "+" : "", g->input_level);
        bar = (g->input_level + 20) / 40.0f;
    } else {
        int level = jack == JACK_AUX ? g->aux_level : io_volume_level(st, jack);
        lv_snprintf(value, sizeof value, "%d", level);
        bar = level / 100.0f;
    }
    if (io_volume_knob_only(st, jack)) {    /* the knob's only */
        lv_snprintf(tag, sizeof tag, "MASTER");
        tag_col = C_ACCENT;
        quiet = 1;
    } else if (st->master_out == MASTER_LR && io_volume_on_knob(st, jack)) {
        lv_snprintf(tag, sizeof tag, "\xC3\x97 MASTER");
    } else {
        int row = row_at(ui, jack);
        if (row)
            lv_snprintf(tag, sizeof tag, T(MSG_VOLUMES_ROW), row);
    }
    dock_set_source(d, i, T(jack_names[jack]), tag, tag_col, value, bar, C_ACCENT, quiet);
}

static void refresh(struct ui_ctx *ui)
{
    const struct settings *st = ui->settings;
    int at, held = io_volume_held(ui->settings, &at), exp = expanded(ui);
    char note[96];
    if (held) {                             /* short here; how to end it on the line under the cards */
        lv_snprintf(note, sizeof note, T(MSG_VOLUMES_HELD), at);
        top_bar_sub_note_col(T(MSG_SETTINGS_VOLUMES), note, C_WARN);
    } else if (s.row == 2) {
        top_bar_sub_note(T(MSG_SETTINGS_VOLUMES), T(MSG_VOLUMES_NOTE_MASTER));
    } else {
        top_bar_sub_note(T(MSG_SETTINGS_VOLUMES), T(exp ? MSG_VOLUMES_NOTE_EXPANDED : MSG_VOLUMES_NOTE_NORMAL));
    }
    const char *targets[SETTINGS_MASTER_OUTS] = { "L = R", "L + R", "L", "R", T(MSG_VOLUMES_SEND_SHORT) };
    top_bar_segments(targets, SETTINGS_MASTER_OUTS, target_at(st), on_target);
    top_bar_status("MASTER", 0);

    theme_set_text(s.label[0], T(MSG_VOLUMES_INPUTS));
    theme_set_text(s.label[1], T(MSG_VOLUMES_OUTPUTS));
    for (int r = 0; r < 2; r++) {
        theme_set_color(s.label[r], r == s.row ? C_PRIMARY : C_SECOND);
        for (int i = 0; i < DOCK_CELLS; i++)
            dock_ring(&s.dock[r], i, r == s.row);
    }
    for (int j = 0; j < SETTINGS_JACKS; j++)
        card(ui, j);

    theme_set_text(s.info[0], T(exp ? MSG_VOLUMES_INFO_EXPANDED : MSG_VOLUMES_INFO_NORMAL));
    int alone = knob_alone(st);
    if (held) {                             /* the whole width: fits in every language */
        lv_snprintf(note, sizeof note, T(MSG_VOLUMES_CATCH), at);
        theme_set_text(s.info[1], note);
    } else if (alone >= 0) {
        char line[96];
        lv_snprintf(line, sizeof line, T(MSG_VOLUMES_INFO_ALONE), T(jack_names[alone]));
        theme_set_text(s.info[1], line);
    } else {
        theme_set_text(s.info[1], T(st->master_out == MASTER_LR_SAME ? MSG_VOLUMES_INFO_SAME : MSG_VOLUMES_INFO_LR));
    }
    theme_set_color(s.info[1], held ? C_WARN : s.row == 2 ? C_PRIMARY : C_SECOND);
}

/* the knob's level (one output alone) and its hold are on screen: redraw when they move */
static void tick(struct ui_ctx *ui)
{
    int alone = knob_alone(ui->settings), at, held = io_volume_held(ui->settings, &at);
    if (ui->settings->master_out == MASTER_LR_SAME)
        alone = JACK_OUT_L;                 /* L and R at the knob's level */
    int level = alone >= 0 ? io_volume_level(ui->settings, alone) : 0;
    if (level != s.seen_level || held != s.seen_held || at != s.seen_at) {
        s.seen_level = level;
        s.seen_held = held;
        s.seen_at = at;
        ui->rev++;
    }
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        select_row(ui, s.row + d);
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        if (s.row == 2)
            step_target(ui, 1);
        else
            select_row(ui, s.row + 1);
        return 1;
    }
    for (int k = ENC_KNOB1; k <= ENC_KNOB3; k++) {
        d = ui_turned(ev, k);
        if (d) {
            if (s.row == 2) {
                if (k == ENC_KNOB1)
                    step_target(ui, d > 0 ? 1 : -1);
            } else {
                change(ui, s.row * 3 + (k - ENC_KNOB1), d);
            }
            return 1;
        }
    }
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_GLOBAL)) {
        ui_back();
        return 1;
    }
    return 0;
}

const struct screen screen_volumes = { create, enter, refresh, input, leave, tick };
