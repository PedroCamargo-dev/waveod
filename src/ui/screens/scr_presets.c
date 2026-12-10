/*
 * PRESETS (the original's bank screen; waveod has a list): the 240 presets as 60 banks of four, a row per bank
 * with A-D like the footswitches. The playing preset is amber, the cursor a white ring; the bar says what plays.
 *
 * Opened by: a tap on the preset in the top bar or on the name on the PRESET tab, the footswitch function BANCOS,
 * MIDI CC 26-28.
 *
 * Controls: MENU turns = cursor, knob 1 = cursor a bank down / up, MENU press = load the cursor's preset (the list
 * stays), EXIT = back, EFX = the chain tab.
 * Footswitches (the original's bank menu): BANK - / + = the cursor a bank down / up (nothing loads), A-D = load
 * that preset of the cursor's bank and go back. LEDs: BANK - / + blinking cyan, A-D cyan, the active preset's
 * key white (ui/leds.c).
 * Touch: tap a preset = load it (the list stays), drag the list up / down = scroll it.
 */
#include "fw/presets.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/top_bar.h"
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define BANKS     (PRESET_COUNT / 4)
#define HEAD_Y    (UI_TOPBAR_H + 2)
#define HEAD_H    14
#define LIST_Y    (HEAD_Y + HEAD_H + 5)
#define ROWS      5
#define CELL_H    35                        /* two lines of a long name */
#define ROW_H     (CELL_H + 5)
#define BANK_W    30
#define GAP       UI_GAP
#define CELL_X    (UI_GUTTER + BANK_W + GAP)
#define CELL_W    ((UI_W - UI_GUTTER - CELL_X - 3 * GAP) / 4)
#define RING      2                         /* the cells' border: their ground, white under the cursor */
#define IN_X      9                         /* the name from the cell's edge */
#define NAME_W    (CELL_W - 2 * IN_X)
#define TRACK_X   (UI_W - UI_GUTTER + 4)    /* the scroll mark, in the right gutter */
#define TRACK_H   (ROWS * ROW_H - 5)

static struct {
    lv_obj_t *bank[ROWS], *cell[ROWS][4], *name[ROWS][4], *track, *thumb;
    int top, drag_top;                      /* the first bank shown */
    int shown_cursor;                       /* the cursor the list last scrolled to */
    int active;                             /* the preset that was active at the last refresh */
    uint8_t down;                           /* footswitches pressed on this screen (A-D, BANK -, BANK +) */
} s SDRAM_BSS;

static int clamp_top(int top)
{
    return top < 0 ? 0 : top > BANKS - ROWS ? BANKS - ROWS : top;
}

static void set_cursor(struct ui_ctx *ui, int index)
{
    ui->preset_cursor = (index % PRESET_COUNT + PRESET_COUNT) % PRESET_COUNT;
    ui->rev++;
}

/* keep the cursor's bank in view when the cursor moves (a list scrolled by hand stays where it is) */
static void follow(struct ui_ctx *ui)
{
    if (ui->preset_cursor == s.shown_cursor)
        return;
    s.shown_cursor = ui->preset_cursor;
    int bank = ui->preset_cursor / 4;
    if (bank < s.top || bank >= s.top + ROWS)
        s.top = clamp_top(bank - ROWS / 2);
}

static void load(struct ui_ctx *ui, int index)
{
    set_cursor(ui, index);
    if (index != ui->rig->index)
        ui_load_preset(index);
}

/* ---------------------------------------------------------------- touch */

static void on_cell(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_DRAG && g->vertical) {           /* scroll */
        if (g->first)
            s.drag_top = s.top;
        s.top = clamp_top(s.drag_top - g->dy / ROW_H);
        ui->rev++;
    } else if (g->kind == GESTURE_TAP) {
        load(ui, (s.top + g->tag / 4) * 4 + g->tag % 4);
    }
}

/* ---------------------------------------------------------------- screen */

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    static const char *const letters[4] = { "A", "B", "C", "D" };
    for (int c = 0; c < 4; c++) {
        lv_obj_t *h = theme_label(root, &font_tag_15, C_SECOND, 0);
        lv_label_set_text_static(h, letters[c]);
        lv_obj_set_pos(h, CELL_X + c * (CELL_W + GAP) + IN_X, HEAD_Y);
    }
    for (int r = 0; r < ROWS; r++) {
        int y = LIST_Y + r * ROW_H;
        s.bank[r] = theme_label(root, &font_value_20, C_SECOND, 0);
        lv_obj_set_pos(s.bank[r], UI_GUTTER, y + (CELL_H - lv_font_get_line_height(&font_value_20)) / 2);
        for (int c = 0; c < 4; c++) {
            lv_obj_t *b = theme_box(root, CELL_X + c * (CELL_W + GAP), y, CELL_W, CELL_H, C_SURFACE);
            lv_obj_set_style_radius(b, R_CARD, 0);
            lv_obj_set_style_border_width(b, RING, 0);
            lv_obj_set_style_border_color(b, rgb(C_SURFACE), 0);
            gesture_bind(b, on_cell, r * 4 + c);
            s.cell[r][c] = b;
            lv_obj_t *t = theme_label(b, &font_body_16, C_PRIMARY, 0);
            lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
            lv_obj_set_width(t, NAME_W);
            lv_obj_set_x(t, IN_X - RING);
            s.name[r][c] = t;
        }
    }
    /* where the five banks shown are among the 60 */
    s.track = theme_box(root, TRACK_X, LIST_Y, 3, TRACK_H, C_SURFACE);
    lv_obj_set_style_radius(s.track, R_TILE, 0);
    s.thumb = theme_box(s.track, 0, 0, 3, TRACK_H * ROWS / BANKS, C_QUIET);
    lv_obj_set_style_radius(s.thumb, R_TILE, 0);
}

static void enter(struct ui_ctx *ui)
{
    s.down = 0;
    s.shown_cursor = -1;
    s.active = ui->rig->index;
    ui->preset_cursor = ui->rig->index;
    follow(ui);
}

static int widest_word(const char *text, const lv_font_t *f)
{
    int most = 0;
    while (*text) {
        uint32_t n = 0;
        while (text[n] && text[n] != ' ')
            n++;
        int w = lv_text_get_width(text, n, f, 0);
        most = w > most ? w : most;
        text += n;
        while (*text == ' ')
            text++;
    }
    return most;
}

/* a cell's name: one line, or two when it is long ("..." after that); a word too wide takes the smaller type
   rather than being cut in two; in the middle of the cell either way */
static void name_set(lv_obj_t *t, const char *text)
{
    const lv_font_t *f = widest_word(text, &font_body_16) > NAME_W ? &font_label_14 : &font_body_16;
    if (lv_obj_get_style_text_font(t, 0) != f)
        lv_obj_set_style_text_font(t, f, 0);
    theme_set_text(t, text);
    int lh = lv_font_get_line_height(f);
    lv_point_t size;
    lv_text_get_size(&size, text, f, 0, 0, NAME_W, LV_TEXT_FLAG_NONE);
    int h = size.y > 2 * lh ? 2 * lh : size.y < lh ? lh : size.y;
    lv_obj_set_height(t, h);
    lv_obj_set_y(t, (CELL_H - 2 * RING - h) / 2);
}

static void refresh(struct ui_ctx *ui)
{
    const struct rig *r = ui->rig;
    if (r->index != s.active) {             /* loaded here or elsewhere (MIDI, the editor): the cursor follows */
        s.active = r->index;
        ui->preset_cursor = r->index;
    }
    follow(ui);
    char text[PRESET_NAME_LEN + 64], label[8];
    preset_label(r->index, label);
    /* a playing preset without a name: "(empty)" when its place is free, else "(no name)" */
    const char *unnamed = T(r->origin == PRESET_EMPTY ? MSG_SCREENS_EMPTY : MSG_SCREENS_UNNAMED);
    lv_snprintf(text, sizeof text, T(MSG_PRESETS_NOTE), label, r->preset.name[0] ? r->preset.name : unnamed);
    top_bar_sub_note(T(MSG_MENU_CARD_PRESETS), text);
    lv_obj_set_y(s.thumb, TRACK_H * s.top / BANKS);
    for (int row = 0; row < ROWS; row++) {
        int bank = s.top + row;
        lv_snprintf(text, sizeof text, "%02d", bank + 1);
        theme_set_text(s.bank[row], text);
        theme_set_color(s.bank[row], bank == r->index / 4 ? C_ACCENT : C_SECOND);
        for (int c = 0; c < 4; c++) {
            int i = bank * 4 + c, active = i == r->index, cursor = i == ui->preset_cursor;
            /* the active one as edited, the others as stored: read every time (a table look-up), a save or the
               Studio may have changed one meanwhile */
            char stored[PRESET_NAME_LEN + 1];
            presets_name(&r->src, i, stored);
            const char *name = active ? r->preset.name : stored;
            if (name[0])
                lv_snprintf(text, sizeof text, "%s%s", name, active && r->dirty ? "*" : "");
            else
                lv_snprintf(text, sizeof text, "%s", active ? unnamed : T(MSG_SCREENS_EMPTY));
            name_set(s.name[row][c], text);
            theme_set_color(s.name[row][c], active ? C_ACCENT : name[0] ? C_PRIMARY : C_QUIET);
            uint32_t bg = active ? C_ACCENT_BG : C_SURFACE;
            theme_set_bg(s.cell[row][c], bg);
            theme_set_border(s.cell[row][c], cursor ? C_PRIMARY : bg);     /* the cursor: the ring only */
        }
    }
}

/* footswitch k (0..3 = A..D, 4 = BANK -, 5 = BANK +) of this screen, -1 = another control */
static int key(const struct input_event *ev)
{
    static const uint32_t keys[6] = { BTN_FS_A, BTN_FS_B, BTN_FS_C, BTN_FS_D, BTN_BANK_DOWN, BTN_BANK_UP };
    if (ev->type == IN_TURN)
        return -1;
    for (int k = 0; k < 6; k++)
        if (keys[k] == 1u << ev->id)
            return k;
    return -1;
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int k = key(ev);
    if (k >= 0) {
        uint8_t bit = (uint8_t)(1u << k);
        if (ev->type == IN_PRESS) {
            s.down |= bit;
            if (k >= 4)
                set_cursor(ui, ui->preset_cursor + (k == 5 ? 4 : -4));
        } else if (ev->type == IN_RELEASE && (s.down & bit)) {   /* pressed here (not the key that opened us) */
            s.down &= (uint8_t)~bit;
            if (k < 4) {
                load(ui, ui->preset_cursor / 4 * 4 + k);
                ui_back();
            }
        }
        return 1;
    }
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        set_cursor(ui, ui->preset_cursor + d);
        return 1;
    }
    if ((d = ui_turned(ev, ENC_KNOB1))) {
        set_cursor(ui, ui->preset_cursor + 4 * d);
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        load(ui, ui->preset_cursor);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT)) {
        ui_back();
        return 1;
    }
    return 0;
}

const struct screen screen_presets = { create, enter, refresh, input };
