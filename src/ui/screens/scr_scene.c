/*
 * Scenes (tab CENAS, waveod's; footswitch scene mode), in one of three views (GLOBAL › DISPLAY › SCENE SCREEN):
 *
 *   CARDS  the preset's number and name in the corner over A and B, BANK - and BANK + above C and D (what they do
 *          in scene mode: factory, the previous / next bank, on the BANK screen while BANK SELECT is WAIT), the
 *          chain's blocks as the home screen's strip of tiles on one line (lit while on: the scene playing), and the
 *          four scenes on the footswitches A-D, each with a mark per block of the chain, in its colour when on in
 *          that scene; the scene playing is lit.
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
 * Touch: tap a scene = recall it, hold it = edit it (the chain tab in that scene); tap BANK -/+ = step on that key;
 * the strip as on the home screen: tap a tile = edit that block, hold it = on/off.
 */
#include "model/route.h"
#include "model/settings.h"
#include "ui/footswitch.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/fs_keys.h"
#include "ui/widgets/home_card.h"
#include "ui/widgets/strip.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define MARK       6                        /* the cards' marks: a block each */
#define MARK_GAP   2
#define MARK_X     10
#define MARK_Y     (FS_KEYS_H - 9 - MARK)
#define C_MARK_OFF C_PICKED_BG

/* the chain view: the map, then the keys */
#define MAP_Y    (UI_TOPBAR_H + 4)
#define MAP_H    88                         /* three rows fill it, two sit in its middle */
#define KEYS_Y   (MAP_Y + MAP_H + 8)
#define KEY_H    (UI_H - 8 - KEYS_Y)
#define HALF_H   ((KEY_H - FS_ROW_GAP) / 2)  /* CHAIN + BANK: C / D and BANK - / + above them */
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
#define C_MAP_WIRE C_EDGE  

enum { V_CARDS, V_CHAIN, V_CHAIN_BANK };     /* settings.scene_view */

struct cell {
    lv_obj_t *box, *icon, *text;
};

static struct {
    int view;                               /* the view built: settings.scene_view */
    lv_obj_t *root;
    struct fs_card cards[6];                /* the chain views: scenes 1-4, BANK -, BANK + */
    /* the cards view */
    lv_obj_t *preset, *number, *pname;
    struct home_card hcard[6];              /* scenes 1-4, BANK -, BANK + */
    /* the chain view's map */
    int rows;                               /* the rows the cells are laid for (0: not yet) */
    struct route_ends e[ROUTE_ROWS];
    lv_obj_t *map;
    lv_obj_t *wire[ROUTE_ROWS];
    lv_point_precise_t pts[ROUTE_ROWS][M_WIRE_PTS];
    uint8_t npts[ROUTE_ROWS];               /* the points each wire was given (0: none yet) */
    lv_obj_t *end[2 * ROUTE_ROWS], *end_text[2 * ROUTE_ROWS];
    struct cell cell[ROUTE_CELLS];
    lv_obj_t *joint[M_JOINTS];
    int jx[M_JOINTS];
} s SDRAM_BSS;

static const char *const keys[4] = { "A", "B", "C", "D" };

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

static void bind(struct fs_card *c, int i)
{
    if (i < 4)
        gesture_bind_hold(c->box, on_card, i, c->track);
    else
        gesture_bind(c->box, on_card, i);
}

/* scene i's card in the chain views: lit while it plays, in the key's scene mode colour (else amber) */
static void scene_card(struct ui_ctx *ui, int i, int act)
{
    const struct rig *r = ui->rig;
    struct fs_card *c = &s.cards[i];
    char tag[24], name[24];
    int on = i == act, own = control_colour(r, i, CM_SCENE), named = r->preset.scenes.name[i][0] != 0;
    uint32_t tint = own ? theme_led_colour(own) : C_ACCENT;
    fs_card_paint(c, on ? (own ? fs_dim(tint) : C_ACCENT_BG) : C_SURFACE, on ? tint : 0, on ? tint : C_SECOND);
    if (named)
        lv_snprintf(name, sizeof name, "%s", r->preset.scenes.name[i]);
    else
        lv_snprintf(name, sizeof name, T(MSG_FSKEYS_SCENE), i + 1);
    if (on && named)
        lv_snprintf(tag, sizeof tag, T(MSG_FSKEYS_PLAYING_N), i + 1);
    else if (on)
        lv_snprintf(tag, sizeof tag, "%s", T(MSG_FSKEYS_PLAYING));
    else if (named)
        lv_snprintf(tag, sizeof tag, T(MSG_FSKEYS_SCENE), i + 1);
    else
        tag[0] = 0;
    fs_card_text(c, tag, on ? tint : C_SECOND, name, C_PRIMARY, 0, 0, 0);
}

/* BANK - / + (card 4 / 5): what the key does in scene mode, the bank, a preset or another function */
static void bank_card(struct ui_ctx *ui, int i)
{
    char text[40];
    const char *own = control_table(ui->rig, i, CM_SCENE, 0)->label[i];
    struct fs_what w = fs_key_text(ui, i, CM_SCENE, 0, text, sizeof text);
    if (own[0])
        lv_snprintf(text, sizeof text, "%s", own);
    fs_card_paint(&s.cards[i], C_SURFACE, 0, C_SECOND);
    fs_card_text(&s.cards[i], "", C_SECOND, text, w.kind == FSK_NOTHING && !own[0] ? C_QUIET : C_PRIMARY, 0, 0, 0);
}

/* the cards view: the preset in the corner, BANK - / + beside it and the four scenes as plates, the one playing
   whole amber */
#define CARD_TOP   (UI_TOPBAR_H + 4)
#define CARD_TOP_H 80
#define CARD_PRESET_W 224
#define CARD_GAP   8
#define CARD_BANK_W ((AVAIL_C - CARD_PRESET_W - 2 * CARD_GAP) / 2)
#define CARD_KEYS_Y (CARD_TOP + CARD_TOP_H + 8)
#define CARD_KEY_H (UI_H - 10 - CARD_KEYS_Y)
#define CARD_KEY_W ((AVAIL_C - 3 * CARD_GAP) / 4)
#define CARD_KEY_X(i) (UI_GUTTER + (i) * (CARD_KEY_W + CARD_GAP))
#define AVAIL_C    (UI_W - 2 * UI_GUTTER)

static void bind_card(struct home_card *c, int i)
{
    if (i < 4)
        gesture_bind_hold(c->box, on_card, i, 0);
    else
        gesture_bind(c->box, on_card, i);
}

static void create_cards(lv_obj_t *root)
{
    static const char *const tabs[6] = { "1", "2", "3", "4", "5", "6" };
    theme_face(root);
    s.preset = theme_frame(root, UI_GUTTER, CARD_TOP, CARD_PRESET_W, CARD_TOP_H, R_ROUND, C_OUTLINE);
    s.number = theme_label(s.preset, &font_stencil_30, C_ACCENT, 0);
    lv_obj_set_pos(s.number, 14, 10);
    s.pname = theme_label(s.preset, &font_body_16, C_PRIMARY, 0);
    theme_one_line(s.pname, CARD_PRESET_W - 28);
    lv_obj_set_pos(s.pname, 14, 44);

    for (int i = 4; i < 6; i++) {
        struct home_card *c = &s.hcard[i];
        int x = UI_GUTTER + CARD_PRESET_W + CARD_GAP + (i - 4) * (CARD_BANK_W + CARD_GAP);
        home_card_create(c, root, tabs[i], 0, x, CARD_TOP, CARD_BANK_W, CARD_TOP_H, &font_value_20);
        bind_card(c, i);
    }
    for (int i = 0; i < 4; i++) {
        struct home_card *c = &s.hcard[i];
        home_card_create(c, root, tabs[i], keys[i], CARD_KEY_X(i), CARD_KEYS_Y, CARD_KEY_W, CARD_KEY_H,
                         &font_value_26);
        bind_card(c, i);
    }
}

/* a scene's plate: its name, whole amber while it plays */
static void refresh_cards(struct ui_ctx *ui)
{
    const struct rig *r = ui->rig;
    char label[8], name[PRESET_NAME_LEN + 1];
    int act = rig_scene_active(r);
    preset_label(r->index, label);
    theme_set_text(s.number, label);
    lv_snprintf(name, sizeof name, "%s", r->preset.name[0] ? r->preset.name : T(MSG_SCREENS_EMPTY));
    theme_set_text(s.pname, name);
    theme_set_color(s.pname, r->preset.name[0] ? C_PRIMARY : C_QUIET);
    for (int i = 0; i < 4; i++) {
        int named = r->preset.scenes.name[i][0] != 0;
        if (named)
            lv_snprintf(name, sizeof name, "%s", r->preset.scenes.name[i]);
        else
            lv_snprintf(name, sizeof name, T(MSG_FSKEYS_SCENE), i + 1);
        home_card_set(&s.hcard[i], "", name, "", 0, i == act);
    }
    for (int i = 4; i < 6; i++)
        home_card_set(&s.hcard[i], "", ui_key_name(i), "", 0, 0);
}

/* ---------------------------------------------------------------- the chain view */

/* shown or hidden only when that changes: a refresh that changes nothing redraws nothing */
static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;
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

/* CHAIN + BANK: scenes 3 and 4 have half a key, under BANK - / + */
static int half(int i)
{
    return s.view == V_CHAIN_BANK && i >= 2 && i < 4;
}

static void create_chain(lv_obj_t *root)
{
    s.rows = 0;
    s.map = theme_box(root, 0, MAP_Y, UI_W, MAP_H, C_BG);
    for (int i = ROUTE_ROWS - 1; i >= 0; i--) {     /* row 1's wire over the others */
        s.wire[i] = lv_line_create(s.map);
        lv_obj_set_pos(s.wire[i], 0, 0);
        lv_obj_set_style_line_width(s.wire[i], 2, 0);
        lv_obj_set_style_line_color(s.wire[i], rgb(C_MAP_WIRE), 0);
        lv_obj_clear_flag(s.wire[i], LV_OBJ_FLAG_CLICKABLE);
    }
    for (int i = 0; i < 2 * ROUTE_ROWS; i++) {      /* a row's end: its name on a pill, or a ring on the wire (the
                                                       same radius makes both: a pill M_PILL_H high, a small circle) */
        s.end[i] = theme_box(s.map, 0, 0, M_PORT, M_PORT, C_BG);
        lv_obj_set_style_radius(s.end[i], R_TILE, 0);
        lv_obj_set_style_border_width(s.end[i], 2, 0);
        lv_obj_set_style_border_color(s.end[i], rgb(C_MAP_WIRE), 0);
        s.end_text[i] = theme_label(s.end[i], &font_label_14, C_SECOND, 0);
        lv_obj_center(s.end_text[i]);           /* once: LVGL keeps it there as the text and the pill change */
    }
    for (int c = 0; c < ROUTE_CELLS; c++) {
        struct cell *n = &s.cell[c];
        n->box = theme_box(s.map, M_X0 + c % ROUTE_COLS * M_PITCH, 0, M_BW, M_CH2, C_SUNK);
        lv_obj_set_style_radius(n->box, R_TILE, 0);
        n->icon = theme_icon(n->box, 0, C_QUIET);
        lv_obj_align(n->icon, LV_ALIGN_LEFT_MID, M_ICON_X, 0);     /* once: kept as the icon and height change */
        n->text = theme_label(n->box, &font_tag_15, C_QUIET, 0);
        lv_obj_set_width(n->text, M_BW - M_TEXT_X - 1);
        lv_label_set_long_mode(n->text, LV_LABEL_LONG_CLIP);
        lv_obj_align(n->text, LV_ALIGN_LEFT_MID, M_TEXT_X, 0);
        show(n->box, 0);
    }
    for (int j = 0; j < M_JOINTS; j++) {
        s.joint[j] = theme_box(s.map, 0, 0, M_DIAMOND, M_DIAMOND, C_SECOND);
        lv_obj_set_style_transform_pivot_x(s.joint[j], M_DIAMOND / 2, 0);
        lv_obj_set_style_transform_pivot_y(s.joint[j], M_DIAMOND / 2, 0);
        lv_obj_set_style_transform_rotation(s.joint[j], 450, 0);
    }
    /* the keys: A-D, and with BANK the BANK - / + halves above C / D (cards 4 and 5) */
    int n = s.view == V_CHAIN_BANK ? 6 : 4;
    for (int i = 0; i < n; i++) {
        struct fs_card *c = &s.cards[i];
        int x = FS_COL_X(i < 4 ? i : i - 2);
        if (i >= 4)
            fs_card_create(c, root, FS_BANK, 0, ui_key_name(i), x, KEYS_Y, FS_COL_W, HALF_H);
        else if (half(i))
            fs_card_create(c, root, FS_HALF, FS_TAG | FS_HOLD, keys[i], x, KEYS_Y + HALF_H + FS_ROW_GAP, FS_COL_W,
                           HALF_H);
        else
            fs_card_create(c, root, FS_KEY, FS_TAG | FS_HOLD, keys[i], x, KEYS_Y, FS_COL_W, KEY_H);
        bind(c, i);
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
    theme_set_bg(o, kind == 2 ? C_BG : C_SURFACE);
    theme_set_border(o, kind == 2 ? C_MAP_WIRE : C_SURFACE);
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
    return out ? x : x + w;
}

static void wire_set(int i, const int (*pts)[2], int n)
{
    int same = s.npts[i] == n;                  /* setting the points redraws the line: only when they change */
    for (int k = 0; k < n; k++) {
        same &= s.pts[i][k].x == pts[k][0] && s.pts[i][k].y == pts[k][1];
        s.pts[i][k] = (lv_point_precise_t){ pts[k][0], pts[k][1] };
    }
    if (!same) {
        s.npts[i] = (uint8_t)n;
        lv_line_set_points(s.wire[i], s.pts[i], (uint32_t)n);
    }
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
        uint32_t fg = on ? theme_menu_color(menu) : C_QUIET;
        theme_set_bg(n->box, on ? theme_menu_dim(menu) : C_SUNK);
        theme_set_icon(n->icon, ui_menu_icon(menu, 15), fg);
        theme_set_text(n->text, ui_slot_tag(ui, slot));
        theme_set_color(n->text, fg);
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
