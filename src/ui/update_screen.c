#include "ui/update_screen.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/sdram_code.h"

#define BAR_Y      150
#define BAR_H      10
#define BAR_W      (UI_W - 2 * UI_GUTTER)
#define R_BAR      5

static lv_obj_t *screen, *percent, *fill, *state, *hint;
static int last_phase, last_percent;

static void build(void)
{
    screen = lv_obj_create(NULL);
    lv_obj_remove_style_all(screen);
    lv_obj_set_style_bg_color(screen, rgb(C_BG), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title = theme_label(screen, &font_tag_15, C_SECOND, 1);
    theme_set_text(title, T(MSG_UPDATE_TITLE));
    lv_obj_set_pos(title, UI_GUTTER, 22);
    percent = theme_label(screen, &font_title_40, C_PRIMARY, 0);
    lv_obj_set_pos(percent, UI_GUTTER, 78);
    state = theme_label(screen, &font_body_16, C_ACCENT, 1);
    lv_obj_set_width(state, 300);
    lv_obj_set_style_text_align(state, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(state, UI_W - UI_GUTTER - 300, 100);

    lv_obj_t *track = theme_box(screen, UI_GUTTER, BAR_Y, BAR_W, BAR_H, C_SUNK);
    lv_obj_set_style_radius(track, R_BAR, 0);
    fill = theme_box(screen, UI_GUTTER, BAR_Y, BAR_H, BAR_H, C_ACCENT);
    lv_obj_set_style_radius(fill, R_BAR, 0);

    hint = theme_label(screen, &font_label_14, C_SECOND, 0);
    lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_line_space(hint, 3, 0);
    lv_obj_set_width(hint, BAR_W);
    lv_obj_set_pos(hint, UI_GUTTER, BAR_Y + BAR_H + 22);
    last_phase = last_percent = -1;
}

void update_screen_show(int phase, int pct)
{
    static const uint16_t names[] = { MSG_UPDATE_RECEIVING, MSG_UPDATE_WRITING, MSG_UPDATE_DONE, MSG_UPDATE_FAILED };
    if (!screen)
        build();
    if (lv_screen_active() != screen)
        lv_screen_load(screen);
    pct = pct < 0 ? 0 : pct > 100 ? 100 : pct;
    if (phase != last_phase) {
        last_phase = phase;
        int failed = phase == UPDATE_FAILED;
        theme_set_text(state, T(names[phase]));
        theme_set_color(state, failed ? C_WARN : C_ACCENT);
        theme_set_bg(fill, failed ? C_WARN : C_ACCENT);
        theme_set_text(hint, T(failed ? MSG_UPDATE_FAILED_HINT : MSG_UPDATE_KEEP_ON));
    }
    if (pct != last_percent) {
        last_percent = pct;
        char text[8];
        lv_snprintf(text, sizeof text, "%d%%", pct);
        theme_set_text(percent, text);
        lv_obj_set_width(fill, BAR_H + (BAR_W - BAR_H) * pct / 100);
    }
    lv_refr_now(NULL);
}

void update_screen_close(void)
{
    if (screen) {
        lv_obj_delete_async(screen);        /* after the caller's screen is loaded */
        screen = 0;
    }
}