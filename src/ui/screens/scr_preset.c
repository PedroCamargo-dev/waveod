/*
 * 01 Preset (home, tab PRESET), top to bottom as the pedal is laid out: the chain as a strip of tiles (with
 * parallel lanes: the PRE blocks, lanes A and B stacked between two marks, the POST blocks; rows with ends of their
 * own: a line of tiles per row), the preset's number and name with its amp / cab, what footswitches A-D do as four
 * pills over them (the bank's four presets, the one playing in amber), and the three quick knobs in the dock.
 *
 * Controls: MENU turns = previous / next preset, MENU press = chain tab, EFX = the next footswitch mode (preset
 * -> stomp -> scenes, the stomp and scene tabs share this), knobs 1-3 = quick knobs, CTRL = the controls map
 * (footswitches, pedals, MIDI, quick knobs; the stomp and scene tabs too).
 * Touch: tap a tile = edit that block, hold it = on/off (a bar fills along its bottom); swipe the preset name left /
 * right = next / previous preset, up / down = bank, tap it = the presets list; a pill is its footswitch: tap = step
 * on it; drag a quick knob = turn it, hold it = what it turns (the assignments).
 */
#include "fw/presets.h"
#include "ui/footswitch.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/dock.h"
#include "ui/widgets/tile.h"
#include "ui/widgets/top_bar.h"
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define STRIP_Y    (UI_TOPBAR_H + 5)
#define TILE_H     26               /* series blocks */
#define LANE_H     19               /* two rows of tiles: lanes A and B, or two rows of their own */
#define LANE_GAP   4
#define ROW3_H     15               /* three rows */
#define ROW3_GAP   3
#define GAP        4
#define DIVIDER    2
#define MAX_W      64
#define AVAIL      (UI_W - 2 * UI_GUTTER)
#define PILL_H     30
#define PILL_Y     (UI_H - UI_DOCK_H - UI_GAP - PILL_H)
#define PILL_PAD   9
#define PILL_NAME  (PILL_PAD + 17)  /* a pill's text, after its letter */
#define HERO_X     (UI_GUTTER + 2)
#define KEYS       4                /* A-D */

struct pill {
    lv_obj_t *box, *key, *name;
};

static struct {
    lv_obj_t *row, *mid;
    struct tile tiles[PRESET_SLOTS];
    lv_obj_t *dividers[2];
    lv_obj_t *number, *name, *subtitle;
    struct pill pills[KEYS];
    struct dock dock;
} s SDRAM_BSS;

/* a tile of the strip, tag = chain position */
static void on_block(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP) {
        ui_edit(g->tag);
    } else if (g->kind == GESTURE_LONG) {
        rig_toggle(ui->rig, ui->rig->preset.order[g->tag]);
        ui_changed();
    }
}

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

/* a pill is its footswitch (tag = the key): tap = step on it; a swipe that starts on it is the name's */
static void on_pill(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP) {
        footswitch_press(ui, g->tag);
        ui_changed();
    } else {
        on_title(ui, g);
    }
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

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    static const char *const keys[KEYS] = { "A", "B", "C", "D" };
    s.mid = theme_box(root, 0, STRIP_Y + TILE_H, UI_W, PILL_Y - STRIP_Y - TILE_H, C_BG);
    gesture_bind(s.mid, on_title, 0);
    s.row = theme_box(root, 0, STRIP_Y, UI_W, TILE_H, C_BG);
    for (int i = 0; i < 2; i++)
        s.dividers[i] = theme_box(s.row, 0, 0, DIVIDER, TILE_H, C_RAISED);
    for (int i = 0; i < PRESET_SLOTS; i++) {
        tile_create(&s.tiles[i], s.row);
        gesture_bind_hold(s.tiles[i].box, on_block, i, s.tiles[i].track);
    }

    s.number = theme_label(root, &font_hero_76, C_ACCENT, -1);
    s.name = theme_label(root, &font_title_40, C_PRIMARY, 0);
    theme_one_line(s.name, 100);
    s.subtitle = theme_label(root, &font_label_12, C_SECOND, 0);
    theme_one_line(s.subtitle, 100);

    for (int k = 0; k < KEYS; k++) {
        struct pill *p = &s.pills[k];
        int x = UI_GUTTER + k * (AVAIL + UI_GAP) / KEYS;
        int w = UI_GUTTER + (k + 1) * (AVAIL + UI_GAP) / KEYS - UI_GAP - x;
        p->box = theme_box(root, x, PILL_Y, w, PILL_H, C_SURFACE);
        lv_obj_set_style_radius(p->box, R_CARD, 0);
        gesture_bind(p->box, on_pill, k);
        p->key = theme_label(p->box, &font_body_14, C_SECOND, 0);
        lv_label_set_text_static(p->key, keys[k]);
        lv_obj_align(p->key, LV_ALIGN_LEFT_MID, PILL_PAD, 0);
        p->name = theme_label(p->box, &font_label_12, C_SECOND, 0);
        theme_one_line(p->name, w - PILL_NAME - PILL_PAD);
        lv_obj_align(p->name, LV_ALIGN_LEFT_MID, PILL_NAME, 0);
    }
    dock_create(&s.dock, root);
    for (int i = 0; i < QUICK_COUNT; i++)
        gesture_bind_hold(s.dock.cell[i].box, on_knob, i, s.dock.cell[i].hold);
}

static void place_block(struct ui_ctx *ui, int pos, int x, int y, int w, int h)
{
    const struct preset *p = &ui->rig->preset;
    struct tile *t = &s.tiles[pos];
    int slot = p->order[pos];
    lv_obj_clear_flag(t->box, LV_OBJ_FLAG_HIDDEN);
    tile_place(t, x, y, w, h);
    tile_set(t, ui_slot_tag(ui, slot), p->slot[slot].menu, p->slot[slot].on);
}

/* the strip; returns its height: one row of tiles, or two / three for lanes and rows */
static int refresh_row(struct ui_ctx *ui)
{
    const struct topology *t = &ui->topo;
    for (int i = 0; i < PRESET_SLOTS; i++)
        lv_obj_add_flag(s.tiles[i].box, LV_OBJ_FLAG_HIDDEN);
    for (int i = 0; i < 2; i++)
        lv_obj_add_flag(s.dividers[i], LV_OBJ_FLAG_HIDDEN);

    if (t->rows) {                                  /* rows with ends of their own: a line of tiles per row */
        int most = 1, h = t->rows == 3 ? ROW3_H : t->rows == 2 ? LANE_H : TILE_H;
        int gap = t->rows == 3 ? ROW3_GAP : LANE_GAP;
        for (int r = 0; r < t->rows; r++)
            if (t->row_cols[r] > most)
                most = t->row_cols[r];
        int w = (AVAIL - (most - 1) * GAP) / most;
        w = w > MAX_W ? MAX_W : w;
        for (int i = 0; i < t->count; i++) {
            const struct topo_node *n = &t->node[i];
            place_block(ui, i, UI_GUTTER + n->col * (w + GAP), n->row * (h + gap), w, h);
        }
        return t->rows * h + (t->rows - 1) * gap;
    }

    if (!t->parallel) {                             /* one row, left to right */
        int n = t->count;
        int w = n ? (AVAIL - (n - 1) * GAP) / n : 0;
        for (int i = 0; i < n; i++) {
            if (w > MAX_W) {                        /* a few blocks: from the left, not stretched */
                place_block(ui, i, UI_GUTTER + i * (MAX_W + GAP), 0, MAX_W, TILE_H);
            } else {                                /* edge to edge: the pixels left over go between them */
                int x = i * (AVAIL + GAP) / n;
                place_block(ui, i, UI_GUTTER + x, 0, (i + 1) * (AVAIL + GAP) / n - GAP - x, TILE_H);
            }
        }
        return TILE_H;
    }

    /* PRE | lane A over lane B | POST, all tiles one width; the marks stand for Split and Merge */
    int pre = t->cols[LANE_PRE], post = t->cols[LANE_POST];
    int lane = t->cols[LANE_A] > t->cols[LANE_B] ? t->cols[LANE_A] : t->cols[LANE_B];
    if (lane < 1)
        lane = 1;
    int cols = pre + lane + post;
    int gaps = (cols - 1) * GAP + 2 * (DIVIDER + GAP);
    int w = (AVAIL - gaps) / cols;
    w = w > MAX_W ? MAX_W : w;
    int height = 2 * LANE_H + LANE_GAP;
    int x_lane = UI_GUTTER + pre * (w + GAP) + DIVIDER + GAP;
    int x_post = x_lane + lane * (w + GAP) + DIVIDER + GAP;
    for (int i = 0; i < 2; i++)
        lv_obj_set_height(s.dividers[i], height);
    lv_obj_clear_flag(s.dividers[0], LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_x(s.dividers[0], x_lane - GAP - DIVIDER);
    if (!t->dual)                                   /* dual L/R: the lanes end at the outputs */
        lv_obj_clear_flag(s.dividers[1], LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_x(s.dividers[1], x_post - GAP - DIVIDER);
    for (int i = 0; i < t->count; i++) {
        const struct topo_node *n = &t->node[i];
        if (n->lane == LANE_PRE)
            place_block(ui, i, UI_GUTTER + n->col * (w + GAP), (height - TILE_H) / 2, w, TILE_H);
        else if (n->lane == LANE_POST)
            place_block(ui, i, x_post + n->col * (w + GAP), (height - TILE_H) / 2, w, TILE_H);
        else
            place_block(ui, i, x_lane + n->col * (w + GAP), n->lane == LANE_A ? 0 : LANE_H + LANE_GAP, w, LANE_H);
    }
    return height;
}

/* what A-D do in this mode, as the footswitches would: the bank's presets (the factory's, and most presets'), else
   the key's first link in the controls' words */
static void refresh_pills(struct ui_ctx *ui)
{
    const struct rig *r = ui->rig;
    int bank = r->index / KEYS, mode = footswitch_mode_bit(ui);
    for (int k = 0; k < KEYS; k++) {
        struct pill *p = &s.pills[k];
        const struct control *l = control_first(r, k, mode, 0, CA_NONE);
        char text[48], stored[PRESET_NAME_LEN + 1];
        int lit = 0, quiet = 0;
        if (l && l->action == CA_FN && l->arg >= FSF_PRESET_A && l->arg <= FSF_PRESET_D) {
            int n = l->arg - FSF_PRESET_A;
            lit = bank * KEYS + n == r->index;
            /* the playing one as edited, the others as stored: read every time (a table look-up), the Studio may
               have stored or moved one of them meanwhile */
            presets_name(&r->src, bank * KEYS + n, stored);
            const char *name = lit ? r->preset.name : stored;
            quiet = !name[0];
            lv_snprintf(text, sizeof text, "%s", name[0] ? name : T(MSG_SCREENS_EMPTY));
        } else if (!l || l->action == CA_NOTHING) {
            quiet = 1;
            lv_snprintf(text, sizeof text, "%s", T(MSG_PRESET_NOTHING));
        } else {
            ui_link_text(ui, l, text, sizeof text);
            lit = control_state(r, k, mode, 0) == 1;
        }
        theme_set_bg(p->box, lit ? C_ACCENT_BG : C_SURFACE);
        theme_set_color(p->key, lit ? C_ACCENT : C_SECOND);
        theme_set_text(p->name, text);
        theme_set_color(p->name, lit ? C_PRIMARY : quiet ? C_QUIET : C_SECOND);
    }
}

static void refresh_knobs(struct ui_ctx *ui)
{
    for (int i = 0; i < QUICK_COUNT; i++) {
        const struct quick_knob *q = &ui->assign.quick[i];
        char value[24];
        if (q->slot == QUICK_VOLUME) {
            lv_snprintf(value, sizeof value, "%d", ui->rig->preset.volume);
            dock_set(&s.dock, i, T(MSG_PRESET_VOLUME), "", value, ui->rig->preset.volume / 100.0f, C_ACCENT, 0);
            continue;
        }
        if (q->slot == QUICK_BPM) {                 /* the global tempo: the preset's is not what plays */
            int bpm = ui->rig->preset.bpm, global = ui->rig->global_bpm != 0;
            lv_snprintf(value, sizeof value, "%d", bpm);
            dock_set(&s.dock, i, "BPM", global ? T(MSG_PRESET_GLOBAL) : "", value, (bpm - 40) / 260.0f, C_ACCENT,
                     global);
            continue;
        }
        struct rig_param p;
        if (q->slot < 0 || rig_param(ui->rig, q->slot, q->k, &p) != 0) {
            dock_set(&s.dock, i, "", "", "\xE2\x80\x93", -1, C_ACCENT, 1);
            continue;
        }
        dock_set(&s.dock, i, p.def.name, ui_slot_tag(ui, q->slot), p.text, ui_param_frac(&p),
                 theme_menu_color(ui->rig->preset.slot[q->slot].menu), 0);
    }
}

static void refresh(struct ui_ctx *ui)
{
    const struct rig *r = ui->rig;
    char label[8], sub[64];
    top_bar_tabs(SCR_PRESET);
    int strip = refresh_row(ui);
    lv_obj_set_height(s.row, strip);
    /* the number and the name take what the strip leaves above the pills */
    int y0 = STRIP_Y + strip + UI_GAP, hh = PILL_Y - UI_GAP - y0;
    lv_obj_set_y(s.mid, y0);
    lv_obj_set_height(s.mid, hh);

    preset_label(r->index, label);
    theme_set_text(s.number, label);
    theme_set_text(s.name, r->preset.name[0] ? r->preset.name : T(MSG_SCREENS_EMPTY));
    theme_set_color(s.name, r->preset.name[0] ? C_PRIMARY : C_QUIET);
    /* subtitle: the amp and cab of the preset, like "Brit 800 · 4x12 V30" */
    sub[0] = 0;
    int amp = -1, cab = -1;
    for (int pos = 0; pos < r->preset.count; pos++) {
        int slot = r->preset.order[pos], m = r->preset.slot[slot].menu;
        if (amp < 0 && (m == MENU_AMP || m == MENU_CLONE))
            amp = slot;
        if (cab < 0 && (m == MENU_CAB || m == MENU_IR))
            cab = slot;
    }
    char a[24] = "", c[24] = "";
    if (amp >= 0)
        ui_slot_name(ui, amp, a, sizeof a);
    if (cab >= 0)
        ui_slot_name(ui, cab, c, sizeof c);
    lv_snprintf(sub, sizeof sub, "%s%s%s", a, a[0] && c[0] ? " \xC2\xB7 " : "", c);
    if (!sub[0])
        lv_snprintf(sub, sizeof sub, "%s", T(r->origin == PRESET_USER ? MSG_PRESET_USER : MSG_PRESET_FACTORY));
    theme_set_text(s.subtitle, sub);

    /* the number, and next to it the name over the subtitle: both centred on the area's middle by what is drawn
       of them (the capitals), not by their lines */
    int num_h = lv_font_get_line_height(&font_hero_76), name_h = lv_font_get_line_height(&font_title_40);
    lv_obj_set_pos(s.number, HERO_X, y0 + (hh - num_h) / 2 + 3);
    lv_obj_update_layout(s.number);
    int x = HERO_X + lv_obj_get_width(s.number) + 14;
    int top = y0 + hh / 2 - 35;
    lv_obj_set_pos(s.name, x, top);
    lv_obj_set_width(s.name, UI_W - UI_GUTTER - x);
    lv_obj_set_pos(s.subtitle, x + 2, top + name_h - 3);
    lv_obj_set_width(s.subtitle, UI_W - UI_GUTTER - x - 2);

    refresh_pills(ui);
    refresh_knobs(ui);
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
    if (ui_pressed(ev, BTN_MENU)) {
        ui_tab(SCR_CHAIN);
        return 1;
    }
    if (ui_pressed(ev, BTN_CTRL)) {                 /* the footswitches, pedals, MIDI and quick knobs */
        ui_go(SCR_CONTROL_MAP);
        return 1;
    }
    if (ui_pressed(ev, BTN_EFX)) {                  /* the next mode: preset -> stomp -> scenes -> preset */
        ui_set_mode((footswitch_mode(ui) + 1) % 3);
        return 1;
    }
    return 0;
}

const struct screen screen_preset = { create, 0, refresh, input };
