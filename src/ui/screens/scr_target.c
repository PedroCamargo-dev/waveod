/*
 * Where a link goes (a link of the links screen, + NOVA LIGAÇÃO, or a link just made on the assign screen), laid
 * out with the system's own pieces: on top the destinations, the chain's blocks as the edit screen's strip (tag and
 * category bar) and then buttons for the scenes, the functions and, on a preset's table, Modulador (an ADSR's
 * trigger), then MIDI out (a pedal: blocks and MIDI; a modulator: blocks); below it the destination under the
 * cursor by name, then what of it as a grid of buttons like the top bar's (a block: on / off, or for a pedal on
 * when it moves / with the group, then its parameters; the scenes; the functions; MOD 1-4 with their type; a
 * control or program change): the cursor framed in white, what the link does now in amber. Picking one sets the
 * link at once, so it is heard; the row of cells at the bottom follows the knobs (a parameter: OFF / ON or heel /
 * toe; MIDI out: number, channel, when / curve, then the CC's OFF / ON values by touch) and K3 is when (a
 * footswitch: pressed, held, while down) or the curve (a pedal's or a MIDI CC's parameter or CC out).
 *
 * The functions start with NENHUMA (REMOVER): taking it removes the link, like MENU held. On the global table a
 * removal takes the link out of every mode it is in (a footswitch pair's looper off the pair everywhere).
 *
 * Controls: MENU turns = the cursor through every choice, MENU press = take it, MENU hold = remove the link;
 * knobs: a parameter's values / when or curve, MIDI out's number / channel / when or curve, else destination /
 * choice / when; EXIT or ‹ = back (a new link left without a choice is dropped).
 * Touch: tap a destination or a choice (= take it); drag the choices up / down = scroll; tap the when / curve cell =
 * the next one; drag a value sideways = turn it.
 */
#include "model/control.h"
#include "model/param_format.h"
#include "platform/sdram.h"
#include "ui/i18n.h"
#include "ui/images/icons.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/param_cell.h"
#include "ui/widgets/top_bar.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define STRIP_Y    UI_TOPBAR_H              /* the chain strip, as on the edit screen */
#define STRIP_H    36
#define STRIP_GAP  3
#define BAR_H      5
#define COL_MAX_W  64
#define SEP_GAP    5
#define TILES      4                        /* scenes, functions, modulator, MIDI */
#define TILE_W     28                       /* an icon; MIDI's, its name: MIDI_W */
#define MIDI_W     36
#define TILE_H     28
#define HEAD_Y     (STRIP_Y + STRIP_H)      /* the destination's name */
#define HEAD_H     30
#define FOOT_H     52
#define FOOT_Y     (UI_H - FOOT_H)
#define GRID_Y     (HEAD_Y + HEAD_H)        /* its choices */
#define GRID_H     (FOOT_Y - 4 - GRID_Y)
#define GRID_COLS  3
#define GRID_ROWS  3
#define GRID_N     (GRID_COLS * GRID_ROWS)
#define BTN_GAP    4
#define BTN_H      ((GRID_H - (GRID_ROWS - 1) * BTN_GAP) / GRID_ROWS)
#define TRACK_W    3
#define GRID_W     (UI_W - 2 * UI_PAD - TRACK_W - 6)
#define BTN_W      ((GRID_W - (GRID_COLS - 1) * BTN_GAP) / GRID_COLS)
#define MAX_ITEMS  48
#define DRAG_RANGE 200                      /* px for a value's whole range */
#define C_FRAME    0x2A2926                 /* the top bar's buttons */
#define C_ACTIVE   0x161514

enum { D_BLOCK, D_SCENE, D_FN, D_MOD, D_MIDI };
enum { M_NUMBER, M_CHANNEL, M_WHEN, M_OFF, M_ON, M_CELLS };    /* a MIDI out link's cells */

struct dest {
    uint8_t kind;
    int8_t slot;
};

struct item {
    uint8_t action, arg;
    int8_t k;                               /* a parameter (rig_param order) */
};

static struct {
    lv_obj_t *cols[PRESET_SLOTS], *col_text[PRESET_SLOTS], *col_bar[PRESET_SLOTS], *sep;
    lv_obj_t *tiles[TILES], *tile_icon[TILES], *tile_text[TILES];
    lv_obj_t *head_tag, *head_icon, *head_name, *head_lane;
    lv_obj_t *grid, *btn[GRID_N], *btn_text[GRID_N], *track, *thumb;
    int top;                                /* the first row of choices shown */
    struct param_cell cells[3];
    struct param_cell mcells[M_CELLS];
    lv_obj_t *hint;
    struct dest dests[PRESET_SLOTS + 4];
    int ndests, cur_dest;
    struct item items[MAX_ITEMS];
    int nitems, cur_item;
    int follow;                             /* the cursor moved: the next refresh scrolls the choices to it (a
                                               drag only scrolls: the cursor may leave the view) */
    int chosen;                             /* something was picked since the screen opened */
    float drag_from;
} s SDRAM_BSS;

static struct control *link(struct ui_ctx *ui)
{
    return &ui_ctl_table(ui)->c[ui->target_link];
}

static int pedal(struct ui_ctx *ui)
{
    return CK_IS_PEDAL(link(ui)->key);
}

/* a modulator: parameters of blocks only (the audio engine moves them, docs/modulators.md) */
static int modulator(struct ui_ctx *ui)
{
    return CK_IS_MOD(link(ui)->key);
}

/* a pedal or a MIDI CC: its links follow a position (heel / toe values, a curve) */
static int sweeps(struct ui_ctx *ui)
{
    return CK_SWEEPS(link(ui)->key);
}

static int midi_out(struct ui_ctx *ui)
{
    return link(ui)->action == CA_MIDI;
}

static int midi_pc(struct ui_ctx *ui)
{
    return midi_out(ui) && (link(ui)->flags & CF_PC);
}

static void edited(struct ui_ctx *ui)
{
    ui_ctl_edited(ui);
}

/* a link of an ALTERNATE footswitch (in every footswitch mode it is in), or of its second function: press links
   only (model/control.h) */
static int press_only(struct ui_ctx *ui)
{
    const struct control *l = link(ui);
    if (l->key >= CK_KEYS)
        return 0;
    if (l->flags & CF_ALT)
        return 1;
    for (int m = CM_PRESET; m <= CM_SCENE; m <<= 1)
        if ((l->modes & m) && !control_edit_alternate(ui->rig, ui_ctl_table(ui), l->key, m))
            return 0;
    return 1;
}

/* the when / curve column: a footswitch's press kinds, the curves of a pedal's or a MIDI CC's parameter or CC out;
   none for the toe switch, an ALTERNATE footswitch and the rest of a pedal's or a MIDI CC's links */
static int when_count(struct ui_ctx *ui)
{
    const struct control *l = link(ui);
    if (sweeps(ui))
        return l->action == CA_PARAM || (midi_out(ui) && !midi_pc(ui)) ? CC_COUNT : 0;
    return l->key == CK_TOE || press_only(ui) ? 0 : 3;
}

static int when_value(struct ui_ctx *ui)
{
    return sweeps(ui) ? link(ui)->curve : link(ui)->when;
}

static const char *when_name(struct ui_ctx *ui, int i)
{
    static const uint16_t whens[3] = { MSG_COMMON_WHEN_PRESS, MSG_COMMON_WHEN_HOLD, MSG_TARGET_WHEN_DOWN };
    static const uint16_t curves[CC_COUNT] = { MSG_SHARED_CURVE_LINEAR, MSG_SHARED_CURVE_SLOW, MSG_SHARED_CURVE_FAST };
    return T(sweeps(ui) ? curves[i % CC_COUNT] : whens[i % 3]);
}

/* ---------------------------------------------------------------- the choices */

static void build_dests(struct ui_ctx *ui)
{
    const struct preset *p = &ui->rig->preset;
    s.ndests = 0;
    for (int pos = 0; pos < p->count && !ui->ctl_global; pos++)     /* the global table: no blocks */
        if (rig_slot_used(ui->rig, p->order[pos]))
            s.dests[s.ndests++] = (struct dest){ D_BLOCK, (int8_t)p->order[pos] };
    if (modulator(ui))
        return;
    if (!pedal(ui)) {
        s.dests[s.ndests++] = (struct dest){ D_SCENE, -1 };
        s.dests[s.ndests++] = (struct dest){ D_FN, -1 };
        if (!ui->ctl_global)                        /* an ADSR's trigger: the preset's table only */
            s.dests[s.ndests++] = (struct dest){ D_MOD, -1 };
    }
    s.dests[s.ndests++] = (struct dest){ D_MIDI, -1 };
}

static void add_item(int action, int arg, int k)
{
    if (s.nitems < MAX_ITEMS)
        s.items[s.nitems++] = (struct item){ (uint8_t)action, (uint8_t)arg, (int8_t)k };
}

static void build_items(struct ui_ctx *ui)
{
    s.nitems = 0;
    if (s.cur_dest < 0 || s.cur_dest >= s.ndests)
        return;
    const struct dest *d = &s.dests[s.cur_dest];
    if (d->kind == D_SCENE) {
        for (int n = 0; n < SCENE_COUNT; n++)
            add_item(CA_SCENE, n, -1);
        add_item(CA_SCENE, SCENE_NEXT, -1);
        add_item(CA_SCENE, SCENE_PREV, -1);
    } else if (d->kind == D_FN) {
        add_item(CA_NONE, 0, -1);                       /* NENHUMA (REMOVER): the link goes */
        for (int i = 0; i < ui_function_count; i++)
            add_item(CA_FN, ui_functions[i], -1);
    } else if (d->kind == D_MOD) {
        for (int n = 0; n < MOD_COUNT; n++)
            add_item(CA_MOD, n, -1);                    /* triggers MOD n (an ADSR) */
    } else if (d->kind == D_MIDI) {
        add_item(CA_MIDI, 0, -1);                       /* control change */
        if (!pedal(ui))
            add_item(CA_MIDI, 1, -1);                   /* program change */
    } else {
        int key = link(ui)->key;
        if (modulator(ui)) {
            /* parameters only */
        } else if (pedal(ui)) {
            add_item(CA_BLOCK, 1, -1);                  /* on when it moves */
            if (key != CK_EXP2)
                add_item(CA_BLOCK, 0, -1);              /* with the group */
        } else {
            add_item(CA_BLOCK, 0, -1);
            add_item(CA_BLOCK, 1, -1);
        }
        for (int k = 0; k < rig_param_count(ui->rig, d->slot); k++) {
            struct rig_param p;
            if (rig_param(ui->rig, d->slot, k, &p) == 0 && p.def.idx < PRESET_KNOBS)
                add_item(CA_PARAM, 0, k);
        }
    }
}

/* the destination and choice the link has now, -1 when not among them */
static int applied_dest(struct ui_ctx *ui)
{
    const struct control *l = link(ui);
    for (int i = 0; i < s.ndests; i++) {
        const struct dest *d = &s.dests[i];
        if ((d->kind == D_BLOCK && (l->action == CA_BLOCK || l->action == CA_PARAM) && l->slot == d->slot) ||
            (d->kind == D_SCENE && l->action == CA_SCENE) || (d->kind == D_FN && l->action == CA_FN) ||
            (d->kind == D_MOD && l->action == CA_MOD) || (d->kind == D_MIDI && l->action == CA_MIDI))
            return i;
    }
    return -1;
}

static int is_applied(struct ui_ctx *ui, const struct item *it)
{
    const struct control *l = link(ui);
    if (it->action == CA_NONE || applied_dest(ui) != s.cur_dest || it->action != l->action)
        return 0;
    if (it->action == CA_PARAM) {
        struct rig_param p;
        return control_param_index(ui->rig, l, &p) == it->k;
    }
    if (it->action == CA_MIDI)
        return it->arg == ((l->flags & CF_PC) != 0);
    return it->arg == l->arg;
}

static int applied_item(struct ui_ctx *ui)
{
    for (int i = 0; i < s.nitems; i++)
        if (is_applied(ui, &s.items[i]))
            return i;
    return -1;
}

static void set_dest(struct ui_ctx *ui, int i)
{
    s.cur_dest = i < 0 ? 0 : i >= s.ndests ? s.ndests - 1 : i;
    build_items(ui);
    int a = applied_item(ui);
    s.cur_item = a >= 0 ? a : 0;
    s.top = 0;
    s.follow = 1;
    ui->rev++;
}

/* the link out (NENHUMA (REMOVER), MENU held), then back: on the global table out of every mode it is in (a
   footswitch's function off the key everywhere), on a preset out of this one only */
static void remove_here(struct ui_ctx *ui)
{
    struct preset_controls *c = ui_ctl_table(ui);
    struct control was = c->c[ui->target_link];
    int key = was.key, modes = 0;
    if (ui->target_new && !s.chosen) {              /* a new link that never went anywhere: dropped on the way out */
        ui_back();
        return;
    }
    if (ui->ctl_global) {
        modes = preset_control_remove_alike(c, ui->target_link);
    } else {                                        /* a preset: it stays out, not the global links back */
        preset_control_remove(c, ui->target_link);
        if (was.action != CA_NOTHING)
            control_keep_out(ui->rig, key, was.modes, was.when == CW_HOLD, (was.flags & CF_ALT) != 0);
        ui_ctl_peek_done(ui);                       /* a copy made to come here stays, with this link out */
    }
    int several = key < CK_TOE && (modes & (modes - 1));          /* more than one mode bit */
    ui->target_new = 0;
    ui_toast(T(several ? MSG_CTL_REMOVED_ALL_MODES : MSG_COMMON_LINK_REMOVED));
    edited(ui);
    ui_back();
}

/* link l about to act on another kind of press: on a preset, when that takes it into a group that plays the
   global table's links (long press <-> press / while held), those are copied in first, so the key keeps doing
   them. 0 = no room (leave it as it is). */
static int join_group(struct ui_ctx *ui, const struct control *l, int when)
{
    int hold = when == CW_HOLD;
    if (ui->ctl_global || CK_PRESS_ONLY(l->key) || (l->when == CW_HOLD) == hold)
        return 1;
    return control_own_group(ui->rig, l->key, l->modes, hold, (l->flags & CF_ALT) != 0) == 0;
}

/* the link now triggers modulator `mod`: a footswitch holds its gate while down; an OFF modulator becomes an ADSR,
   another type is told (the trigger does nothing until it is an ADSR) */
static void trigger(struct ui_ctx *ui, struct control *l, int mod)
{
    if (l->key < CK_KEYS && !press_only(ui) && join_group(ui, l, CW_MOMENT))
        l->when = CW_MOMENT;
    struct preset_mod *m = &ui->rig->preset.mods.m[mod % MOD_COUNT];
    char text[64];
    if (m->type == MOD_ADSR)
        return;
    if (m->type == MOD_OFF) {
        preset_mod_default(m, MOD_ADSR);
        m->type = MOD_ADSR;
        lv_snprintf(text, sizeof text, T(MSG_TARGET_MOD_MADE_ADSR), mod + 1);
    } else {
        lv_snprintf(text, sizeof text, T(MSG_TARGET_MOD_NOT_ADSR), mod + 1);
    }
    ui_toast(text);
}

/* the link takes the choice under the cursor */
static void take(struct ui_ctx *ui)
{
    if (s.cur_item < 0 || s.cur_item >= s.nitems)
        return;
    const struct item *it = &s.items[s.cur_item];
    if (it->action == CA_NONE) {
        remove_here(ui);
        return;
    }
    struct control *l = link(ui);
    s.chosen = 1;
    if (is_applied(ui, it)) {                       /* again: keeps its values */
        ui->rev++;
        return;
    }
    int slot = s.dests[s.cur_dest].slot;
    if (it->action == CA_PARAM) {
        l->slot = (int8_t)slot;
        control_set_param(ui->rig, l, it->k);
    } else if (it->action == CA_MIDI) {
        control_set_midi(l, it->arg);
    } else {
        l->action = it->action;
        l->slot = (int8_t)(it->action == CA_BLOCK ? slot : -1);
        l->arg = it->arg;
        l->flags &= CF_ALT;                 /* still the key's second function's when it was */
        if (it->action == CA_MOD)
            trigger(ui, l, it->arg);
    }
    if (when_count(ui) && when_value(ui) >= when_count(ui)) {
        l->when = CW_PRESS;
        l->curve = CC_LINEAR;
    }
    edited(ui);
}

/* the cursor over every choice, destination after destination */
static void step_cursor(struct ui_ctx *ui, int d)
{
    while (d) {
        int dir = d > 0 ? 1 : -1;
        int i = s.cur_item + dir;
        if (i >= 0 && i < s.nitems) {
            s.cur_item = i;
        } else {
            int next = s.cur_dest + dir;
            if (next < 0 || next >= s.ndests)
                break;
            s.cur_dest = next;
            build_items(ui);
            s.cur_item = dir > 0 ? 0 : s.nitems - 1;
            s.top = s.cur_item / GRID_COLS;
        }
        d -= dir;
    }
    s.follow = 1;
    ui->rev++;
}

static void set_when(struct ui_ctx *ui, int v)
{
    int n = when_count(ui);
    if (!n)
        return;
    v = (v % n + n) % n;
    if (sweeps(ui)) {
        link(ui)->curve = (uint8_t)v;
    } else if (!join_group(ui, link(ui), v)) {
        ui_toast(T(MSG_COMMON_TABLE_FULL));
        return;
    } else {
        link(ui)->when = (uint8_t)v;
    }
    edited(ui);
}

static int midi_field(struct ui_ctx *ui, int field)
{
    const struct control *l = link(ui);
    return field == M_NUMBER ? l->arg : field == M_CHANNEL ? l->slot & 15 :
           (int)((field == M_OFF ? l->off : l->on) + 0.5f);
}

/* a MIDI out link's number, channel, OFF / ON value */
static void set_midi(struct ui_ctx *ui, int field, int v)
{
    struct control *l = link(ui);
    int max = field == M_CHANNEL ? 15 : 127;
    v = v < 0 ? 0 : v > max ? max : v;
    if (field == M_WHEN || v == midi_field(ui, field))
        return;
    if (field == M_NUMBER)
        l->arg = (uint8_t)v;
    else if (field == M_CHANNEL)
        l->slot = (int8_t)v;
    else if (field == M_OFF)
        l->off = (float)v;
    else
        l->on = (float)v;
    edited(ui);
}

static void set_value(struct ui_ctx *ui, int which, float v)
{
    struct rig_param p;
    struct control *l = link(ui);
    if (control_param_index(ui->rig, l, &p) < 0)
        return;
    float step = p.def.step > 0 ? p.def.step : 1.0f;
    v = p.def.min + (float)(int)((v - p.def.min) / step + (v >= p.def.min ? 0.5f : -0.5f)) * step;
    v = v < p.def.min ? p.def.min : v > p.def.max ? p.def.max : v;
    float *to = which ? &l->on : &l->off;
    if (*to != v) {
        *to = v;
        edited(ui);
    }
}

static void step_value(struct ui_ctx *ui, int which, int d)
{
    struct rig_param p;
    struct control *l = link(ui);
    if (control_param_index(ui->rig, l, &p) < 0)
        return;
    set_value(ui, which, (which ? l->on : l->off) + (float)d * (p.def.step > 0 ? p.def.step : 1.0f));
}

static int valid(struct ui_ctx *ui)
{
    return ui->target_link >= 0 && ui->target_link < ui_ctl_table(ui)->count;
}

/* leaving by any way: a new link without a choice goes */
static void leave(struct ui_ctx *ui)
{
    int dropped = ui->target_new && !s.chosen && valid(ui);
    if (dropped) {
        preset_control_remove(ui_ctl_table(ui), ui->target_link);
        ui_changed();
    }
    ui->target_new = 0;
    ui_ctl_peek_end(ui, dropped);           /* a group copied only to come here, nothing changed: as it was */
}

/* the link went (another preset loaded): back */
static void tick(struct ui_ctx *ui)
{
    if (!valid(ui)) {
        ui->target_new = 0;
        ui_back();
    }
}


/* ---------------------------------------------------------------- touch */

static int block_count(void)
{
    int n = 0;
    while (n < s.ndests && s.dests[n].kind == D_BLOCK)
        n++;
    return n;
}

/* a block of the strip (tag = its place), or one of the other destinations (PRESET_SLOTS + n) */
static void on_col(struct ui_ctx *ui, const struct gesture *g)
{
    int i = g->tag < PRESET_SLOTS ? g->tag : block_count() + g->tag - PRESET_SLOTS;
    if (g->kind == GESTURE_TAP && i < s.ndests)
        set_dest(ui, i);
}

/* the choices: tap = take it, drag up / down = scroll a row every BTN_H */
static void on_grid(struct ui_ctx *ui, const struct gesture *g)
{
    static int base;
    int rows = (s.nitems + GRID_COLS - 1) / GRID_COLS;
    if (g->kind == GESTURE_DRAG && g->vertical) {
        if (g->first)
            base = s.top;
        int t = base - g->dy / (BTN_H + BTN_GAP);
        t = t > rows - GRID_ROWS ? rows - GRID_ROWS : t;
        s.top = t < 0 ? 0 : t;
        ui->rev++;
        return;
    }
    if (g->kind != GESTURE_TAP)
        return;
    int c = (g->x - UI_PAD) / (BTN_W + BTN_GAP), r = (g->y - GRID_Y) / (BTN_H + BTN_GAP);
    if (c < 0 || c >= GRID_COLS || r < 0 || r >= GRID_ROWS)
        return;
    int i = (s.top + r) * GRID_COLS + c;
    if (i < s.nitems) {
        s.cur_item = i;
        take(ui);
    }
}

/* a parameter's OFF / ON dragged sideways: its range over DRAG_RANGE px; when / curve (cell 2): tap = the next
   one, drag = a step every 40 px */
static void on_cell(struct ui_ctx *ui, const struct gesture *g)
{
    static int from;
    struct rig_param p;
    struct control *l = link(ui);
    if (g->tag == 2) {
        if (g->kind == GESTURE_TAP) {
            set_when(ui, when_value(ui) + 1);
        } else if (g->kind == GESTURE_DRAG && !g->vertical) {
            if (g->first)
                from = when_value(ui);
            if (when_value(ui) != from + g->dx / 40)
                set_when(ui, from + g->dx / 40);
        }
        return;
    }
    if (g->kind != GESTURE_DRAG || g->vertical || control_param_index(ui->rig, l, &p) < 0)
        return;
    if (g->first)
        s.drag_from = g->tag ? l->on : l->off;
    set_value(ui, g->tag, s.drag_from + (float)g->dx * (p.def.max - p.def.min) / DRAG_RANGE);
}

/* a MIDI out cell dragged sideways: its value over DRAG_RANGE px (when / curve: a step every 40 px) */
static void on_mcell(struct ui_ctx *ui, const struct gesture *g)
{
    static int from;
    if (!midi_out(ui) || g->kind != GESTURE_DRAG || g->vertical)
        return;
    if (g->tag == M_WHEN) {
        if (g->first)
            from = when_value(ui);
        if (when_value(ui) != from + g->dx / 40)
            set_when(ui, from + g->dx / 40);
        return;
    }
    int max = g->tag == M_CHANNEL ? 15 : 127;
    if (g->first)
        from = midi_field(ui, g->tag);
    set_midi(ui, g->tag, from + g->dx * (max + 1) / DRAG_RANGE);
}

/* ---------------------------------------------------------------- drawing */

/* a button like the top bar's and its popups': 1 px frame; the cursor and what is picked get 2 px (see style) */
static lv_obj_t *button(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *o = theme_box(parent, x, y, w, h, C_BG);
    lv_obj_set_style_radius(o, 4, 0);
    lv_obj_set_style_border_width(o, 1, 0);
    lv_obj_set_style_border_color(o, rgb(C_FRAME), 0);
    return o;
}

/* cursor = white frame, picked = amber frame on the active fill, else the plain frame */
static void style(lv_obj_t *o, int cursor, int picked)
{
    theme_set_border(o, cursor ? C_TEXT : picked ? C_ACCENT : C_FRAME);
    lv_obj_set_style_border_width(o, cursor || picked ? 2 : 1, 0);
    theme_set_bg(o, picked ? C_ACTIVE : C_BG);
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    for (int i = 0; i < PRESET_SLOTS; i++) {       /* the chain, as on the edit screen */
        s.cols[i] = theme_box(root, 0, STRIP_Y, 10, STRIP_H, C_BG);
        lv_obj_set_style_bg_opa(s.cols[i], LV_OPA_TRANSP, 0);
        s.col_text[i] = theme_label(s.cols[i], &font_tag_12, C_OFF, 1);
        lv_obj_align(s.col_text[i], LV_ALIGN_TOP_MID, 0, 4);
        s.col_bar[i] = theme_box(s.cols[i], 0, STRIP_H - 9 - BAR_H, 10, BAR_H, C_BORDER_OFF);
        lv_obj_set_style_outline_color(s.col_bar[i], rgb(C_TEXT), 0);
        lv_obj_set_style_outline_pad(s.col_bar[i], 1, 0);
        gesture_bind(s.cols[i], on_col, i);
    }
    s.sep = theme_box(root, 0, STRIP_Y + 6, 1, TILE_H - 8, C_BORDER_OFF);
    for (int i = 0; i < TILES; i++) {               /* scenes, functions, modulator, MIDI */
        s.tiles[i] = button(root, 0, STRIP_Y + 2, TILE_W, TILE_H);
        s.tile_icon[i] = theme_icon(s.tiles[i], 0, C_LABEL);
        lv_obj_center(s.tile_icon[i]);
        s.tile_text[i] = theme_label(s.tiles[i], &font_tag_12, C_LABEL, 1);
        lv_label_set_text(s.tile_text[i], "MIDI");
        lv_obj_center(s.tile_text[i]);
        gesture_bind(s.tiles[i], on_col, PRESET_SLOTS + i);
    }

    theme_box(root, 0, HEAD_Y, UI_W, 1, C_LINE);
    s.head_tag = theme_label(root, &font_tag_12, C_LABEL, 1);
    s.head_icon = theme_icon(root, 0, C_TEXT);
    s.head_name = theme_label(root, &font_value_20, C_TEXT, 0);
    lv_label_set_long_mode(s.head_name, LV_LABEL_LONG_DOT);
    s.head_lane = theme_label(root, &font_tag_12, C_LABEL, 1);
    lv_obj_align(s.head_lane, LV_ALIGN_TOP_RIGHT, -UI_PAD, HEAD_Y + (HEAD_H - 14) / 2);

    s.grid = theme_box(root, UI_PAD, GRID_Y, GRID_W, GRID_H, C_BG);
    gesture_bind(s.grid, on_grid, 0);
    for (int i = 0; i < GRID_N; i++) {
        int c = i % GRID_COLS, r = i / GRID_COLS;
        s.btn[i] = button(s.grid, c * (BTN_W + BTN_GAP), r * (BTN_H + BTN_GAP), BTN_W, BTN_H);
        s.btn_text[i] = theme_label(s.btn[i], &font_body_14, C_LABEL, 0);
        lv_obj_set_width(s.btn_text[i], BTN_W - 14);
        lv_label_set_long_mode(s.btn_text[i], LV_LABEL_LONG_DOT);
        lv_obj_align(s.btn_text[i], LV_ALIGN_LEFT_MID, 7, 0);
    }
    s.track = theme_box(root, UI_W - UI_PAD - TRACK_W, GRID_Y, TRACK_W, GRID_H, C_TRACK);
    s.thumb = theme_box(s.track, 0, 0, TRACK_W, 10, C_DIM);

    theme_box(root, 0, FOOT_Y, UI_W, 1, C_LINE);
    for (int i = 0; i < 3; i++) {
        param_cell_create(&s.cells[i], root, i * UI_W / 3, FOOT_Y + 1, UI_W / 3, FOOT_H - 1, &font_value_20, i > 0);
        gesture_bind(s.cells[i].box, on_cell, i);
    }
    for (int i = 0; i < M_CELLS; i++) {
        param_cell_create(&s.mcells[i], root, i * UI_W / M_CELLS, FOOT_Y + 1, UI_W / M_CELLS, FOOT_H - 1,
                          &font_value_20, i > 0);
        lv_obj_set_width(s.mcells[i].label, UI_W / M_CELLS - 2 * 14);    /* no source tag: the whole width */
        gesture_bind(s.mcells[i].box, on_mcell, i);
    }
    s.hint = theme_label(root, &font_body_14, C_LABEL, 0);
    lv_label_set_long_mode(s.hint, LV_LABEL_LONG_WRAP);                 /* two lines at most */
    lv_obj_set_pos(s.hint, UI_PAD, FOOT_Y + (FOOT_H - 18) / 2);
}

static void enter(struct ui_ctx *ui)
{
    s.chosen = 0;
    build_dests(ui);
    int a = ui->target_new ? -1 : applied_dest(ui);     /* a new link starts at the first block */
    s.cur_dest = a >= 0 ? a : 0;
    build_items(ui);
    a = applied_item(ui);
    s.cur_item = a >= 0 ? a : 0;
    s.top = s.cur_item / GRID_COLS - 1;
    s.follow = 1;
}

static void item_text(struct ui_ctx *ui, const struct item *it, char *out, unsigned size)
{
    char name[24] = "?";
    if (it->action == CA_PARAM) {
        struct rig_param p;
        if (rig_param(ui->rig, s.dests[s.cur_dest].slot, it->k, &p) == 0)
            ui_param_label(&p, name, sizeof name);
        lv_snprintf(out, size, "%s", name);
    } else if (it->action == CA_BLOCK) {
        lv_snprintf(out, size, "%s", T(pedal(ui) ? (it->arg ? MSG_CTL_ON_MOVE : MSG_CTL_WITH_GROUP) :
                                        it->arg ? MSG_TARGET_BLOCK_OFF : MSG_TARGET_BLOCK_ON));
    } else if (it->action == CA_SCENE) {
        if (it->arg < SCENE_COUNT) {
            rig_scene_name(ui->rig, it->arg, name);
            lv_snprintf(out, size, "%d \xC2\xB7 %s", it->arg + 1, name);
        } else {
            lv_snprintf(out, size, "%s", T(it->arg == SCENE_NEXT ? MSG_SHARED_SCENE_NEXT : MSG_SHARED_SCENE_PREV));
        }
    } else if (it->action == CA_MIDI) {
        lv_snprintf(out, size, "%s", T(it->arg ? MSG_TARGET_SEND_PC : MSG_TARGET_SEND_CC));
    } else if (it->action == CA_MOD) {
        static const uint16_t types[MOD_TYPES] = { MSG_MOD_SHORT_OFF, MSG_MOD_SHORT_LFO, MSG_MOD_SHORT_ENV,
                                                   MSG_MOD_SHORT_SEQ, MSG_MOD_SHORT_ADSR };
        lv_snprintf(out, size, "MOD %d \xC2\xB7 %s", it->arg + 1,
                    T(types[ui->rig->preset.mods.m[it->arg % MOD_COUNT].type % MOD_TYPES]));
    } else if (it->action == CA_NONE) {
        lv_snprintf(out, size, "%s", T(MSG_TARGET_REMOVE));
    } else {
        lv_snprintf(out, size, "%s", assign_fn_name(it->arg));
    }
}

static void show(lv_obj_t *o, int on)
{
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static const lv_image_dsc_t *dest_icon(int kind)
{
    return kind == D_SCENE ? &icon_tab_scene : kind == D_FN ? &icon_tab_stomp : kind == D_MOD ? &icon_resample :
           &icon_next_16;
}

static int tile_w(int kind)
{
    return kind == D_MIDI ? MIDI_W : TILE_W;
}

static const char *dest_name(int kind)
{
    return kind == D_SCENE ? T(MSG_TARGET_DEST_SCENES) : kind == D_FN ? T(MSG_TARGET_DEST_FUNCTIONS) :
           kind == D_MOD ? T(MSG_TARGET_DEST_MOD) : "MIDI";
}

/* the destinations: the chain's blocks (tag + category bar, as on the edit screen; the cursor's bar framed in
   white, the block the link goes to now named in amber), then the other destinations as buttons */
static void refresh_strip(struct ui_ctx *ui)
{
    const struct preset *p = &ui->rig->preset;
    int nb = block_count(), nt = s.ndests - nb;
    int applied = ui->target_new && !s.chosen ? -1 : applied_dest(ui);     /* a new link goes nowhere yet */
    int tiles_w = 0;
    for (int i = nb; i < s.ndests; i++)
        tiles_w += tile_w(s.dests[i].kind) + (i > nb ? STRIP_GAP : 0);
    int strip_w = UI_W - 2 * UI_PAD - (nt && nb ? tiles_w + 2 * SEP_GAP + 1 : tiles_w);
    int w = nb ? (strip_w - (nb - 1) * STRIP_GAP) / nb : 0;
    if (w > COL_MAX_W)
        w = COL_MAX_W;
    for (int i = 0; i < PRESET_SLOTS; i++) {
        show(s.cols[i], i < nb);
        if (i >= nb)
            continue;
        int sl = s.dests[i].slot, cur = i == s.cur_dest, on = p->slot[sl].on;
        lv_obj_set_pos(s.cols[i], UI_PAD + i * (w + STRIP_GAP), STRIP_Y);
        lv_obj_set_width(s.cols[i], w);
        lv_obj_set_width(s.col_bar[i], w);
        theme_set_text(s.col_text[i], ui_slot_tag(ui, sl));
        lv_obj_set_style_text_letter_space(s.col_text[i], w < 26 ? 0 : 1, 0);
        theme_set_color(s.col_text[i], cur ? C_TEXT : i == applied ? C_ACCENT : on ? C_LABEL : C_DIM);
        lv_obj_align(s.col_text[i], LV_ALIGN_TOP_MID, 0, 4);
        theme_set_bg(s.col_bar[i], on ? theme_menu_color(p->slot[sl].menu) : C_BORDER_OFF);
        lv_obj_set_style_outline_width(s.col_bar[i], cur ? 2 : 0, 0);
    }
    int x = UI_PAD + (nb ? nb * (w + STRIP_GAP) - STRIP_GAP : 0);
    show(s.sep, nb && nt);
    if (nb && nt) {
        lv_obj_set_x(s.sep, x + SEP_GAP);
        x += 2 * SEP_GAP + 1;
    }
    for (int i = 0; i < TILES; i++) {
        int k = nb + i;
        show(s.tiles[i], i < nt);
        if (i >= nt)
            continue;
        int kind = s.dests[k].kind, midi = kind == D_MIDI;
        uint32_t c = k == s.cur_dest || k == applied ? C_TEXT : C_LABEL;
        lv_obj_set_x(s.tiles[i], x);
        lv_obj_set_width(s.tiles[i], tile_w(kind));
        x += tile_w(kind) + STRIP_GAP;
        style(s.tiles[i], k == s.cur_dest, k == applied);
        show(s.tile_icon[i], !midi);
        show(s.tile_text[i], midi);
        if (midi)
            theme_set_color(s.tile_text[i], c);
        else
            theme_set_icon(s.tile_icon[i], dest_icon(kind), c);
    }
}

/* the destination under the cursor, named: a block's tag, name and place in the chain, else its icon and name */
static void refresh_head(struct ui_ctx *ui)
{
    if (!s.ndests)
        return;
    const struct dest *d = &s.dests[s.cur_dest];
    const struct preset *p = &ui->rig->preset;
    int y = HEAD_Y + 1 + (HEAD_H - 1) / 2;
    char name[32], lane[32] = "";
    int x = UI_PAD;
    if (d->kind == D_BLOCK) {
        show(s.head_icon, 0);
        show(s.head_tag, 1);
        theme_set_text(s.head_tag, ui_slot_tag(ui, d->slot));
        theme_set_color(s.head_tag, theme_menu_color(p->slot[d->slot].menu));
        lv_obj_set_pos(s.head_tag, x, y - 7);
        lv_obj_update_layout(s.head_tag);
        x += lv_obj_get_width(s.head_tag) + 8;
        ui_slot_name(ui, d->slot, name, sizeof name);
        for (int pos = 0; pos < p->count; pos++)
            if (p->order[pos] == d->slot)
                ui_lane_name(ui, pos, lane, sizeof lane);
    } else {
        show(s.head_tag, 0);
        show(s.head_icon, d->kind != D_MIDI);
        if (d->kind != D_MIDI) {
            theme_set_icon(s.head_icon, dest_icon(d->kind), C_TEXT);
            lv_obj_update_layout(s.head_icon);
            lv_obj_set_pos(s.head_icon, x, y - lv_obj_get_height(s.head_icon) / 2 + 1);
            x += 24;
        }
        lv_snprintf(name, sizeof name, "%s", dest_name(d->kind));
    }
    theme_set_text(s.head_lane, lane);
    lv_obj_update_layout(s.head_lane);
    theme_set_text(s.head_name, name);
    lv_obj_set_pos(s.head_name, x, y - 12);
    lv_obj_set_width(s.head_name, UI_W - UI_PAD - x - (lane[0] ? lv_obj_get_width(s.head_lane) + 12 : 0));
}

/* the choices of that destination: the cursor framed in white, what the link does now in amber */
static void refresh_grid(struct ui_ctx *ui)
{
    int rows = (s.nitems + GRID_COLS - 1) / GRID_COLS, row = s.cur_item / GRID_COLS;
    if (s.follow && row < s.top)
        s.top = row;
    if (s.follow && row > s.top + GRID_ROWS - 1)
        s.top = row - GRID_ROWS + 1;
    if (s.top > rows - GRID_ROWS)
        s.top = rows - GRID_ROWS;
    if (s.top < 0)
        s.top = 0;
    s.follow = 0;
    for (int i = 0; i < GRID_N; i++) {
        int k = s.top * GRID_COLS + i;
        show(s.btn[i], k < s.nitems);
        if (k >= s.nitems)
            continue;
        char text[32];
        item_text(ui, &s.items[k], text, sizeof text);
        theme_set_text(s.btn_text[i], text);
        int on = !(ui->target_new && !s.chosen) && is_applied(ui, &s.items[k]), cur = k == s.cur_item;
        style(s.btn[i], cur, on);
        theme_set_color(s.btn_text[i], cur || on ? C_TEXT : C_LABEL);
    }
    show(s.track, rows > GRID_ROWS);
    if (rows > GRID_ROWS) {
        int h = GRID_H * GRID_ROWS / rows;
        lv_obj_set_height(s.thumb, h);
        lv_obj_set_y(s.thumb, (GRID_H - h) * s.top / (rows - GRID_ROWS));
    }
}

/* the heel / toe labels: a pedal's, a modulator's (0 / 100 %), a MIDI CC's (its value 0 / 127), else OFF / ON */
static const char *end_label(struct ui_ctx *ui, int toe)
{
    if (pedal(ui))
        return T(toe ? MSG_TARGET_TOE : MSG_TARGET_HEEL);
    if (modulator(ui))
        return toe ? "MOD 100%" : "MOD 0%";
    if (sweeps(ui))
        return T(toe ? MSG_TARGET_AT_127 : MSG_TARGET_AT_0);
    return toe ? "ON" : "OFF";
}

/* a MIDI out link: number, channel, when / curve, then the CC's two values */
static void refresh_midi(struct ui_ctx *ui)
{
    char text[M_CELLS][16];
    int pc = midi_pc(ui);
    lv_snprintf(text[M_NUMBER], 16, "%d", midi_field(ui, M_NUMBER));
    lv_snprintf(text[M_CHANNEL], 16, "%d", midi_field(ui, M_CHANNEL) + 1);
    lv_snprintf(text[M_OFF], 16, "%d", midi_field(ui, M_OFF));
    lv_snprintf(text[M_ON], 16, "%d", midi_field(ui, M_ON));
    for (int i = 0; i < M_CELLS; i++)
        show(s.mcells[i].box, (i < M_OFF || !pc) && (i != M_WHEN || when_count(ui)));
    param_cell_set(&s.mcells[M_NUMBER], pc ? "PC" : "CC", "", text[M_NUMBER],
                   (float)midi_field(ui, M_NUMBER) / 127.0f, C_LABEL, C_TEXT, C_ACCENT);
    param_cell_set(&s.mcells[M_CHANNEL], T(MSG_TARGET_CHANNEL), "", text[M_CHANNEL], -1, C_LABEL, C_TEXT, C_ACCENT);
    param_cell_set(&s.mcells[M_WHEN], T(sweeps(ui) ? MSG_TARGET_CURVE : MSG_TARGET_WHEN), "",
                   when_count(ui) ? when_name(ui, when_value(ui)) : "", -1, C_LABEL, C_TEXT, C_ACCENT);
    param_cell_set(&s.mcells[M_OFF], end_label(ui, 0), "", text[M_OFF], (float)midi_field(ui, M_OFF) / 127.0f,
                   C_LABEL, C_TEXT, C_ACCENT);
    param_cell_set(&s.mcells[M_ON], end_label(ui, 1), "", text[M_ON], (float)midi_field(ui, M_ON) / 127.0f,
                   C_LABEL, C_TEXT, C_ACCENT);
}

/* below: a parameter's OFF / ON (K1 / K2), MIDI out's cells, else a hint; when / curve in the K3 cell */
static void refresh_foot(struct ui_ctx *ui)
{
    const struct control *l = link(ui);
    struct rig_param p;
    int param = control_param_index(ui->rig, l, &p) >= 0, midi = midi_out(ui), nw = when_count(ui);
    for (int i = 0; i < M_CELLS && !midi; i++)
        show(s.mcells[i].box, 0);
    if (midi) {
        for (int i = 0; i < 3; i++)
            show(s.cells[i].box, 0);
        show(s.hint, 0);
        refresh_midi(ui);
        return;
    }
    show(s.cells[0].box, param);
    show(s.cells[1].box, param);
    show(s.cells[2].box, nw > 0);
    uint32_t col = param ? theme_menu_color(ui->rig->preset.slot[l->slot].menu) : C_ACCENT;
    if (nw)
        param_cell_set(&s.cells[2], T(sweeps(ui) ? MSG_TARGET_CURVE : MSG_TARGET_WHEN), "",
                       when_name(ui, when_value(ui)), -1,
                       C_LABEL, C_TEXT, col);
    if (!param) {
        lv_obj_set_width(s.hint, (nw ? 2 * UI_W / 3 : UI_W) - 2 * UI_PAD);
        theme_set_text(s.hint, T(ui->target_new && !s.chosen ? MSG_TARGET_HINT_NEW : nw ? MSG_TARGET_HINT_WHEN :
                                 MSG_TARGET_HINT_REMOVE));
        show(s.hint, 1);
        lv_obj_update_layout(s.hint);
        lv_obj_set_y(s.hint, FOOT_Y + 1 + (FOOT_H - 1 - lv_obj_get_height(s.hint)) / 2);
        return;
    }
    show(s.hint, 0);
    float span = p.def.max > p.def.min ? p.def.max - p.def.min : 1.0f;
    char lo[16], hi[16];
    param_format(&p.def, l->off, 0, lo, sizeof lo);
    param_format(&p.def, l->on, 0, hi, sizeof hi);
    param_cell_set(&s.cells[0], end_label(ui, 0), "", lo, (l->off - p.def.min) / span, C_LABEL, C_TEXT, col);
    param_cell_set(&s.cells[1], end_label(ui, 1), "", hi, (l->on - p.def.min) / span, C_LABEL, C_TEXT, col);
}

static void refresh(struct ui_ctx *ui)
{
    if (!valid(ui))
        return;                                     /* tick goes back */
    const struct control *l = link(ui);
    char title[48];
    const char *pre = ui->ctl_global ? "GLOBAL \xC2\xB7 " : "";
    if (l->key >= CK_TOE)
        lv_snprintf(title, sizeof title, T(MSG_TARGET_TITLE), pre, ui_key_name(l->key));
    else
        lv_snprintf(title, sizeof title, T(MSG_TARGET_TITLE_MODES), pre, ui_key_name(l->key),
                    l->modes == CM_ALL ? T(MSG_TARGET_ALL) : l->modes & CM_STOMP ? "STOMP" :
                    l->modes & CM_SCENE ? T(MSG_TOP_SCENES) : "PRESET");
    top_bar_sub(title);
    build_dests(ui);
    if (s.cur_dest >= s.ndests)
        s.cur_dest = s.ndests ? s.ndests - 1 : 0;
    build_items(ui);
    if (s.cur_item >= s.nitems)
        s.cur_item = s.nitems ? s.nitems - 1 : 0;
    refresh_strip(ui);
    refresh_head(ui);
    refresh_grid(ui);
    refresh_foot(ui);
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    if (!valid(ui))
        return 0;
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        step_cursor(ui, d);
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {                 /* acts on release: held = remove */
        ui_menu_down();
        return 1;
    }
    if (ui_menu_held(ev)) {
        remove_here(ui);
        return 1;
    }
    if (ui_menu_click(ev)) {
        take(ui);
        return 1;
    }
    struct rig_param p;
    int param = control_param_index(ui->rig, link(ui), &p) >= 0;
    for (int k = ENC_KNOB1; k <= ENC_KNOB3; k++) {
        d = ui_turned(ev, k);
        if (!d)
            continue;
        int i = k - ENC_KNOB1;
        if (i == 2)
            set_when(ui, when_value(ui) + d);
        else if (param)
            step_value(ui, i, ev->fast ? ev->fast : d);
        else if (midi_out(ui))
            set_midi(ui, i ? M_CHANNEL : M_NUMBER, midi_field(ui, i ? M_CHANNEL : M_NUMBER) +
                     (!i && ev->fast ? ev->fast : d));
        else if (i == 0)
            set_dest(ui, s.cur_dest + d);
        else
            step_cursor(ui, d);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT)) {
        ui_back();
        return 1;
    }
    return 0;
}

const struct screen screen_target = { create, enter, refresh, input, leave, tick };
