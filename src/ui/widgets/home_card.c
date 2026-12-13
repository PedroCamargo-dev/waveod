#include "ui/widgets/home_card.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: the homes run from SDRAM */

#define TAB_W      22
#define TAB_H      20
#define TAB_R      5
#define TAB_X      7                /* the number's badge: inside the card, clear of its corner */
#define TAB_Y      7
#define INSET      6                /* the texts' room: the cards are narrow, a long name still fits a line */
#define BAR_INSET  14
#define WRAP_H     90               /* a card taller than this wraps a long name in two lines */

static void paint_badge(struct home_card *c)
{
    if (!c->tab)
        return;
    uint32_t bg = c->active ? C_BG : c->colour ? c->colour : C_EDGE;
    theme_set_bg(c->tab, bg);
    /* the number reads on the badge: dark ink on a light colour, the light ink on a dark one */
    theme_set_color(c->tab_text,
                    c->active ? C_ACCENT_INK
                              : lv_color_luminance(lv_color_hex(bg)) > 128 ? C_BG : C_PRIMARY);
}

/* the content block (the cell over the name) centred in the card; a short card starts it under the badge */
static void layout(struct home_card *c)
{
    int cell_h = c->cell ? lv_font_get_line_height(&font_tag_15) : 0;
    int gap = c->cell ? 2 : 0;
    int line_h = lv_font_get_line_height(lv_obj_get_style_text_font(c->name, 0));
    int content_h = cell_h + gap + line_h * c->lines;
    int content_y = (c->h - content_h) / 2;
    if (c->tab && content_y < TAB_Y + TAB_H + 3)
        content_y = TAB_Y + TAB_H + 3;
    if (c->cell)
        lv_obj_set_y(c->cell, content_y);
    lv_obj_set_y(c->name, content_y + cell_h + gap);
    lv_obj_set_height(c->name, line_h * c->lines);
}

void home_card_create(struct home_card *c, lv_obj_t *parent, const char *tab, int x, int y, int w, int h,
                      const lv_font_t *name_font, unsigned parts)
{
    c->box = theme_frame(parent, x, y, w, h, R_ROUND, C_OUTLINE);
    c->colour = 0;
    c->active = 0;
    c->h = h;
    c->lines = 1;
    if (tab && tab[0]) {
        c->tab = theme_box(c->box, TAB_X, TAB_Y, TAB_W, TAB_H, C_EDGE);
        lv_obj_set_style_radius(c->tab, TAB_R, 0);
        c->tab_text = theme_label(c->tab, &font_tag_15, C_PRIMARY, 0);
        lv_label_set_text_static(c->tab_text, tab);
        lv_obj_center(c->tab_text);
    } else {
        c->tab = 0;
        c->tab_text = 0;
    }

    c->name_font = name_font;
    c->w = w;
    c->name_room = w - 2 * INSET;
    c->cell = 0;
    c->bar = 0;

    if (parts & HC_CELL) {
        c->cell = theme_label(c->box, &font_tag_15, C_QUIET, 0);
        lv_obj_set_width(c->cell, w - 2 * INSET);
        lv_obj_set_style_text_align(c->cell, LV_TEXT_ALIGN_CENTER, 0);
    }
    c->name = theme_label(c->box, name_font, C_TEXT, 0);
    lv_obj_set_pos(c->name, INSET, 0);
    theme_one_line(c->name, w - 2 * INSET);
    lv_obj_set_style_text_align(c->name, LV_TEXT_ALIGN_CENTER, 0);
    if (parts & HC_BAR)
        c->bar = theme_box(c->box, BAR_INSET, h - 5, w - 2 * BAR_INSET, 3, C_OUTLINE);

    layout(c);
    paint_badge(c);
}

/* whether the name has a word break (a long one wraps there) */
static int has_space(const char *s)
{
    for (; *s; s++)
        if (*s == ' ')
            return 1;
    return 0;
}

void home_card_set(struct home_card *c, const char *cell, const char *name, int on, int active)
{
    c->active = active;
    theme_set_text(c->name, name);

    /* a name too long for one line wraps in two on a tall card ("Tap tempo"), else takes the smaller type */
    int width = (int)lv_text_get_width(name, (uint32_t)lv_strlen(name), c->name_font, 0);
    const lv_font_t *font = c->name_font;
    int lines = 1;
    if (width > c->name_room) {
        if (c->h >= WRAP_H && has_space(name))
            lines = 2;
        else
            font = &font_body_16;
    }
    if (c->lines != lines || lv_obj_get_style_text_font(c->name, 0) != font) {
        c->lines = lines;
        lv_obj_set_style_text_font(c->name, font, 0);
        if (lines == 2) {
            lv_label_set_long_mode(c->name, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(c->name, c->name_room);
        } else {
            theme_one_line(c->name, c->name_room);
        }
        layout(c);
    }

    if (c->cell)
        theme_set_text(c->cell, cell);

    /* a scene that plays fills the accent; a block that is on keeps the face, its name bright and its bar lit */
    theme_set_bg(c->box, C_ACCENT);
    lv_obj_set_style_bg_opa(c->box, active ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    theme_set_border(c->box, active ? C_ACCENT_INK : C_OUTLINE);
    theme_set_color(c->name, active ? C_PRIMARY : on ? C_PRIMARY : C_SECOND);
    if (c->cell)
        theme_set_color(c->cell, active ? C_PRIMARY : on ? C_SECOND : C_QUIET);
    if (c->bar)
        theme_set_bg(c->bar, active ? C_PRIMARY : on ? c->colour ? c->colour : C_ACCENT_INK : C_OUTLINE);
    paint_badge(c);
}

void home_card_badge(struct home_card *c, uint32_t colour)
{
    c->colour = colour;
    paint_badge(c);
}

void home_card_dim(struct home_card *c)
{
    c->colour = 0;
    theme_set_border(c->box, C_EDGE);
    theme_set_color(c->name, C_QUIET);
    if (c->cell)
        theme_set_color(c->cell, C_FAINT);
    if (c->bar)
        theme_set_bg(c->bar, C_EDGE);
    paint_badge(c);
}
