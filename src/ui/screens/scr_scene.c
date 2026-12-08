/*
 * Scenes (tab CENAS, waveod's; footswitch scene mode), in one of two views (GLOBAL › DISPLAY › SCENE SCREEN):
 *
 *   CARDS  the four scenes of the preset on the footswitches A-D, like the stomp tab's cards, with the blocks
 *          each one has on (a mark per block of the chain, in its colour when on); the active scene is lit.
 *          BANK - and BANK + above C and D show what they do in scene mode (factory: the previous / next bank, on
 *          the BANK screen while BANK SELECT is WAIT); the preset's number, its name and the active scene fill
 *          the corner over A and B.
 *   CHAIN  the chain as a small map on top, laid like the chain tab's grid (its rows, 2 or 3, the split and merge
 *          diamonds, each row's ends), every block lit in its colour while it is on; the four scenes below, as
 *          big keys. The map only shows: it takes no touch.
 *   CHAIN + BANK  the same, with C and D cut in two like the pedal's footswitches: BANK - and BANK + (as on the
 *          cards) in their top halves, scenes 3 and 4 below.
 *
 * This tab is for playing: scenes are edited on the chain (and block) screens, with the scene button of the top
 * bar (C1..C4: choose, copy, rename, revert); there switching blocks and turning parameters change the active
 * scene only (KNOBS NA CENA, GLOBAL › PRESETS).
 *
 * Controls: footswitches (ui/footswitch.c), the rest as on the home screen.
 * Touch: tap a scene = recall it, hold it = edit it (the chain tab in that scene); tap BANK -/+ = step on that key.
 */
#include "model/route.h"
#include "model/settings.h"
#include "ui/footswitch.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define GRID_GAP 7
#define GRID_Y   (UI_TOPBAR_H + 8)
#define CARD_W   ((UI_W - 2 * UI_PAD - 3 * GRID_GAP) / 4)
#define CARD_H   ((UI_H - GRID_Y - UI_PAD - GRID_GAP) / 2)
#define CARD_PAD 8
#define MARK_H   8
#define MARK_GAP 2
#define MARK_Y   (CARD_H - CARD_PAD - 2 - MARK_H)
#define MARK_MAX 14                         /* widest mark (few blocks) */
#define C_ACTIVE 0x161514
#define C_FRAME  0x2A2926

/* the chain view: the map, then the keys */
#define MAP_Y    (UI_TOPBAR_H + 4)
#define MAP_H    88                         /* three rows fill it, two sit in its middle */
#define KEYS_Y   (MAP_Y + MAP_H + 6)
#define KEY_H    (UI_H - KEYS_Y - 8)
#define HALF_H   ((KEY_H - GRID_GAP) / 2)    /* CHAIN + BANK: C / D and BANK - / + above them */
#define M_X0     44                         /* the cells: the first one's x, from one column to the next, width */
#define M_PITCH  68
#define M_BW     52
#define M_CH2    26                         /* two rows: the cells' height, from one row to the next */
#define M_ROW2   36
#define M_CH3    24                         /* three rows */
#define M_ROW3   32
#define M_X_L    22                         /* the wires' turns left and right of the cells */
#define M_X_R    458
#define M_PILL_H 16
#define M_PORT   8                          /* a linked end: a ring on the wire */
#define M_X_OUT  446
#define M_X_LR   440                        /* the wider "OUT L" / "OUT R" */
#define M_DIAMOND 9
#define M_JOINTS 4                          /* the mode's split and merge, the third row's */
#define M_WIRE_PTS 10
#define M_ICON_X 4
#define M_TEXT_X 20                         /* the tag beside the icon: up to 4 letters (LOOP) */
#define C_JOINT  0xC9C6BF

enum { V_CARDS, V_CHAIN, V_CHAIN_BANK };     /* settings.scene_view */

struct card {
    lv_obj_t *box, *key, *tag, *name, *strip;
    lv_obj_t *mark[PRESET_SLOTS];
};

struct cell {
    lv_obj_t *box, *icon, *text;
};

static struct {
    int view;                               /* the view built: settings.scene_view */
    lv_obj_t *root;
    lv_obj_t *number, *title, *scene;
    struct card cards[6];                   /* scenes 1-4, BANK -, BANK + */
    /* the chain view's map */
    int rows;                               /* the rows the cells are laid for (0: not yet) */
    struct route_ends e[ROUTE_ROWS];
    lv_obj_t *map;
    lv_obj_t *wire[ROUTE_ROWS];
    lv_point_precise_t pts[ROUTE_ROWS][M_WIRE_PTS];
    lv_obj_t *end[2 * ROUTE_ROWS], *end_text[2 * ROUTE_ROWS];
    uint8_t end_kind[2 * ROUTE_ROWS];       /* as last drawn: 1 pill, 2 ring (0: not yet) */
    struct cell cell[ROUTE_CELLS];
    lv_obj_t *joint[M_JOINTS];
    int jx[M_JOINTS];
} s SDRAM_BSS;

/* ---------------------------------------------------------------- the cards */

/* grid cell of card i: the scenes in the bottom row, BANK -/+ in the top row's last two columns */
static void cell(int i, int *x, int *y)
{
    int col = i < 4 ? i : i - 2;
    *x = UI_PAD + col * (CARD_W + GRID_GAP);
    *y = GRID_Y + (i < 4 ? CARD_H + GRID_GAP : 0);
}

static void on_card(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->tag >= 4) {                      /* BANK -/+: step on the key */
        if (g->kind == GESTURE_TAP) {
            footswitch_press(ui, g->tag);
            ui_changed();
        }
        return;
    }
    if (g->kind == GESTURE_TAP)
        footswitch_scene(ui, g->tag);
    else if (g->kind == GESTURE_LONG) {
        ui->rig->scene_chosen = 1;
        footswitch_scene(ui, g->tag);
        ui_tab(SCR_CHAIN);
    }
}

static const char *const keys[6] = { "A", "B", "C", "D", "\xE2\x88\x92", "+" };

static void create_cards(lv_obj_t *root)
{
    s.number = theme_label(root, &font_value_26, C_ACCENT, 0);
    lv_obj_set_pos(s.number, UI_PAD, GRID_Y + 2);
    s.title = theme_label(root, &font_value_26, C_TEXT, 0);
    lv_obj_set_width(s.title, 2 * CARD_W + GRID_GAP - 4);
    lv_label_set_long_mode(s.title, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(s.title, UI_PAD, GRID_Y + 34);
    s.scene = theme_label(root, &font_tag_12, C_ACCENT, 1);
    lv_obj_set_pos(s.scene, UI_PAD, GRID_Y + CARD_H - 16);
    for (int i = 0; i < 6; i++) {
        struct card *c = &s.cards[i];
        int x, y;
        cell(i, &x, &y);
        c->box = theme_box(root, x, y, CARD_W, CARD_H, C_BG);
        if (i < 4)
            gesture_bind_hold(c->box, on_card, i, 0);
        else
            gesture_bind(c->box, on_card, i);
        lv_obj_set_style_radius(c->box, 3, 0);
        lv_obj_set_style_border_width(c->box, 2, 0);
        c->key = theme_label(c->box, &font_letter_26, C_OFF, 0);
        lv_obj_set_pos(c->key, CARD_PAD, CARD_PAD - 6);
        lv_label_set_text_static(c->key, keys[i]);
        c->tag = theme_label(c->box, &font_tag_12, C_OFF, 1);
        lv_obj_align(c->tag, LV_ALIGN_TOP_RIGHT, -CARD_PAD, CARD_PAD);
        c->name = theme_label(c->box, &font_value_20, C_OFF, 0);
        lv_obj_set_width(c->name, CARD_W - 2 * CARD_PAD - 4);
        lv_label_set_long_mode(c->name, LV_LABEL_LONG_WRAP);
        c->strip = theme_box(c->box, CARD_PAD, MARK_Y, CARD_W - 2 * CARD_PAD - 4, MARK_H, C_BG);
        lv_obj_set_style_bg_opa(c->strip, LV_OPA_TRANSP, 0);
        lv_obj_clear_flag(c->strip, LV_OBJ_FLAG_CLICKABLE);
        for (int m = 0; m < PRESET_SLOTS && i < 4; m++) {
            c->mark[m] = theme_box(c->strip, 0, 0, 4, MARK_H, C_LINE);
            lv_obj_set_style_radius(c->mark[m], 1, 0);
        }
    }
}

/* the marks of scene n: a block of the chain each (not the split and merge), its colour when on there */
static void marks(struct ui_ctx *ui, struct card *c, int n, int active)
{
    const struct rig *r = ui->rig;
    int slots[PRESET_SLOTS], count = 0;
    for (int i = 0; i < ui->topo.count; i++)
        if (ui->topo.node[i].kind == NODE_EFFECT)
            slots[count++] = ui->topo.node[i].slot;
    int room = CARD_W - 2 * CARD_PAD - 4;
    int w = count ? (room - (count - 1) * MARK_GAP) / count : 0;
    w = w > MARK_MAX ? MARK_MAX : w;
    for (int m = 0; m < PRESET_SLOTS; m++) {
        if (m >= count) {
            lv_obj_add_flag(c->mark[m], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        int slot = slots[m];
        int on = r->preset.scenes.on[n] >> slot & 1u;
        lv_obj_clear_flag(c->mark[m], LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(c->mark[m], m * (w + MARK_GAP), 0);
        lv_obj_set_width(c->mark[m], w);
        theme_set_bg(c->mark[m], on ? theme_menu_color(r->preset.slot[slot].menu) : active ? C_WIRE : C_LINE);
    }
}

/* CHAIN + BANK: scenes 3 and 4 have half a key, under BANK - / + */
static int half(int i)
{
    return s.view == V_CHAIN_BANK && i >= 2 && i < 4;
}

/* scene i's card or key: lit while active, in the key's scene mode colour (else the accent) */
static void scene_card(struct ui_ctx *ui, int i, int act)
{
    const struct rig *r = ui->rig;
    struct card *c = &s.cards[i];
    char text[8], name[SCENE_NAME_LEN + 1];
    int on = i == act;
    rig_scene_name(r, i, name);
    theme_set_bg(c->box, on ? C_ACTIVE : C_BG);
    int own = control_colour(r, i, CM_SCENE);
    uint32_t tint = own ? theme_led_colour(own) : C_ACCENT;
    theme_set_border(c->box, on ? tint : C_FRAME);
    theme_set_color(c->key, s.view ? (on ? tint : C_OFF) : on ? C_TEXT : C_OFF);
    lv_snprintf(text, sizeof text, "%d", i + 1);
    theme_set_text(c->tag, text);
    theme_set_color(c->tag, on ? tint : C_OFF);
    theme_set_text(c->name, name);
    theme_set_color(c->name, on ? C_TEXT : C_LABEL);
    if (s.view)                             /* a half key (CHAIN + BANK's C / D): closer to its edge */
        lv_obj_align(c->name, LV_ALIGN_BOTTOM_LEFT, CARD_PAD - 2, half(i) ? -2 : -CARD_PAD + 2);
    else
        lv_obj_align_to(c->name, c->strip, LV_ALIGN_OUT_TOP_LEFT, 0, -8);
}

/* BANK - / + (card 4 / 5): what the key does in scene mode, the bank, a preset or another function */
static void bank_card(struct ui_ctx *ui, int i)
{
    const struct rig *r = ui->rig;
    struct card *c = &s.cards[i];
    char label[8], text[40];
    const struct control *l = control_first(r, i, CM_SCENE, 0, CA_FN);
    const char *own = control_table(r, i, CM_SCENE, 0)->label[i];
    int fn = l ? l->arg : FSF_NONE, d = fn == FSF_BANK_UP || fn == FSF_PRESET_UP ? 1 : -1;
    const char *tag = "";
    if (own[0]) {
        lv_snprintf(text, sizeof text, "%s", own);
    } else if (fn == FSF_BANK_UP || fn == FSF_BANK_DOWN) {
        int banks = PRESET_COUNT / 4;
        lv_snprintf(text, sizeof text, T(MSG_BANK_TO), ((r->index / 4 + d) % banks + banks) % banks + 1);
        tag = T(MSG_BANK_TITLE);
    } else if (fn == FSF_PRESET_UP || fn == FSF_PRESET_DOWN) {
        int index = ((r->index + d) % PRESET_COUNT + PRESET_COUNT) % PRESET_COUNT;
        char pname[PRESET_NAME_LEN + 1];
        presets_name(&r->src, index, pname);
        preset_label(index, label);
        lv_snprintf(text, sizeof text, "%s %s", label, pname[0] ? pname : T(MSG_SCREENS_EMPTY));
        tag = "PRESET";
    } else {
        lv_snprintf(text, sizeof text, "%s", assign_fn_name(fn));
    }
    theme_set_bg(c->box, C_BG);
    theme_set_border(c->box, C_FRAME);
    theme_set_color(c->key, C_LABEL);
    theme_set_text(c->tag, tag);
    theme_set_color(c->tag, C_OFF);
    theme_set_text(c->name, text);
    theme_set_color(c->name, C_LABEL);
    lv_obj_align(c->name, LV_ALIGN_BOTTOM_LEFT, CARD_PAD - 2, s.view == V_CHAIN_BANK ? -2 : -CARD_PAD + 2);
}

static void refresh_cards(struct ui_ctx *ui)
{
    const struct rig *r = ui->rig;
    char label[8], text[40], name[SCENE_NAME_LEN + 1];
    preset_label(r->index, label);
    theme_set_text(s.number, label);
    theme_set_text(s.title, r->preset.name);
    int act = rig_scene_active(r);
    rig_scene_name(r, act, name);
    lv_snprintf(text, sizeof text, T(MSG_SCENE_ACTIVE), name);
    theme_set_text(s.scene, text);

    for (int i = 0; i < 4; i++) {
        scene_card(ui, i, act);
        marks(ui, &s.cards[i], i, i == act);
    }
    for (int i = 4; i < 6; i++)
        bank_card(ui, i);
}

/* ---------------------------------------------------------------- the chain view */

static void show(lv_obj_t *o, int on)
{
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static int cell_h(void)
{
    return s.rows == 3 ? M_CH3 : M_CH2;
}

static int row_y(int row)                   /* the rows sit in the middle of the map */
{
    int pitch = s.rows == 3 ? M_ROW3 : M_ROW2;
    return (MAP_H - cell_h() - (s.rows - 1) * pitch) / 2 + row * pitch;
}

static int wire_y(int row)
{
    return row_y(row) + cell_h() / 2;
}

static int mid_y(int row)                   /* the corridor below a row */
{
    int pitch = s.rows == 3 ? M_ROW3 : M_ROW2;
    return row_y(row) + cell_h() + (pitch - cell_h()) / 2;
}

static int gap_x(int g)                     /* between columns g-1 and g */
{
    return M_X0 + g * M_PITCH - (M_PITCH - M_BW) / 2;
}

static void create_chain(lv_obj_t *root)
{
    s.rows = 0;
    s.map = theme_box(root, 0, MAP_Y, UI_W, MAP_H, C_BG);
    lv_obj_clear_flag(s.map, LV_OBJ_FLAG_CLICKABLE);
    for (int i = ROUTE_ROWS - 1; i >= 0; i--) {     /* row 1's wire over the others */
        s.wire[i] = lv_line_create(s.map);
        lv_obj_set_pos(s.wire[i], 0, 0);
        lv_obj_set_style_line_width(s.wire[i], 2, 0);
        lv_obj_set_style_line_color(s.wire[i], rgb(C_WIRE), 0);
        lv_obj_clear_flag(s.wire[i], LV_OBJ_FLAG_CLICKABLE);
    }
    for (int i = 0; i < 2 * ROUTE_ROWS; i++) {
        s.end[i] = theme_box(s.map, 0, 0, M_PORT, M_PORT, C_BG);
        lv_obj_set_style_border_width(s.end[i], 2, 0);
        lv_obj_set_style_border_color(s.end[i], rgb(C_WIRE), 0);
        lv_obj_clear_flag(s.end[i], LV_OBJ_FLAG_CLICKABLE);
        s.end_text[i] = theme_label(s.end[i], &font_label_12, C_LABEL, 0);
    }
    for (int c = 0; c < ROUTE_CELLS; c++) {
        struct cell *n = &s.cell[c];
        n->box = theme_box(s.map, M_X0 + c % ROUTE_COLS * M_PITCH, 0, M_BW, M_CH2, C_BG);
        lv_obj_set_style_radius(n->box, 4, 0);
        lv_obj_set_style_border_width(n->box, 2, 0);
        lv_obj_clear_flag(n->box, LV_OBJ_FLAG_CLICKABLE);
        n->icon = theme_icon(n->box, 0, C_OFF);
        n->text = theme_label(n->box, &font_tag_12, C_OFF, 0);
        lv_obj_set_width(n->text, M_BW - M_TEXT_X - 1);
        lv_label_set_long_mode(n->text, LV_LABEL_LONG_CLIP);
        show(n->box, 0);
    }
    for (int j = 0; j < M_JOINTS; j++) {
        s.joint[j] = theme_box(s.map, 0, 0, M_DIAMOND, M_DIAMOND, C_JOINT);
        lv_obj_clear_flag(s.joint[j], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_transform_pivot_x(s.joint[j], M_DIAMOND / 2, 0);
        lv_obj_set_style_transform_pivot_y(s.joint[j], M_DIAMOND / 2, 0);
        lv_obj_set_style_transform_rotation(s.joint[j], 450, 0);
    }
    /* the keys: A-D, and with BANK the BANK - / + halves above C / D (cards 4 and 5) */
    int w = (UI_W - 2 * UI_PAD - 3 * GRID_GAP) / 4, n = s.view == V_CHAIN_BANK ? 6 : 4;
    for (int i = 0; i < n; i++) {
        struct card *c = &s.cards[i];
        int col = i < 4 ? i : i - 2, small = half(i) || i >= 4;
        int y = i < 4 && small ? KEYS_Y + HALF_H + GRID_GAP : KEYS_Y;
        c->box = theme_box(root, UI_PAD + col * (w + GRID_GAP), y, w, small ? HALF_H : KEY_H, C_BG);
        if (i < 4)
            gesture_bind_hold(c->box, on_card, i, 0);
        else
            gesture_bind(c->box, on_card, i);
        lv_obj_set_style_radius(c->box, 3, 0);
        lv_obj_set_style_border_width(c->box, 2, 0);
        c->key = theme_label(c->box, small ? &font_letter_26 : &font_title_40, C_OFF, 0);
        lv_obj_set_pos(c->key, CARD_PAD, 0);
        lv_label_set_text_static(c->key, keys[i]);
        c->tag = theme_label(c->box, &font_tag_12, C_OFF, 1);
        lv_obj_align(c->tag, LV_ALIGN_TOP_RIGHT, -CARD_PAD, CARD_PAD);
        c->name = theme_label(c->box, &font_value_20, C_OFF, 0);
        lv_obj_set_width(c->name, w - 2 * CARD_PAD - 4);
        lv_label_set_long_mode(c->name, small ? LV_LABEL_LONG_DOT : LV_LABEL_LONG_WRAP);
    }
}

/* a row's end: 0 = none (the row is off, or row 2 goes on from it), 1 = a pill, 2 = a ring */
static int end_shown(int row, int out)
{
    const struct route_ends *e = &s.e[row];
    if (row >= s.rows)
        return 0;
    if (!out)
        return e->src == REND_PREV || e->src == REND_SPLIT ? 2 : 1;
    return e->dst == REND_NEXT ? 0 : e->dst == REND_MERGE ? 2 : 1;
}

/* the name on a row's own end (as the chain tab's) */
static const char *end_name(const struct preset_route *r, int row, int out)
{
    const struct route_ends *e = &s.e[row];
    if (!out)
        return e->src == REND_RTN ? "RTN" : e->src == REND_AUX ? "AUX" : "IN";
    if (e->dst == REND_SND)
        return "SND";
    if (!r->out[row].pan) {
        int pan = route_out_pan(r, row);
        if (pan == 0 || pan == 100)
            return pan ? "OUT R" : "OUT L";
    }
    return "OUT";
}

/* a row's end: its pill or its ring; returns the x its wire runs to */
static int end_place(const struct preset_route *r, int row, int out)
{
    int i = row * 2 + out, kind = end_shown(row, out), y = wire_y(row);
    lv_obj_t *o = s.end[i];
    show(o, kind != 0);
    if (!kind)
        return out ? M_X_R : M_X_L;
    if (s.end_kind[i] != kind) {
        s.end_kind[i] = (uint8_t)kind;
        lv_obj_set_style_radius(o, kind == 2 ? M_PORT / 2 : M_PILL_H / 2, 0);
    }
    if (kind == 2) {
        int x = out ? M_X_R : M_X_L;
        lv_obj_set_pos(o, x - M_PORT / 2, y - M_PORT / 2);
        lv_obj_set_size(o, M_PORT, M_PORT);
        theme_set_text(s.end_text[i], "");
        return x;
    }
    const char *text = end_name(r, row, out);
    int wide = text[3] != 0, w = wide ? UI_W - 2 - M_X_LR : text[1] == 'N' && !out ? 24 : 30;
    int x = out ? (wide ? M_X_LR : M_X_OUT) : 3;
    lv_obj_set_pos(o, x, y - M_PILL_H / 2);
    lv_obj_set_size(o, w, M_PILL_H);
    theme_set_text(s.end_text[i], text);
    lv_obj_center(s.end_text[i]);
    return out ? x : x + w;
}

static void wire_set(int i, const int (*pts)[2], int n)
{
    for (int k = 0; k < n; k++)
        s.pts[i][k] = (lv_point_precise_t){ pts[k][0], pts[k][1] };
    lv_line_set_points(s.wire[i], s.pts[i], (uint32_t)n);
    show(s.wire[i], 1);
}

/* the wires as the chain tab draws them: row 1 (on into row 2 in series), each other row from its input or its
   split, round the left, to its output or round the right to its merge */
static void refresh_wires(const struct preset_route *r)
{
    const struct route_ends *e = s.e;
    int series = e[1].src == REND_PREV, x_in[ROUTE_ROWS], x_out[ROUTE_ROWS];
    int pts[M_WIRE_PTS][2], n = 0;
#define P(x, y) (pts[n][0] = (x), pts[n][1] = (y), n++)
    for (int row = 0; row < ROUTE_ROWS; row++) {
        x_in[row] = end_place(r, row, 0);
        x_out[row] = end_place(r, row, 1);
    }
    P(x_in[0], wire_y(0));
    if (series) {
        P(M_X_R, wire_y(0));
        P(M_X_R, mid_y(0));
        P(M_X_L, mid_y(0));
        P(M_X_L, wire_y(1));
        P(x_out[1], wire_y(1));
    } else {
        P(x_out[0], wire_y(0));
    }
    wire_set(0, (const int (*)[2])pts, n);
    for (int row = 1; row < ROUTE_ROWS; row++) {
        if (row >= s.rows || (row == 1 && series)) {
            show(s.wire[row], 0);
            continue;
        }
        int js = row == 1 ? 0 : 2, jm = js + 1, y = wire_y(row), up = mid_y(row - 1), down = up;
        if (e[row].src == REND_SPLIT && e[row].dst == REND_MERGE && s.jx[jm] < s.jx[js])
            up -= 2, down += 2;
        n = 0;
        if (e[row].src == REND_SPLIT) {
            P(s.jx[js], wire_y(e[row].srow));
            P(s.jx[js], up);
            P(M_X_L, up);
            P(M_X_L, y);
        } else {
            P(x_in[row], y);
        }
        if (e[row].dst == REND_MERGE) {
            P(M_X_R, y);
            P(M_X_R, down);
            P(s.jx[jm], down);
            P(s.jx[jm], wire_y(e[row].drow));
        } else {
            P(x_out[row], y);
        }
        wire_set(row, (const int (*)[2])pts, n);
    }
#undef P
}

static void refresh_map(struct ui_ctx *ui)
{
    const struct preset *p = &ui->rig->preset;
    const struct preset_route *r = &p->route;
    struct route_ends *e = s.e;
    if (!route_ends(r, e))                  /* never: the rig keeps the routing playable */
        memset(e, 0, sizeof s.e);
    int rows = route_rows(r);
    if (rows != s.rows) {                   /* the cells' places and height */
        s.rows = rows;
        for (int c = 0; c < ROUTE_CELLS; c++) {
            lv_obj_set_y(s.cell[c].box, row_y(c / ROUTE_COLS));
            lv_obj_set_height(s.cell[c].box, cell_h());
        }
    }

    /* the diamonds; two in one gap stand side by side */
    const int jshown[M_JOINTS] = { e[1].src == REND_SPLIT, e[1].dst == REND_MERGE, e[2].src == REND_SPLIT,
                                   e[2].dst == REND_MERGE };
    const int jrow[M_JOINTS] = { e[1].srow, e[1].drow, e[2].srow, e[2].drow };
    const int jcol[M_JOINTS] = { e[1].scol, e[1].dcol, e[2].scol, e[2].dcol };
    for (int j = 0; j < M_JOINTS; j++)
        s.jx[j] = gap_x(jcol[j]);
    for (int a = 0; a < M_JOINTS; a++)
        for (int b = a + 1; b < M_JOINTS; b++)
            if (jshown[a] && jshown[b] && jrow[a] == jrow[b] && jcol[a] == jcol[b]) {
                s.jx[a] -= 5;
                s.jx[b] += 5;
            }
    refresh_wires(r);
    for (int j = 0; j < M_JOINTS; j++) {
        show(s.joint[j], jshown[j] && jrow[j] < s.rows);
        lv_obj_set_pos(s.joint[j], s.jx[j] - M_DIAMOND / 2, wire_y(jrow[j]) - M_DIAMOND / 2);
    }

    /* the blocks, lit in their colour while on; the empty cells are not drawn (the wire runs through) */
    for (int c = 0; c < ROUTE_CELLS; c++) {
        struct cell *n = &s.cell[c];
        int slot = c < s.rows * ROUTE_COLS ? route_slot_at(p, c) : -1;
        show(n->box, slot >= 0);
        if (slot < 0)
            continue;
        int on = p->slot[slot].on, menu = p->slot[slot].menu;
        uint32_t col = theme_menu_color(menu), fg = on ? col : C_OFF;
        theme_set_bg(n->box, on ? theme_menu_dim(menu) : C_BG);
        theme_set_border(n->box, on ? col : C_WIRE);
        theme_set_icon(n->icon, ui_menu_icon(menu, 15), fg);
        lv_obj_align(n->icon, LV_ALIGN_LEFT_MID, M_ICON_X - 2, 0);
        theme_set_text(n->text, ui_slot_tag(ui, slot));
        theme_set_color(n->text, fg);
        lv_obj_align(n->text, LV_ALIGN_LEFT_MID, M_TEXT_X - 2, 0);
    }
}

static void refresh_chain(struct ui_ctx *ui)
{
    refresh_map(ui);
    int act = rig_scene_active(ui->rig);
    for (int i = 0; i < 4; i++)
        scene_card(ui, i, act);
    if (s.view == V_CHAIN_BANK)
        for (int i = 4; i < 6; i++)
            bank_card(ui, i);
}

/* ---------------------------------------------------------------- the screen */

static void build(struct ui_ctx *ui, lv_obj_t *root)
{
    memset(&s, 0, sizeof s);
    s.root = root;
    s.view = ui->settings->scene_view;
    if (s.view)
        create_chain(root);
    else
        create_cards(root);
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    build(ui, root);
}

static void refresh(struct ui_ctx *ui)
{
    if (ui->settings->scene_view != s.view) {  /* the view changed (GLOBAL, the editor): built again */
        lv_obj_clean(s.root);
        build(ui, s.root);
    }
    top_bar_tabs(SCR_SCENE);
    if (s.view)
        refresh_chain(ui);
    else
        refresh_cards(ui);
}

/* knobs, MENU and EFX behave as on the preset tab; EXIT stays (this is home in scene mode) */
static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    if (ui_pressed(ev, BTN_CTRL)) {                 /* the footswitches and pedals */
        ui_go(SCR_CONTROL_MAP);
        return 1;
    }
    return screen_preset.input(ui, ev);
}

const struct screen screen_scene = { create, 0, refresh, input };
