/*
 * 01 Preset (home, tab PRESET), the face perforated by dots: the preset's number in stencil letters in a card that
 * is a window in the face (a swipe on it = the next / previous preset, up / down = bank), its name under it (tap =
 * the presets list), the chain as a ruler (a tick per slot: lit while its block is on; tap = the chain tab) and the
 * three quick knobs as bars along the bottom: the value over the line, the target under it.
 *
 * Controls: MENU turns = previous / next preset, MENU press or EFX = chain tab (the stomp and scene tabs share
 * this), knobs 1-3 = quick knobs, CTRL = the controls map (footswitches, pedals, MIDI, quick knobs; the stomp and
 * scene tabs too).
 * Touch: swipe the number left / right = next / previous preset, up / down = bank, tap it = the presets list; a
 * ruler tick = the chain tab; drag a knob's bar = turn it, hold it = what it turns (the assignments).
 */
#include "fw/presets.h"
#include "ui/footswitch.h"
#include "ui/i18n.h"
#include "ui/images/icons.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/top_bar.h"
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define CARD_Y     (UI_TOPBAR_H + 5)
#define CARD_H     90
#define NAME_Y     (CARD_Y + CARD_H + 8)
#define NAME_H     30
#define RULER_Y    (NAME_Y + NAME_H + 7)
#define TICK_TALL  14
#define TICK_LOW   8
#define VALUE_Y    207               /* the quick bars: the value, the line, the target */
#define LINE_Y     234
#define LABEL_Y    243
#define AVAIL      (UI_W - 2 * UI_GUTTER)
#define BAR_GAP    10
#define BAR_W      ((AVAIL - 2 * BAR_GAP) / 3)
#define BAR_X(i)   (UI_GUTTER + (i) * (BAR_W + BAR_GAP))
#define ARROW_PAD  13

struct bar {
    lv_obj_t *hit, *value, *track, *fill, *label;
};

static struct {
    lv_obj_t *card, *number, *prev, *next, *name_bar, *name, *ruler_hit;
    lv_obj_t *ticks[PRESET_SLOTS];
    struct bar bars[QUICK_COUNT];
} s SDRAM_BSS;

static void on_title(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP) {                   /* the presets list */
        ui_go(SCR_PRESETS);
        return;
    }
    int d = gesture_swipe_x(g);
    if (d) {
        ui_load_preset(ui->rig->index - d);         /* finger to the left = next */
        return;
    }
    d = gesture_swipe_y(g);
    if (d)
        ui_press(d < 0 ? BTN_BANK_UP : BTN_BANK_DOWN);
}

static void on_ruler(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        ui_tab(SCR_CHAIN);
    else
        on_title(ui, g);                            /* a swipe that starts low is the number's */
}

/* drag = turn it, hold = what it turns (the assignments, on its row) */
static void on_knob(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_LONG) {
        ui->assign_row = g->tag;
        ui_go(SCR_ASSIGN);
        return;
    }
    const struct quick_knob *q = &ui->assign.quick[g->tag];
    if (q->slot == QUICK_VOLUME)
        ui_volume_drag(ui, g);
    else if (q->slot == QUICK_BPM)
        ui_bpm_drag(ui, g);
    else
        ui_param_drag(ui, q->slot, q->k, g);
}

/* a label centred on x, its baseline as the font lays it */
static void centre_at(lv_obj_t *label, int cx, int y)
{
    lv_obj_update_layout(label);
    lv_obj_set_pos(label, cx - lv_obj_get_width(label) / 2, y);
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    theme_face(root);

    /* the number, a card that is a window in the face; the chevrons say a swipe moves it */
    s.card = theme_frame(root, UI_GUTTER, CARD_Y, AVAIL, CARD_H, R_ROUND, C_OUTLINE);
    gesture_bind(s.card, on_title, 0);
    s.number = theme_label(s.card, &font_stencil_76, C_ACCENT, 0);
    theme_set_text(s.number, "01A");
    s.prev = theme_icon(s.card, &icon_prev_16, C_ACCENT);
    s.next = theme_icon(s.card, &icon_next_16, C_ACCENT);
    lv_obj_align(s.prev, LV_ALIGN_LEFT_MID, ARROW_PAD, 0);
    lv_obj_align(s.next, LV_ALIGN_RIGHT_MID, -ARROW_PAD, 0);

    /* its name, in a bar of its own: the same card, a line high */
    s.name_bar = theme_frame(root, UI_GUTTER, NAME_Y, AVAIL, NAME_H, R_CARD, C_OUTLINE);
    gesture_bind(s.name_bar, on_title, 0);
    s.name = theme_label(s.name_bar, &font_value_20, C_PRIMARY, 0);
    lv_obj_set_width(s.name, AVAIL - 2 * 16);
    lv_obj_set_style_text_align(s.name, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(s.name);

    /* the chain as a ruler: one tick per slot, tall while the slot has a block */
    s.ruler_hit = theme_box(root, 0, RULER_Y - 3, UI_W, TICK_TALL + 6, C_BG);
    lv_obj_set_style_bg_opa(s.ruler_hit, LV_OPA_TRANSP, 0);
    gesture_bind(s.ruler_hit, on_ruler, 0);
    for (int i = 0; i < PRESET_SLOTS; i++) {
        int x = UI_GUTTER + i * (AVAIL - 2) / (PRESET_SLOTS - 1);
        s.ticks[i] = theme_box(root, x, RULER_Y, 2, TICK_LOW, C_OUTLINE);
    }

    /* the three quick knobs: the value over a line, the target under it */
    for (int i = 0; i < QUICK_COUNT; i++) {
        struct bar *b = &s.bars[i];
        b->value = theme_label(root, &font_value_20, C_ACCENT, 0);
        lv_obj_set_width(b->value, BAR_W);
        lv_obj_set_style_text_align(b->value, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(b->value, BAR_X(i), VALUE_Y);
        theme_one_line(b->value, BAR_W);
        b->track = theme_box(root, BAR_X(i), LINE_Y, BAR_W, 2, C_OUTLINE);
        b->fill = theme_box(root, BAR_X(i), LINE_Y, 0, 2, C_ACCENT);
        b->label = theme_label(root, &font_tag_15, C_PRIMARY, 0);
        lv_obj_set_width(b->label, BAR_W);
        lv_obj_set_style_text_align(b->label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(b->label, BAR_X(i), LABEL_Y);
        theme_one_line(b->label, BAR_W);
        b->hit = theme_box(root, BAR_X(i) - 2, VALUE_Y - 4, BAR_W + 4, UI_H - VALUE_Y, C_BG);
        lv_obj_set_style_bg_opa(b->hit, LV_OPA_TRANSP, 0);
        gesture_bind_hold(b->hit, on_knob, i, 0);
    }
}

/* the block's place in the chain grid, like "A3-DRV": the row's letter, the column and the menu tag */
static void quick_tag(struct ui_ctx *ui, int slot, char *out, unsigned size)
{
    const char *tag = ui_slot_tag(ui, slot);
    if (slot >= 0) {
        for (int i = 0; i < ui->topo.count; i++) {
            const struct topo_node *n = &ui->topo.node[i];
            if (n->slot == slot && n->cell >= 0) {
                lv_snprintf(out, size, "%c%d-%s", n->cell / ROUTE_COLS ? 'B' : 'A', n->cell % ROUTE_COLS + 1, tag);
                return;
            }
        }
    }
    lv_snprintf(out, size, "%s", tag);
}

/* one quick knob: its value, the line's fill, the target under it */
static void refresh_bar(struct ui_ctx *ui, int i)
{
    struct bar *b = &s.bars[i];
    const struct quick_knob *q = &ui->assign.quick[i];
    char value[24], text[48];
    float frac = 0.0f;
    if (q->slot == QUICK_VOLUME) {
        lv_snprintf(value, sizeof value, "%d", ui->rig->preset.volume);
        lv_snprintf(text, sizeof text, "%s", T(MSG_PRESET_VOLUME));
        frac = ui->rig->preset.volume / 100.0f;
    } else if (q->slot == QUICK_BPM) {
        int bpm = ui->rig->preset.bpm;
        lv_snprintf(value, sizeof value, "%d", bpm);
        lv_snprintf(text, sizeof text, "BPM%s%s", ui->rig->global_bpm ? " \xC2\xB7 " : "",
                    ui->rig->global_bpm ? T(MSG_PRESET_GLOBAL) : "");
        frac = (bpm - 40) / 260.0f;
    } else {
        struct rig_param p;
        if (q->slot < 0 || rig_param(ui->rig, q->slot, q->k, &p) != 0) {
            theme_set_text(b->value, "\xE2\x80\x93");
            theme_set_text(b->label, "");
            lv_obj_set_width(b->fill, 0);
            return;
        }
        char tag[24];
        quick_tag(ui, q->slot, tag, sizeof tag);
        lv_snprintf(value, sizeof value, "%s", p.text);
        lv_snprintf(text, sizeof text, "%s %s", tag, p.def.name);
        frac = ui_param_frac(&p);
    }
    theme_set_text(b->value, value);
    theme_set_text(b->label, text);
    int w = (int)(frac * BAR_W + 0.5f);
    lv_obj_set_width(b->fill, w);
}

static void refresh(struct ui_ctx *ui)
{
    const struct rig *r = ui->rig;
    char label[8], name[PRESET_NAME_LEN + 1];
    top_bar_tabs(SCR_PRESET);

    preset_label(r->index, label);
    theme_set_text(s.number, label);
    lv_obj_update_layout(s.number);
    lv_obj_align(s.number, LV_ALIGN_CENTER, 0, 1);
    lv_snprintf(name, sizeof name, "%s", r->preset.name[0] ? r->preset.name : T(MSG_SCREENS_EMPTY));
    theme_set_text(s.name, name);
    theme_set_color(s.name, r->preset.name[0] ? C_PRIMARY : C_QUIET);

    /* the ruler: a slot with a block is tall, its block on amber, off quiet; an empty slot is a low line */
    for (int i = 0; i < PRESET_SLOTS; i++) {
        int used = i < r->preset.count;
        int slot = used ? r->preset.order[i] : -1;
        int on = used && r->preset.slot[slot].on;
        lv_obj_set_height(s.ticks[i], used ? TICK_TALL : TICK_LOW);
        lv_obj_set_y(s.ticks[i], used ? RULER_Y : RULER_Y + (TICK_TALL - TICK_LOW) / 2);
        theme_set_bg(s.ticks[i], on ? C_ACCENT : used ? C_FAINT : C_OUTLINE);
    }
    for (int i = 0; i < QUICK_COUNT; i++)
        refresh_bar(ui, i);
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        ui_load_preset(ui->rig->index + d);
        return 1;
    }
    for (int i = 0; i < QUICK_COUNT; i++) {
        if (ev->type != IN_TURN || ev->id != ENC_KNOB1 + i)
            continue;
        const struct quick_knob *q = &ui->assign.quick[i];
        if (q->slot == QUICK_VOLUME)
            rig_set_volume(ui->rig, ui->rig->preset.volume + ev->delta);
        else if (q->slot == QUICK_BPM)
            rig_set_bpm(ui->rig, ui->rig->preset.bpm + ev->fast);
        else if (q->slot >= 0)
            rig_param_nudge(ui->rig, q->slot, q->k, ev->fast);
        ui_changed();
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU) || ui_pressed(ev, BTN_EFX)) {
        ui_tab(SCR_CHAIN);
        return 1;
    }
    if (ui_pressed(ev, BTN_CTRL)) {                 /* the footswitches, pedals, MIDI and quick knobs */
        ui_go(SCR_CONTROL_MAP);
        return 1;
    }
    return 0;
}

const struct screen screen_preset = { create, 0, refresh, input };
