#include "ui/widgets/fs_keys.h"
#include "fw/presets.h"
#include "model/control.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

#define PAD_X   10                  /* the text's inset from the card's outer edge */
#define BORDER  2                   /* children are placed inside it */
#define INSET   (PAD_X - BORDER)
#define DOT     10
#define NAME_Y  32                  /* FS_CARD: the name under the letter */
#define FOOT_Y  24                  /* FS_CARD: the bottom line, from the card's bottom */
#define LINES   2                   /* FS_CARD / FS_KEY: the name's lines at most */
#define SIDE_GAP 8                  /* FS_SIDE: between the letter and the words */
#define LH_12   14                  /* font_label_12's line */

/* ---------------------------------------------------------------- the corner */

void fs_corner_create(struct fs_corner *c, lv_obj_t *parent, int x, int y, int w, int h)
{
    c->x = (int16_t)x, c->y = (int16_t)y, c->w = (int16_t)w, c->h = (int16_t)h;
    c->number = theme_label(parent, &font_letter_26, C_ACCENT, 0);
    c->name = theme_label(parent, &font_value_20, C_PRIMARY, 0);
    theme_one_line(c->name, w);
}

void fs_corner_set(struct fs_corner *c, int index, const char *name)
{
    char label[8];
    preset_label(index, label);
    fs_corner_text(c, label, name[0] ? name : T(MSG_SCREENS_EMPTY), name[0] ? C_PRIMARY : C_QUIET);
}

void fs_corner_text(struct fs_corner *c, const char *number, const char *name, uint32_t name_col)
{
    theme_set_text(c->number, number);
    theme_set_text(c->name, name);
    theme_set_color(c->name, name_col);
    /* the number in the middle of the row by its capitals, the name after it on the same baseline */
    int y = c->y + (c->h - lv_font_get_line_height(&font_letter_26)) / 2 - 1;
    lv_obj_set_pos(c->number, c->x, y);
    lv_obj_update_layout(c->number);
    int x = c->x + lv_obj_get_width(c->number) + 8;
    int base26 = lv_font_get_line_height(&font_letter_26) - font_letter_26.base_line;
    int base20 = lv_font_get_line_height(&font_value_20) - font_value_20.base_line;
    lv_obj_set_pos(c->name, x, y + base26 - base20);
    lv_obj_set_width(c->name, c->x + c->w - x);
}

/* ---------------------------------------------------------------- the cards */

static const lv_font_t *name_font(int form)
{
    return form == FS_SIDE ? &font_label_12 : form == FS_HALF || form == FS_BANK ? &font_body_14 : &font_value_20;
}

/* FS_SIDE: the words' left edge inside the card, after its letter */
static int side_x(const struct fs_card *c)
{
    const char *k = lv_label_get_text(c->key);
    return INSET + lv_text_get_width(k, (uint32_t)strlen(k), &font_value_20, 0) + SIDE_GAP;
}

static int tag_y(int form)                  /* the tag beside the letter, on its capitals' middle */
{
    return form == FS_KEY ? 16 : form == FS_HALF ? 10 : form == FS_BANK ? 3 : 11;
}

void fs_card_create(struct fs_card *c, lv_obj_t *parent, int form, int parts, const char *key, int x, int y, int w,
                    int h)
{
    c->form = (uint8_t)form;
    c->w = (int16_t)w, c->h = (int16_t)h;
    c->box = theme_box(parent, x, y, w, h, C_SURFACE);
    lv_obj_set_style_radius(c->box, R_CARD, 0);
    lv_obj_set_style_border_width(c->box, BORDER, 0);
    lv_obj_set_style_border_color(c->box, rgb(C_SURFACE), 0);
    c->track = c->tag = c->dot = c->sub = c->foot = 0;
    if (parts & FS_HOLD) {
        /* children sit inside the 2 px border; the bar clears the bottom line of text */
        int ty = form == FS_KEY || form == FS_HALF || form == FS_SIDE ? h - 6 : h - 7;
        c->track = theme_box(c->box, INSET, ty, w - 2 * PAD_X, 2, C_BG);
        lv_obj_set_style_bg_opa(c->track, LV_OPA_TRANSP, 0);
    }

    const lv_font_t *kf = form == FS_KEY ? &font_title_40 : form == FS_BANK ? &font_label_12
                          : form == FS_SIDE ? &font_value_20 : &font_letter_26;
    c->key = theme_label(c->box, kf, C_SECOND, 0);
    lv_label_set_text_static(c->key, key);
    lv_obj_set_pos(c->key, INSET, form == FS_KEY ? -2 : form == FS_HALF ? 0 : form == FS_BANK ? 3
                                  : form == FS_SIDE ? (h - 2 * BORDER - lv_font_get_line_height(kf)) / 2 : 1);

    if (parts & FS_TAG) {
        c->tag = theme_label(c->box, &font_label_12, C_SECOND, 0);
        lv_obj_align(c->tag, LV_ALIGN_TOP_RIGHT, -INSET, tag_y(form));
    }

    if (parts & FS_DOT) {
        c->dot = theme_box(c->box, w - BORDER - PAD_X - DOT, form == FS_BANK ? 5 : 13, DOT, DOT, C_SURFACE);
        lv_obj_set_style_radius(c->dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(c->dot, 2, 0);
        lv_obj_add_flag(c->dot, LV_OBJ_FLAG_HIDDEN);
    }

    c->name = theme_label(c->box, name_font(form), C_PRIMARY, 0);
    if (form == FS_SIDE) {                          /* the words beside the letter; fs_card_text places them */
        int x = side_x(c);
        theme_one_line(c->name, w - PAD_X - BORDER - x);
        lv_obj_set_x(c->name, x);
        c->sub = theme_label(c->box, &font_label_12, C_SECOND, 0);
        theme_one_line(c->sub, w - PAD_X - BORDER - x);
        lv_obj_set_x(c->sub, x);
        return;
    }
    if (form == FS_HALF || form == FS_BANK) {
        theme_one_line(c->name, w - 2 * PAD_X);
        lv_obj_set_pos(c->name, INSET, form == FS_BANK ? 16 : h - 6 - lv_font_get_line_height(&font_body_14));
    } else {
        lv_label_set_long_mode(c->name, LV_LABEL_LONG_DOT);
        lv_obj_set_width(c->name, w - 2 * PAD_X);
        lv_obj_set_pos(c->name, INSET, NAME_Y);
    }
    if (parts & FS_SUB) {
        c->sub = theme_label(c->box, &font_label_12, C_SECOND, 0);
        theme_one_line(c->sub, w - 2 * PAD_X);
    }
    if (parts & FS_FOOT) {
        c->foot = theme_label(c->box, &font_label_12, C_SECOND, 0);
        theme_one_line(c->foot, w - 2 * PAD_X);
        lv_obj_set_pos(c->foot, INSET, h - FOOT_Y);
    }
}

void fs_card_paint(struct fs_card *c, uint32_t bg, uint32_t ring, uint32_t key)
{
    theme_set_bg(c->box, bg);
    theme_set_border(c->box, ring ? ring : bg);
    theme_set_color(c->key, key);
}

/* shown or hidden only when that changes: a refresh that changes nothing redraws nothing */
static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

void fs_card_dot(struct fs_card *c, uint32_t col, int filled)
{
    if (!c->dot)
        return;
    show(c->dot, col != 0);
    if (!col)
        return;
    theme_set_border(c->dot, col);
    theme_set_bg(c->dot, filled ? col : lv_color_to_u32(lv_obj_get_style_bg_color(c->box, 0)) & 0xFFFFFF);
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

void fs_card_text(struct fs_card *c, const char *tag, uint32_t tag_col, const char *name, uint32_t name_col,
                  const char *sub, uint32_t sub_col, const char *foot)
{
    if (c->tag) {
        theme_set_text(c->tag, tag);
        theme_set_color(c->tag, tag_col);
        /* the tag left of the dot (aligned top right since create: only its offset, and only when it changes) */
        lv_obj_set_x(c->tag, c->dot && !lv_obj_has_flag(c->dot, LV_OBJ_FLAG_HIDDEN) ? -INSET - DOT - 6 : -INSET);
    }
    theme_set_text(c->name, name);
    theme_set_color(c->name, name_col);
    if (c->form == FS_SIDE) {                       /* one line or two, in the card's middle */
        int inner = c->h - 2 * BORDER, two = sub && sub[0];
        int y = (inner - (two ? 2 : 1) * LH_12) / 2;
        lv_obj_set_y(c->name, y);                   /* (LVGL leaves a value that is the same alone) */
        lv_obj_set_y(c->sub, y + LH_12);
    }
    if (c->form == FS_CARD || c->form == FS_KEY) {
        /* up to two lines, "..." after that; FS_KEY: on the card's bottom, FS_CARD: under the letter. A word too
           wide for the card takes the smaller type rather than being cut in two. */
        const lv_font_t *f = widest_word(name, name_font(c->form)) > c->w - 2 * PAD_X ? &font_body_14 :
                             name_font(c->form);
        if (lv_obj_get_style_text_font(c->name, 0) != f)
            lv_obj_set_style_text_font(c->name, f, 0);
        int lh = lv_font_get_line_height(f);
        lv_point_t size;
        lv_text_get_size(&size, name, f, 0, 0, c->w - 2 * PAD_X, LV_TEXT_FLAG_NONE);
        int h = size.y > LINES * lh ? LINES * lh : size.y < lh ? lh : size.y;
        lv_obj_set_height(c->name, h);
        if (c->form == FS_KEY)
            lv_obj_set_y(c->name, c->h - 4 - h);
        if (c->sub)
            lv_obj_set_pos(c->sub, INSET, NAME_Y + h - 2);
    }
    if (c->sub) {
        theme_set_text(c->sub, sub);
        theme_set_color(c->sub, sub_col);
    }
    if (c->foot)
        theme_set_text(c->foot, foot);
}

uint32_t fs_dim(uint32_t col)
{
    return lv_color_to_u32(lv_color_mix(rgb(col), rgb(C_BG), 44)) & 0xFFFFFF;
}

/* ---------------------------------------------------------------- what a key does */

const char *fs_fn_name(int fn)
{
    static const uint16_t names[] = {
        [FSF_LOOPER] = MSG_FSKEYS_FN_LOOPER, [FSF_DRUM] = MSG_FSKEYS_FN_DRUM, [FSF_TUNER] = MSG_FSKEYS_FN_TUNER,
        [FSF_TAP] = MSG_FSKEYS_FN_TAP, [FSF_BANK_UP] = MSG_FSKEYS_FN_BANK_UP, [FSF_BANK_DOWN] = MSG_FSKEYS_FN_BANK_DOWN,
        [FSF_PRESET_UP] = MSG_FSKEYS_FN_PRESET_UP, [FSF_PRESET_DOWN] = MSG_FSKEYS_FN_PRESET_DOWN,
        [FSF_BANK_MENU] = MSG_FSKEYS_FN_BANK_MENU, [FSF_DRUM_NEXT] = MSG_FSKEYS_FN_DRUM_NEXT,
        [FSF_DRUM_PREV] = MSG_FSKEYS_FN_DRUM_PREV, [FSF_MODE] = MSG_FSKEYS_FN_MODE,
    };
    static char text[24];
    if (fn >= FSF_CTRL1 && fn <= FSF_CTRL4) {
        lv_snprintf(text, sizeof text, "CTRL %d", fn - FSF_CTRL1 + 1);
        return text;
    }
    if (fn >= FSF_PRESET_A && fn <= FSF_PRESET_D) {
        char letter[2] = { (char)('A' + fn - FSF_PRESET_A), 0 };
        lv_snprintf(text, sizeof text, T(MSG_FSKEYS_FN_PRESET_N), letter);
        return text;
    }
    if (fn >= FSF_SLOT1 && fn <= FSF_SLOT12)
        return T(MSG_FSKEYS_FN_BLOCK);
    if (fn == FSF_EXP_AB)
        return "EXP A/B";
    if (fn > 0 && fn < (int)(sizeof names / sizeof names[0]) && names[fn])
        return T(names[fn]);
    return T(MSG_PRESET_NOTHING);
}

/* a function's words: bank and preset steps say where they go */
static void fn_text(const struct rig *r, int fn, char *out, unsigned size)
{
    int d = fn == FSF_BANK_UP || fn == FSF_PRESET_UP ? 1 : -1;
    if (fn == FSF_BANK_UP || fn == FSF_BANK_DOWN) {
        int banks = PRESET_COUNT / 4;
        lv_snprintf(out, size, T(MSG_FSKEYS_BANK), ((r->index / 4 + d) % banks + banks) % banks + 1);
    } else if (fn == FSF_PRESET_UP || fn == FSF_PRESET_DOWN) {
        int index = ((r->index + d) % PRESET_COUNT + PRESET_COUNT) % PRESET_COUNT;
        char label[8], name[PRESET_NAME_LEN + 1];
        presets_name(&r->src, index, name);
        preset_label(index, label);
        lv_snprintf(out, size, "%s %s", label, name[0] ? name : T(MSG_SCREENS_EMPTY));
    } else {
        lv_snprintf(out, size, "%s", fs_fn_name(fn));
    }
}

struct fs_what fs_key_text(struct ui_ctx *ui, int key, int mode, int hold, char *out, unsigned size)
{
    const struct rig *r = ui->rig;
    struct fs_what w = { FSK_NOTHING, -1, 0 };
    const struct control *any = control_first(r, key, mode, hold, CA_NONE);
    const struct control *blk = control_first(r, key, mode, hold, CA_BLOCK);
    const struct control *prm = control_first(r, key, mode, hold, CA_PARAM);
    const struct control *sc = control_first(r, key, mode, hold, CA_SCENE);
    const struct control *mid = control_first(r, key, mode, hold, CA_MIDI);
    const struct control *fn = control_first(r, key, mode, hold, CA_FN);
    int members = control_count(r, key, mode, hold, CA_BLOCK) + control_count(r, key, mode, hold, CA_PARAM);
    char first[24];
    if (!any || any->action == CA_NOTHING) {
        lv_snprintf(out, size, "%s", T(MSG_PRESET_NOTHING));
    } else if (blk && rig_slot_used(r, blk->slot)) {    /* a block, and how many more blocks and parameters */
        w.kind = FSK_BLOCK, w.slot = blk->slot;
        ui_slot_name(ui, blk->slot, first, sizeof first);
        if (members > 1)
            lv_snprintf(out, size, "%s +%d", first, members - 1);
        else
            lv_snprintf(out, size, "%s", first);
    } else if (prm && rig_slot_used(r, prm->slot)) {    /* a parameter: its name */
        struct rig_param p;
        w.kind = FSK_PARAM, w.slot = prm->slot;
        lv_snprintf(first, sizeof first, "%s",
                    control_param_index(r, prm, &p) >= 0 ? p.def.name : ui_slot_tag(ui, prm->slot));
        if (members > 1)
            lv_snprintf(out, size, "%s +%d", first, members - 1);
        else
            lv_snprintf(out, size, "%s", first);
    } else if (sc) {
        w.kind = FSK_SCENE, w.arg = sc->arg;
        if (sc->arg < SCENE_COUNT && r->preset.scenes.name[sc->arg][0])
            lv_snprintf(out, size, "%s", r->preset.scenes.name[sc->arg]);
        else if (sc->arg < SCENE_COUNT)
            lv_snprintf(out, size, T(MSG_FSKEYS_SCENE), sc->arg + 1);
        else
            lv_snprintf(out, size, "%s", T(sc->arg == SCENE_NEXT ? MSG_FSKEYS_SCENE_NEXT : MSG_FSKEYS_SCENE_PREV));
    } else if (mid) {
        w.kind = FSK_MIDI;
        lv_snprintf(out, size, "%s %d", mid->flags & CF_PC ? "PC" : "CC", mid->arg);
    } else if (fn) {
        w.kind = FSK_FN, w.arg = fn->arg;
        fn_text(r, fn->arg, out, size);
    } else {                                            /* a modulator's trigger, a link to a block gone */
        w.kind = FSK_OTHER;
        ui_link_text(ui, any, out, size);
    }
    return w;
}
