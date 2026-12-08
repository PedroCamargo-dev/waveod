/*
 * A key's links (a card of CONTROLES, scr_control_map.c; EXP): what a footswitch does in a footswitch mode, or
 * what the toe switch and the expression pedals move, as the preset's control table (fw/preset_format.h,
 * model/control.c); where each goes is chosen on the destination screen (scr_target.c). Not in the design; a
 * list like the settings.
 *
 * Rows (knob 1 / MENU press):
 *   TECLA              key (A..D, BANK -/+, the pairs, in preset mode the active preset's key again, the toe
 *                      switch, EXP 1A / 1B / 2, MIDI CC 1..127; the modulators have their own screen,
 *                      scr_mods.c) / learn it: the next footswitch pressed, pedal
 *                      moved or MIDI CC received
 *   NOME NO CARD       - / the name keyboard (A..D, BANK -/+)
 *   COR                automatic or a LED colour
 *   MODO               (A..D, BANK -/+) LIVRE / ALTERNADO (keymode, fw/preset_format.h); on a preset also
 *                      GLOBAL · (the global table's)
 *   one row per link   - / where it goes (the destination screen)
 *   + NOVA LIGAÇÃO     - / a new one, on the destination screen
 * An ALTERNADO key has two functions, switched by holding it 2 s (ui/footswitch.c), its links in two lists:
 *   FUNÇÃO 1 · one row per link (those without CF_ALT), + NOVA LIGAÇÃO · FUNÇÃO 1
 *   FUNÇÃO 2 · one row per link (CF_ALT), + NOVA LIGAÇÃO · FUNÇÃO 2
 * where only press links act: its long press and momentary ones show as off (kept for LIVRE). A LIVRE key's second
 * function's links are kept, not shown.
 * MENU hold removes the selected link; EFX = the mode edited (preset, stomp, scenes); EXIT stops learning, else
 * goes back.
 *
 * Two keys get a view of their own instead of the list, made of the system's cells and the map's cards:
 *   a LIVRE footswitch (A..D, BANK -/+, a pair, the preset's key again): TECLA, NOME NO CARD, COR and MODO as cells
 *     on top (knob 1 / MENU press as on the rows), below a column per kind of press (PRESSIONAR, ENQUANTO
 *     PRESSIONADO, SEGURAR), each with its links as cards (the block's tag in its colour and name, what it does
 *     below; the global table's in grey) and + NOVA LIGAÇÃO, which makes a link of that kind. On a preset a bar over
 *     each group's columns (the press and while held links are one group, the long press ones another:
 *     model/control.c) says where its links come from and changes it (knob 1, MENU press or a tap = the next one):
 *     TABELA GLOBAL, ESTE PRESET (the global links copied, or the preset's own back) or NADA (a NOTHING link);
 *     the preset's links of a group turned away are kept while the screen stays on the key, so turning back loses
 *     none;
 *   an expression pedal (EXP 1A / 1B / 2): TECLA and the pedal's position as cells, below a card per link with its
 *     range (heel to toe) as a bar and the value now marked on it, following the pedal.
 * MENU turns over the cells and cards in reading order (column by column); hold a card = remove it.
 * Touch: tap a row to select it (tap again = MENU press), drag it sideways = knob 1, hold a link = remove it.
 * Changes are part of the preset (EDITADO) and saved with it; on the global table (GLOBAL › CONTROLES GLOBAIS,
 * ui->ctl_global) they are stored when the control screens are left. On a preset, the global links of the groups it
 * has no links in follow its own as GLOBAL rows: MENU press opens one on the destination screen, on a copy of its
 * group in the preset that stays only if something is changed there (ui_ctl_peek: looking changes nothing; the
 * same for + NOVA LIGAÇÃO left without a destination); MENU hold takes that link out of this preset (the rest of
 * its group copied). A link removed stays removed: the last one of a group the global table has links for leaves
 * a CA_NOTHING link, not the global ones back (the group's source, or removing the NOTHING row, brings them).
 */
#include "model/control.h"
#include "model/param_format.h"
#include "platform/sdram.h"
#include "platform/time.h"
#include "ui/footswitch.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/param_cell.h"
#include "ui/widgets/row_list.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define ROW_H    32
#define DRAG_PX  24

/* the footswitch view (a LIVRE footswitch): its settings as cells, then a column per kind of press */
#define HEAD_H   46
#define COL_GAP  8
#define COL_W    ((UI_W - 2 * UI_PAD - 2 * COL_GAP) / 3)
#define TITLE_Y  (HEAD_H + 8)                   /* in the view, which starts below the top bar */
#define SLOT_Y   (TITLE_Y + 18)
#define SLOT_H   34
#define SLOT_GAP 4
#define SLOTS    4                              /* cards (and + NOVA LIGAÇÃO) shown per column, at most */
#define SRC_Y    (HEAD_H + 6)                   /* the groups' sources (a preset): a bar over each group's columns */
#define SRC_H    20
#define SRC_DY   (SRC_H + 5)                    /* ... which moves the titles and the cards down: one card less */
#define C_CARD   0x2A2926                       /* the map's cards */
#define C_FRAME  0x2A2926                       /* the top bar's buttons */

enum { R_KEY, R_NAME, R_COLOUR, R_MODE, R_LINKS };

struct slot {
    lv_obj_t *box, *tag, *name, *sub;
};

/* the pedal view (EXP 1A / 1B / 2): its key and position as cells, then a card per link with a range bar */
#define P_KEY_W  160
#define P_HEAD_H 52                             /* a cell with its bar (the pedal's position) */
#define PSLOT_Y  (P_HEAD_H + 8)
#define PSLOTS   4
#define BAR_X    150                            /* in a card */
#define BAR_W    (UI_W - 2 * UI_PAD - BAR_X - 70)
#define BAR_H    6

struct pslot {
    lv_obj_t *box, *tag, *name, *track, *fill, *mark, *value;
};

static struct {
    struct row_list list;
    int grid;                               /* the footswitch view instead of the list */
    lv_obj_t *view, *head_edge, *col_title[3];
    struct param_cell head[R_LINKS];
    struct slot slots[3][SLOTS];
    int8_t col_k[3][CONTROL_MAX + 1];       /* per column (col_when): s.links indexes, -1 = + NEW */
    int col_n[3], col_top[3];
    lv_obj_t *src_box[2], *src_text[2];     /* a group's source (press and while held / long press), on a preset */
    struct control kept[2][CONTROL_MAX];    /* the preset's links of a group turned to another source: back with it */
    int nkept[2], kept_key, kept_mode;
    uint32_t kept_loads;                    /* ... of that key and mode of the preset loaded then */
    int vsel;                               /* the view's cursor: the cells (R_KEY..R_MODE), the sources (a preset),
                                               then column by column */
    int follow;                             /* the cursor moved: the next refresh scrolls its column / the cards to it (a
                                               drag only scrolls) */
    int pedal_view;                         /* the pedal view instead of the list */
    lv_obj_t *pview, *pedge;
    struct param_cell pcells[2];
    struct pslot pslots[PSLOTS];
    int psel, ptop;
    float last_pos;
    char titles[ROW_LIST_MAX][64];
    int key;                                /* enum control_key */
    int mode;                               /* enum control_mode bit edited */
    int alternate;                          /* the key is ALTERNADO in that mode (two functions) */
    int links[CONTROL_MAX], nlinks;         /* table entries of the key, in the rows' order */
    int npri;                               /* ... the first npri its first function's, then the second one's */
    uint8_t from_global[CONTROL_MAX];       /* that row is a global link (a group the preset has no links in) */
    int global;                             /* editing the global table (GLOBAL › CONTROLES GLOBAIS) */
    int first;                              /* the first link row (R_LINKS) */
    int drag_start;
} s SDRAM_BSS;

static const char *key_name(int key)
{
    return key == CK_AGAIN ? T(MSG_CTL_AGAIN) : ui_key_name(key);
}

static const uint16_t curve_names[CC_COUNT] = { MSG_SHARED_CURVE_LINEAR, MSG_SHARED_CURVE_SLOW, MSG_SHARED_CURVE_FAST };

static const uint16_t colour_names[8] = {
    MSG_SHARED_COLOUR_AUTO, MSG_SHARED_COLOUR_RED, MSG_SHARED_COLOUR_GREEN, MSG_SHARED_COLOUR_YELLOW,
    MSG_SHARED_COLOUR_BLUE, MSG_SHARED_COLOUR_MAGENTA, MSG_SHARED_COLOUR_CYAN, MSG_SHARED_COLOUR_WHITE,
};

static int pedal(void)
{
    return CK_IS_PEDAL(s.key);
}

static struct preset_controls *table(struct ui_ctx *ui)
{
    return ui_ctl_table(ui);
}

/* the keys offered: footswitches and pairs, the active preset's key (preset mode only, not global), the toe
   switch, the pedals, the MIDI CCs (these three in every mode); not the modulators (scr_mods.c) */
static int key_ok(int mode, int key)
{
    return key >= 0 && CK_VALID(key) && (key != CK_AGAIN || (mode == CM_PRESET && !s.global)) &&
           !CK_IS_MOD(key);
}

/* the next key offered after `key` (dir 1) or before it (-1), round */
static int next_key(int mode, int key, int dir)
{
    for (int n = 0; n < 2 * 256; n++) {
        key = dir > 0 ? (key + 1 == CK_COUNT ? CK_MIDI : key + 1 > 255 ? 0 : key + 1)
                      : (key - 1 < 0 ? 255 : key == CK_MIDI ? CK_COUNT - 1 : key - 1);
        if (key_ok(mode, key))
            return key;
    }
    return 0;
}

static int step_key(int mode, int key, int d)
{
    for (; d > 0; d--)
        key = next_key(mode, key, 1);
    for (; d < 0; d++)
        key = next_key(mode, key, -1);
    return key;
}

/* the view's columns: the press group's two kinds side by side (one source over both), then the long press */
static const uint8_t col_when[3] = { CW_PRESS, CW_MOMENT, CW_HOLD };

/* a link of the key's first function (alt 0) or its second one (alt 1, CF_ALT) */
static int in_function(const struct control *l, int alt)
{
    return ((l->flags & CF_ALT) != 0) == (alt != 0);
}

/* the links of a group that act (model/control.c): a LIVRE key's press (with the momentary) or long press links, an
   ALTERNADO key's press links */
static int in_group(const struct control *l, int hold, int alt)
{
    if (l->key != s.key || !(l->modes & s.mode) || !in_function(l, alt))
        return 0;
    if (s.alternate)
        return !hold && l->when == CW_PRESS;
    return hold ? l->when == CW_HOLD : l->when != CW_HOLD;
}

/* rows: the (first function's) links, + NOVA LIGAÇÃO, then (ALTERNADO) the second function's and its + NOVA LIGAÇÃO */
static int row_add(void)
{
    return s.first + s.npri;
}

static int row_add_alt(void)
{
    return s.alternate ? row_add() + 1 + (s.nlinks - s.npri) : -1;
}

static int last_row(void)
{
    return s.alternate ? row_add_alt() : row_add();
}

/* the link a row shows (index into s.links), -1 = none */
static int link_at(int row)
{
    if (row >= s.first && row < row_add())
        return row - s.first;
    if (s.alternate && row > row_add() && row < row_add_alt())
        return s.npri + row - row_add() - 1;
    return -1;
}

static int row_alt(int row)
{
    int k = link_at(row);
    return k >= s.npri;
}

/* the key's links in the edited mode; on a preset, the global ones of the groups (press, long press) it has none
   in after them */
static void collect(struct ui_ctx *ui)
{
    const struct preset_controls *c = table(ui), *g = &ui->rig->global;
    s.alternate = s.key < CK_KEYS && control_edit_alternate(ui->rig, c, s.key, s.mode);
    s.first = R_LINKS;
    int max = ROW_LIST_MAX - s.first - 2;
    s.nlinks = s.npri = 0;
    for (int alt = 0; alt < (s.alternate ? 2 : 1); alt++) {
        int own[2] = { 0, 0 };
        for (int i = 0; i < c->count && s.nlinks < max; i++)
            if (c->c[i].key == s.key && (c->c[i].modes & s.mode) && in_function(&c->c[i], alt)) {
                own[0] += in_group(&c->c[i], 0, alt);
                own[1] += in_group(&c->c[i], 1, alt);
                s.from_global[s.nlinks] = 0;
                s.links[s.nlinks++] = i;
            }
        for (int i = 0; !s.global && i < g->count && s.nlinks < max; i++)
            if ((in_group(&g->c[i], 0, alt) && !own[0]) || (in_group(&g->c[i], 1, alt) && !own[1])) {
                s.from_global[s.nlinks] = 1;
                s.links[s.nlinks++] = i;
            }
        if (!alt)
            s.npri = s.nlinks;
    }
    /* a LIVRE footswitch (or pair, or the preset's key again): the view, its links by kind of press (a NOTHING link
       is no card: its group's source says it) */
    s.grid = s.key < CK_TOE && !s.alternate;
    s.pedal_view = CK_IS_PEDAL(s.key);
    for (int col = 0; col < 3; col++)
        s.col_n[col] = 0;
    for (int k = 0; s.grid && k < s.npri; k++) {
        const struct control *l = s.from_global[k] ? &g->c[s.links[k]] : &c->c[s.links[k]];
        if (l->action == CA_NOTHING && !s.global)
            continue;
        for (int col = 0; col < 3; col++)
            if (col_when[col] == l->when)
                s.col_k[col][s.col_n[col]++] = (int8_t)k;
    }
    for (int col = 0; s.grid && col < 3; col++)
        s.col_k[col][s.col_n[col]++] = -1;
    if (s.kept_key != s.key || s.kept_mode != s.mode || s.kept_loads != ui->rig->loads) {
        s.nkept[0] = s.nkept[1] = 0;                /* another key, mode or preset: not its links */
        s.kept_key = s.key;
        s.kept_mode = s.mode;
        s.kept_loads = ui->rig->loads;
    }
}

static int row_global(int row)
{
    int k = link_at(row);
    return k >= 0 && s.from_global[k];
}

/* a row's link in the edited table, -1 = none (or a global link shown on a preset) */
static int row_link(int row)
{
    int k = link_at(row);
    return k >= 0 && !s.from_global[k] ? s.links[k] : -1;
}

static const struct control *row_control(struct ui_ctx *ui, int row)
{
    int k = link_at(row);
    if (k < 0)
        return 0;
    return s.from_global[k] ? &ui->rig->global.c[s.links[k]] : &table(ui)->c[s.links[k]];
}

static int key_modes(void)
{
    return s.key >= CK_TOE ? CM_ALL : s.mode;   /* the toe switch, the pedals, MIDI: the same in every mode */
}

/* how many global links a group (hold: the long press one) has before global link `upto` (-1: in all) */
static int global_links(struct ui_ctx *ui, int hold, int alt, int upto)
{
    const struct preset_controls *g = &ui->rig->global;
    int n = 0;
    for (int i = 0; i < (upto < 0 ? g->count : upto); i++)
        n += in_group(&g->c[i], hold, alt);
    return n;
}

/* the global links of a group copied into the preset, which then has that group (control_own_group: all of them or
   none); the table index of the copy of global link `which` (-1: the table is full) */
static int copy_group(struct ui_ctx *ui, int hold, int alt, int which)
{
    struct preset_controls *c = &ui->rig->preset.controls;
    int base = c->count, at = global_links(ui, hold, alt, which);
    if (control_own_group(ui->rig, s.key, key_modes(), hold, alt) != 0 || c->count == base) {
        ui_toast(T(MSG_COMMON_TABLE_FULL));
        return -1;
    }
    if (!alt)
        s.nkept[hold] = 0;                  /* the preset's by another way than its source: nothing to bring back */
    return base + at;
}

/* a group of the view (0: press and while held, 1: long press) given its next source (d: before / after), round:
   GLOBAL TABLE, THIS PRESET, NOTHING. The preset's links are kept while the screen stays on the key, so turning
   back brings them (control_set_source). A group the global table has no links for has nothing to choose. */
static void step_source(struct ui_ctx *ui, int grp, int d)
{
    struct rig *r = ui->rig;
    if (s.global || !global_links(ui, grp, 0, -1))
        return;
    int from = control_source(r, s.key, key_modes(), grp, 0), to = from;
    for (int n = 0; n < 2; n++) {
        to = (to + (d > 0 ? 1 : 2)) % 3;
        int e = control_set_source(r, s.key, key_modes(), grp, 0, to, s.kept[grp], &s.nkept[grp]);
        if (e < 0) {
            ui_toast(T(MSG_COMMON_TABLE_FULL));
            return;
        }
        if (e == 0) {
            collect(ui);
            ui_ctl_edited(ui);
            return;
        }
    }
}

static void edited(struct ui_ctx *ui)
{
    ui_ctl_edited(ui);
}

/* the link of a row made the edited mode's own (a link shared with other modes splits), its table index */
static int own(struct ui_ctx *ui, int row)
{
    struct preset_controls *c = table(ui);
    int i = row_link(row);
    if (i < 0)
        return -1;
    if (c->c[i].modes != s.mode && s.key < CK_TOE) {   /* the toe switch and the pedals are the same in every mode */
        if (c->count >= CONTROL_MAX) {
            ui_toast(T(MSG_COMMON_TABLE_FULL));
            return -1;
        }
        /* the copy right after it: the rows keep their order */
        memmove(&c->c[i + 2], &c->c[i + 1], (size_t)(c->count - i - 1) * sizeof c->c[0]);
        c->count++;
        c->c[i + 1] = c->c[i];
        c->c[i + 1].modes = (uint8_t)s.mode;
        c->c[i].modes &= (uint8_t)~s.mode;
        collect(ui);
        i++;
    }
    return i;
}

/* ---------------------------------------------------------------- changes */

static void knob(struct ui_ctx *ui, int row, int d)
{
    struct preset_controls *c = table(ui);
    if (row == R_KEY) {
        s.key = step_key(s.mode, s.key, d);
        collect(ui);
        ui->rev++;
    } else if (row == R_COLOUR && s.key < CK_KEYS) {
        uint8_t *colours = control_colours(c, s.mode);    /* scene mode has its own */
        colours[s.key] = (uint8_t)(((colours[s.key] + d) % 8 + 8) % 8);
        edited(ui);
    } else if (row == R_MODE && s.key < CK_KEYS) {
        /* the global table: LIVRE, ALTERNADO; a preset: GLOBAL (-1), LIVRE, ALTERNADO */
        int lo = s.global ? 0 : -1, n = 2 - lo;
        int v = control_keymode(c, s.key, s.mode, s.global) - lo;
        v = ((v + d) % n + n) % n + lo;
        control_set_keymode(c, s.key, s.mode, v);
        ui->rig->alt_keys &= (uint8_t)~(1u << s.key);   /* a new mode starts on the first function */
        int had = s.alternate;
        collect(ui);
        s.list.sel = s.vsel = R_MODE;                   /* the list and the view swap: still on MODO */
        int off = 0;                                    /* its links that do nothing in ALTERNADO */
        for (int k = 0; s.alternate && !had && k < s.npri; k++)
            off += !s.from_global[k] && c->c[s.links[k]].when != CW_PRESS;
        if (off)
            ui_toast(T(MSG_CTL_PRESS_ONLY_NOTE));
        edited(ui);
    }
}

/* a new link (pressed, held or while down) that does nothing yet: the destination screen gives it one, or drops
   it. On a preset whose group of that press is the global one, that group is copied in first (the new link joins
   it), and a group that did nothing loses its NOTHING link; both are taken back with a link dropped
   (ui_ctl_peek). */
static void add_link(struct ui_ctx *ui, int alt, int when)
{
    int hold = when == CW_HOLD;
    ui_ctl_peek(ui);
    if (!s.global) {
        if (control_own_group(ui->rig, s.key, key_modes(), hold, alt) != 0) {
            ui_toast(T(MSG_COMMON_TABLE_FULL));
            ui_ctl_peek_end(ui, 1);
            return;
        }
        control_group_take(ui->rig, s.key, key_modes(), hold, alt, 1, 0, 0);
        ui_ctl_peek_arm(ui, 0);
    }
    struct control l = { .key = (uint8_t)s.key, .modes = (uint8_t)key_modes(),
                         .when = (uint8_t)when, .action = CA_FN, .slot = -1, .arg = FSF_NONE,
                         .flags = (uint8_t)(alt ? CF_ALT : 0) };
    if (preset_control_add(table(ui), &l) != 0) {
        ui_toast(T(MSG_COMMON_TABLE_FULL));
        ui_ctl_peek_end(ui, 1);
        collect(ui);
        return;
    }
    if (!alt)
        s.nkept[hold] = 0;                  /* the preset's by another way than its source: nothing to bring back */
    collect(ui);
    s.list.sel = alt ? row_add_alt() - 1 : row_add() - 1;
    ui_target(table(ui)->count - 1, 1);
}

/* a link just left a group of the preset: when that leaves the group without links and the global table has some
   there, a NOTHING link keeps those out. What was removed stays removed; the group's source (the view's bar, or
   removing the NOTHING row) brings the global links back. */
static void keep_out(struct ui_ctx *ui, int hold, int alt)
{
    control_keep_out(ui->rig, s.key, key_modes(), hold, alt);
}

static void remove_link(struct ui_ctx *ui, int row)
{
    struct preset_controls *c = table(ui);
    if (row_global(row)) {                      /* out of this preset: its group becomes the preset's without it */
        int hold = row_control(ui, row)->when == CW_HOLD, alt = row_alt(row);
        int i = copy_group(ui, hold, alt, s.links[link_at(row)]);
        if (i < 0)
            return;
        preset_control_remove(c, i);
        keep_out(ui, hold, alt);
        collect(ui);
        ui_toast(T(MSG_COMMON_LINK_REMOVED));
        edited(ui);
        return;
    }
    int i = row_link(row);
    if (i < 0)
        return;
    if (s.global) {                             /* the global table: out of every mode (fw/preset_format.h) */
        int modes = preset_control_remove_alike(c, i);
        collect(ui);
        ui_toast(T(s.key < CK_TOE && (modes & (modes - 1)) ? MSG_CTL_REMOVED_ALL_MODES : MSG_COMMON_LINK_REMOVED));
        edited(ui);
        return;
    }
    int hold = c->c[i].when == CW_HOLD, alt = (c->c[i].flags & CF_ALT) != 0, real = c->c[i].action != CA_NOTHING;
    if (c->c[i].modes != s.mode && s.key < CK_TOE)
        c->c[i].modes &= (uint8_t)~s.mode;      /* still in the other modes */
    else
        preset_control_remove(c, i);
    if (real)                                   /* a NOTHING link removed: the global links are back */
        keep_out(ui, hold, alt);
    collect(ui);
    ui_toast(T(MSG_COMMON_LINK_REMOVED));
    edited(ui);
}

/* learning the key: the footswitch or pedal the player uses next */
static void learned(struct ui_ctx *ui, int key, int hold)
{
    (void)hold;
    if (!key_ok(s.mode, key))
        return;
    s.key = key;
    s.list.sel = s.vsel = s.psel = R_KEY;
    collect(ui);
    ui->rev++;
}

static void activate(struct ui_ctx *ui, int row)
{
    if (row == R_KEY) {
        ui_learn(ui->learned == learned ? 0 : learned);
    } else if (row == R_NAME) {
        if (s.key < CK_KEYS)
            ui_name_key(s.key);
    } else if (row == row_add()) {
        add_link(ui, 0, CW_PRESS);
    } else if (row == row_add_alt()) {
        add_link(ui, 1, CW_PRESS);
    } else if (row_global(row)) {               /* opened on a copy of its group in the preset, which stays only if
                                                   something is changed there (ui_ctl_peek) */
        ui_ctl_peek(ui);
        int i = copy_group(ui, row_control(ui, row)->when == CW_HOLD, row_alt(row), s.links[link_at(row)]);
        if (i >= 0) {
            ui_ctl_peek_arm(ui, 1);
            ui_target(i, 0);
        } else {
            ui_ctl_peek_end(ui, 1);
        }
    } else if (row_link(row) >= 0) {
        int i = own(ui, row);
        if (i >= 0)
            ui_target(i, 0);
    } else {
        knob(ui, row, 1);
    }
}

/* ---------------------------------------------------------------- text */

static const char *when_text(int when)
{
    return T(when == CW_HOLD ? MSG_COMMON_WHEN_HOLD : when == CW_MOMENT ? MSG_COMMON_WHEN_MOMENT : MSG_COMMON_WHEN_PRESS);
}

void ui_link_text(struct ui_ctx *ui, const struct control *l, char *out, unsigned size)
{
    char name[24] = "?";
    if (l->action == CA_NOTHING) {
        lv_snprintf(out, size, "%s", T(MSG_CTL_NOTHING));
    } else if (l->action == CA_MIDI) {
        if (l->flags & CF_PC)
            lv_snprintf(out, size, T(MSG_CTL_MIDI_PC), l->arg, (l->slot & 15) + 1);
        else
            lv_snprintf(out, size, T(MSG_CTL_MIDI_CC), l->arg, (int)l->off, (int)l->on,
                        (l->slot & 15) + 1);
    } else if (CK_IS_PEDAL(l->key) && l->action == CA_BLOCK) {
        ui_slot_name(ui, l->slot, name, sizeof name);
        lv_snprintf(out, size, "%s %s \xC2\xB7 %s", ui_slot_tag(ui, l->slot), name,
                    T(l->arg ? MSG_CTL_ON_MOVE : MSG_CTL_WITH_GROUP));
    } else if (l->action == CA_BLOCK) {
        ui_slot_name(ui, l->slot, name, sizeof name);
        lv_snprintf(out, size, "%s %s \xC2\xB7 %s", ui_slot_tag(ui, l->slot), name, T(l->arg ? MSG_CTL_BLOCK_OFF : MSG_CTL_BLOCK_ON));
    } else if (l->action == CA_PARAM) {
        struct rig_param p;
        char lo[16], hi[16];
        if (control_param_index(ui->rig, l, &p) < 0) {
            lv_snprintf(out, size, "%s ?", ui_slot_tag(ui, l->slot));
            return;
        }
        ui_param_label(&p, name, sizeof name);
        param_format(&p.def, l->off, 0, lo, sizeof lo);
        param_format(&p.def, l->on, 0, hi, sizeof hi);
        if (CK_SWEEPS(l->key) && l->curve != CC_LINEAR)
            lv_snprintf(out, size, "%s %s %s \xC2\xBB %s \xC2\xB7 %s", ui_slot_tag(ui, l->slot), name, lo, hi,
                        T(curve_names[l->curve % CC_COUNT]));
        else
            lv_snprintf(out, size, "%s %s %s \xC2\xBB %s", ui_slot_tag(ui, l->slot), name, lo, hi);
    } else if (l->action == CA_MOD) {
        static const uint16_t types[MOD_TYPES] = { MSG_MOD_SHORT_OFF, MSG_MOD_SHORT_LFO, MSG_MOD_SHORT_ENV,
                                                   MSG_MOD_SHORT_SEQ, MSG_MOD_SHORT_ADSR };
        lv_snprintf(out, size, "MOD %d \xC2\xB7 %s", l->arg % MOD_COUNT + 1,
                    T(types[ui->rig->preset.mods.m[l->arg % MOD_COUNT].type % MOD_TYPES]));
    } else if (l->action == CA_SCENE) {
        if (l->arg < SCENE_COUNT) {
            rig_scene_name(ui->rig, l->arg, name);
            lv_snprintf(out, size, T(MSG_CTL_SCENE), l->arg + 1, name);
        } else {
            lv_snprintf(out, size, "%s", T(l->arg == SCENE_NEXT ? MSG_SHARED_SCENE_NEXT : MSG_SHARED_SCENE_PREV));
        }
    } else {
        lv_snprintf(out, size, "%s", assign_fn_name(l->arg));
    }
}

static void value_text(void *ctx, int row, char *out, unsigned size)
{
    struct ui_ctx *ui = ctx;
    const struct preset_controls *c = table(ui);
    if (row == R_KEY && ui->learned == learned) {
        lv_snprintf(out, size, "%s", T(MSG_CTL_LEARNING));
    } else if (row == R_KEY) {
        lv_snprintf(out, size, "%s \xC2\xB7 %d", key_name(s.key), s.nlinks);
    } else if (row == R_NAME) {
        lv_snprintf(out, size, "%s", s.key >= CK_KEYS ? "-" :
                                     c->label[s.key][0] ? c->label[s.key] : T(MSG_CTL_AUTOMATIC));
    } else if (row == R_COLOUR) {
        lv_snprintf(out, size, "%s", s.key >= CK_KEYS ? "-" : T(colour_names[(s.mode == CM_SCENE ? c->scene_colour : c->colour)[s.key] & 7]));
    } else if (row == R_MODE) {
        int v = s.key < CK_KEYS ? control_keymode(c, s.key, s.mode, s.global) : 0;
        const char *name = T(s.alternate ? MSG_CTL_MODE_ALT : MSG_CTL_MODE_FREE);
        if (s.key >= CK_KEYS)
            lv_snprintf(out, size, "-");
        else if (v < 0)
            lv_snprintf(out, size, T(MSG_CTL_MODE_GLOBAL), name);
        else
            lv_snprintf(out, size, "%s", name);
    } else if (row == row_add() || row == row_add_alt()) {
        lv_snprintf(out, size, "%s", T(MSG_COMMON_MENU_ARROW));
    } else if (row_control(ui, row)) {
        ui_link_text(ui, row_control(ui, row), out, size);
    } else {
        out[0] = 0;
    }
}

/* ---------------------------------------------------------------- touch */

static void on_row(struct ui_ctx *ui, const struct gesture *g)
{
    struct row_list *l = &s.list;
    if (g->tag >= l->count)
        return;
    if (row_list_scroll(l, g)) {
        ui->rev++;
    } else if (g->kind == GESTURE_TAP) {
        if (l->sel == g->tag)
            activate(ui, g->tag);
        l->sel = g->tag;
        ui->rev++;
    } else if (g->kind == GESTURE_LONG && row_link(g->tag) >= 0) {
        l->sel = g->tag;
        remove_link(ui, g->tag);
    } else if (g->kind == GESTURE_DRAG) {
        if (g->first)
            s.drag_start = 0;
        l->sel = g->tag;
        int steps = g->dx / DRAG_PX;
        if (steps != s.drag_start) {
            knob(ui, g->tag, steps - s.drag_start);
            s.drag_start = steps;
        }
    }
}

/* ---------------------------------------------------------------- the footswitch view */

/* the cursor's places: the cells, on a preset the two sources (press and while held, long press), then the cards */
static int view_cards(void)
{
    return R_LINKS + (s.global ? 0 : 2);
}

/* the cards a column shows: one less under the sources' bars */
static int view_rows(void)
{
    return s.global ? SLOTS : SLOTS - 1;
}

/* the group whose source is under view cursor `sel` (0 / 1), -1 = not one */
static int view_src(int sel)
{
    return sel >= R_LINKS && sel < view_cards() ? sel - R_LINKS : -1;
}

static int view_count(void)
{
    return view_cards() + s.col_n[0] + s.col_n[1] + s.col_n[2];
}

/* the column and entry under view cursor `sel`; 0 for a cell or a source */
static int view_at(int sel, int *col, int *idx)
{
    sel -= view_cards();
    for (int c = 0; sel >= 0 && c < 3; sel -= s.col_n[c++])
        if (sel < s.col_n[c]) {
            *col = c;
            *idx = sel;
            return 1;
        }
    return 0;
}

static int view_sel(int col, int idx)
{
    int sel = view_cards() + idx;
    for (int c = 0; c < col; c++)
        sel += s.col_n[c];
    return sel;
}

static void view_activate(struct ui_ctx *ui, int sel)
{
    int col, idx;
    if (view_src(sel) >= 0)
        step_source(ui, view_src(sel), 1);
    else if (!view_at(sel, &col, &idx))
        activate(ui, sel);
    else if (s.col_k[col][idx] < 0)
        add_link(ui, 0, col_when[col]);     /* the new card comes before + NOVA LIGAÇÃO: the cursor is on it */
    else
        activate(ui, s.first + s.col_k[col][idx]);
}

static void view_remove(struct ui_ctx *ui, int sel)
{
    int col, idx;
    if (view_at(sel, &col, &idx) && s.col_k[col][idx] >= 0)
        remove_link(ui, s.first + s.col_k[col][idx]);
}

static void on_head(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP) {
        if (s.vsel == g->tag)
            activate(ui, g->tag);
        s.vsel = g->tag;
        ui->rev++;
    } else if (g->kind == GESTURE_DRAG && !g->vertical) {
        if (g->first)
            s.drag_start = 0;
        s.vsel = g->tag;
        int steps = g->dx / DRAG_PX;
        if (steps != s.drag_start) {
            knob(ui, g->tag, steps - s.drag_start);
            s.drag_start = steps;
        }
    }
}

/* a group's source (tag = the group): tap selects, again = the next one; dragged sideways = knob 1 */
static void on_src(struct ui_ctx *ui, const struct gesture *g)
{
    int sel = R_LINKS + g->tag;
    if (g->kind == GESTURE_TAP) {
        if (s.vsel == sel)
            step_source(ui, g->tag, 1);
        s.vsel = sel;
        ui->rev++;
    } else if (g->kind == GESTURE_DRAG && !g->vertical) {
        if (g->first)
            s.drag_start = 0;
        s.vsel = sel;
        int steps = g->dx / DRAG_PX;
        if (steps != s.drag_start) {
            step_source(ui, g->tag, steps - s.drag_start);
            s.drag_start = steps;
        }
        ui->rev++;
    }
}

/* a card (tag = column * SLOTS + its place): tap selects, again = MENU press, hold = remove; + NOVA LIGAÇÃO: tap */
static void on_slot(struct ui_ctx *ui, const struct gesture *g)
{
    int col = g->tag / SLOTS, idx = s.col_top[col] + g->tag % SLOTS;
    if (idx >= s.col_n[col])
        return;
    static int base;
    if (g->kind == GESTURE_DRAG && g->vertical) {     /* the column up / down */
        if (g->first)
            base = s.col_top[col];
        s.col_top[col] = base - g->dy / (SLOT_H + SLOT_GAP);
        ui->rev++;
        return;
    }
    int sel = view_sel(col, idx), add = s.col_k[col][idx] < 0;
    s.follow = 1;
    if (g->kind == GESTURE_TAP) {
        if (s.vsel == sel || add)
            view_activate(ui, sel);
        s.vsel = sel;
        ui->rev++;
    } else if (g->kind == GESTURE_LONG && !add) {
        s.vsel = sel;
        view_remove(ui, sel);
    }
}

static const int16_t head_w[R_LINKS] = { 96, 128, 112, 144 };   /* KEY, CARD NAME, COLOR, MODE: by their values */

static int head_x(int i)
{
    int x = 0;
    while (i > 0)
        x += head_w[--i];
    return x;
}

/* KEY alone across the row (a pair, the preset's key again: no card of their own; learning: its text), else the
   four cells */
static void head_layout(int full)
{
    for (int i = 0; i < R_LINKS; i++) {
        struct param_cell *c = &s.head[i];
        int w = full ? UI_W : head_w[i];
        if (i && full) {
            lv_obj_add_flag(c->box, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_clear_flag(c->box, LV_OBJ_FLAG_HIDDEN);
        if (lv_obj_get_width(c->box) != w) {
            lv_obj_set_width(c->box, w);
            lv_obj_set_width(c->value, w - 28);
            c->bar_w = w - 28;
        }
    }
}

static void view_create(lv_obj_t *root)
{
    s.view = theme_box(root, 0, UI_TOPBAR_H, UI_W, UI_H - UI_TOPBAR_H, C_BG);
    for (int i = 0, x = 0; i < R_LINKS; x += head_w[i++]) {
        param_cell_create(&s.head[i], s.view, x, 0, head_w[i], HEAD_H, &font_body_14, i > 0);   /* settings: the
                                                                                                small values */
        gesture_bind(s.head[i].box, on_head, i);
    }
    s.head_edge = theme_box(s.view, 0, 0, 3, HEAD_H, C_ACCENT);      /* the edit screen's row edge */
    theme_box(s.view, 0, HEAD_H, UI_W, 1, C_LINE);
    for (int g = 0; g < 2; g++) {                   /* the sources: a framed bar over the group's columns */
        s.src_box[g] = theme_box(s.view, UI_PAD + (g ? 2 * (COL_W + COL_GAP) : 0), SRC_Y,
                                 g ? COL_W : 2 * COL_W + COL_GAP, SRC_H, C_BG);
        lv_obj_set_style_radius(s.src_box[g], 4, 0);
        lv_obj_set_style_border_width(s.src_box[g], 1, 0);
        theme_set_border(s.src_box[g], C_FRAME);
        lv_obj_set_style_outline_color(s.src_box[g], rgb(C_ACCENT), 0);
        lv_obj_set_style_outline_pad(s.src_box[g], 2, 0);
        gesture_bind(s.src_box[g], on_src, g);
        s.src_text[g] = theme_label(s.src_box[g], &font_tag_12, C_LABEL, 1);
        lv_obj_align(s.src_text[g], LV_ALIGN_LEFT_MID, 7, 0);
    }
    for (int c = 0; c < 3; c++) {
        int x = UI_PAD + c * (COL_W + COL_GAP);
        s.col_title[c] = theme_label(s.view, &font_tag_12, C_LABEL, 1);
        lv_obj_set_pos(s.col_title[c], x + 2, TITLE_Y);
        for (int j = 0; j < SLOTS; j++) {
            struct slot *sl = &s.slots[c][j];
            sl->box = theme_box(s.view, x, SLOT_Y + j * (SLOT_H + SLOT_GAP), COL_W, SLOT_H, C_BG);
            lv_obj_set_style_radius(sl->box, 3, 0);
            lv_obj_set_style_outline_color(sl->box, rgb(C_ACCENT), 0);
            lv_obj_set_style_outline_pad(sl->box, 2, 0);
            gesture_bind_hold(sl->box, on_slot, c * SLOTS + j, 0);
            sl->tag = theme_label(sl->box, &font_tag_12, C_LABEL, 1);
            sl->name = theme_label(sl->box, &font_body_14, C_TEXT, 0);
            lv_label_set_long_mode(sl->name, LV_LABEL_LONG_DOT);
            lv_obj_set_height(sl->name, lv_font_get_line_height(&font_body_14));
            sl->sub = theme_label(sl->box, &font_tag_12, C_LABEL, 1);
            lv_label_set_long_mode(sl->sub, LV_LABEL_LONG_DOT);
            lv_obj_set_width(sl->sub, COL_W - 14);
        }
    }
}

/* a card's text: the block's tag (its colour) and name or the parameter, what it does below; else the link's text */
static uint32_t card_parts(struct ui_ctx *ui, const struct control *l, char *tag, char *name, char *sub)
{
    struct rig_param p;
    tag[0] = sub[0] = 0;
    if ((l->action == CA_BLOCK || l->action == CA_PARAM) && l->slot >= 0) {
        lv_snprintf(tag, 8, "%s", ui_slot_tag(ui, l->slot));
        if (l->action == CA_PARAM && control_param_index(ui->rig, l, &p) >= 0) {
            char lo[16], hi[16];
            ui_param_label(&p, name, 24);
            param_format(&p.def, l->off, 0, lo, sizeof lo);
            param_format(&p.def, l->on, 0, hi, sizeof hi);
            lv_snprintf(sub, 40, "%s \xC2\xBB %s", lo, hi);
        } else {
            ui_slot_name(ui, l->slot, name, 24);
            lv_snprintf(sub, 40, "%s", T(l->arg ? MSG_CTL_BLOCK_OFF : MSG_CTL_BLOCK_ON));
        }
        return theme_menu_color(ui->rig->preset.slot[l->slot].menu);
    }
    ui_link_text(ui, l, name, 40);
    return C_LABEL;
}

static void refresh_slot(struct ui_ctx *ui, struct slot *sl, int k, int cursor)
{
    lv_obj_set_style_outline_width(sl->box, cursor ? 2 : 0, 0);
    if (k < 0) {                                        /* + NOVA LIGAÇÃO: a plain framed button */
        lv_obj_set_style_border_width(sl->box, 1, 0);
        theme_set_border(sl->box, C_FRAME);
        lv_obj_set_style_radius(sl->box, 4, 0);
        lv_obj_add_flag(sl->tag, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(sl->sub, LV_OBJ_FLAG_HIDDEN);
        theme_set_text(sl->name, T(MSG_COMMON_NEW_LINK));
        theme_set_color(sl->name, cursor ? C_TEXT : C_LABEL);
        lv_obj_set_width(sl->name, LV_SIZE_CONTENT);
        lv_obj_center(sl->name);
        return;
    }
    const struct control *l = row_control(ui, s.first + k);
    char tag[8], name[40], sub[48], text[64];
    uint32_t tc = card_parts(ui, l, tag, name, sub);
    int global = s.from_global[k];
    int gate = !s.global && l->when == CW_HOLD && s.key < CK_KEYS && control_gates(ui->rig, s.key, s.mode);
    if (gate) {                                         /* a held key holding a gate: it does nothing */
        lv_snprintf(text, sizeof text, T(MSG_CTL_WHEN_OFF), when_text(l->when));
        lv_snprintf(sub, sizeof sub, "%s", text);
    }
    if (global) {                                       /* the global table's, as on the map: grey */
        lv_snprintf(text, sizeof text, "%s%s", T(MSG_CTL_ROW_GLOBAL), sub);
        for (char *d = text; !sub[0] && *d; d++)       /* "GLOBAL · " alone: "GLOBAL" */
            if (d[0] == ' ' && d[1] == '\xC2') {
                *d = 0;
                break;
            }
        lv_snprintf(sub, sizeof sub, "%s", text);
    }
    lv_obj_set_style_border_width(sl->box, 2, 0);
    theme_set_border(sl->box, C_CARD);
    lv_obj_set_style_radius(sl->box, 3, 0);
    theme_set_text(sl->tag, tag);
    theme_set_color(sl->tag, global || gate ? C_LABEL : tc);
    lv_obj_set_pos(sl->tag, 7, 3);
    if (tag[0])
        lv_obj_clear_flag(sl->tag, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(sl->tag, LV_OBJ_FLAG_HIDDEN);
    lv_obj_update_layout(sl->tag);
    int x = tag[0] ? 7 + lv_obj_get_width(sl->tag) + 5 : 7;
    theme_set_text(sl->name, name);
    theme_set_color(sl->name, global || gate ? C_LABEL : C_TEXT);
    lv_obj_set_width(sl->name, COL_W - 7 - x);
    lv_obj_align(sl->name, LV_ALIGN_TOP_LEFT, x,           /* + NOVA LIGAÇÃO centred it */
                 sub[0] ? 0 : (SLOT_H - 4 - lv_font_get_line_height(&font_body_14)) / 2);
    theme_set_text(sl->sub, sub);
    lv_obj_set_pos(sl->sub, 7, 17);
    if (sub[0])
        lv_obj_clear_flag(sl->sub, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(sl->sub, LV_OBJ_FLAG_HIDDEN);
}

static void view_refresh(struct ui_ctx *ui)
{
    static const uint16_t heads[R_LINKS] = { MSG_CTL_ROW_KEY, MSG_CTL_ROW_NAME, MSG_CTL_ROW_COLOUR, MSG_CTL_ROW_MODE };
    static const uint16_t sources[3] = { MSG_CTL_SRC_GLOBAL, MSG_CTL_SRC_PRESET, MSG_CTL_SRC_NOTHING };
    if (s.vsel >= view_count())
        s.vsel = view_count() - 1;
    int learning = ui->learned == learned;
    head_layout(learning || s.key >= CK_KEYS);
    for (int i = 0; i < R_LINKS; i++) {
        char v[64];
        if (i == R_KEY)                                 /* the name only: the cards are below */
            lv_snprintf(v, sizeof v, "%s", learning ? T(MSG_CTL_LEARNING) : key_name(s.key));
        else
            value_text(ui, i, v, sizeof v);
        int sel = s.vsel == i;
        param_cell_set(&s.head[i], T(heads[i]), "", v, -1, C_LABEL, sel || (!i && learning) ? C_ACCENT : C_TEXT,
                       C_ACCENT);
    }
    if (s.vsel < R_LINKS) {
        lv_obj_clear_flag(s.head_edge, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_x(s.head_edge, head_x(s.vsel));
    } else {
        lv_obj_add_flag(s.head_edge, LV_OBJ_FLAG_HIDDEN);
    }
    /* a preset: where each group's links come from, over its columns (grey: the global table's, like its cards;
       dim: no global links for it, nothing to choose) */
    int dy = s.global ? 0 : SRC_DY, rows = view_rows();
    for (int g = 0; g < 2; g++) {
        if (s.global) {
            lv_obj_add_flag(s.src_box[g], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_clear_flag(s.src_box[g], LV_OBJ_FLAG_HIDDEN);
        int src = control_source(ui->rig, s.key, key_modes(), g, 0), any = global_links(ui, g, 0, -1);
        theme_set_text(s.src_text[g], src == CS_GLOBAL && !any ? "\xE2\x80\x93" : T(sources[src]));
        theme_set_color(s.src_text[g], !any ? C_OFF : view_src(s.vsel) == g ? C_ACCENT : src == CS_PRESET ? C_TEXT : C_LABEL);
        lv_obj_set_style_outline_width(s.src_box[g], view_src(s.vsel) == g ? 2 : 0, 0);
    }
    int ccol = -1, cidx = -1;
    view_at(s.vsel, &ccol, &cidx);
    for (int c = 0; c < 3; c++) {
        int n = s.col_n[c];
        if (s.follow && c == ccol && cidx < s.col_top[c])   /* the cursor in view */
            s.col_top[c] = cidx;
        if (s.follow && c == ccol && cidx >= s.col_top[c] + rows)
            s.col_top[c] = cidx - rows + 1;
        if (s.col_top[c] > n - rows)
            s.col_top[c] = n - rows;
        if (s.col_top[c] < 0)
            s.col_top[c] = 0;
        char title[40];
        if (n - 1 > rows - 1)                           /* more cards than fit: how many */
            lv_snprintf(title, sizeof title, "%s \xC2\xB7 %d", when_text(col_when[c]), n - 1);
        else
            lv_snprintf(title, sizeof title, "%s", when_text(col_when[c]));
        theme_set_text(s.col_title[c], title);
        theme_set_color(s.col_title[c], c == ccol ? C_TEXT : C_LABEL);
        lv_obj_set_y(s.col_title[c], TITLE_Y + dy);
        for (int j = 0; j < SLOTS; j++) {
            int idx = s.col_top[c] + j;
            struct slot *sl = &s.slots[c][j];
            lv_obj_set_y(sl->box, SLOT_Y + dy + j * (SLOT_H + SLOT_GAP));
            if (idx >= n || j >= rows) {
                lv_obj_add_flag(sl->box, LV_OBJ_FLAG_HIDDEN);
                continue;
            }
            lv_obj_clear_flag(sl->box, LV_OBJ_FLAG_HIDDEN);
            refresh_slot(ui, sl, s.col_k[c][idx], c == ccol && idx == cidx);
        }
    }
}

/* ---------------------------------------------------------------- the pedal view */

static void show(lv_obj_t *o, int on)
{
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

/* an expression pedal: the key and the pedal's position as cells, then a card per link with its range (heel to toe)
   on a bar, the value now marked; cursor: 0 = the key cell, 1.. the cards, then + NOVA LIGAÇÃO */
static int pedal_count(void)
{
    return 1 + s.nlinks + 1;
}

static void pedal_activate(struct ui_ctx *ui, int sel)
{
    if (sel == 0)
        activate(ui, R_KEY);
    else if (sel <= s.nlinks)
        activate(ui, s.first + sel - 1);
    else
        add_link(ui, 0, CW_PRESS);          /* the new card comes before + NOVA LIGAÇÃO: the cursor is on it */
}

static void on_pcell(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->tag != 0)
        return;
    if (g->kind == GESTURE_TAP) {
        if (s.psel == 0)
            activate(ui, R_KEY);
        s.psel = 0;
        ui->rev++;
    } else if (g->kind == GESTURE_DRAG && !g->vertical) {
        if (g->first)
            s.drag_start = 0;
        s.psel = 0;
        int steps = g->dx / DRAG_PX;
        if (steps != s.drag_start) {
            knob(ui, R_KEY, steps - s.drag_start);
            s.drag_start = steps;
        }
    }
}

static void on_pslot(struct ui_ctx *ui, const struct gesture *g)
{
    static int base;
    if (g->kind == GESTURE_DRAG && g->vertical) {     /* the cards up / down */
        if (g->first)
            base = s.ptop;
        s.ptop = base - g->dy / (SLOT_H + SLOT_GAP);
        ui->rev++;
        return;
    }
    int sel = 1 + s.ptop + g->tag;
    if (sel >= pedal_count())
        return;
    s.follow = 1;
    if (g->kind == GESTURE_TAP) {
        if (s.psel == sel || sel > s.nlinks)
            pedal_activate(ui, sel);
        s.psel = sel;
        ui->rev++;
    } else if (g->kind == GESTURE_LONG && sel <= s.nlinks) {
        s.psel = sel;
        remove_link(ui, s.first + sel - 1);
    }
}

static void pedal_create(lv_obj_t *root)
{
    s.pview = theme_box(root, 0, UI_TOPBAR_H, UI_W, UI_H - UI_TOPBAR_H, C_BG);
    param_cell_create(&s.pcells[0], s.pview, 0, 0, P_KEY_W, P_HEAD_H, &font_value_20, 0);
    param_cell_create(&s.pcells[1], s.pview, P_KEY_W, 0, UI_W - P_KEY_W, P_HEAD_H, &font_value_20, 1);
    gesture_bind(s.pcells[0].box, on_pcell, 0);
    s.pedge = theme_box(s.pview, 0, 0, 3, P_HEAD_H, C_ACCENT);
    theme_box(s.pview, 0, P_HEAD_H, UI_W, 1, C_LINE);
    for (int j = 0; j < PSLOTS; j++) {
        struct pslot *p = &s.pslots[j];
        p->box = theme_box(s.pview, UI_PAD, PSLOT_Y + j * (SLOT_H + SLOT_GAP), UI_W - 2 * UI_PAD, SLOT_H, C_BG);
        lv_obj_set_style_outline_color(p->box, rgb(C_ACCENT), 0);
        lv_obj_set_style_outline_pad(p->box, 2, 0);
        gesture_bind_hold(p->box, on_pslot, j, 0);
        p->tag = theme_label(p->box, &font_tag_12, C_LABEL, 1);
        p->name = theme_label(p->box, &font_body_14, C_TEXT, 0);
        lv_label_set_long_mode(p->name, LV_LABEL_LONG_DOT);
        lv_obj_set_height(p->name, lv_font_get_line_height(&font_body_14));
        p->track = theme_box(p->box, BAR_X, (SLOT_H - 4 - BAR_H) / 2, BAR_W, BAR_H, C_TRACK);
        p->fill = theme_box(p->track, 0, 0, 10, BAR_H, C_LABEL);
        p->mark = theme_box(p->box, BAR_X, (SLOT_H - 4 - 14) / 2, 2, 14, C_TEXT);
        p->value = theme_label(p->box, &font_body_14, C_TEXT, 0);
    }
}

static void refresh_pslot(struct ui_ctx *ui, struct pslot *p, int k, int cursor)
{
    lv_obj_set_style_outline_width(p->box, cursor ? 2 : 0, 0);
    int add = k < 0;
    struct rig_param rp;
    const struct control *l = add ? 0 : row_control(ui, s.first + k);
    int param = l && l->action == CA_PARAM && control_param_index(ui->rig, l, &rp) >= 0;
    lv_obj_set_style_border_width(p->box, add ? 1 : 2, 0);
    theme_set_border(p->box, add ? C_FRAME : C_CARD);
    lv_obj_set_style_radius(p->box, add ? 4 : 3, 0);
    show(p->track, param);
    show(p->mark, param);
    show(p->value, param);
    if (add) {
        lv_obj_add_flag(p->tag, LV_OBJ_FLAG_HIDDEN);
        theme_set_text(p->name, T(MSG_COMMON_NEW_LINK));
        theme_set_color(p->name, cursor ? C_TEXT : C_LABEL);
        lv_obj_set_width(p->name, LV_SIZE_CONTENT);
        lv_obj_center(p->name);
        return;
    }
    lv_obj_clear_flag(p->tag, LV_OBJ_FLAG_HIDDEN);
    char tag[8], name[40], sub[48];
    uint32_t tc = card_parts(ui, l, tag, name, sub);
    int global = s.from_global[k];
    if (param) {                                        /* tag over the parameter's name, its range on the bar */
        theme_set_text(p->tag, tag);
        lv_obj_align(p->tag, LV_ALIGN_TOP_LEFT, 7, 1);
        lv_obj_set_width(p->name, BAR_X - 14);
        lv_obj_align(p->name, LV_ALIGN_TOP_LEFT, 7, 13);
        float span = rp.def.max > rp.def.min ? rp.def.max - rp.def.min : 1.0f;
        float a = (l->off - rp.def.min) / span, b = (l->on - rp.def.min) / span, v = (rp.value - rp.def.min) / span;
        float lo = a < b ? a : b, hi = a < b ? b : a;
        lv_obj_set_x(p->fill, (int)(lo * BAR_W));
        lv_obj_set_width(p->fill, (int)((hi - lo) * BAR_W) > 2 ? (int)((hi - lo) * BAR_W) : 2);
        theme_set_bg(p->fill, global ? C_LABEL : tc);
        v = v < 0 ? 0 : v > 1 ? 1 : v;
        lv_obj_set_x(p->mark, BAR_X + (int)(v * (BAR_W - 2)));
        param_format(&rp.def, rp.value, 0, sub, sizeof sub);
        theme_set_text(p->value, sub);
        lv_obj_align(p->value, LV_ALIGN_RIGHT_MID, -7, 0);
    } else {                                            /* a block or MIDI: the text, as on the list */
        char text[64];
        ui_link_text(ui, l, text, sizeof text);
        lv_snprintf(name, sizeof name, "%s", text);
        theme_set_text(p->tag, global ? T(MSG_CTL_ROW_GLOBAL) : "");
        lv_obj_align(p->tag, LV_ALIGN_TOP_LEFT, 7, 1);
        lv_obj_set_width(p->name, UI_W - 2 * UI_PAD - 14);
        lv_obj_align(p->name, LV_ALIGN_TOP_LEFT, 7, global ? 13 : (SLOT_H - 4 - lv_font_get_line_height(&font_body_14)) / 2);
    }
    theme_set_color(p->tag, global ? C_LABEL : tc);
    theme_set_text(p->name, name);
    theme_set_color(p->name, global ? C_LABEL : C_TEXT);
}

static float pedal_pos(struct ui_ctx *ui)
{
    return ui->pedals->pos[s.key == CK_EXP2];
}

static void pedal_refresh(struct ui_ctx *ui)
{
    char v[64];
    if (s.psel >= pedal_count())
        s.psel = pedal_count() - 1;
    value_text(ui, R_KEY, v, sizeof v);
    param_cell_set(&s.pcells[0], T(MSG_CTL_ROW_KEY), "", v, -1, C_LABEL,
                   s.psel == 0 || ui->learned == learned ? C_ACCENT : C_TEXT, C_ACCENT);
    float pos = pedal_pos(ui);
    s.last_pos = pos;
    lv_snprintf(v, sizeof v, "%d %%", (int)(pos * 100.0f + 0.5f));
    param_cell_set(&s.pcells[1], "PEDAL", "", v, pos, C_LABEL, C_TEXT, C_NEUTRAL_ON);
    if (s.psel == 0)
        lv_obj_clear_flag(s.pedge, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(s.pedge, LV_OBJ_FLAG_HIDDEN);
    int n = s.nlinks + 1, cur = s.psel - 1;           /* the cards and + NOVA LIGAÇÃO */
    if (s.follow && cur >= 0 && cur < s.ptop)
        s.ptop = cur;
    if (s.follow && cur >= s.ptop + PSLOTS)
        s.ptop = cur - PSLOTS + 1;
    s.follow = 0;
    if (s.ptop > n - PSLOTS)
        s.ptop = n - PSLOTS;
    if (s.ptop < 0)
        s.ptop = 0;
    for (int j = 0; j < PSLOTS; j++) {
        int i = s.ptop + j;
        if (i >= n) {
            lv_obj_add_flag(s.pslots[j].box, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_clear_flag(s.pslots[j].box, LV_OBJ_FLAG_HIDDEN);
        refresh_pslot(ui, &s.pslots[j], i < s.nlinks ? i : -1, i == cur);
    }
}

/* the pedal moved: its position and the values now drawn again */
static void tick(struct ui_ctx *ui)
{
    if (s.pedal_view) {
        float d = pedal_pos(ui) - s.last_pos;
        if (d > 0.004f || d < -0.004f)
            ui->rev++;
    }
}

/* ---------------------------------------------------------------- screen */

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    row_list_create(&s.list, root, ROW_LIST_MAX, UI_TOPBAR_H, ROW_H, on_row);
    view_create(root);
    pedal_create(root);
}

/* opened on ui_controls' key, mode and link when given; back from the destination screen as it was */
static void enter(struct ui_ctx *ui)
{
    s.global = ui->ctl_global;
    if (ui->controls_key >= 0 || ui->controls_mode) {
        s.mode = ui->controls_mode ? ui->controls_mode : footswitch_mode_bit(ui);
        if (ui->controls_key >= 0)
            s.key = ui->controls_key;
        s.list.sel = 0;
        s.list.top = 0;
        s.vsel = view_cards();                          /* the view: on the first press card */
        s.nkept[0] = s.nkept[1] = 0;                    /* opened anew: no links kept from a source turned */
        s.psel = 1;                                     /* the pedal view: on the first card */
        s.follow = 1;
        s.ptop = 0;
        s.col_top[0] = s.col_top[1] = s.col_top[2] = 0;
    } else if (!s.mode) {
        s.mode = footswitch_mode_bit(ui);
    }
    if (!key_ok(s.mode, s.key))
        s.key = 0;
    collect(ui);
    for (int r = s.first; r <= last_row(); r++)
        if (link_at(r) >= 0 && !s.from_global[link_at(r)] && s.links[link_at(r)] == ui->controls_link)
            s.list.sel = r;
    for (int c = 0; s.grid && c < 3; c++)
        for (int i = 0; i < s.col_n[c]; i++) {
            int k = s.col_k[c][i];
            if (k >= 0 && !s.from_global[k] && s.links[k] == ui->controls_link)
                s.vsel = view_sel(c, i);
        }
    for (int k = 0; s.pedal_view && k < s.nlinks; k++)
        if (!s.from_global[k] && s.links[k] == ui->controls_link)
            s.psel = 1 + k;
    ui->controls_key = -1;
    ui->controls_mode = 0;
    ui->controls_link = -1;
    s.follow = 1;                                   /* back with a new card: in view */
}

static void refresh(struct ui_ctx *ui)
{
    static const uint16_t modes[] = { 0, MSG_COMMON_MODE_PRESET, MSG_COMMON_MODE_STOMP, 0, MSG_COMMON_MODE_SCENES };
    char title[48];
    const char *pre = s.global ? T(MSG_CTL_PREFIX_GLOBAL) : "";
    if (CK_IS_MIDI(s.key))
        lv_snprintf(title, sizeof title, T(MSG_CTL_TITLE_MIDI), pre);
    else if (CK_IS_EXT(s.key))                      /* the same in every mode */
        lv_snprintf(title, sizeof title, "%s%s", pre, T(s.global ? MSG_CTL_KEYS : MSG_CTL_FOOTSWITCHES));
    else if (s.key >= CK_TOE)
        lv_snprintf(title, sizeof title, T(MSG_CTL_TITLE_PEDALS), pre);
    else
        lv_snprintf(title, sizeof title, "%s%s \xC2\xB7 %s", pre, T(s.global ? MSG_CTL_KEYS : MSG_CTL_FOOTSWITCHES),
                    T(modes[s.mode]));
    top_bar_sub(title);
    collect(ui);
    struct row_list *l = &s.list;
    show(s.view, s.grid);
    show(s.pview, s.pedal_view);
    if (s.grid || s.pedal_view) {                   /* the footswitch or pedal view over the list */
        for (int r = 0; r < ROW_LIST_MAX; r++)
            lv_obj_add_flag(l->rows[r], LV_OBJ_FLAG_HIDDEN);
        if (s.grid)
            view_refresh(ui);
        else
            pedal_refresh(ui);
        s.follow = 0;
        return;
    }
    int n = last_row() + 1;
    for (int r = n; r < ROW_LIST_MAX; r++)
        lv_obj_add_flag(l->rows[r], LV_OBJ_FLAG_HIDDEN);
    l->count = n;
    l->last_stop = n - 1;
    if (l->sel >= n)
        l->sel = n - 1;
    lv_snprintf(s.titles[R_KEY], sizeof s.titles[0], "%s", T(MSG_CTL_ROW_KEY));
    lv_snprintf(s.titles[R_NAME], sizeof s.titles[0], "%s", T(MSG_CTL_ROW_NAME));
    lv_snprintf(s.titles[R_COLOUR], sizeof s.titles[0], "%s", T(MSG_CTL_ROW_COLOUR));
    lv_snprintf(s.titles[R_MODE], sizeof s.titles[0], "%s", T(MSG_CTL_ROW_MODE));
    for (int r = s.first; r <= last_row(); r++) {
        int k = link_at(r);
        if (k < 0)
            continue;
        const struct control *l = row_control(ui, r);
        char fn[24] = "", when[32];
        if (s.alternate)
            lv_snprintf(fn, sizeof fn, T(MSG_CTL_FN_PREFIX), k >= s.npri ? 2 : 1);
        int gate = !s.global && l->when == CW_HOLD && s.key < CK_KEYS && control_gates(ui->rig, s.key, s.mode);
        if ((s.alternate && l->when != CW_PRESS) || gate)  /* does nothing in ALTERNADO / on a key holding a gate */
            lv_snprintf(when, sizeof when, T(MSG_CTL_WHEN_OFF), when_text(l->when));
        else
            lv_snprintf(when, sizeof when, "%s", pedal() ? "PEDAL" : CK_IS_MIDI(s.key) ? "MIDI" :
                                                 s.key == CK_TOE ? T(MSG_COMMON_WHEN_PRESS) : when_text(l->when));
        lv_snprintf(s.titles[r], sizeof s.titles[0], "%s%s%s", fn, s.from_global[k] ? T(MSG_CTL_ROW_GLOBAL) : "",
                    when);
    }
    if (s.alternate) {
        lv_snprintf(s.titles[row_add()], sizeof s.titles[0], T(MSG_CTL_FN_NEW), 1);
        lv_snprintf(s.titles[row_add_alt()], sizeof s.titles[0], T(MSG_CTL_FN_NEW), 2);
    } else {
        lv_snprintf(s.titles[row_add()], sizeof s.titles[0], "%s", T(MSG_COMMON_NEW_LINK));
    }
    for (int r = 0; r < n; r++)
        row_list_title(l, r, s.titles[r]);
    row_list_refresh(l, value_text, ui);
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        if (s.grid) {
            int n = view_count();
            s.vsel = ((s.vsel + d) % n + n) % n;
            s.follow = 1;
        } else if (s.pedal_view) {
            int n = pedal_count();
            s.psel = ((s.psel + d) % n + n) % n;
            s.follow = 1;
        } else {
            row_list_step(&s.list, d);
        }
        ui->rev++;
        return 1;
    }
    d = ui_turned(ev, ENC_KNOB1);
    if (d) {
        if (s.pedal_view)
            knob(ui, s.psel == 0 ? R_KEY : -1, d);
        else if (!s.grid)
            knob(ui, s.list.sel, d);
        else if (s.vsel < R_LINKS)
            knob(ui, s.vsel, d);
        else if (view_src(s.vsel) >= 0)
            step_source(ui, view_src(s.vsel), d);
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {                 /* acts on release: held = remove */
        ui_menu_down();
        return 1;
    }
    if (ui_menu_held(ev)) {
        if (s.grid)
            view_remove(ui, s.vsel);
        else if (s.pedal_view && s.psel >= 1 && s.psel <= s.nlinks)
            remove_link(ui, s.first + s.psel - 1);
        else if (!s.pedal_view)
            remove_link(ui, s.list.sel);
        return 1;
    }
    if (ui_menu_click(ev)) {
        if (s.grid)
            view_activate(ui, s.vsel);
        else if (s.pedal_view)
            pedal_activate(ui, s.psel);
        else
            activate(ui, s.list.sel);
        return 1;
    }
    if (ui_pressed(ev, BTN_EFX)) {                  /* the next mode */
        s.mode = s.mode == CM_PRESET ? CM_STOMP : s.mode == CM_STOMP ? CM_SCENE : CM_PRESET;
        if (!key_ok(s.mode, s.key))
            s.key = 0;
        collect(ui);
        ui->rev++;
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT) && ui->learned) {     /* stop learning */
        ui_learn(0);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_CTRL)) {
        ui_back();
        return 1;
    }
    return 0;
}

const struct screen screen_controls = { create, enter, refresh, input, 0, tick };
