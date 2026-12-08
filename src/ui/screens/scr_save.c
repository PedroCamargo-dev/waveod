/*
 * Save: choose where the edited preset goes, then save (or swap). A card with the destination (its number, the
 * preset there now and what saving does to it, < > beside it), a card with the name it is saved under (tap = the
 * keyboard) and the bank (knob 2), and Cancel / Swap / Save along the bottom; the bar says which preset is saved.
 *
 * Controls: MENU or knob 1 turns = destination, knob 2 = destination bank, footswitches A-D = letter in the
 * destination bank, BANK up / down = bank, CTRL = name, MENU press or SAVE = save, EFX = swap (the edited preset
 * goes to the destination, the destination's preset to where it came from), EXIT = cancel.
 * Touch: Save / Swap / Name / Cancel, the < > buttons (held: one step too), swipe the destination card sideways
 * (one preset) or up / down (bank); ‹ = cancel.
 */
#include "fw/presets.h"
#include "ui/i18n.h"
#include "ui/images/icons.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/top_bar.h"
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define CARD_X    UI_GUTTER
#define CARD_W    (UI_W - 2 * UI_GUTTER)
#define DEST_Y    (UI_TOPBAR_H + 2)
#define DEST_H    70
#define RING      2                         /* the destination's white ring: the MENU knob moves it */
#define NUM_X     12                        /* the number from the card's inner edge */
#define ARROW_HIT 44                        /* < and >: taps over the card's height, a 32 px circle drawn */
#define ARROW_D   32
#define ARROWS_X  (CARD_W - 2 * RING - 6 - 2 * ARROW_HIT)
#define ROWS_Y    (DEST_Y + DEST_H + UI_GAP)
#define ROW_H     36
#define ROW_PAD   12
#define BTN_H     44
#define BTN_Y     (UI_H - 8 - BTN_H)
#define BTN_GAP   8
#define LH_12     14
#define LH_20     24

enum { B_CANCEL, B_SWAP, B_SAVE, BUTTONS };

static struct {
    lv_obj_t *dest, *number, *to, *name, *state;
    lv_obj_t *name_value, *name_arrow, *bank_value, *bank_hint;
    lv_obj_t *btn[BUTTONS], *btn_text[BUTTONS];
} s SDRAM_BSS;

static void move(struct ui_ctx *ui, int d)
{
    ui->save_target = ((ui->save_target + d) % PRESET_COUNT + PRESET_COUNT) % PRESET_COUNT;
    ui->rev++;
}

static void leave(struct ui_ctx *ui)
{
    (void)ui;
    ui_back();
}

static void save(struct ui_ctx *ui)
{
    char label[8], text[48];
    theme_set_text(s.btn_text[B_SAVE], T(MSG_SAVE_SAVING));
    lv_obj_center(s.btn_text[B_SAVE]);
    lv_refr_now(NULL);                      /* the write blocks the loop for a moment */
    preset_label(ui->save_target, label);
    if (rig_save(ui->rig, ui->save_target) == 0) {
        lv_snprintf(text, sizeof text, T(MSG_SAVE_SAVED), label);
        ui_changed();
        ui_toast(text);
        leave(ui);
    }
    ui->rev++;                              /* the button's word again */
}

static void swap(struct ui_ctx *ui)
{
    char from[8], to[8], text[48];
    if (ui->save_target == ui->rig->index) {
        ui_toast(T(MSG_SAVE_PICK_OTHER));
        return;
    }
    preset_label(ui->rig->index, from);
    preset_label(ui->save_target, to);
    theme_set_text(s.btn_text[B_SAVE], T(MSG_SAVE_SAVING));
    lv_obj_center(s.btn_text[B_SAVE]);
    lv_refr_now(NULL);
    if (rig_swap(ui->rig, ui->save_target) == 0) {
        lv_snprintf(text, sizeof text, T(MSG_SAVE_SWAPPED), from, to);
        ui_changed();
        ui_toast(text);
        leave(ui);
    }
    ui->rev++;
}

/* ---------------------------------------------------------------- touch */

static void on_dest(struct ui_ctx *ui, const struct gesture *g)
{
    int d = gesture_swipe_x(g);
    if (d)
        move(ui, -d);                       /* finger to the left = next */
    d = gesture_swipe_y(g);
    if (d)
        move(ui, d < 0 ? 4 : -4);
}

static void on_arrow(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP || g->kind == GESTURE_LONG)
        move(ui, g->tag);
    else
        on_dest(ui, g);                     /* a swipe that starts on an arrow is the card's */
}

static void on_name(struct ui_ctx *ui, const struct gesture *g)
{
    (void)ui;
    if (g->kind == GESTURE_TAP)
        ui_go(SCR_NAME);
}

static void on_button(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_TAP)
        return;
    if (g->tag == B_SAVE)
        save(ui);
    else if (g->tag == B_SWAP)
        swap(ui);
    else
        leave(ui);
}

/* ---------------------------------------------------------------- drawing */

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    /* the destination: children sit inside the ring */
    s.dest = theme_box(root, CARD_X, DEST_Y, CARD_W, DEST_H, C_SURFACE);
    lv_obj_set_style_radius(s.dest, R_CARD, 0);
    lv_obj_set_style_border_width(s.dest, RING, 0);
    lv_obj_set_style_border_color(s.dest, rgb(C_PRIMARY), 0);
    gesture_bind(s.dest, on_dest, 0);
    s.number = theme_label(s.dest, &font_title_40, C_ACCENT, 0);
    lv_obj_set_pos(s.number, NUM_X - RING, (DEST_H - 2 * RING - lv_font_get_line_height(&font_title_40)) / 2);
    int top = (DEST_H - 2 * RING - (2 * LH_12 + LH_20)) / 2;
    s.to = theme_label(s.dest, &font_label_12, C_SECOND, 0);
    lv_label_set_text(s.to, T(MSG_SAVE_TO));
    lv_obj_set_y(s.to, top);
    s.name = theme_label(s.dest, &font_value_20, C_PRIMARY, 0);
    theme_one_line(s.name, 100);
    lv_obj_set_y(s.name, top + LH_12);
    s.state = theme_label(s.dest, &font_label_12, C_SECOND, 0);
    theme_one_line(s.state, 100);
    lv_obj_set_y(s.state, top + LH_12 + LH_20);
    for (int i = 0; i < 2; i++) {
        lv_obj_t *hit = theme_box(s.dest, ARROWS_X + i * ARROW_HIT, 0, ARROW_HIT, DEST_H - 2 * RING, C_SURFACE);
        lv_obj_set_style_bg_opa(hit, LV_OPA_TRANSP, 0);
        gesture_bind(hit, on_arrow, i ? 1 : -1);
        lv_obj_t *dot = theme_box(hit, (ARROW_HIT - ARROW_D) / 2, (DEST_H - 2 * RING - ARROW_D) / 2, ARROW_D, ARROW_D,
                                  C_RAISED);
        lv_obj_set_style_radius(dot, R_ROUND, 0);
        lv_obj_center(theme_icon(dot, i ? &icon_next_16 : &icon_prev_16, C_PRIMARY));
    }

    /* the name it is saved under (tap = the keyboard), the bank (knob 2) */
    lv_obj_t *rows = theme_box(root, CARD_X, ROWS_Y, CARD_W, 2 * ROW_H + 1, C_SURFACE);
    lv_obj_set_style_radius(rows, R_CARD, 0);
    lv_obj_t *row = theme_box(rows, 0, 0, CARD_W, ROW_H, C_SURFACE);
    lv_obj_set_style_radius(row, R_CARD, 0);
    lv_obj_set_style_bg_color(row, rgb(C_RAISED), LV_STATE_PRESSED);
    gesture_bind(row, on_name, 0);
    lv_obj_t *t = theme_label(row, &font_body_14, C_PRIMARY, 0);
    lv_label_set_text(t, T(MSG_SAVE_ROW_NAME));
    lv_obj_align(t, LV_ALIGN_LEFT_MID, ROW_PAD, 0);
    s.name_arrow = theme_icon(row, &icon_next_12, C_SECOND);
    lv_obj_align(s.name_arrow, LV_ALIGN_RIGHT_MID, -ROW_PAD + 3, 0);
    s.name_value = theme_label(row, &font_body_14, C_SECOND, 0);
    theme_one_line(s.name_value, CARD_W / 2);
    lv_obj_set_style_text_align(s.name_value, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(s.name_value, LV_ALIGN_RIGHT_MID, -ROW_PAD - 14, 0);
    theme_box(rows, ROW_PAD, ROW_H, CARD_W - ROW_PAD, 1, C_RAISED);
    t = theme_label(rows, &font_body_14, C_PRIMARY, 0);
    lv_label_set_text(t, T(MSG_BANK_WORD));
    lv_obj_set_pos(t, ROW_PAD, ROW_H + 1 + (ROW_H - 17) / 2);
    s.bank_hint = theme_label(rows, &font_label_12, C_QUIET, 0);
    lv_label_set_text(s.bank_hint, T(MSG_SAVE_KNOB2));
    lv_obj_align(s.bank_hint, LV_ALIGN_TOP_RIGHT, -ROW_PAD, ROW_H + 1 + (ROW_H - LH_12) / 2);
    s.bank_value = theme_label(rows, &font_body_14, C_SECOND, 0);

    /* Cancel, Swap, Save */
    static const uint16_t words[BUTTONS] = { MSG_SAVE_CANCEL, MSG_SAVE_SWAP_BTN, MSG_SAVE_BAR };
    for (int i = 0; i < BUTTONS; i++) {
        int x = CARD_X + i * (CARD_W + BTN_GAP) / BUTTONS;
        int w = CARD_X + (i + 1) * (CARD_W + BTN_GAP) / BUTTONS - BTN_GAP - x;
        int save = i == B_SAVE;
        lv_obj_t *b = theme_box(root, x, BTN_Y, w, BTN_H, save ? C_ACCENT : C_SURFACE);
        lv_obj_set_style_radius(b, R_CARD, 0);
        lv_obj_set_style_bg_color(b, rgb(save ? C_PRIMARY : C_RAISED), LV_STATE_PRESSED);
        gesture_bind(b, on_button, i);
        s.btn[i] = b;
        s.btn_text[i] = theme_label(b, &font_body_14, save ? C_BG : C_PRIMARY, 0);
        theme_one_line(s.btn_text[i], w - 16);
        lv_obj_set_style_text_align(s.btn_text[i], LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_text(s.btn_text[i], T(words[i]));
        lv_obj_center(s.btn_text[i]);
    }
}

static void refresh(struct ui_ctx *ui)
{
    const struct rig *r = ui->rig;
    char text[PRESET_NAME_LEN + 64], label[8], name[PRESET_NAME_LEN + 1];
    const char *own = r->preset.name[0] ? r->preset.name : T(MSG_SCREENS_UNNAMED);
    preset_label(r->index, label);
    lv_snprintf(text, sizeof text, T(r->dirty ? MSG_SAVE_NOTE_CHANGED : MSG_SAVE_NOTE), label, own);
    top_bar_sub_note(T(MSG_SAVE_BAR), text);

    /* the destination: what is there and what saving does to it */
    int t = ui->save_target, same = t == r->index;
    preset_label(t, label);
    theme_set_text(s.number, label);
    enum preset_origin origin = presets_origin(&r->src, t);
    presets_name(&r->src, t, name);
    int empty = !same && origin == PRESET_EMPTY;
    const char *there = same ? own : empty ? T(MSG_SCREENS_EMPTY) : name[0] ? name : T(MSG_SCREENS_UNNAMED);
    theme_set_text(s.name, there);
    theme_set_color(s.name, empty || (same && !r->preset.name[0]) ? C_QUIET : C_PRIMARY);
    if (same)
        lv_snprintf(text, sizeof text, "%s", T(MSG_SAVE_SAME));
    else if (empty)
        lv_snprintf(text, sizeof text, "%s", T(MSG_SAVE_FREE));
    else if (origin == PRESET_FACTORY)          /* its name is on the line above: room for the words */
        lv_snprintf(text, sizeof text, "%s", T(MSG_SAVE_REPLACES_FACTORY));
    else
        lv_snprintf(text, sizeof text, T(MSG_SAVE_REPLACES_USER), there);
    theme_set_text(s.state, text);
    theme_set_color(s.state, same || empty ? C_SECOND : C_ACCENT);
    lv_obj_update_layout(s.number);
    int x = NUM_X - RING + lv_obj_get_width(s.number) + 12, w = ARROWS_X - x - 4;
    lv_obj_set_x(s.to, x);
    lv_obj_set_x(s.name, x);
    lv_obj_set_width(s.name, w);
    lv_obj_set_x(s.state, x);
    lv_obj_set_width(s.state, w);

    /* the name it goes under, the bank */
    theme_set_text(s.name_value, own);
    theme_set_color(s.name_value, r->preset.name[0] ? C_SECOND : C_QUIET);
    lv_snprintf(text, sizeof text, "%02d", t / 4 + 1);
    theme_set_text(s.bank_value, text);
    lv_obj_update_layout(s.bank_hint);
    lv_obj_align_to(s.bank_value, s.bank_hint, LV_ALIGN_OUT_LEFT_MID, -8, 0);

    /* Swap: quiet on the preset's own place (EFX there says why); Save says when it replaces */
    theme_set_text(s.btn_text[B_SWAP], T(same || empty ? MSG_SAVE_SWAP_BTN : MSG_SAVE_SWAP_TWO));
    theme_set_bg(s.btn[B_SWAP], same ? C_SUNK : C_SURFACE);
    theme_set_color(s.btn_text[B_SWAP], same ? C_QUIET : C_PRIMARY);
    theme_set_text(s.btn_text[B_SAVE], T(same || empty ? MSG_SAVE_BAR : MSG_SAVE_REPLACE));
    theme_set_text(s.btn_text[B_CANCEL], T(MSG_SAVE_CANCEL));
    for (int i = 0; i < BUTTONS; i++)
        lv_obj_center(s.btn_text[i]);
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU) + ui_turned(ev, ENC_KNOB1);
    if (d) {
        move(ui, d);
        return 1;
    }
    d = ui_turned(ev, ENC_KNOB2);
    if (d) {
        move(ui, 4 * d);
        return 1;
    }
    if (ev->type != IN_PRESS)
        return 0;
    uint32_t b = 1u << ev->id;
    if (b & (BTN_FS_A | BTN_FS_B | BTN_FS_C | BTN_FS_D)) {
        int letter = b == BTN_FS_A ? 0 : b == BTN_FS_B ? 1 : b == BTN_FS_C ? 2 : 3;
        ui->save_target = ui->save_target / 4 * 4 + letter;
        ui->rev++;
        return 1;
    }
    if (b == BTN_BANK_UP || b == BTN_BANK_DOWN) {
        move(ui, b == BTN_BANK_UP ? 4 : -4);
        return 1;
    }
    if (b == BTN_MENU || b == BTN_SAVE) {
        save(ui);
        return 1;
    }
    if (b == BTN_CTRL) {
        ui_go(SCR_NAME);
        return 1;
    }
    if (b == BTN_EFX) {
        swap(ui);
        return 1;
    }
    if (b == BTN_EXIT) {
        leave(ui);
        return 1;
    }
    return 0;
}

const struct screen screen_save = { create, 0, refresh, input };
