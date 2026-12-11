/*
 * 04 Tuner (tab TUNER): the note in very large letters with its octave, a scale of 41 ticks (-50..+50 cents,
 * the centre one tall and white) with a sliding bar, then the frequency, a word for where the note is (too low,
 * in tune, too high) and the cents. Green within 3 cents, and it stays green until 6 cents off so a reading
 * jittering at the threshold does not blink (model/tuner.h); amber otherwise. No clear note: a quiet dash, the
 * scale alone. A grey line at the bottom gives the reference, whether the output is muted (unless the settings
 * say otherwise) and what the touch and the footswitches do.
 *
 * The view is chosen in GLOBAL › AFINADOR › VISOR, or a tap on the scale steps through the three (the screen obeys;
 * nothing switches by itself).
 *
 * STROBE: two bands of stripes in place of the scale, running right when the note is sharp and left when it is flat,
 * faster the further off (the lower band, dimmer, at half the speed, for the last cents); they stand still in tune.
 *
 * POLY: six columns, E A D G B E, each with its string's name and a mark on a vertical scale of -50..+50 cents
 * (up is sharp), green within 3 cents, and the cents under it; a string that does not sound is quiet
 * (model/tuner.h).
 *
 * Opened from the MENU screen, by a footswitch link to TUNER (factory presets: A + B) or from the settings. A to
 * D, EXIT, MENU or GLOBAL go back; the footswitches do nothing else (ui.c: footswitch_skip). EFX opens
 * the chain tab. The knobs do nothing; the top bar is the home screens'.
 *
 * Per frame (a note sounding) only what moved is redrawn: the bar (its old and new place) or the strobe's box,
 * and a label whose text changed.
 */
#include "model/tuner.h"
#include "platform/time.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

LV_FONT_DECLARE(font_note_140)

#define PAD         UI_GUTTER
#define NOTE_Y0     UI_TOPBAR_H
#define NOTE_Y1     168                     /* the note's area; then the scale, the reading, the line of help */
#define NOTE_CAP    98                      /* font_note_140's capitals */
#define OCT_GAP     4
#define SCALE_X     PAD
#define SCALE_Y     (NOTE_Y1 + 6)
#define SCALE_W     (UI_W - 2 * PAD)
#define SCALE_H     38
#define TICKS       41
#define TICK0_X     (SCALE_X + 8)           /* -50 cents; a tick each 2.5 cents */
#define TICK_DX     11
#define CENTRE_X    (TICK0_X + (TICKS / 2) * TICK_DX)
#define PX_CENT     ((float)TICK_DX / 2.5f)
#define MAJOR_H     34
#define MINOR_H     22
#define BAR_W       9
#define BAR_H       32
#define ROW_Y       (SCALE_Y + SCALE_H + 6)  /* the reading: Hz, the word, the cents */
#define ROW_X       (PAD + 4)
#define HINT_Y      (ROW_Y + 24 + 6)
#define C_TICK      C_EDGE  
#define STROBE_IN   6                       /* the stripes' box inside the scale's */
#define STROBE_X    (SCALE_X + STROBE_IN)
#define STROBE_W    436                     /* about as wide as the ticks */
#define STROBE_P    32                      /* the upper band's period (px); the lower band's is twice that */
#define STROBE_K    8.0f                    /* px per second per cent */
#define BAND_H      14
#define BAND_Y1     19                      /* the lower band, from the upper one's top */
#define BAND_DIM    115                     /* the lower band: 45 % */
#define COL_W       (SCALE_W / TUNER_STRINGS)   /* the strummed view: a column per string */
#define COL_NAME_Y  (UI_TOPBAR_H + 4)
#define COL_Y0      102                     /* the scale: +50 cents here, -50 at COL_Y0 + 100 (a pixel a cent) */
#define COL_MARK_W  36
#define COL_MARK_H  8
#define PLACED_NONE (-1)                    /* place_note: nothing placed yet */
#define PLACED_DASH (-2)                    /* the dash of no note */

static struct {
    lv_obj_t *note, *octave;
    lv_obj_t *ticks[TICKS], *indicator;
    lv_obj_t *hz, *word, *cents, *hint;
    lv_obj_t *scale_hit, *strobe;
    struct {
        lv_obj_t *name, *track, *zero, *top, *bottom, *mark, *cents;
        int tuned;                          /* the mark is green (and stays so until 6 cents off) */
    } col[TUNER_STRINGS];
    float phase[2];                         /* the bands' offsets (px) */
    int drawn[2];                           /* ... where the strobe last drew them */
    float speed;                            /* px per second of the upper band */
    int tuned;                              /* the note is green (the hysteresis state) */
    int placed;                             /* the note and octave last placed (note * 16 + octave), -1 = none */
    int hint_key;                           /* what the bottom line was written for (hint), -1 = nothing */
    uint32_t colour, moved_at;
} s SDRAM_BSS;

/* the strobe: two bands of stripes, the upper one 20 px lit of each 32, the lower 42 of 64 and dimmer, offset by
   their phases (the box clips them) */
static void strobe_draw(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(s.strobe, &a);
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = rgb(s.colour);
    d.radius = R_TILE;
    for (int r = 0; r < 2; r++) {
        int p = STROBE_P << r, lit = r ? 42 : 20, y = a.y1 + r * BAND_Y1;
        d.bg_opa = r ? BAND_DIM : LV_OPA_COVER;
        for (int x = (int)s.phase[r] - p; x < STROBE_W; x += p) {
            lv_area_t b = { a.x1 + x, y, a.x1 + x + lit - 1, y + BAND_H - 1 };
            lv_draw_rect(layer, &d, &b);
        }
        s.drawn[r] = (int)s.phase[r];
    }
}

static void on_scale(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_TAP)
        return;
    ui->settings->tuner_view = (uint8_t)((ui->settings->tuner_view + 1) % SETTINGS_TUNER_VIEWS);
    settings_touch();                       /* written after a pause */
    ui->rev++;
}

/* a label's top so that its baseline is at y */
static int top_for(const lv_font_t *f, int y)
{
    return y - (lv_font_get_line_height(f) - f->base_line);
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    s.note = theme_label(root, &font_note_140, C_QUIET, 0);
    s.octave = theme_label(root, &font_title_40, C_SECOND, 0);
    for (int i = 0; i < TICKS; i++) {
        int centre = i == TICKS / 2, major = i % 5 == 0;
        int h = centre ? SCALE_H : major ? MAJOR_H : MINOR_H;
        s.ticks[i] = theme_box(root, TICK0_X + i * TICK_DX - 1, SCALE_Y + (SCALE_H - h) / 2, 2, h,
                               centre ? C_PRIMARY : C_TICK);
    }
    s.indicator = theme_box(root, CENTRE_X - BAR_W / 2, SCALE_Y + (SCALE_H - BAR_H) / 2, BAR_W, BAR_H, C_ACCENT);
    lv_obj_set_style_radius(s.indicator, R_TILE, 0);
    s.strobe = theme_box(root, STROBE_X, SCALE_Y + (SCALE_H - BAND_Y1 - BAND_H) / 2, STROBE_W, BAND_Y1 + BAND_H,
                         C_BG);
    lv_obj_set_style_bg_opa(s.strobe, LV_OPA_TRANSP, 0);
    lv_obj_add_event_cb(s.strobe, strobe_draw, LV_EVENT_DRAW_MAIN, 0);
    s.scale_hit = theme_box(root, 0, SCALE_Y - 6, UI_W, SCALE_H + 12, C_BG);
    lv_obj_set_style_bg_opa(s.scale_hit, LV_OPA_TRANSP, 0);
    gesture_bind(s.scale_hit, on_scale, 0);
    s.colour = C_RAISED;
    s.placed = PLACED_NONE;
    s.hint_key = -1;

    /* the reading on one baseline: the Hz at the left, the word in the middle, the cents at the right */
    int base = ROW_Y + lv_font_get_line_height(&font_value_20) - font_value_20.base_line;
    s.hz = theme_label(root, &font_body_16, C_SECOND, 0);
    lv_obj_set_pos(s.hz, ROW_X, top_for(&font_body_16, base));
    s.word = theme_label(root, &font_value_20, C_ACCENT_INK, 0);
    lv_obj_align(s.word, LV_ALIGN_TOP_MID, 0, ROW_Y);
    s.cents = theme_label(root, &font_body_16, C_ACCENT_INK, 0);
    lv_obj_align(s.cents, LV_ALIGN_TOP_RIGHT, -ROW_X, top_for(&font_body_16, base));
    s.hint = theme_label(root, &font_label_14, C_SECOND, 0);
    theme_one_line(s.hint, UI_W - 2 * ROW_X);
    lv_obj_set_pos(s.hint, ROW_X, HINT_Y);

    for (int i = 0; i < TUNER_STRINGS; i++) {
        static const char *const open[TUNER_STRINGS] = { "E", "A", "D", "G", "B", "E" };
        int cx = SCALE_X + i * COL_W + COL_W / 2;
        s.col[i].name = theme_label(root, &font_title_40, C_QUIET, 0);
        theme_set_text(s.col[i].name, open[i]);
        lv_obj_update_layout(s.col[i].name);
        lv_obj_set_pos(s.col[i].name, cx - lv_obj_get_width(s.col[i].name) / 2, COL_NAME_Y);
        s.col[i].track = theme_box(root, cx - 1, COL_Y0, 2, 101, C_TICK);
        s.col[i].top = theme_box(root, cx - 6, COL_Y0, 12, 2, C_TICK);
        s.col[i].bottom = theme_box(root, cx - 6, COL_Y0 + 99, 12, 2, C_TICK);
        s.col[i].zero = theme_box(root, cx - 14, COL_Y0 + 49, 28, 2, C_PRIMARY);
        s.col[i].mark = theme_box(root, cx - COL_MARK_W / 2, COL_Y0 + 50 - COL_MARK_H / 2, COL_MARK_W, COL_MARK_H,
                                  C_ACCENT_INK);
        lv_obj_set_style_radius(s.col[i].mark, R_TILE, 0);
        s.col[i].cents = theme_label(root, &font_label_14, C_SECOND, 0);
        lv_obj_set_width(s.col[i].cents, COL_W);
        lv_obj_set_style_text_align(s.col[i].cents, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(s.col[i].cents, cx - COL_W / 2, COL_Y0 + 104);
    }
}

static void enter(struct ui_ctx *ui)
{
    s.tuned = 0;
    for (int i = 0; i < TUNER_STRINGS; i++)
        s.col[i].tuned = 0;
    tuner_start(ui->settings->a4, ui->settings->tuner_mute, ui->settings->tuner_view);
}

static void leave(struct ui_ctx *ui)
{
    (void)ui;
    tuner_stop();
}

static void reading(struct ui_ctx *ui);

static void tick(struct ui_ctx *ui)
{
    if (tuner_poll())
        reading(ui);                        /* the reading only: the top bar waits for a refresh (ui->rev) */
    uint32_t now = time_ms();
    if (ui->settings->tuner_view != TUNER_STROBE || now - s.moved_at < 33)  /* about 30 frames per second */
        return;
    float dt = (float)(now - s.moved_at) * 0.001f;
    s.moved_at = now;
    if (s.speed == 0.0f || dt > 0.2f)
        return;
    for (int r = 0; r < 2; r++) {
        float p = (float)(STROBE_P << r);
        s.phase[r] += s.speed * dt / (float)(1 << r);
        while (s.phase[r] >= p)
            s.phase[r] -= p;
        while (s.phase[r] < 0)
            s.phase[r] += p;
    }
    if ((int)s.phase[0] != s.drawn[0] || (int)s.phase[1] != s.drawn[1])
        lv_obj_invalidate(s.strobe);        /* a whole pixel moved: the stripes' box only */
}

/* the note and its octave as one group, centred, sharing a baseline; only when either changed */
static void place_note(int key)
{
    if (key == s.placed)
        return;
    s.placed = key;
    lv_obj_update_layout(s.note);
    lv_obj_update_layout(s.octave);
    int wn = lv_obj_get_width(s.note), wo = lv_label_get_text(s.octave)[0] ? lv_obj_get_width(s.octave) : 0;
    int x = (UI_W - wn - (wo ? wo + OCT_GAP : 0)) / 2;
    int baseline = NOTE_Y0 + (NOTE_Y1 - NOTE_Y0 + NOTE_CAP) / 2;
    lv_obj_set_pos(s.note, x, top_for(&font_note_140, baseline));
    lv_obj_set_pos(s.octave, x + wn + OCT_GAP, top_for(&font_title_40, baseline));
}

/* shown or hidden, touching the object only when that changes (no redraw otherwise); one copy, not inlined at each
   of the objects of both views */
__attribute__((noinline)) static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static void set_colour(uint32_t colour)
{
    if (colour != s.colour) {
        s.colour = colour;
        lv_obj_invalidate(s.strobe);
    }
}

/* "+31 cents", "+1 cent", "−3 cents"; without the unit "+31" (the strummed columns) */
static void cents_text(char *out, int size, int ci, int unit)
{
    int n = ci < 0 ? -ci : ci;
    const char *sign = ci > 0 ? "+" : ci < 0 ? "\xE2\x88\x92" : "";
    lv_snprintf(out, size, unit ? T(n == 1 ? MSG_TUNER_CENT : MSG_TUNER_CENTS) : "%s%d", sign, n);
}

/* the strummed view: each string's mark and cents */
static void refresh_strings(const struct tuner_reading *r)
{
    for (int i = 0; i < TUNER_STRINGS; i++) {
        char txt[24];
        if (!r->string[i].valid) {
            s.col[i].tuned = 0;
            theme_set_color(s.col[i].name, C_QUIET);
            show(s.col[i].mark, 0);
            theme_set_text(s.col[i].cents, "");
            continue;
        }
        float c = r->string[i].cents < -50 ? -50 : r->string[i].cents > 50 ? 50 : r->string[i].cents;
        s.col[i].tuned = tuner_tuned(s.col[i].tuned, c);
        uint32_t color = s.col[i].tuned ? C_TUNED : C_ACCENT_INK;
        int ci = (int)(c >= 0 ? c + 0.5f : c - 0.5f);
        theme_set_color(s.col[i].name, color);
        theme_set_bg(s.col[i].mark, color);
        show(s.col[i].mark, 1);
        lv_obj_set_y(s.col[i].mark, COL_Y0 + 50 - ci - COL_MARK_H / 2);
        cents_text(txt, sizeof txt, ci, 0);
        theme_set_text(s.col[i].cents, txt);
        theme_set_color(s.col[i].cents, color);
    }
}

/* the line at the bottom: the reference, the output muted, what a tap on the scale does in this view (0 needle,
    1 strobe, 2 poly: there the scale is not there), the footswitches; written when any of it changed */
static void hint(const struct ui_ctx *ui, int view)
{
    static const uint16_t what[3] = { MSG_TUNER_HINT_STROBE, MSG_TUNER_HINT_STRUM, MSG_TUNER_HINT_NEEDLE };
    int key = view | (ui->settings->tuner_mute ? 4 : 0) | ui->settings->a4 << 3;
    if (key == s.hint_key)
        return;
    s.hint_key = key;
    char text[200];
    int n = lv_snprintf(text, sizeof text, T(MSG_TUNER_REF), ui->settings->a4);
    if (ui->settings->tuner_mute && n < (int)sizeof text)
        n += lv_snprintf(text + n, sizeof text - n, " \xC2\xB7 %s", T(MSG_TUNER_MUTED));
    if (n < (int)sizeof text)
        lv_snprintf(text + n, sizeof text - n, " \xC2\xB7 %s", T(what[view]));
    theme_set_text(s.hint, text);
}

/* the reading: which view, the note, the bar or the strobe's speed, the words */
static void reading(struct ui_ctx *ui)
{
    char hz[24], cents[24], oct[4];
    struct tuner_reading r;
    tuner_get(&r);
    int view = ui->settings->tuner_view;
    int strobe = view == TUNER_STROBE, poly = view == TUNER_POLY, one = !poly;
    tuner_set_view(view);                   /* the model gives the six strings only for the poly view */
    for (int i = 0; i < TICKS; i++)
        show(s.ticks[i], one && !strobe);
    show(s.strobe, one && strobe);
    show(s.note, one);
    show(s.octave, one);
    show(s.hz, one);
    show(s.word, one);
    show(s.cents, one);
    show(s.scale_hit, 1);                   /* the tap that steps the view, over the scale or the columns' band */
    for (int i = 0; i < TUNER_STRINGS; i++) {
        show(s.col[i].name, !one);
        show(s.col[i].track, !one);
        show(s.col[i].zero, !one);
        show(s.col[i].top, !one);
        show(s.col[i].bottom, !one);
        show(s.col[i].cents, !one);
        if (one)
            show(s.col[i].mark, 0);
    }
    hint(ui, view);
    if (poly) {
        show(s.indicator, 0);
        s.speed = 0.0f;
        refresh_strings(&r);
        return;
    }

    if (!r.valid) {                         /* no clear note: a quiet dash, the scale alone */
        theme_set_text(s.note, "-");
        theme_set_text(s.octave, "");
        theme_set_color(s.note, C_QUIET);
        show(s.indicator, 0);
        theme_set_text(s.hz, "");
        theme_set_text(s.word, "");
        theme_set_text(s.cents, "");
        place_note(PLACED_DASH);
        s.speed = 0.0f;
        s.tuned = 0;
        set_colour(C_RAISED);
        return;
    }
    float c = r.cents < -50 ? -50 : r.cents > 50 ? 50 : r.cents;
    s.tuned = tuner_tuned(s.tuned, c);
    uint32_t color = s.tuned ? C_TUNED : C_ACCENT_INK;
    theme_set_text(s.note, tuner_note_name(r.note));
    theme_set_color(s.note, color);
    lv_snprintf(oct, sizeof oct, "%d", r.octave);
    theme_set_text(s.octave, oct);
    place_note(r.note * 16 + r.octave);

    s.speed = r.cents * STROBE_K;           /* sharp: to the right */
    set_colour(color);
    show(s.indicator, !strobe);
    theme_set_bg(s.indicator, color);
    lv_obj_set_x(s.indicator, CENTRE_X + (int)(c * PX_CENT + (c >= 0 ? 0.5f : -0.5f)) - BAR_W / 2);

    int tenths = (int)(r.hz * 10.0f + 0.5f);
    lv_snprintf(hz, sizeof hz, "%d.%d Hz", tenths / 10, tenths % 10);
    int ci = (int)(c >= 0 ? c + 0.5f : c - 0.5f);
    cents_text(cents, sizeof cents, ci, 1);
    theme_set_text(s.hz, hz);
    theme_set_text(s.word, T(s.tuned ? MSG_TUNER_IN_TUNE : c < 0 ? MSG_TUNER_LOW : MSG_TUNER_HIGH));
    theme_set_color(s.word, color);
    theme_set_text(s.cents, cents);
    theme_set_color(s.cents, color);
}

static void refresh(struct ui_ctx *ui)
{
    top_bar_tabs(SCR_TUNER);
    reading(ui);
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    if (ev->type != IN_PRESS)
        return 1;
    uint32_t b = 1u << ev->id;
    (void)ui;
    if (b & (BTN_FS_A | BTN_FS_B | BTN_FS_C | BTN_FS_D | BTN_EXIT | BTN_MENU | BTN_GLOBAL))
        ui_back();
    return b != BTN_EFX;                    /* EFX: the chain tab (ui.c) */
}

const struct screen screen_tuner = { create, enter, refresh, input, leave, tick };
