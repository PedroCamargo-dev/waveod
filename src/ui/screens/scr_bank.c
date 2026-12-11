/*
 * BANK: the original's bank screen (0x0E, FUN_80002694), opened by BANK - / + with GLOBAL › PRESETS › BANK SELECT
 * on WAIT (record 0 +0x2D = 0, the factory setting) and by the BANK MENU function. One bank at a time, laid out
 * like the footswitches (the STOMP tab's cards, ui/widgets/fs_keys.h): the four presets of the bank along the bottom
 * over A-D, the banks BANK - / + go to above C and D, the bank's number in the corner over A and B with the preset
 * still playing. Nothing loads until A-D choose: the preset playing goes on while the banks are looked through.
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
#include "ui/widgets/fs_keys.h"
#include "ui/widgets/top_bar.h"
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define BANKS     (PRESET_COUNT / 4)
#define KEYS      6                         /* A, B, C, D, BANK -, BANK + */
#define REPEAT_MS 200                       /* a held BANK key: a bank every so often (ui/footswitch.c's) */
#define ROW_GAP   8
#define KEYS_Y    (FS_HEAD_Y + FS_HEAD_H + ROW_GAP)
#define KEYS_H    (UI_H - 8 - KEYS_Y)
#define CORNER_X  (UI_GUTTER + 2)
#define CORNER_W  (2 * FS_COL_W + FS_COL_GAP - 2)
#define NUMBER_Y  (FS_HEAD_Y + 6)           /* the number's line, then the preset playing under it */
#define NUMBER_H  28
#define C_AMBER_DIM theme_rgb(TR_ACCENT_DIM) /* the playing letter between blinks: amber half on its ground */

static struct {
    struct fs_corner corner;
    lv_obj_t *playing;
    struct fs_card cards[KEYS];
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

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    static const char *const keys[4] = { "A", "B", "C", "D" };
    lv_obj_t *corner = theme_box(root, UI_GUTTER, FS_HEAD_Y, 2 * FS_COL_W + FS_COL_GAP, FS_HEAD_H, C_BG);
    gesture_bind(corner, on_corner, 0);
    fs_corner_create(&s.corner, root, CORNER_X, NUMBER_Y, CORNER_W, NUMBER_H);
    s.playing = theme_label(root, &font_label_14, C_SECOND, 0);
    theme_one_line(s.playing, CORNER_W);
    lv_obj_set_pos(s.playing, CORNER_X, NUMBER_Y + NUMBER_H);
    for (int i = 0; i < KEYS; i++) {
        struct fs_card *c = &s.cards[i];
        if (i < 4)
            fs_card_create(c, root, FS_CARD, FS_TAG | FS_FOOT, keys[i], FS_COL_X(i), KEYS_Y, FS_COL_W, KEYS_H);
        else
            fs_card_create(c, root, FS_BANK, 0, ui_key_name(i), FS_COL_X(i - 2), FS_HEAD_Y, FS_COL_W, FS_HEAD_H);
        gesture_bind(c->box, on_card, i);
    }
}

static void enter(struct ui_ctx *ui)
{
    (void)ui;
    s.repeat = 0;
    s.names_bank = -1;                      /* a save or a rename since: read again */
    s.lit = -1;
}

/* the cards' grounds and letters; the letters blink with the LEDs (between blinks: quiet), the playing preset's
   in amber */
static void paint(const struct ui_ctx *ui)
{
    int lit = leds_bank_lit();
    if (lit == s.lit)
        return;
    s.lit = lit;
    for (int i = 0; i < KEYS; i++) {
        int playing = i < 4 && s.bank * 4 + i == ui->rig->index;
        if (playing)
            fs_card_paint(&s.cards[i], C_ACCENT_BG, C_ACCENT, lit ? C_ACCENT : C_AMBER_DIM);
        else
            fs_card_paint(&s.cards[i], C_SURFACE, 0, lit ? C_PRIMARY : C_QUIET);
    }
}

static void refresh(struct ui_ctx *ui)
{
    const struct rig *r = ui->rig;
    char text[PRESET_NAME_LEN + 40], label[8];
    top_bar_sub_note(T(MSG_BANK_STEP_ON), T(MSG_BANK_NOTE));
    if (s.names_bank != s.bank) {
        for (int k = 0; k < 4; k++)
            presets_name(&r->src, s.bank * 4 + k, s.names[k]);
        s.names_bank = s.bank;
    }
    lv_snprintf(text, sizeof text, "%02d", s.bank + 1);
    fs_corner_text(&s.corner, text, T(MSG_BANK_WORD), C_PRIMARY);
    preset_label(r->index, label);
    char name[PRESET_NAME_LEN + 16];
    /* a playing preset without a name: "(empty)" when its place is free, else "(no name)" */
    const char *unnamed = T(r->origin == PRESET_EMPTY ? MSG_SCREENS_EMPTY : MSG_SCREENS_UNNAMED);
    lv_snprintf(name, sizeof name, "%s%s", r->preset.name[0] ? r->preset.name : unnamed, r->dirty ? "*" : "");
    lv_snprintf(text, sizeof text, T(r->index / 4 == s.bank ? MSG_BANK_PLAYING_NOW : MSG_BANK_STILL_PLAYING), label,
                name);
    theme_set_text(s.playing, text);

    for (int k = 0; k < 4; k++) {
        int i = s.bank * 4 + k, playing = i == r->index;
        const char *stored = playing ? r->preset.name : s.names[k];  /* the playing one: as edited */
        if (stored[0])
            lv_snprintf(name, sizeof name, "%s%s", stored, playing && r->dirty ? "*" : "");
        else
            lv_snprintf(name, sizeof name, "%s", playing ? unnamed : T(MSG_SCREENS_EMPTY));
        preset_label(i, label);
        fs_card_text(&s.cards[k], playing ? T(MSG_FSKEYS_PLAYING) : "", C_ACCENT_INK, name,
                     stored[0] ? C_PRIMARY : C_QUIET, 0, 0, label);
    }
    for (int k = 4; k < KEYS; k++) {        /* where BANK - / + go */
        lv_snprintf(text, sizeof text, T(MSG_FSKEYS_BANK), wrap(s.bank + (k == 5 ? 1 : -1)) + 1);
        fs_card_text(&s.cards[k], "", 0, text, C_PRIMARY, 0, 0, 0);
    }
    s.lit = -1;                             /* the grounds and letters again */
    paint(ui);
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
    paint(ui);
}

const struct screen screen_bank = { create, enter, refresh, input, 0, tick };
