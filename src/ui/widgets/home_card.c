#include "ui/widgets/home_card.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: the homes run from SDRAM */

#define TAB_W      30
#define TAB_H      22
#define TAB_X      6                /* the number's badge: inside the card, clear of its corner */
#define TAB_Y      6
#define INSET      14

void home_card_create(struct home_card *c, lv_obj_t *parent, const char *tab, const char *letter, int x, int y, int w,
                      int h, const lv_font_t *name_font, unsigned parts)
{
    int compact = h < 90;
    c->box = theme_frame(parent, x, y, w, h, R_ROUND, C_OUTLINE);
    if (tab && tab[0]) {
        c->tab = theme_box(c->box, TAB_X, TAB_Y, TAB_W, TAB_H, C_ACCENT);
        lv_obj_set_style_radius(c->tab, R_CARD, 0);
        c->tab_text = theme_label(c->tab, &font_tag_15, C_BG, 0);
        lv_label_set_text_static(c->tab_text, tab);
        lv_obj_center(c->tab_text);
    } else {
        c->tab = 0;
        c->tab_text = 0;
    }

    c->name_font = name_font;
    c->w = w;
    c->name_room = w - 2 * INSET;
    /* Zero out optional parts to avoid stale pointers from SDRAM reuse */
    c->cell = 0;
    c->state = 0;
    c->bar = 0;
    c->sep = 0;
    if (letter) {
        c->letter = theme_label(c->box, compact ? &font_letter_26 : &font_letter_44, C_ACCENT_INK, 0);
        lv_label_set_text_static(c->letter, letter);
        lv_obj_set_width(c->letter, w);
        lv_obj_set_style_text_align(c->letter, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_y(c->letter, compact ? 0 : 14);
        /* Separator line below the letter title */
        int sep_y = compact ? lv_font_get_line_height(&font_letter_26) + 2
                            : 14 + lv_font_get_line_height(&font_letter_44) + 4;
        c->sep = theme_box(c->box, INSET, sep_y, w - 2 * INSET, 1, C_EDGE);
        c->name = theme_label(c->box, name_font, C_PRIMARY, 0);
        theme_one_line(c->name, w - 2 * INSET - (compact ? 0 : 26));
        int name_y = compact ? h - lv_font_get_line_height(name_font) - 4 : h - 40;
        if (!(parts & (HC_CELL | HC_STATE | HC_BAR)))
            name_y = h - lv_font_get_line_height(name_font) - 14;
        lv_obj_set_pos(c->name, INSET, name_y);
        if (parts & HC_CELL) {
            c->cell = theme_label(c->box, &font_tag_15, C_SECOND, 0);
            lv_obj_set_pos(c->cell, INSET, h - 44);
        }
        if (parts & HC_STATE) {
            c->state = theme_label(c->box, &font_tag_15, C_ACCENT_INK, 0);
            lv_obj_align(c->state, LV_ALIGN_BOTTOM_RIGHT, -INSET, -18);
        }
        if (parts & HC_BAR)
            c->bar = theme_box(c->box, INSET, h - 11, w - 2 * INSET, 4, C_OUTLINE);
    } else {
        c->letter = 0;
        c->name = theme_label(c->box, name_font, C_PRIMARY, 0);
        theme_one_line(c->name, w - 2 * INSET);
        lv_obj_set_pos(c->name, INSET, compact ? h - lv_font_get_line_height(name_font) - 4 : h - 36);
    }
}

void home_card_wide_name(struct home_card *c, int wide)
{
    int room = c->w - 2 * INSET - (wide ? 0 : 26);
    if (c->name_room == room)
        return;
    c->name_room = room;
    theme_one_line(c->name, room);
}

void home_card_set(struct home_card *c, const char *cell, const char *name, const char *state, int on, int active)
{
    theme_set_text(c->name, name);
    const lv_font_t *fit = lv_text_get_width(name, (uint32_t)lv_strlen(name), c->name_font, 0) > c->name_room
                               ? &font_body_16 : c->name_font;
    if (lv_obj_get_style_text_font(c->name, 0) != fit)
        lv_obj_set_style_text_font(c->name, fit, 0);
    /* Active: filled accent background with bright border; inactive: transparent with dim outline.
       Stronger contrast than before — active cards read immediately as "live". */
    theme_set_bg(c->box, active ? C_ACCENT : C_BG);
    lv_obj_set_style_bg_opa(c->box, active ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    theme_set_border(c->box, active ? C_ACCENT_INK : C_OUTLINE);
    if (c->tab) {
        theme_set_bg(c->tab, active ? C_BG : C_ACCENT);
        theme_set_color(c->tab_text, active ? C_ACCENT_INK : C_PRIMARY);
    }
    theme_set_color(c->name, active ? C_PRIMARY : C_TEXT);
    if (c->sep)
        theme_set_bg(c->sep, active ? C_PRIMARY : C_EDGE);
    if (c->cell) {
        theme_set_text(c->cell, cell);
        theme_set_color(c->cell, active ? C_PRIMARY : C_SECOND);
    }
    if (c->letter)
        theme_set_color(c->letter, active ? C_PRIMARY : on ? C_ACCENT_INK : C_QUIET);
    if (c->state) {
        theme_set_text(c->state, state);
        theme_set_color(c->state, active ? C_PRIMARY : on ? C_ACCENT_INK : C_QUIET);
        theme_set_bg(c->bar, active ? C_PRIMARY : on ? theme_rgb(TR_ACCENT_DIM) : C_OUTLINE);
    }
}

/* Dim the entire card for empty/unassigned state: letter, name, border all muted.
   Call after home_card_set to override its colours. */
void home_card_dim(struct home_card *c)
{
    theme_set_border(c->box, C_EDGE);
    if (c->letter)
        theme_set_color(c->letter, C_FAINT);
    if (c->sep)
        theme_set_bg(c->sep, C_FAINT);
    theme_set_color(c->name, C_QUIET);
    if (c->cell)
        theme_set_color(c->cell, C_FAINT);
    if (c->state) {
        theme_set_color(c->state, C_FAINT);
        theme_set_bg(c->bar, C_EDGE);
    }
}
