/*
 * MENU (≡ in the top bar): the places that are not the footswitch modes as cards, each with a word on how it
 * is (Chain: its blocks; Tuner: the A reference; Presets: the bank; Controls; Looper: its state; Drums: playing or
 * not; Output EQ: on or off; Settings; Volumes; Utilities: Controls, Settings and Volumes have none), and at the
 * bottom the processor's load and
 * the effects' memory in % (the levels themselves are the top bar's ladders). A place chosen replaces the menu
 * (‹ / EXIT there come back to where ≡ was tapped).
 *
 * Controls: MENU turns = a card (a white ring), MENU press = open it, EXIT = back. Touch: tap a card = open it.
 */
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
#include "engine/drums.h"
#include "engine/looper.h"
#endif

#include "engine/pools.h"
#include "model/globals.h"
#include "model/settings.h"
#include "ui/images/icons.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#ifndef WAVEOD_VERSION
#define WAVEOD_VERSION "dev"
#endif

#define LH_12     14                         /* a 14 px label's line as laid out */
#define GRID_Y    (UI_TOPBAR_H + 2)          /* the cards, under the bar */
#define GRID_GAP  8
#define FOOT_Y    (UI_H - 8 - LH_12)         /* the numbers' line at the bottom */
#define CARD_ROWS ((CARDS + 3) / 4)              /* the cards' rows: 2 without looper/drum, 3 with them */
#define CARD_H    ((FOOT_Y - 4 - GRID_Y - (CARD_ROWS - 1) * GRID_GAP) / CARD_ROWS)
#define LOAD_GAP  16                         /* between the processor and the memory */
#define NAME_GAP  6                          /* a name to its number */
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
#define CARDS     10
#else
#define CARDS     8
#endif
#define CARD_W    ((UI_W - 2 * UI_GUTTER - 3 * GRID_GAP) / 4)
#define RING      2                          /* the cards' border: their ground, white under the cursor */
#define IN_X      10                         /* the cards' insides */
#define IN_Y      10

#ifdef WAVEOD_ENABLE_LOOPER_DRUM
enum { P_CHAIN, P_TUNER, P_PRESETS, P_CONTROLS, P_LOOPER, P_DRUMS, P_EQ, P_SETTINGS, P_VOLUMES, P_UTILS };
#else
enum { P_CHAIN, P_TUNER, P_PRESETS, P_CONTROLS, P_EQ, P_SETTINGS, P_VOLUMES, P_UTILS };
#endif

static const struct {
    uint16_t name;                          /* message id */
    const lv_image_dsc_t *icon;
    enum screen_id id;
    int tab;                                /* a main screen: shown as a tab (no way back) */
} items[CARDS] = {
    [P_CHAIN] = { MSG_MENU_CARD_CHAIN, &icon_m_chain, SCR_CHAIN, 1 },
    [P_TUNER] = { MSG_FSKEYS_FN_TUNER, &icon_g_tuner, SCR_TUNER, 1 },
    [P_PRESETS] = { MSG_MENU_CARD_PRESETS, &icon_g_presets, SCR_PRESETS, 0 },
    [P_CONTROLS] = { MSG_MENU_CARD_CONTROLS, &icon_g_controls, SCR_CONTROL_MAP, 0 },
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
    [P_LOOPER] = { MSG_FSKEYS_FN_LOOPER, &icon_m_looper, SCR_LOOPER, 0 },
    [P_DRUMS] = { MSG_FSKEYS_FN_DRUM, &icon_m_drum, SCR_DRUM, 0 },
#endif
    [P_EQ] = { MSG_MENU_CARD_EQ, &icon_g_eq, SCR_EQ, 0 },
    [P_SETTINGS] = { MSG_MENU_CARD_SETTINGS, &icon_m_global, SCR_SETTINGS, 0 },
    [P_VOLUMES] = { MSG_SETTINGS_VOLUMES, &icon_g_io, SCR_VOLUMES, 0 },
    [P_UTILS] = { MSG_MENU_CARD_UTILS, &icon_m_utils, SCR_UTILS, 0 },
};

static struct {
    lv_obj_t *card[CARDS], *icon[CARDS], *name[CARDS], *sub[CARDS];
    lv_obj_t *load_name[2], *load[2];        /* the processor, the memory */
    int sel;
    uint32_t subs_at;
} s SDRAM_BSS;

static void open(struct ui_ctx *ui, int i)
{
    s.sel = i;
    ui_back();                              /* the menu goes; back from the place returns where ≡ was tapped */
    if (items[i].tab)
        ui_tab(items[i].id);
    else if (ui->current != items[i].id)
        ui_go(items[i].id);
}

static void on_card(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        open(ui, g->tag);
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    for (int m = 0; m < 2; m++) {
        s.load_name[m] = theme_label(root, &font_label_14, C_SECOND, 0);
        s.load[m] = theme_label(root, &font_label_14, C_PRIMARY, 0);
    }
    for (int i = 0; i < CARDS; i++) {
        int x = UI_GUTTER + i % 4 * (CARD_W + GRID_GAP), y = GRID_Y + i / 4 * (CARD_H + GRID_GAP);
        lv_obj_t *c = theme_frame(root, x, y, CARD_W, CARD_H, R_CARD, C_OUTLINE);
        lv_obj_set_style_border_width(c, RING, 0);
        gesture_bind(c, on_card, i);
        s.card[i] = c;
        /* children sit inside the border */
        s.icon[i] = theme_icon(c, items[i].icon, C_PRIMARY);
        lv_obj_set_pos(s.icon[i], IN_X - RING - 1, IN_Y - RING - 1);
        int sub_y = CARD_H - RING - IN_Y - LH_12;
        s.name[i] = theme_label(c, &font_value_20, C_PRIMARY, 0);        /* name_set places it */
        lv_label_set_long_mode(s.name[i], LV_LABEL_LONG_DOT);
        lv_obj_set_x(s.name[i], IN_X - RING);
        s.sub[i] = theme_label(c, &font_label_14, C_SECOND, 0);
        theme_one_line(s.sub[i], CARD_W - 2 * IN_X);
        lv_obj_set_pos(s.sub[i], IN_X - RING, sub_y);
    }
}

static int text_w(const char *text, const lv_font_t *f)
{
    return lv_text_get_width(text, strlen(text), f, 0);
}

/* The numbers' line at the bottom right: the processor and the memory, their numbers as wide as "100%" so nothing
   moves between refreshes, laid out again on one (the language may have changed). */
static void layout_footer(void)
{
    static const uint16_t load[2] = { MSG_MENU_PROCESSOR, MSG_MENU_MEMORY };
    int num_w = text_w("100%", &font_label_14), x = UI_W - UI_GUTTER;
    for (int m = 1; m >= 0; m--) {                  /* the memory at the right end */
        x -= num_w;
        lv_obj_set_pos(s.load[m], x, FOOT_Y);
        theme_set_text(s.load_name[m], T(load[m]));
        int nw = text_w(T(load[m]), &font_label_14);
        x -= nw + NAME_GAP;
        lv_obj_set_pos(s.load_name[m], x, FOOT_Y);
        x -= LOAD_GAP;
    }
}

/* the two numbers in %: the processor's load amber from 75, red from 90 (the memory moves only with the preset) */
static void numbers(struct ui_ctx *ui)
{
    int p[2] = { top_bar_dsp_percent(ui->stats.worst_ms), pools_percent() };
    for (int i = 0; i < 2; i++) {
        char text[8];
        lv_snprintf(text, sizeof text, "%d%%", p[i]);
        theme_set_text(s.load[i], text);
        theme_set_color(s.load[i], p[i] >= 90 ? C_CLIP : p[i] >= 75 ? C_ACCENT_INK : C_PRIMARY);
    }
}

/* the cards' words: what each place holds now (also on tick) */
static void subs(struct ui_ctx *ui)
{
    const struct rig *r = ui->rig;
    char text[32];
    int blocks = 0;
    for (int i = 0; i < ui->topo.count; i++)
        blocks += ui->topo.node[i].kind == NODE_EFFECT;
    if (blocks == 1)
        lv_snprintf(text, sizeof text, "%s", T(MSG_MENU_BLOCK_ONE));
    else if (blocks)
        lv_snprintf(text, sizeof text, T(MSG_MENU_BLOCKS), blocks);
    else
        text[0] = 0;
    theme_set_text(s.sub[P_CHAIN], text);
    lv_snprintf(text, sizeof text, T(MSG_MENU_A4), ui->settings->a4);
    theme_set_text(s.sub[P_TUNER], text);
    lv_snprintf(text, sizeof text, T(MSG_MENU_BANK_OF), r->index / 4 + 1, PRESET_COUNT / 4);
    theme_set_text(s.sub[P_PRESETS], text);
    #ifdef WAVEOD_ENABLE_LOOPER_DRUM
    struct looper_status st;
    looper_status(&st);
    uint16_t loop = st.armed && st.state == LOOP_EMPTY ? MSG_MENU_LOOP_ARMED
                    : st.state == LOOP_EMPTY ? MSG_MENU_LOOP_EMPTY
                    : st.state == LOOP_STOPPED ? MSG_MENU_LOOP_STOPPED
                    : st.state == LOOP_PLAY ? MSG_MENU_LOOP_PLAYING
                    : st.state == LOOP_REC ? MSG_MENU_LOOP_RECORDING
                    : st.state == LOOP_DUB ? MSG_MENU_LOOP_OVERDUB : 0;
    theme_set_text(s.sub[P_LOOPER], loop ? T(loop) : "");
    theme_set_text(s.sub[P_DRUMS], !drums_available() ? ""
                                   : T(drums_playing() ? MSG_MENU_DRUM_PLAYING : MSG_MENU_DRUM_STOPPED));
#endif
    theme_set_text(s.sub[P_EQ], T(ui->globals->eq_on ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF));
    theme_set_text(s.sub[P_UTILS], T(MSG_MENU_UTILS_SUB));
}

/* a card's name on one line in f, its baseline over the words */
static void name_set(lv_obj_t *l, const char *text, const lv_font_t *f)
{
    int w = CARD_W - 2 * IN_X, y = CARD_H - RING - IN_Y - LH_12 - 3;
    if (lv_obj_get_style_text_font(l, 0) != f)
        lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_size(l, w, lv_font_get_line_height(f));
    lv_obj_set_y(l, y - (lv_font_get_line_height(f) - f->base_line));
    theme_set_text(l, text);
}

static void refresh(struct ui_ctx *ui)
{
    top_bar_sub(T(MSG_MENU_TITLE));
    char version[48];
    lv_snprintf(version, sizeof version, T(MSG_MENU_FIRMWARE), WAVEOD_VERSION);
    top_bar_status(version, 0);
    layout_footer();
    numbers(ui);
    /* the names in one size: 20 px when all of them fit their cards, else 14 for all (then "...") */
    const lv_font_t *f = &font_value_20;
    for (int i = 0; i < CARDS; i++)
        if (text_w(T(items[i].name), &font_value_20) > CARD_W - 2 * IN_X)
            f = &font_body_16;
    for (int i = 0; i < CARDS; i++) {
        theme_set_border(s.card[i], i == s.sel ? C_PRIMARY : C_OUTLINE);   /* the cursor: the ring only */
        name_set(s.name[i], T(items[i].name), f);
    }
    subs(ui);
}

/* the cards' words, every 50 ms (the looper and the drums move under the screen) */
static void tick(struct ui_ctx *ui)
{
    uint32_t now = lv_tick_get();
    if (now - s.subs_at < 50)
        return;
    s.subs_at = now;
    subs(ui);
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        s.sel = ((s.sel + d) % CARDS + CARDS) % CARDS;
        ui->rev++;
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        open(ui, s.sel);
        return 1;
    }
    return 0;
}

const struct screen screen_menu = { create, 0, refresh, input, 0, tick };
