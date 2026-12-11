/*
 * The home screen's knobs (Knobs on the footswitch map, or hold a quick knob on the home screen), in the rounded style
 * (ui/theme.h), the design's board 11: what quick knobs 1-3 turn and the side pedal 1 starts on, kept in the preset.
 *
 * Bar: "Home screen knobs", under it that this is kept in the preset. A card of three rows, Knob 1-3, each with what
 * it turns at its right after a dot in its colour ("Blues OD · Gain", the block's name alone when the parameter does
 * not fit or the block is missing; "Preset tempo", "Preset volume"; nothing: a quiet dash); a line saying what knobs
 * 1 and 2 do; a card with the row "Pedal 1 starts on" (Side A / Side B).
 *
 * Rows and controls (knob 1 / knob 2):
 *   Knob 1-3            target (the chain's blocks, tempo, volume, nothing) / its parameter
 *   Pedal 1 starts on   A / B
 * MENU turns pick a row (round), MENU press = knob 1 one step, EXIT or CTRL goes back, EFX = the chain tab. Touch: tap a row to select
 * it (tap again = MENU press), drag it sideways = knob 1. Changes are part of the preset (EDITADO) and saved with it.
 */
#include "platform/sdram.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/list_col.h"
#include "ui/widgets/top_bar.h"
#include <stddef.h>
#include <string.h>
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define DRAG_PX   24
#define CARD_X    UI_GUTTER
#define CARD_W    (UI_W - 2 * UI_GUTTER)
#define ROW_H     40
#define KNOBS_Y   (UI_TOPBAR_H + 2)
#define HINT_Y    (KNOBS_Y + 2 * LIST_COL_PAD + QUICK_KNOBS * ROW_H + 4)
#define GROUP_Y   (HINT_Y + 14 + 12)
#define PAD       10                        /* a row's texts from its ends (inside the ring) */
#define DOT       8
#define DOT_GAP   8
#define VALUE_GAP 16                        /* between a row's name and its value */
#define ROW_W     (CARD_W - LIST_COL_PAD - LIST_COL_END)

enum {
    R_QK = 0,                               /* 3 */
    R_EXP_GROUP = R_QK + QUICK_KNOBS,
    R_COUNT,
};

struct line {
    lv_obj_t *dot, *value;
    uint32_t value_set;
};

static struct {
    struct list_col knobs, group;
    struct line line[R_COUNT];
    lv_obj_t *hint;
    int sel;
    int drag_start, drag_row;
} s SDRAM_BSS;

static struct preset *preset(struct ui_ctx *ui)
{
    return &ui->rig->preset;
}

/* the assignment fields of the preset, from qk_target up to raw */
#define ASSIGN_FIRST offsetof(struct preset, qk_target)
#define ASSIGN_SIZE  (offsetof(struct preset, raw) - ASSIGN_FIRST)

static uint8_t before[ASSIGN_SIZE] SDRAM_BSS;

static void snapshot(struct ui_ctx *ui)
{
    memcpy(before, (const uint8_t *)preset(ui) + ASSIGN_FIRST, ASSIGN_SIZE);
}

/* the preset counts as edited only when an assignment really changed */
static void edited(struct ui_ctx *ui)
{
    if (memcmp(before, (const uint8_t *)preset(ui) + ASSIGN_FIRST, ASSIGN_SIZE) != 0)
        ui->rig->dirty = 1;
    ui_changed();
}

/* ---------------------------------------------------------------- choices */

/* next target in [-1, effects in chain order..., extra...] after `cur`, d steps */
static int step_target(struct ui_ctx *ui, int cur, int d, int with_extra)
{
    int list[PRESET_SLOTS + 3], n = 0;
    const struct preset *p = preset(ui);
    list[n++] = -1;
    for (int pos = 0; pos < p->count; pos++)
        list[n++] = p->order[pos];
    if (with_extra) {
        list[n++] = QK_BPM;
        list[n++] = QK_VOLUME;
    }
    int i = 0;
    while (i < n && list[i] != cur)
        i++;
    if (i == n)
        i = 0;
    return list[((i + d) % n + n) % n];
}

static int step_param(struct ui_ctx *ui, int slot, int cur, int d)
{
    int n = rig_param_count(ui->rig, slot);
    return n ? ((cur + d) % n + n) % n : 0;
}

/* ---------------------------------------------------------------- changes */

static void knob(struct ui_ctx *ui, int row, int knob_no, int d)
{
    struct preset *p = preset(ui);
    snapshot(ui);
    if (row < R_EXP_GROUP) {
        int i = row - R_QK;
        if (knob_no == 0)
            p->qk_target[i] = (int8_t)step_target(ui, p->qk_target[i], d, 1);
        else if (knob_no == 1 && p->qk_target[i] >= 0 && p->qk_target[i] < PRESET_SLOTS)
            p->qk_param[i] = (int8_t)step_param(ui, p->qk_target[i], p->qk_param[i], d);
        if (knob_no == 0)
            p->qk_param[i] = 0;
    } else if (row == R_EXP_GROUP) {
        if (knob_no == 0)
            p->exp_group = !p->exp_group;
    }
    edited(ui);
}

static void activate(struct ui_ctx *ui, int row)
{
    knob(ui, row, 0, 1);
}

/* ---------------------------------------------------------------- touch */

static void touch(struct ui_ctx *ui, const struct gesture *g, struct list_col *c, int first, int rows)
{
    if (g->kind == GESTURE_DRAG && !g->vertical) {     /* sideways on a row: knob 1 */
        if (g->first) {
            s.drag_row = first + list_col_row_at(c, g->y - g->dy);
            s.drag_start = 0;
        }
        s.sel = s.drag_row;
        ui->rev++;
        int steps = g->dx / DRAG_PX;
        if (steps != s.drag_start) {
            knob(ui, s.drag_row, 0, steps - s.drag_start);
            s.drag_start = steps;
        }
        return;
    }
    int top = 0, i = list_col_touch(c, g, &top, rows);
    if (i >= 0) {
        if (s.sel == first + i)
            activate(ui, first + i);
        s.sel = first + i;
        ui->rev++;
    }
}

static void on_knobs(struct ui_ctx *ui, const struct gesture *g)
{
    touch(ui, g, &s.knobs, R_QK, QUICK_KNOBS);
}

static void on_group(struct ui_ctx *ui, const struct gesture *g)
{
    touch(ui, g, &s.group, R_EXP_GROUP, 1);
}

/* ---------------------------------------------------------------- drawing */

static void line_create(struct line *l, lv_obj_t *box)
{
    l->dot = theme_box(box, PAD - LIST_COL_RING, (ROW_H - 2 * LIST_COL_RING - DOT) / 2, DOT, DOT, C_ACCENT);
    lv_obj_set_style_radius(l->dot, LV_RADIUS_CIRCLE, 0);
    l->value = theme_label(box, &font_body_16, C_SECOND, 0);
    lv_label_set_long_mode(l->value, LV_LABEL_LONG_DOT);
    lv_obj_set_height(l->value, lv_font_get_line_height(&font_body_16));
    lv_obj_align(l->value, LV_ALIGN_RIGHT_MID, -(PAD - LIST_COL_RING), 0);
    l->value_set = 0;
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    list_col_create(&s.knobs, root, CARD_X, KNOBS_Y, CARD_W, ROW_H, QUICK_KNOBS, on_knobs);
    for (int i = 0; i < QUICK_KNOBS; i++) {
        line_create(&s.line[R_QK + i], s.knobs.rows[i].box);
        if (i < QUICK_KNOBS - 1)            /* the lines between the rows */
            theme_box(s.knobs.card, LIST_COL_PAD + PAD, LIST_COL_PAD + (i + 1) * ROW_H, ROW_W - PAD, 1, C_RAISED);
    }
    s.hint = theme_label(root, &font_label_14, C_SECOND, 0);
    lv_obj_set_pos(s.hint, CARD_X + PAD + LIST_COL_PAD, HINT_Y);
    lv_obj_set_width(s.hint, CARD_W - 2 * (PAD + LIST_COL_PAD));
    lv_label_set_long_mode(s.hint, LV_LABEL_LONG_WRAP);
    list_col_create(&s.group, root, CARD_X, GROUP_Y, CARD_W, ROW_H, 1, on_group);
    line_create(&s.line[R_EXP_GROUP], s.group.rows[0].box);
    lv_obj_add_flag(s.line[R_EXP_GROUP].dot, LV_OBJ_FLAG_HIDDEN);
}

static void enter(struct ui_ctx *ui)
{
    if (ui->assign_row >= 0 && ui->assign_row < R_COUNT)   /* a quick knob held on the home screen */
        s.sel = ui->assign_row;
    ui->assign_row = -1;
}

static int text_w(const char *t)
{
    return lv_text_get_width(t, (uint32_t)strlen(t), &font_body_16, 0);
}

/* what quick knob i turns, in the room the name leaves: "Blues OD · Gain", the block alone when that does not fit */
static void target_words(struct ui_ctx *ui, int i, int room, char *out, unsigned size, uint32_t *dot)
{
    const struct preset *p = preset(ui);
    int slot = p->qk_target[i];
    *dot = 0;
    if (slot == QK_BPM || slot == QK_VOLUME) {
        lv_snprintf(out, size, "%s", T(slot == QK_BPM ? MSG_ASSIGN_TEMPO : MSG_PRESET_VOLUME));
        *dot = C_ACCENT_INK;
    } else if (slot >= 0 && slot < PRESET_SLOTS && rig_slot_used(ui->rig, slot)) {
        struct rig_param prm;
        char name[32];
        ui_slot_name(ui, slot, name, sizeof name);
        *dot = theme_menu_color(p->slot[slot].menu);
        if (rig_param(ui->rig, slot, p->qk_param[i], &prm) == 0) {
            lv_snprintf(out, size, "%s \xC2\xB7 %s", name, prm.def.name);
            if (text_w(out) <= room)
                return;
        }
        lv_snprintf(out, size, "%s", name);
    } else {
        lv_snprintf(out, size, "\xE2\x80\x93");
    }
}

static void row_refresh(struct ui_ctx *ui, struct list_col *c, int i, int row)
{
    struct line *l = &s.line[row];
    char name[48], value[64];
    uint32_t dot = 0;
    if (row < R_EXP_GROUP)
        lv_snprintf(name, sizeof name, T(MSG_ASSIGN_KNOB), row - R_QK + 1);
    else
        lv_snprintf(name, sizeof name, "%s", T(MSG_ASSIGN_PEDAL1));
    int nx = PAD - LIST_COL_RING + (row < R_EXP_GROUP ? DOT + DOT_GAP : 0);
    int right = PAD - LIST_COL_RING, inner = ROW_W - 2 * LIST_COL_RING;
    int nw = text_w(name), room = inner - nx - nw - VALUE_GAP - right;
    if (row < R_EXP_GROUP)
        target_words(ui, row - R_QK, room, value, sizeof value, &dot);
    else
        lv_snprintf(value, sizeof value, "%s", T(preset(ui)->exp_group ? MSG_CTLKEY_SIDE_B : MSG_CTLKEY_SIDE_A));
    int vw = text_w(value);
    vw = vw > room ? room : vw;
    list_col_paint(c, i, 0, s.sel == row);
    list_col_name(c, i, &font_body_16, nx, nw, name);
    if (row < R_EXP_GROUP) {
        if (dot)
            theme_set_bg(l->dot, dot);
        if (lv_obj_has_flag(l->dot, LV_OBJ_FLAG_HIDDEN) == (dot != 0)) {
            if (dot)
                lv_obj_clear_flag(l->dot, LV_OBJ_FLAG_HIDDEN);
            else
                lv_obj_add_flag(l->dot, LV_OBJ_FLAG_HIDDEN);
        }
    }
    lv_obj_set_width(l->value, vw > 1 ? vw : 1);
    uint32_t h = list_col_hash(value);
    if (h != l->value_set) {
        l->value_set = h;
        lv_label_set_text(l->value, value);
    }
    theme_set_color(l->value, row < R_EXP_GROUP && !dot ? C_QUIET : C_SECOND);
}

static void refresh(struct ui_ctx *ui)
{
    top_bar_sub_note(T(MSG_ASSIGN_BAR), T(MSG_ASSIGN_NOTE));
    for (int i = 0; i < QUICK_KNOBS; i++)
        row_refresh(ui, &s.knobs, i, R_QK + i);
    row_refresh(ui, &s.group, 0, R_EXP_GROUP);
    theme_set_text(s.hint, T(MSG_ASSIGN_HINT));
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        s.sel = ((s.sel + d) % R_COUNT + R_COUNT) % R_COUNT;
        ui->rev++;
        return 1;
    }
    for (int k = ENC_KNOB1; k <= ENC_KNOB3; k++) {
        d = ui_turned(ev, k);
        if (d) {
            knob(ui, s.sel, k - ENC_KNOB1, d);
            return 1;
        }
    }
    if (ui_pressed(ev, BTN_MENU)) {
        activate(ui, s.sel);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_CTRL)) {
        ui_back();
        return 1;
    }
    return 0;
}

const struct screen screen_assign = { create, enter, refresh, input, 0, 0 };
