/*
 * 02 Stomp (tab STOMP), the face perforated by dots: the preset's number and name in the corner over A and B,
 * BANK - and BANK + beside it, and A-D along the bottom as four cards laid like the footswitches, each with its
 * number in a badge of the key's colour (1-4; 5 and 6 on the banks), the block's cell over its name centred in
 * the card and a bar along it while the block is on.
 *
 * Controls: footswitches (ui/footswitch.c), MENU press or EFX = chain tab, CTRL = the footswitches and pedals
 * (scr_control_map.c), knobs 1-3 = quick knobs (same as the home screen).
 * Touch: a card is its footswitch: tap = step on it, hold = its detail (a bar fills along its bottom): the block
 * selected on the chain, or the key's links (CONTROLES) when it has no block.
 */
#include "model/control.h"
#include "model/settings.h"
#include "ui/footswitch.h"
#include "ui/i18n.h"
#include "ui/leds.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/fs_keys.h"
#include "ui/widgets/home_card.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define AVAIL_W    (UI_W - 2 * UI_GUTTER)
#define GAP        8
#define TOP_Y      (UI_TOPBAR_H + 4)
#define TOP_H      80
#define PRESET_W   224
#define BANK_W     ((AVAIL_W - PRESET_W - 2 * GAP) / 2)
#define BANK_X(i)  (UI_GUTTER + PRESET_W + GAP + (i) * (BANK_W + GAP))
#define KEYS_Y     (TOP_Y + TOP_H + 8)
#define KEY_H      (UI_H - 10 - KEYS_Y)
#define KEY_W      ((AVAIL_W - 3 * GAP) / 4)
#define KEY_X(i)   (UI_GUTTER + (i) * (KEY_W + GAP))
#define INSET      14

static struct {
    lv_obj_t *preset, *number, *pname;
    struct home_card bank[2];
    struct home_card keys[4];
} s SDRAM_BSS;

static const char *const keys[4] = { "A", "B", "C", "D" };

/* a card is its footswitch: tap = step on it, hold = its detail (the block's edit screen, else the key's links) */
static void on_card(struct ui_ctx *ui, const struct gesture *g)
{
    int slot = ui->assign.stomp[g->tag].slot;
    if (g->kind == GESTURE_TAP) {
        footswitch_press(ui, g->tag);
        ui_changed();
    } else if (g->kind == GESTURE_LONG) {
        if (slot >= 0 && rig_slot_used(ui->rig, slot))
            for (int pos = 0; pos < ui->rig->preset.count; pos++)
                if (ui->rig->preset.order[pos] == slot) {
                    ui_edit(pos);
                    return;
                }
        ui_controls(g->tag, CM_STOMP, -1);
    }
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    static const char *const numbers[6] = { "1", "2", "3", "4", "5", "6" };
    theme_face(root);

    s.preset = theme_frame(root, UI_GUTTER, TOP_Y, PRESET_W, TOP_H, R_ROUND, C_OUTLINE);
    s.number = theme_label(s.preset, &font_stencil_30, C_ACCENT_INK, 0);
    lv_obj_set_width(s.number, PRESET_W - 2 * INSET);
    lv_obj_set_style_text_align(s.number, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s.number, INSET, 12);
    s.pname = theme_label(s.preset, &font_body_16, C_PRIMARY, 0);
    theme_one_line(s.pname, PRESET_W - 2 * INSET);
    lv_obj_set_style_text_align(s.pname, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s.pname, INSET, 44);

    for (int i = 0; i < 2; i++) {                   /* BANK - / BANK + */
        home_card_create(&s.bank[i], root, numbers[4 + i], BANK_X(i), TOP_Y, BANK_W, TOP_H, &font_value_20, 0);
        gesture_bind_hold(s.bank[i].box, on_card, 4 + i, 0);
    }
    for (int i = 0; i < 4; i++) {                   /* A-D */
        home_card_create(&s.keys[i], root, numbers[i], KEY_X(i), KEYS_Y, KEY_W, KEY_H, &font_value_26,
                         HC_CELL | HC_BAR);
        gesture_bind_hold(s.keys[i].box, on_card, i, 0);
    }
}

/* a key's card as the pedal plays it: the cell it switches, the block's tag, its colour, on / off, the bar */
static void refresh_key(struct ui_ctx *ui, struct home_card *c, int key)
{
    const struct control *l = control_first(ui->rig, key, CM_STOMP, 0, CA_NONE);
    int slot = ui->assign.stomp[key].slot;
    const char *tag = slot >= 0 && rig_slot_used(ui->rig, slot) ? ui_slot_tag(ui, slot) : 0;
    char cell[16] = "", name[48];
    if (tag) {
        for (int i = 0; i < ui->topo.count; i++)
            if (ui->topo.node[i].slot == slot && ui->topo.node[i].cell >= 0)
                lv_snprintf(cell, sizeof cell, "%c%d", ui->topo.node[i].row ? 'B' : 'A',
                            ui->topo.node[i].gcol + 1);
        lv_snprintf(name, sizeof name, "%s", tag);
    } else {
        fs_key_text(ui, key, CM_STOMP, 0, name, sizeof name);
    }
    int on = l != 0 && control_state(ui->rig, key, CM_STOMP, 0) == 1;
    int empty = !l || l->action == CA_NOTHING;
    home_card_set(c, cell, name, on, 0);
    home_card_badge(c, leds_key_colour(ui, key));
    if (empty)
        home_card_dim(c);                       /* unassigned key: dim entire card for visual distinction */
}

static void refresh(struct ui_ctx *ui)
{
    const struct rig *r = ui->rig;
    char label[8], name[PRESET_NAME_LEN + 1];
    top_bar_tabs(SCR_STOMP);
    preset_label(r->index, label);
    theme_set_text(s.number, label);
    lv_snprintf(name, sizeof name, "%s", r->preset.name[0] ? r->preset.name : T(MSG_SCREENS_EMPTY));
    theme_set_text(s.pname, name);
    theme_set_color(s.pname, r->preset.name[0] ? C_PRIMARY : C_QUIET);

    for (int i = 0; i < 2; i++) {                   /* the bank keys: their names while they step the bank, else
                                                       what they do (a preset may remap them); dimmer border separates
                                                       bank cards from key cards A-D */
        const struct control *l = control_first(r, 4 + i, CM_STOMP, 0, CA_NONE);
        char what[40];
        int bank_step = l && l->action == CA_FN && (l->arg == FSF_BANK_DOWN || l->arg == FSF_BANK_UP);
        if (bank_step || !l || l->action == CA_NOTHING)
            home_card_set(&s.bank[i], "", ui_key_name(4 + i), 0, 0);
        else {
            fs_key_text(ui, 4 + i, CM_STOMP, 0, what, sizeof what);
            home_card_set(&s.bank[i], "", what, 0, 0);
        }
        int col = control_colour(r, 4 + i, CM_STOMP, 0);
        home_card_badge(&s.bank[i], col ? theme_led_colour(col) : 0);
        theme_set_border(s.bank[i].box, C_EDGE);
        theme_set_color(s.bank[i].name, C_SECOND);
    }
    for (int i = 0; i < 4; i++)
        refresh_key(ui, &s.keys[i], i);
}

/* knobs, MENU and EFX behave as on the preset tab; EXIT stays (this is home in stomp mode) */
static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    if (ui_pressed(ev, BTN_CTRL)) {
        ui_go(SCR_CONTROL_MAP);
        return 1;
    }
    return screen_preset.input(ui, ev);
}

const struct screen screen_stomp = { create, 0, refresh, input };
