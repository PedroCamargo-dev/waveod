/*
 * Assign a parameter (hold a parameter on the edit screen, or EXP there for the row's last parameter turned): the
 * footswitches and the pedals drawn where they sit, like CONTROLES, the ones that already move the parameter lit
 * with their values. While the screen is shown the next footswitch pressed (held = on the long press) or pedal
 * moved or MIDI CC received gets a link to the parameter, as does tapping a card; then the destination screen opens
 * on it for its values. Footswitches get it in stomp mode, the toe switch, the pedals and MIDI in every mode. Below:
 * UM VALOR POR CENA (a scene parameter), MIDI (lit when a CC moves the parameter) and the parameter (knob 1: another
 * of the block). Not in the design.
 *
 * Controls: MENU turns = a card (MIDI last), MENU press = its link (a new one when unlit; MIDI: send a CC), MENU
 * hold = remove the card's links to the parameter, knob 1 = the parameter, EFX = UM VALOR POR CENA, EXIT or EXP =
 * back.
 * Touch: tap a card = as MENU press, hold it = remove; tap UM VALOR POR CENA = flip it.
 *
 * The same for a block's on / off (ui_link_block: CTRL on a block of the chain; link_param -1): the footswitch
 * stepped on (held = on the long press) switches the block on and off in stomp mode, a pedal turns it on when it
 * moves, a MIDI CC from 64 up; the same footswitch again removes it, and the screen stays for the next one. A key
 * playing the global table's links there gets them copied first, so it keeps doing that too. Knob 1 = another
 * block; a lit card opens its link on the destination screen.
 */
#include "model/control.h"
#include "model/param_format.h"
#include "platform/sdram.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define CARDS    8
#define GRID_GAP 7
#define GRID_Y   (UI_TOPBAR_H + 8)
#define BAR_H    34
#define BAR_Y    (UI_H - 4 - BAR_H)
#define CARD_W   ((UI_W - 2 * UI_PAD - 3 * GRID_GAP) / 4)
#define CARD_H   ((BAR_Y - 6 - GRID_Y - GRID_GAP) / 2)
#define CARD_PAD 7
#define LINE_Y   34
#define LINE_H   18
#define SCENE_W  172
#define MIDI_X   (UI_PAD + SCENE_W + 8)
#define MIDI_W   150
#define MIDI     CARDS                      /* the MIDI box, after the cards */

struct card {
    lv_obj_t *box, *key, *line[2];
};

static struct {
    struct card cards[CARDS];
    lv_obj_t *scene, *scene_text, *param_text, *midi, *midi_text, *hint;
    int sel;
} s SDRAM_BSS;

/* cards: A-D, then EXP 1, EXP 2, BANK -, BANK + (the top row, left to right) */
static const uint8_t card_key[CARDS] = { CK_A, CK_B, CK_C, CK_D, CK_EXP1A, CK_EXP2, CK_BANK_DOWN, CK_BANK_UP };
static const char *const card_name[CARDS] = { "A", "B", "C", "D", "EXP 1", "EXP 2", "\xE2\x88\x92", "+" };

static void cell(int i, int *x, int *y)
{
    int col = i < 4 ? i : i - 4;
    *x = UI_PAD + col * (CARD_W + GRID_GAP);
    *y = GRID_Y + (i < 4 ? CARD_H + GRID_GAP : 0);
}

static int pedal_card(int i)
{
    return card_key[i] >= CK_TOE;
}

static int on_card(int i, int key)
{
    if (i == MIDI)
        return CK_IS_MIDI(key);
    if (card_key[i] == CK_EXP1A)
        return key == CK_EXP1A || key == CK_EXP1B || key == CK_TOE;
    return key == card_key[i];
}

static int param(struct ui_ctx *ui, struct rig_param *out)
{
    return rig_param(ui->rig, ui->link_slot, ui->link_param, out) == 0 ? out->def.idx : -1;
}

/* linking the block's on / off rather than one of its parameters */
static int block_mode(const struct ui_ctx *ui)
{
    return ui->link_param < 0;
}

/* link l switches the block on / off where this screen puts it (stomp mode; the pedals and MIDI: every mode) */
static int block_link(const struct ui_ctx *ui, const struct control *l)
{
    return l->action == CA_BLOCK && l->slot == ui->link_slot && (l->key >= CK_TOE || (l->modes & CM_STOMP));
}

/* the card's first link to the parameter, or to the block's on / off (from table index `from`), or -1 */
static int card_link(struct ui_ctx *ui, int i, int from)
{
    if (block_mode(ui)) {
        const struct preset_controls *c = &ui->rig->preset.controls;
        for (int k = from; k < c->count; k++)
            if (block_link(ui, &c->c[k]) && on_card(i, c->c[k].key))
                return k;
        return -1;
    }
    struct rig_param p;
    int knob = param(ui, &p);
    for (int k = control_find_param(ui->rig, ui->link_slot, knob, from); knob >= 0 && k >= 0;
         k = control_find_param(ui->rig, ui->link_slot, knob, k + 1))
        if (on_card(i, ui->rig->preset.controls.c[k].key))
            return k;
    return -1;
}

static void edited(struct ui_ctx *ui)
{
    rig_set_dirty(ui->rig, 1);
    ui_changed();
}

/* ---------------------------------------------------------------- changes */

static void add(struct ui_ctx *ui, int key, int hold);

/* the block on / off from key (held: its long press). The same footswitch again (same press) takes it off. A
   footswitch playing the global table's links there has them copied into the preset first (the preset's own
   group replaces the global one: control_table), in the function it plays now. Learning goes on. */
static void add_block(struct ui_ctx *ui, int key, int hold)
{
    struct rig *r = ui->rig;
    struct preset_controls *c = &r->preset.controls;
    int every = key >= CK_TOE, when = every || !hold ? CW_PRESS : CW_HOLD;
    int alt = !every && control_alt(r, key, CM_STOMP);
    char name[24], text[64];
    ui_slot_name(ui, ui->link_slot, name, sizeof name);
    for (int k = 0; k < c->count; k++) {
        const struct control *l = &c->c[k];
        if (l->key != key || !block_link(ui, l) || (!every && (l->when == CW_HOLD) != (when == CW_HOLD)))
            continue;
        if (!every && l->modes != CM_STOMP)
            c->c[k].modes &= (uint8_t)~CM_STOMP;   /* still in the other modes */
        else
            preset_control_remove(c, k);
        ui_toast(T(MSG_COMMON_LINK_REMOVED));
        edited(ui);
        ui_learn(add);
        return;
    }
    if (!every && control_from_global(r, key, CM_STOMP, when == CW_HOLD, alt)) {
        const struct preset_controls *g = &r->global;
        for (int k = 0; k < g->count; k++) {
            struct control l = g->c[k];
            if (l.key != key || !(l.modes & CM_STOMP) || ((l.flags & CF_ALT) != 0) != alt ||
                (l.when == CW_HOLD) != (when == CW_HOLD))
                continue;
            l.modes = CM_STOMP;
            if (preset_control_add(c, &l) != 0)
                break;
        }
    }
    struct control l = { .key = (uint8_t)key, .modes = (uint8_t)(every ? CM_ALL : CM_STOMP), .when = (uint8_t)when,
                         .action = CA_BLOCK, .slot = (int8_t)ui->link_slot,
                         .arg = (uint8_t)(CK_IS_PEDAL(key) ? 1 : 0),          /* a pedal: on when it moves */
                         .flags = (uint8_t)(alt ? CF_ALT : 0) };
    if (preset_control_add(c, &l) != 0) {
        ui_toast(T(MSG_COMMON_TABLE_FULL));
    } else {
        lv_snprintf(text, sizeof text, T(MSG_LINK_LINKED), ui_key_name(key), name);
        ui_toast(text);
        edited(ui);
    }
    ui_learn(add);
}

/* a new link from key (also what the learning gives), then its values on the destination screen */
static void add(struct ui_ctx *ui, int key, int hold)
{
    if (block_mode(ui)) {
        add_block(ui, key, hold);
        return;
    }
    int i = control_add_param(ui->rig, key, CM_STOMP, hold ? CW_HOLD : CW_PRESS, ui->link_slot, ui->link_param);
    if (i < 0) {
        ui_toast(T(MSG_COMMON_TABLE_FULL));
        ui_learn(add);
        return;
    }
    edited(ui);
    ui_target(i, 0);
}

static void open(struct ui_ctx *ui, int i)
{
    int k = card_link(ui, i, 0);
    if (k >= 0)
        ui_target(k, 0);
    else if (i == MIDI)
        ui_toast(T(MSG_LINK_SEND_CC));              /* learning is on */
    else
        add(ui, card_key[i] == CK_EXP1A && ui->rig->preset.exp_group ? CK_EXP1B : card_key[i], 0);
}

static void remove_card(struct ui_ctx *ui, int i)
{
    int n = 0;
    for (int k = card_link(ui, i, 0); k >= 0; k = card_link(ui, i, k)) {
        preset_control_remove(&ui->rig->preset.controls, k);
        n++;
    }
    if (n) {
        ui_toast(T(MSG_COMMON_LINK_REMOVED));
        edited(ui);
    }
}

static void flip_scene(struct ui_ctx *ui)
{
    rig_scene_param_toggle(ui->rig, ui->link_slot, ui->link_param);
    ui_changed();
}

static void on_card_touch(struct ui_ctx *ui, const struct gesture *g)
{
    s.sel = g->tag;
    if (g->kind == GESTURE_TAP)
        open(ui, g->tag);
    else if (g->kind == GESTURE_LONG)
        remove_card(ui, g->tag);
}

static void on_scene(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP && !block_mode(ui))
        flip_scene(ui);
}

/* ---------------------------------------------------------------- text */

/* "A 0 » 100", "SEG 50 » 100", "PRESET 0 » 1" */
static void link_line(struct ui_ctx *ui, const struct control *l, char *out, unsigned size)
{
    struct rig_param p;
    char lo[16], hi[16];
    if (control_param_index(ui->rig, l, &p) < 0) {
        out[0] = 0;
        return;
    }
    param_format(&p.def, l->off, 0, lo, sizeof lo);
    param_format(&p.def, l->on, 0, hi, sizeof hi);
    char cc[12] = "";
    if (CK_IS_MIDI(l->key))
        lv_snprintf(cc, sizeof cc, "CC %d ", l->key - CK_MIDI);
    const char *pre = CK_IS_MIDI(l->key) ? cc : l->key == CK_EXP1A ? "A " : l->key == CK_EXP1B ? "B " :
                      l->key == CK_TOE ? T(MSG_CTLMAP_PREFIX_TOE) :
                      CK_PRESS_ONLY(l->key) ? "" : l->when == CW_HOLD ? T(MSG_CTLMAP_PREFIX_HOLD) :
                      l->when == CW_MOMENT ? "MOM " : CK_IS_EXT(l->key) ? "" :
                      !(l->modes & CM_STOMP) ? (l->modes & CM_SCENE ? T(MSG_LINK_PREFIX_SCENES) : "PRESET ") : "";
    lv_snprintf(out, size, "%s%s%s \xC2\xBB %s", l->flags & CF_ALT ? "F2 " : "", pre, lo, hi);
}

/* a block link: when it acts ("PRESS", "HOLD", "A ON WHEN MOVED", "CC 80") */
static void block_line(const struct control *l, char *out, unsigned size)
{
    if (CK_IS_MIDI(l->key)) {
        lv_snprintf(out, size, "CC %d", l->key - CK_MIDI);
        return;
    }
    const char *pre = l->key == CK_EXP1A ? "A " : l->key == CK_EXP1B ? "B " : "";
    if (CK_IS_PEDAL(l->key))
        lv_snprintf(out, size, "%s%s", pre, T(l->arg ? MSG_CTL_ON_MOVE : MSG_CTL_WITH_GROUP));
    else if (l->key == CK_TOE)
        lv_snprintf(out, size, "%s", T(MSG_COMMON_WHEN_PRESS));
    else
        lv_snprintf(out, size, "%s%s", l->flags & CF_ALT ? "F2 " : "",
                    T(l->when == CW_HOLD ? MSG_COMMON_WHEN_HOLD : l->when == CW_MOMENT ? MSG_TARGET_WHEN_DOWN
                                                                                       : MSG_COMMON_WHEN_PRESS));
}

/* knob 1: another block of the chain (block mode), in chain order, not the routing ones */
static void next_block(struct ui_ctx *ui, int d)
{
    const struct preset *p = &ui->rig->preset;
    int n = p->count, at = 0;
    for (int pos = 0; pos < n; pos++)
        if (p->order[pos] == ui->link_slot)
            at = pos;
    for (int step = 1; step <= n; step++) {
        int slot = p->order[((at + d * step) % n + n) % n];
        if (rig_slot_used(ui->rig, slot) && !rig_is_routing(ui->rig, slot)) {
            ui->link_slot = slot;
            return;
        }
    }
}

/* ---------------------------------------------------------------- screen */

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    for (int i = 0; i < CARDS; i++) {
        struct card *c = &s.cards[i];
        int x, y;
        cell(i, &x, &y);
        c->box = theme_box(root, x, y, CARD_W, CARD_H, C_BG);
        gesture_bind_hold(c->box, on_card_touch, i, 0);
        lv_obj_set_style_radius(c->box, 3, 0);
        lv_obj_set_style_border_width(c->box, 2, 0);
        lv_obj_set_style_outline_color(c->box, rgb(C_ACCENT), 0);
        lv_obj_set_style_outline_pad(c->box, 2, 0);
        c->key = theme_label(c->box, pedal_card(i) ? &font_value_20 : &font_letter_26, C_TEXT, 0);
        lv_obj_set_pos(c->key, CARD_PAD, pedal_card(i) ? CARD_PAD : CARD_PAD - 6);
        lv_label_set_text_static(c->key, card_name[i]);

        for (int n = 0; n < 2; n++) {
            c->line[n] = theme_label(c->box, n ? &font_body_14 : &font_value_20, C_OFF, 0);
            lv_obj_set_width(c->line[n], CARD_W - 2 * CARD_PAD - 4);
            lv_obj_set_height(c->line[n], lv_font_get_line_height(n ? &font_body_14 : &font_value_20));
            lv_label_set_long_mode(c->line[n], LV_LABEL_LONG_DOT);
            lv_obj_set_pos(c->line[n], CARD_PAD, LINE_Y + n * (LINE_H + 6));
        }
    }
    s.scene = theme_box(root, UI_PAD, BAR_Y, SCENE_W, BAR_H, C_BG);
    lv_obj_set_style_radius(s.scene, 3, 0);
    lv_obj_set_style_border_width(s.scene, 2, 0);
    gesture_bind(s.scene, on_scene, 0);
    s.scene_text = theme_label(s.scene, &font_tag_12, C_LABEL, 1);
    lv_obj_center(s.scene_text);
    s.midi = theme_box(root, MIDI_X, BAR_Y, MIDI_W, BAR_H, C_BG);
    lv_obj_set_style_radius(s.midi, 3, 0);
    lv_obj_set_style_border_width(s.midi, 2, 0);
    lv_obj_set_style_outline_color(s.midi, rgb(C_ACCENT), 0);
    lv_obj_set_style_outline_pad(s.midi, 2, 0);
    gesture_bind_hold(s.midi, on_card_touch, MIDI, 0);
    s.midi_text = theme_label(s.midi, &font_tag_12, C_LABEL, 1);
    lv_obj_set_width(s.midi_text, MIDI_W - 12);
    lv_label_set_long_mode(s.midi_text, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(s.midi_text, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(s.midi_text);
    s.param_text = theme_label(root, &font_tag_12, C_LABEL, 1);
    lv_obj_set_width(s.param_text, UI_W - UI_PAD - (MIDI_X + MIDI_W + 8));
    lv_obj_set_height(s.param_text, lv_font_get_line_height(&font_tag_12));
    lv_label_set_long_mode(s.param_text, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(s.param_text, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(s.param_text, MIDI_X + MIDI_W + 8, BAR_Y + (BAR_H - 14) / 2);
    s.hint = theme_label(root, &font_tag_12, C_LABEL, 1);   /* block mode: in place of UM VALOR POR CENA */
    lv_obj_set_width(s.hint, SCENE_W);
    lv_obj_set_height(s.hint, 2 * lv_font_get_line_height(&font_tag_12));
    lv_label_set_long_mode(s.hint, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(s.hint, UI_PAD, BAR_Y + 2);
}

static void enter(struct ui_ctx *ui)
{
    ui_learn(add);
}

static void refresh(struct ui_ctx *ui)
{
    struct rig_param p;
    char title[80], label[24] = "?";
    int block = block_mode(ui);
    if (block) {
        char name[24];
        ui_slot_name(ui, ui->link_slot, name, sizeof name);
        lv_snprintf(label, sizeof label, "%s %s", ui_slot_tag(ui, ui->link_slot), name);
        lv_snprintf(title, sizeof title, T(MSG_LINK_BLOCK_TITLE), label);
    } else {
        if (param(ui, &p) >= 0)
            ui_param_label(&p, label, sizeof label);
        lv_snprintf(title, sizeof title, T(MSG_LINK_TITLE), label);
    }
    top_bar_sub(title);

    uint32_t col = rig_slot_used(ui->rig, ui->link_slot) ? theme_menu_color(ui->rig->preset.slot[ui->link_slot].menu)
                                                          : C_ACCENT;
    const struct preset_controls *c = &ui->rig->preset.controls;
    for (int i = 0; i < CARDS; i++) {
        struct card *cd = &s.cards[i];
        int k = card_link(ui, i, 0), lit = k >= 0;
        char text[32] = "", more[24] = "";
        if (lit) {
            if (block)
                block_line(&c->c[k], text, sizeof text);
            else
                link_line(ui, &c->c[k], text, sizeof text);
            int n = 0;
            for (int j = k; j >= 0; j = card_link(ui, i, j + 1))
                n++;
            if (n > 1)
                lv_snprintf(more, sizeof more, T(MSG_LINK_MORE), n - 1);
        } else {
            int others = 0;                         /* what the key does already (stomp mode) */
            for (int j = 0; j < c->count; j++)
                others += on_card(i, c->c[j].key) && (pedal_card(i) || (c->c[j].modes & CM_STOMP));
            lv_snprintf(text, sizeof text, "+");
            if (others)
                lv_snprintf(more, sizeof more, T(MSG_LINK_IN_USE), others);
        }
        theme_set_text(cd->line[0], text);
        theme_set_color(cd->line[0], lit ? C_TEXT : C_DIM);
        theme_set_text(cd->line[1], more);
        theme_set_color(cd->line[1], lit ? C_LABEL : C_DIM);

        theme_set_border(cd->box, lit ? col : 0x2A2926);
        theme_set_bg(cd->box, lit ? 0x161514 : C_BG);
        theme_set_color(cd->key, lit ? C_TEXT : C_OFF);
        lv_obj_set_style_outline_width(cd->box, i == s.sel ? 2 : 0, 0);
    }

    int m = card_link(ui, MIDI, 0);
    char mtext[40];
    lv_snprintf(mtext, sizeof mtext, "%s", T(MSG_LINK_MIDI_SEND));
    if (m >= 0) {
        int n = 0;
        for (int j = m; j >= 0; j = card_link(ui, MIDI, j + 1))
            n++;
        if (block)
            block_line(&c->c[m], mtext, sizeof mtext);
        else
            link_line(ui, &c->c[m], mtext, sizeof mtext);
        if (n > 1)
            lv_snprintf(mtext + strlen(mtext), sizeof mtext - strlen(mtext), " +%d", n - 1);
    }
    theme_set_text(s.midi_text, mtext);
    theme_set_color(s.midi_text, m >= 0 ? C_TEXT : C_LABEL);
    theme_set_border(s.midi, m >= 0 ? col : 0x2A2926);
    theme_set_bg(s.midi, m >= 0 ? 0x161514 : C_BG);
    lv_obj_set_style_outline_width(s.midi, s.sel == MIDI ? 2 : 0, 0);
    lv_obj_center(s.midi_text);

    char ptext[48];
    if (block) {                                    /* a block is on or off in each scene anyway */
        lv_obj_add_flag(s.scene, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s.hint, LV_OBJ_FLAG_HIDDEN);
        theme_set_text(s.hint, T(MSG_LINK_BLOCK_HINT));
        lv_snprintf(ptext, sizeof ptext, "%s \xC2\xB7 K1", label);
    } else {
        lv_obj_clear_flag(s.scene, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s.hint, LV_OBJ_FLAG_HIDDEN);
        int scene = rig_scene_param(ui->rig, ui->link_slot, ui->link_param);
        theme_set_text(s.scene_text, T(scene ? MSG_LINK_SCENE_YES : MSG_LINK_SCENE_NO));
        theme_set_color(s.scene_text, scene ? C_TEXT : C_LABEL);
        theme_set_border(s.scene, scene ? C_ACCENT : 0x2A2926);
        lv_obj_center(s.scene_text);
        lv_snprintf(ptext, sizeof ptext, "%s \xC2\xB7 %s \xC2\xB7 K1", ui_slot_tag(ui, ui->link_slot), label);
    }
    theme_set_text(s.param_text, ptext);
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        s.sel = ((s.sel + d) % (CARDS + 1) + CARDS + 1) % (CARDS + 1);
        ui->rev++;
        return 1;
    }
    d = ui_turned(ev, ENC_KNOB1);
    if (d && block_mode(ui)) {
        next_block(ui, d);
        ui->rev++;
        return 1;
    }
    if (d) {
        int n = rig_param_count(ui->rig, ui->link_slot);
        if (n) {
            ui->link_param = ((ui->link_param + d) % n + n) % n;
            ui->rev++;
        }
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {                 /* acts on release: held = remove */
        ui_menu_down();
        return 1;
    }
    if (ui_menu_held(ev)) {
        remove_card(ui, s.sel);
        return 1;
    }
    if (ui_menu_click(ev)) {
        open(ui, s.sel);
        return 1;
    }
    if (ui_pressed(ev, BTN_EFX)) {
        if (!block_mode(ui))
            flip_scene(ui);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_EXP) || (block_mode(ui) && ui_pressed(ev, BTN_CTRL))) {
        ui_back();
        return 1;
    }
    return 0;
}

const struct screen screen_link = { create, enter, refresh, input, 0, 0 };
