/*
 * BANK: the original's bank screen (0x0E, FUN_80002694), opened by BANK - / + with GLOBAL › PRESETS › BANK SELECT
 * on WAIT (record 0 +0x2D = 0, the factory setting) and by the BANK MENU function. One bank at a time, laid out
 * like the footswitches (as the STOMP tab): the four presets of the bank along the bottom over A-D, the banks
 * BANK - / + go to above C and D, the bank's number in the corner over A and B with the preset still playing.
 * Nothing loads until A-D choose: the preset playing goes on while the banks are looked through.
 *
 * Controls (the original's event table 0x800C1E4C): BANK - / + = the bank before / after (wrapping 01 <-> 60;
 * held: one every REPEAT_MS), A-D = load that preset of the bank and go back (on the press, like the original),
 * EXIT = back, nothing loaded. MENU or knob 1 turns = the bank, MENU press = the whole PRESETS list.
 * MIDI CC 22 / 26 and 23 / 27 = the bank after / before (ui/midi_control.c).
 * Touch: tap a preset = load it and go back; tap BANK - / + = the bank; swipe the corner sideways = the bank.
 * LEDs (ui/leds.c): all six blink cyan together at 500 ms, the playing preset's key white; the letters on the
 * cards blink with them.
 */
#include "fw/preset_format.h"
#include "fw/presets.h"
#include "platform/time.h"
#include "ui/i18n.h"
#include "ui/leds.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/top_bar.h"
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define BANKS     (PRESET_COUNT / 4)
#define KEYS      6                         /* A, B, C, D, BANK -, BANK + */
#define REPEAT_MS 200                       /* a held BANK key: a bank every so often (ui/footswitch.c's) */
#define GRID_GAP  7                         /* the STOMP tab's grid */
#define GRID_Y    (UI_TOPBAR_H + 8)
#define CARD_W    ((UI_W - 2 * UI_PAD - 3 * GRID_GAP) / 4)
#define CARD_H    ((UI_H - GRID_Y - UI_PAD - GRID_GAP) / 2)
#define CARD_PAD  8
#define CORNER_W  (2 * CARD_W + GRID_GAP)   /* over A and B */
#define COL_X     (UI_PAD + 104)            /* the playing preset, right of the bank's number */
#define COL_W     (UI_PAD + CORNER_W - COL_X)
#define C_FRAME   0x2A2926
#define C_ACTIVE  0x161514

struct card {
    lv_obj_t *box, *key, *tag, *name;
};

static struct {
    lv_obj_t *number, *playing_tag, *playing_label, *playing_name;
    struct card cards[KEYS];
    char names[4][PRESET_NAME_LEN + 1];     /* the shown bank's, as stored */
    int bank;                               /* the bank shown, 0..59 */
    int names_bank;                         /* the bank `names` holds, -1 = read again */
    int repeat;                             /* a held BANK key: -1 / +1, 0 = none */
    uint32_t repeat_at;
    int lit;                                /* the letters' blink, as the LEDs */
} s SDRAM_BSS;

static int wrap(int bank)
{
    return (bank % BANKS + BANKS) % BANKS;
}

static void set_bank(struct ui_ctx *ui, int bank)
{
    s.bank = wrap(bank);
    ui->rev++;
}

void ui_bank(int step)
{
    struct ui_ctx *ui = ui_context();
    if (ui->current == SCR_BANK) {
        set_bank(ui, s.bank + step);
        return;
    }
    s.bank = wrap(ui->rig->index / 4 + step);
    ui_go(SCR_BANK);
}

int ui_bank_shown(void)
{
    return ui_context()->current == SCR_BANK ? s.bank : -1;
}

/* preset k (0..3) of the shown bank: loaded, and back to where the screen was opened from. Back first, so a
   screen about a block of the old preset (EDIT...) closes with the load (ui_load_preset). */
static void choose(struct ui_ctx *ui, int k)
{
    int index = s.bank * 4 + k;
    ui_back();
    if (index != ui->rig->index)
        ui_load_preset(index);
}

/* ---------------------------------------------------------------- touch */

static void on_card(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_TAP)
        return;
    if (g->tag < 4)
        choose(ui, g->tag);
    else
        set_bank(ui, s.bank + (g->tag == 5 ? 1 : -1));
}

static void on_corner(struct ui_ctx *ui, const struct gesture *g)
{
    int d = g->kind == GESTURE_DRAG_END ? gesture_swipe_x(g) : 0;
    if (d)
        set_bank(ui, s.bank - d);           /* swipe left = the next bank, like turning a page */
}

/* ---------------------------------------------------------------- screen */

/* grid cell of key i: A-D in the bottom row, BANK -/+ in the top row's last two columns (the STOMP tab's) */
static void cell(int i, int *x, int *y)
{
    int col = i < 4 ? i : i - 2;
    *x = UI_PAD + col * (CARD_W + GRID_GAP);
    *y = GRID_Y + (i < 4 ? CARD_H + GRID_GAP : 0);
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    static const char *const keys[KEYS] = { "A", "B", "C", "D", "\xE2\x88\x92", "+" };
    lv_obj_t *corner = theme_box(root, UI_PAD, GRID_Y, CORNER_W, CARD_H, C_BG);
    gesture_bind(corner, on_corner, 0);
    lv_obj_t *t = theme_label(corner, &font_tag_12, C_LABEL, 1);
    lv_label_set_text(t, T(MSG_BANK_TITLE));
    lv_obj_set_pos(t, 0, 0);
    s.number = theme_label(corner, &font_hero_76, C_ACCENT, -1);
    lv_obj_set_pos(s.number, 0, 18);
    s.playing_tag = theme_label(corner, &font_tag_12, C_OFF, 1);
    lv_label_set_text(s.playing_tag, T(MSG_BANK_PLAYING));
    lv_obj_set_pos(s.playing_tag, COL_X - UI_PAD, 0);
    s.playing_label = theme_label(corner, &font_value_20, C_ACCENT, 0);
    lv_obj_set_pos(s.playing_label, COL_X - UI_PAD, 18);
    s.playing_name = theme_label(corner, &font_body_14, C_LABEL, 0);
    lv_obj_set_width(s.playing_name, COL_W);
    lv_label_set_long_mode(s.playing_name, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_max_height(s.playing_name, CARD_H - 46, 0);
    lv_obj_set_pos(s.playing_name, COL_X - UI_PAD, 46);

    for (int i = 0; i < KEYS; i++) {
        struct card *c = &s.cards[i];
        int x, y;
        cell(i, &x, &y);
        c->box = theme_box(root, x, y, CARD_W, CARD_H, C_BG);
        gesture_bind(c->box, on_card, i);
        lv_obj_set_style_radius(c->box, 3, 0);
        lv_obj_set_style_border_width(c->box, 2, 0);
        c->key = theme_label(c->box, &font_letter_26, C_TEXT, 0);
        lv_obj_set_pos(c->key, CARD_PAD, CARD_PAD - 6);
        lv_label_set_text_static(c->key, keys[i]);
        c->tag = theme_label(c->box, &font_tag_12, C_OFF, 1);
        lv_obj_align(c->tag, LV_ALIGN_TOP_RIGHT, -CARD_PAD, CARD_PAD);
        c->name = theme_label(c->box, &font_value_20, C_TEXT, 0);
        lv_obj_set_width(c->name, CARD_W - 2 * CARD_PAD - 4);
        lv_label_set_long_mode(c->name, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_max_height(c->name, 2 * lv_font_get_line_height(&font_value_20), 0);
        lv_obj_align(c->name, LV_ALIGN_BOTTOM_LEFT, CARD_PAD - 2, -CARD_PAD + 2);
    }
}

static void enter(struct ui_ctx *ui)
{
    (void)ui;
    s.repeat = 0;
    s.names_bank = -1;                      /* a save or a rename since: read again */
    s.lit = -1;
}

/* the letters blink with the LEDs: lit = text colour, else dim; the playing preset's in amber */
static void blink(const struct ui_ctx *ui)
{
    int lit = leds_bank_lit();
    if (lit == s.lit)
        return;
    s.lit = lit;
    for (int i = 0; i < KEYS; i++) {
        int playing = i < 4 && s.bank * 4 + i == ui->rig->index;
        theme_set_color(s.cards[i].key, !lit ? C_OFF : playing ? C_ACCENT : C_TEXT);
    }
}

static void refresh(struct ui_ctx *ui)
{
    const struct rig *r = ui->rig;
    char text[PRESET_NAME_LEN + 8], label[8];
    top_bar_sub(T(MSG_BANK_TITLE));
    if (s.names_bank != s.bank) {
        for (int k = 0; k < 4; k++)
            presets_name(&r->src, s.bank * 4 + k, s.names[k]);
        s.names_bank = s.bank;
    }
    lv_snprintf(text, sizeof text, "%02d", s.bank + 1);
    theme_set_text(s.number, text);
    preset_label(r->index, label);
    theme_set_text(s.playing_label, label);
    lv_snprintf(text, sizeof text, "%s%s", r->preset.name, r->dirty ? "*" : "");
    theme_set_text(s.playing_name, text);

    for (int k = 0; k < 4; k++) {
        struct card *c = &s.cards[k];
        int i = s.bank * 4 + k, playing = i == r->index;
        const char *name = playing ? r->preset.name : s.names[k];  /* the playing one: as edited */
        if (name[0])
            lv_snprintf(text, sizeof text, "%s%s", name, playing && r->dirty ? "*" : "");
        else
            lv_snprintf(text, sizeof text, "%s", T(MSG_SCREENS_EMPTY));
        theme_set_text(c->name, text);
        theme_set_color(c->name, playing ? C_ACCENT : name[0] ? C_TEXT : C_DIM);
        preset_label(i, label);
        theme_set_text(c->tag, label);
        theme_set_color(c->tag, playing ? C_ACCENT : C_OFF);
        theme_set_bg(c->box, playing ? C_ACTIVE : C_BG);
        theme_set_border(c->box, playing ? C_ACCENT : C_FRAME);
    }
    for (int k = 4; k < KEYS; k++) {        /* where BANK - / + go */
        struct card *c = &s.cards[k];
        lv_snprintf(text, sizeof text, T(MSG_BANK_TO), wrap(s.bank + (k == 5 ? 1 : -1)) + 1);
        theme_set_text(c->name, text);
        theme_set_color(c->name, C_LABEL);
        theme_set_text(c->tag, "");
        theme_set_bg(c->box, C_BG);
        theme_set_border(c->box, C_FRAME);
    }
    s.lit = -1;                             /* the letters' colours again */
    blink(ui);
}

/* footswitch k (0..3 = A..D, 4 = BANK -, 5 = BANK +), -1 = another control */
static int key(const struct input_event *ev)
{
    static const uint32_t keys[KEYS] = { BTN_FS_A, BTN_FS_B, BTN_FS_C, BTN_FS_D, BTN_BANK_DOWN, BTN_BANK_UP };
    if (ev->type == IN_TURN)
        return -1;
    for (int k = 0; k < KEYS; k++)
        if (keys[k] == 1u << ev->id)
            return k;
    return -1;
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int k = key(ev);
    if (k >= 0) {
        int d = k == 5 ? 1 : -1;
        if (ev->type == IN_PRESS) {
            if (k < 4)
                choose(ui, k);
            else
                set_bank(ui, s.bank + d);
        } else if (ev->type == IN_HOLD && k >= 4) {
            /* held: one bank after another, also the key that opened the screen (the original's repeat event,
               0x51402 / 0x51502); a key whose long press opened it repeats through ui/footswitch.c instead */
            s.repeat = d;
            s.repeat_at = time_ms() + REPEAT_MS;
        } else if (ev->type == IN_RELEASE && k >= 4) {
            s.repeat = 0;
        }
        return 1;
    }
    int d = ui_turned(ev, ENC_MENU);
    if (!d)
        d = ui_turned(ev, ENC_KNOB1);
    if (d) {
        set_bank(ui, s.bank + d);
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {         /* the whole list instead */
        ui_back();
        ui_go(SCR_PRESETS);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT)) {
        ui_back();
        return 1;
    }
    return 0;
}

static void tick(struct ui_ctx *ui)
{
    if (s.repeat && (int32_t)(time_ms() - s.repeat_at) >= 0) {
        s.repeat_at += REPEAT_MS;
        set_bank(ui, s.bank + s.repeat);
    }
    blink(ui);
}

const struct screen screen_bank = { create, enter, refresh, input, 0, tick };
