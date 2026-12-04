#include "ui/theme.h"
#include "fw/library.h"
#include <string.h>

static const struct theme_palette palettes[THEME_COUNT] = {
    [THEME_BLUE_DARK] = {
        .bg = 0x0D0F12, .surface = 0x14181F, .raised = 0x1B212B, .elevated = 0x232B38,
        .line = 0x242B36, .track = 0x262E3B, .wire = 0x3E4A5C, .border_off = 0x2E3746,
        .dim = 0x525E70, .off = 0x697589, .label = 0x94A0B4, .text = 0xF0F3F7, .neutral_on = 0xDCE2EC,
        .accent = 0x38BDF8, .amber = 0xF5B041, .tuned = 0x34D399, .clip = 0xF87171,
    },
    [THEME_VIVO] = {
        .bg = 0x000000, .surface = 0x16181C, .raised = 0x21242B, .elevated = 0x2C303A,
        .line = 0x2A2E36, .track = 0x262A32, .wire = 0x4A5260, .border_off = 0x363C46,
        .dim = 0x58606E, .off = 0x7A8290, .label = 0xA8B0BC, .text = 0xFFFFFF, .neutral_on = 0xE6EAF0,
        .accent = 0x00AEEF, .amber = 0xFF8C00, .tuned = 0x22C55E, .clip = 0xEF4444,
    },
    [THEME_CONTRAST] = {
        .bg = 0x000000, .surface = 0x0A0C10, .raised = 0x141820, .elevated = 0x1E2430,
        .line = 0x485468, .track = 0x3A4556, .wire = 0x8CA0BC, .border_off = 0x64748B,
        .dim = 0x8899B0, .off = 0xB4C2D4, .label = 0xDCE6F2, .text = 0xFFFFFF, .neutral_on = 0xFFFFFF,
        .accent = 0xFFD600, .amber = 0x00F0FF, .tuned = 0x00FF7F, .clip = 0xFF2E43,
    },
    [THEME_SNOW] = {
        .bg = 0xEDF1F7, .surface = 0xFFFFFF, .raised = 0xDFE7F2, .elevated = 0xCBD5E1,
        .line = 0xCBD5E1, .track = 0xCBD5E1, .wire = 0x64748B, .border_off = 0x94A3B8,
        .dim = 0x64748B, .off = 0x475569, .label = 0x334155, .text = 0x0F172A, .neutral_on = 0x1E293B,
        .accent = 0x0284C7, .amber = 0xD97706, .tuned = 0x059669, .clip = 0xDC2626,
    },
    [THEME_COLORFULL] = {
        .bg = 0x080412, .surface = 0x130B26, .raised = 0x201340, .elevated = 0x2E1C59,
        .line = 0x422878, .track = 0x311E59, .wire = 0x8B5CF6, .border_off = 0x5B3AA3,
        .dim = 0x846CB3, .off = 0xB39DDB, .label = 0xE0C3FC, .text = 0xFFFFFF, .neutral_on = 0xF5E6FF,
        .accent = 0xFF2EF5, .amber = 0x00F5FF, .tuned = 0x39FF14, .clip = 0xFF2A6D,
    },
};

static const char *const theme_names[THEME_COUNT] = {
    [THEME_BLUE_DARK] = "BLUE-DARK",
    [THEME_VIVO]      = "VIVO",
    [THEME_CONTRAST]  = "CONTRASTE",
    [THEME_SNOW]      = "SNOW",
    [THEME_COLORFULL] = "COLORFULL",
};

static int active_theme = THEME_BLUE_DARK;
const struct theme_palette *theme_pal = &palettes[THEME_BLUE_DARK];

void theme_set(int id)
{
    if (id < 0 || id >= THEME_COUNT)
        id = THEME_BLUE_DARK;
    active_theme = id;
    theme_pal = &palettes[id];
}

int theme_current(void)
{
    return active_theme;
}

const char *theme_name(int id)
{
    return theme_names[(id >= 0 && id < THEME_COUNT) ? id : THEME_BLUE_DARK];
}

/* Category palette (1:1 with studio/ui/src/lib/menus.ts) */
static const uint32_t menu_bright[LIB_MAX_MENUS] = {
    [MENU_DYN] = 0x22D3EE, [MENU_FX] = 0xE879F9,  [MENU_WAH] = 0xFB7185,  [MENU_DRV] = 0xF97316,
    [MENU_AMP] = 0xF5B041, [MENU_CAB] = 0xEAB308, [MENU_IR] = 0xEAB308,   [MENU_EQ] = 0x4ADE80,
    [MENU_MOD] = 0xA78BFA, [MENU_DLY] = 0x60A5FA, [MENU_RVB] = 0x2DD4BF,  [MENU_CLONE] = 0xFB923C,
    [MENU_LOOP] = 0x818CF8, [MENU_SND] = 0x818CF8, [MENU_RTN] = 0x818CF8, [MENU_VOL] = 0xA3E635,
};
static const uint32_t menu_dark[LIB_MAX_MENUS] = {
    [MENU_DYN] = 0x0B2B33, [MENU_FX] = 0x2F1534,  [MENU_WAH] = 0x32141B,  [MENU_DRV] = 0x331A0B,
    [MENU_AMP] = 0x31220B, [MENU_CAB] = 0x2E2508, [MENU_IR] = 0x2E2508,   [MENU_EQ] = 0x0E2B1A,
    [MENU_MOD] = 0x211938, [MENU_DLY] = 0x112238, [MENU_RVB] = 0x0B2B28,  [MENU_CLONE] = 0x331D0C,
    [MENU_LOOP] = 0x1A1E3A, [MENU_SND] = 0x1A1E3A, [MENU_RTN] = 0x1A1E3A, [MENU_VOL] = 0x212D0C,
};
static const uint32_t menu_snow_fg[LIB_MAX_MENUS] = {
    [MENU_DYN] = 0x0284C7, [MENU_FX] = 0xA21CAF,  [MENU_WAH] = 0xE11D48,  [MENU_DRV] = 0xEA580C,
    [MENU_AMP] = 0xD97706, [MENU_CAB] = 0xB45309, [MENU_IR] = 0xB45309,   [MENU_EQ] = 0x16A34A,
    [MENU_MOD] = 0x7C3AED, [MENU_DLY] = 0x2563EB, [MENU_RVB] = 0x0D9488,  [MENU_CLONE] = 0xC2410C,
    [MENU_LOOP] = 0x4F46E5, [MENU_SND] = 0x4F46E5, [MENU_RTN] = 0x4F46E5, [MENU_VOL] = 0x65A30D,
};
static const uint32_t menu_snow_bg[LIB_MAX_MENUS] = {
    [MENU_DYN] = 0xE0F2FE, [MENU_FX] = 0xFAE8FF,  [MENU_WAH] = 0xFFE4E6,  [MENU_DRV] = 0xFFEDD5,
    [MENU_AMP] = 0xFEF3C7, [MENU_CAB] = 0xFEF9C3, [MENU_IR] = 0xFEF9C3,   [MENU_EQ] = 0xDCFCE7,
    [MENU_MOD] = 0xEDE9FE, [MENU_DLY] = 0xDBEAFE, [MENU_RVB] = 0xCCFBF1,  [MENU_CLONE] = 0xFFEDD5,
    [MENU_LOOP] = 0xE0E7FF, [MENU_SND] = 0xE0E7FF, [MENU_RTN] = 0xE0E7FF, [MENU_VOL] = 0xECFCCB,
};
static const uint32_t menu_neon[LIB_MAX_MENUS] = {
    [MENU_DYN] = 0x00F5FF, [MENU_FX] = 0xFF2EF5,  [MENU_WAH] = 0xFF2A6D,  [MENU_DRV] = 0xFF6B00,
    [MENU_AMP] = 0xFFE600, [MENU_CAB] = 0xFFAA00, [MENU_IR] = 0xFFAA00,   [MENU_EQ] = 0x39FF14,
    [MENU_MOD] = 0xB84DFF, [MENU_DLY] = 0x00B4FF, [MENU_RVB] = 0x00FFC8,  [MENU_CLONE] = 0xFF7B00,
    [MENU_LOOP] = 0x7A5CFF, [MENU_SND] = 0x7A5CFF, [MENU_RTN] = 0x7A5CFF, [MENU_VOL] = 0xCCFF00,
};

uint32_t theme_menu_color(int menu)
{
    if (menu < 0 || menu >= LIB_MAX_MENUS)
        return C_TEXT;
    if (active_theme == THEME_SNOW)
        return menu_snow_fg[menu];
    if (active_theme == THEME_COLORFULL)
        return menu_neon[menu];
    return menu_bright[menu];
}

uint32_t theme_menu_dim(int menu)
{
    if (menu < 0 || menu >= LIB_MAX_MENUS)
        return C_LINE;
    if (active_theme == THEME_CONTRAST)
        return 0x080A0E;
    if (active_theme == THEME_SNOW)
        return menu_snow_bg[menu];
    return menu_dark[menu];
}

uint32_t theme_led_colour(int led)
{
    /* enum led_colour: red, green, yellow, blue, magenta, cyan, white */
    const uint32_t rgb_of[8] = { C_OFF, C_CLIP, C_TUNED, C_ACCENT, 0x5B8DEF, 0xD86BE0, 0x4FD1D9, C_TEXT };
    return led > 0 && led < 8 ? rgb_of[led] : C_OFF;
}

lv_obj_t *theme_box(lv_obj_t *parent, int x, int y, int w, int h, uint32_t bg)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(o, rgb(bg), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}

lv_obj_t *theme_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, int letter_space)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, rgb(color), 0);
    lv_obj_set_style_text_letter_space(l, letter_space, 0);
    lv_label_set_text(l, "");
    return l;
}

lv_obj_t *theme_icon(lv_obj_t *parent, const lv_image_dsc_t *icon, uint32_t color)
{
    lv_obj_t *o = lv_image_create(parent);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_image_recolor_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_image_recolor(o, rgb(color), 0);
    if (icon)
        lv_image_set_src(o, icon);
    return o;
}

void theme_set_icon(lv_obj_t *obj, const lv_image_dsc_t *icon, uint32_t color)
{
    if (lv_image_get_src(obj) != icon)
        lv_image_set_src(obj, icon);
    if (lv_color_to_u32(lv_obj_get_style_image_recolor(obj, 0)) != lv_color_to_u32(rgb(color)))
        lv_obj_set_style_image_recolor(obj, rgb(color), 0);
}

void theme_set_text(lv_obj_t *label, const char *text)
{
    const char *cur = lv_label_get_text(label);
    if (!cur || strcmp(cur, text) != 0)
        lv_label_set_text(label, text);
}

void theme_set_color(lv_obj_t *obj, uint32_t color)
{
    if (lv_color_to_u32(lv_obj_get_style_text_color(obj, 0)) != lv_color_to_u32(rgb(color)))
        lv_obj_set_style_text_color(obj, rgb(color), 0);
}

void theme_set_bg(lv_obj_t *obj, uint32_t color)
{
    if (lv_color_to_u32(lv_obj_get_style_bg_color(obj, 0)) != lv_color_to_u32(rgb(color)))
        lv_obj_set_style_bg_color(obj, rgb(color), 0);
}

void theme_set_border(lv_obj_t *obj, uint32_t color)
{
    if (lv_color_to_u32(lv_obj_get_style_border_color(obj, 0)) != lv_color_to_u32(rgb(color)))
        lv_obj_set_style_border_color(obj, rgb(color), 0);
}
