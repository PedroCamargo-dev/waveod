/*
 * 02 Stomp (tab STOMP): what each footswitch does in stomp mode, as cards laid like the footswitches on the pedal:
 * A-D along the bottom (usually CTRL 1-4, each switching its member blocks: the first one's name and how many more,
 * whether it is on, what holding the key does), BANK - and BANK + above C and D, the preset's number and name in the
 * corner over A and B, and between the rows what the pairs A + B, B + C and C + D do.
 *
 * Controls: footswitches (ui/footswitch.c), EFX = the next mode (scenes), MENU press = chain tab, CTRL = the
 * footswitches and pedals (scr_control_map.c), knobs 1-3 = quick knobs (same as the home screen).
 * Touch: a card is its footswitch: tap = step on it, hold = its detail (a bar fills along its bottom): the block's
 * edit screen, or the key's links (CONTROLES) when it has no block. The pairs only show (no touch: a stray finger on
 * them would start the tuner or the looper).
 */
#include "model/control.h"
#include "ui/footswitch.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/fs_keys.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define PAIRS      3                        /* A + B, B + C, C + D (BANK - + BANK + has no room here) */
#define PAIR_COL   ((UI_W - 2 * UI_GUTTER - 7 * FS_COL_GAP) / 8)
#define PAIR_W     (2 * PAIR_COL + FS_COL_GAP)
#define PAIR_PAD   8
#define PAIR_GAP   5                        /* between "A + B" and what it does */

struct pair {
    lv_obj_t *box, *keys, *name;
};

static struct {
    struct fs_corner corner;
    struct fs_card cards[STOMP_COUNT];
    struct pair pairs[PAIRS];
} s SDRAM_BSS;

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
    static const char *const keys[4] = { "A", "B", "C", "D" };
    fs_corner_create(&s.corner, root, UI_GUTTER + 2, FS_HEAD_Y, 2 * FS_COL_W + FS_COL_GAP - 2, FS_HEAD_H);
    for (int i = 0; i < STOMP_COUNT; i++) {
        struct fs_card *c = &s.cards[i];
        int parts = FS_TAG | FS_DOT | FS_HOLD;
        if (i < 4)
            fs_card_create(c, root, FS_CARD, parts | FS_SUB | FS_FOOT, keys[i], FS_COL_X(i), FS_KEYS_Y, FS_COL_W,
                           FS_KEYS_H);
        else
            fs_card_create(c, root, FS_BANK, parts, ui_key_name(i), FS_COL_X(i - 2), FS_HEAD_Y, FS_COL_W, FS_HEAD_H);
        gesture_bind_hold(c->box, on_card, i, c->track);
    }
    for (int i = 0; i < PAIRS; i++) {
        struct pair *p = &s.pairs[i];
        /* text on the ground, no pill: it shows, it is not pressed */
        p->box = theme_box(root, UI_GUTTER + (1 + 2 * i) * (PAIR_COL + FS_COL_GAP), FS_STRIP_Y, PAIR_W, FS_STRIP_H,
                           C_BG);
        p->keys = theme_label(p->box, &font_label_12, C_SECOND, 0);
        lv_label_set_text_static(p->keys, ui_key_name(CK_COMBO + i));
        p->name = theme_label(p->box, &font_label_12, C_PRIMARY, 0);
        theme_one_line(p->name, 1);
        int y = (FS_STRIP_H - lv_font_get_line_height(&font_label_12)) / 2 - 1;
        lv_obj_set_y(p->keys, y);
        lv_obj_set_y(p->name, y);
    }
}

/* footswitch i's card: what it does (its own name, else from its links), on / off, what holding it does */
static void refresh_card(struct ui_ctx *ui, int i)
{
    const struct rig *r = ui->rig;
    struct fs_card *c = &s.cards[i];
    char name[40], sub[32] = "", foot[48] = "", what[40];
    const struct preset_controls *tab = control_table(r, i, CM_STOMP, 0);
    int alt = control_alt(r, i, CM_STOMP);           /* its second function: the card's name is the first one's */
    struct fs_what w = fs_key_text(ui, i, CM_STOMP, 0, name, sizeof name);
    if (!alt && tab->label[i][0])
        lv_snprintf(name, sizeof name, "%s", tab->label[i]);
    int state = control_state(r, i, CM_STOMP, 0), on = state == 1;
    int menu = w.slot >= 0 ? r->preset.slot[w.slot].menu : -1, own = tab->colour[i];
    uint32_t col = own ? theme_led_colour(own) : menu >= 0 ? theme_menu_color(menu) : C_ACCENT;
    uint32_t bg = !on ? C_SURFACE : own ? fs_dim(col) : menu >= 0 ? theme_menu_dim(menu) : C_ACCENT_BG;
    fs_card_paint(c, bg, 0, on ? C_PRIMARY : C_SECOND);
    /* the dot: filled while on (or when the key runs something without a state), a ring while off; BANK - / + only
       with a state or a colour of their own (the bank steps are their usual job) */
    int dot = w.kind != FSK_NOTHING && (i < 4 || state >= 0 || own);
    fs_card_dot(c, dot ? col : 0, state >= 0 ? on : 1);

    if (state >= 0 && (w.kind == FSK_PARAM || w.kind == FSK_MIDI))  /* whose: the block's tag, or MIDI */
        lv_snprintf(sub, sizeof sub, "%s \xC2\xB7 %s", w.kind == FSK_MIDI ? "MIDI" : ui_slot_tag(ui, w.slot),
                    T(on ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF));
    else if (state >= 0)
        lv_snprintf(sub, sizeof sub, "%s", T(on ? MSG_FSKEYS_ON : MSG_FSKEYS_OFF));
    else if (w.kind == FSK_FN && w.arg == FSF_TAP)
        lv_snprintf(sub, sizeof sub, "%d BPM", rig_tempo(r));
    else if (w.kind == FSK_SCENE && w.arg < SCENE_COUNT && r->preset.scenes.name[w.arg][0])
        lv_snprintf(sub, sizeof sub, T(MSG_FSKEYS_SCENE), w.arg + 1);
    else if (w.kind == FSK_MIDI)
        lv_snprintf(sub, sizeof sub, "MIDI");

    /* holding it: an ALTERNATE key switches to its other function; else its long press, or where its links are */
    if (control_alternate(r, i, CM_STOMP)) {
        lv_snprintf(foot, sizeof foot, T(MSG_FSKEYS_HOLD), alt ? "F1" : "F2");
    } else if (control_gates(r, i, CM_STOMP)) {
        foot[0] = 0;                                     /* held: a modulator's gate open, no long press */
    } else if (control_count(r, i, CM_STOMP, 1, CA_NONE)) {
        if (fs_key_text(ui, i, CM_STOMP, 1, what, sizeof what).kind != FSK_NOTHING)
            lv_snprintf(foot, sizeof foot, T(MSG_FSKEYS_HOLD), what);
    } else if (control_from_global(r, i, CM_STOMP, 0, alt)) {
        lv_snprintf(foot, sizeof foot, "%s", T(MSG_FSKEYS_EVERY));
    }                                                    /* else quiet: holding it does nothing */
    fs_card_text(c, alt ? "F2" : "", C_ACCENT, name, w.kind == FSK_NOTHING ? C_QUIET : C_PRIMARY, sub,
                 on ? col : C_SECOND, foot);
}

/* what pair i does; one that does nothing: its keys only, quiet */
static void refresh_pair(struct ui_ctx *ui, int i)
{
    struct pair *p = &s.pairs[i];
    char text[40];
    int empty = fs_key_text(ui, CK_COMBO + i, CM_STOMP, 0, text, sizeof text).kind == FSK_NOTHING;
    theme_set_color(p->keys, empty ? C_QUIET : C_SECOND);
    theme_set_text(p->name, empty ? "" : text);
    /* "A + B  Tuner" in the middle of its two columns, the name cut short when it is too long */
    const char *keys = lv_label_get_text(p->keys);
    int kw = lv_text_get_width(keys, (uint32_t)strlen(keys), &font_label_12, 0);
    int nw = empty ? 0 : lv_text_get_width(text, (uint32_t)strlen(text), &font_label_12, 0);
    int room = PAIR_W - 2 * PAIR_PAD - kw - PAIR_GAP;
    nw = nw > room ? room : nw;
    int x = (PAIR_W - kw - (nw ? PAIR_GAP + nw : 0)) / 2;
    lv_obj_set_x(p->keys, x);
    lv_obj_set_x(p->name, x + kw + PAIR_GAP);
    lv_obj_set_width(p->name, nw > 0 ? nw : 1);
}

static void refresh(struct ui_ctx *ui)
{
    top_bar_tabs(SCR_STOMP);
    fs_corner_set(&s.corner, ui->rig->index, ui->rig->preset.name);
    for (int i = 0; i < STOMP_COUNT; i++)
        refresh_card(ui, i);
    for (int i = 0; i < PAIRS; i++)
        refresh_pair(ui, i);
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
