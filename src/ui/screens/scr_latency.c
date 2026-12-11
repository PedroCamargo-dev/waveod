/*
 * Settings › Latency test (engine/latency.h), in the rounded style (ui/theme.h): the five routes as segments on top
 * (a tap, the knobs or MENU turns pick one), what to plug in under them, then the result in large figures with its
 * samples, the runs' spread, the level and the match beside it, the Measure / Cancel button (the MENU knob's ring:
 * MENU press is it) with a dash per run under it, and at the bottom a bar with the parts (the buffers' LAT_BUFFERS
 * samples and the converters'; or, through the preset, what the preset adds).
 *
 * Controls: MENU turns or knobs = route, MENU press = start / cancel, EXIT or GLOBAL = back. Touch: a route, the
 * button. Leaving the screen cancels a test running. A test started from waveod Studio shows here too.
 */
#include "engine/latency.h"
#include "platform/audio.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/list_col.h"
#include "ui/widgets/segs.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define SEGS_Y    (UI_TOPBAR_H + 2)
#define SEGS_H    30
#define TEXT_X    (UI_GUTTER + 2)
#define TEXT_W    (UI_W - 2 * TEXT_X)
#define LH_12     14                            /* the labels' line as laid out (font_label_14's own: 16) */
#define HINT_Y    (SEGS_Y + SEGS_H + 8)         /* two lines */
#define MID_Y     (HINT_Y + 2 * LH_12 + 8)      /* the result's row, its items centred */
#define MID_H     (BAR_Y - 8 - MID_Y)
#define MID_C     (MID_Y + MID_H / 2)
#define BUTTON_H  44
#define BUTTON_PAD 22
#define BUTTON_Y  (MID_C - BUTTON_H / 2)
#define RING      2
#define GAP       14                            /* between the figures, their lines and the button */
#define COL_MIN   120                           /* the lines beside the figures keep at least this */
#define COL_LINES 3
#define RUNS_Y    (BUTTON_Y + BUTTON_H + 6)
#define RUNS_H    3
#define RUNS_GAP  3
#define BAR_Y     (UI_H - 10 - LH_12 - 4 - BAR_H)
#define BAR_H     8
#define BAR_W     (UI_W - 2 * UI_GUTTER)
#define PART_GAP  2
#define PARTS_Y   (BAR_Y + BAR_H + 4)
#define C_PART    C_MID                         /* the buffers' part */

/* the segments from left to right: the cables, then the one without (the routes' numbers are the protocol's) */
static const uint8_t order[LAT_ROUTES] = { LAT_OUT_L, LAT_OUT_R, LAT_SEND, LAT_AUX, LAT_PRESET };

static const uint16_t route_name[LAT_ROUTES] = {
    [LAT_OUT_L] = MSG_LATENCY_SCR_ROUTE_L, [LAT_OUT_R] = MSG_LATENCY_SCR_ROUTE_R,
    [LAT_SEND] = MSG_LATENCY_SCR_ROUTE_SEND, [LAT_AUX] = MSG_LATENCY_SCR_ROUTE_AUX,
    [LAT_PRESET] = MSG_LATENCY_SCR_ROUTE_PRESET,
};

static const uint16_t hints[LAT_ROUTES] = {
    [LAT_OUT_L] = MSG_LATENCY_SCR_HINT_OUT_L, [LAT_OUT_R] = MSG_LATENCY_SCR_HINT_OUT_R,
    [LAT_SEND] = MSG_LATENCY_SCR_HINT_FX, [LAT_AUX] = MSG_LATENCY_SCR_HINT_AUX,
    [LAT_PRESET] = MSG_LATENCY_SCR_HINT_PRESET,
};

static struct {
    struct segs routes;
    lv_obj_t *hint, *big, *lines, *button, *button_text, *runs[LAT_RUNS];
    lv_obj_t *track, *part_a, *part_b, *label_a, *label_b;
    uint32_t hint_set, lines_set, a_set, b_set;     /* hashes of the texts given (a cut label holds the dots) */
    int button_w;
    int route;
    uint32_t seen;
} s SDRAM_BSS;

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;                             /* as it is: no redraw */
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static int text_w(const char *t, const lv_font_t *f)
{
    return lv_text_get_width(t, (uint32_t)strlen(t), f, 0);
}

/* a label that may end in "...": set when the text is not the one given last */
static void set_hashed(lv_obj_t *l, uint32_t *set, const char *text)
{
    uint32_t h = list_col_hash(text);
    if (h != *set) {
        *set = h;
        lv_label_set_text(l, text);
    }
}

/* v with one decimal ("135.0"); hundredths when cents */
static void decimal(char *out, unsigned size, float v, int cents)
{
    int scale = cents ? 100 : 10, neg = v < 0;
    int n = (int)((neg ? -v : v) * (float)scale + 0.5f);
    if (cents)
        lv_snprintf(out, size, "%s%d.%02d", neg ? "-" : "", n / 100, n % 100);
    else
        lv_snprintf(out, size, "%s%d.%d", neg ? "-" : "", n / 10, n % 10);
}

static float to_ms(float samples)
{
    return samples * (1000.0f / (float)AUDIO_RATE);
}

static int busy(void)
{
    struct latency_result r;
    latency_get(&r);
    return r.status == LAT_BUSY;
}

/* a route's segment, counted from the left */
static int place(int route)
{
    for (int i = 0; i < LAT_ROUTES; i++)
        if (order[i] == route)
            return i;
    return 0;
}

static void pick(struct ui_ctx *ui, int at)
{
    if (busy())
        return;
    s.route = order[(at % LAT_ROUTES + LAT_ROUTES) % LAT_ROUTES];
    ui->rev++;
}

static void run(struct ui_ctx *ui)
{
    if (busy())
        latency_cancel();
    else
        latency_start(s.route);
    ui->rev++;
}

/* ---------------------------------------------------------------- touch */

static void on_route(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        pick(ui, g->tag);
}

static void on_button(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        run(ui);
}

/* ---------------------------------------------------------------- screen */

static lv_obj_t *part(lv_obj_t *parent, uint32_t c)
{
    lv_obj_t *o = theme_box(parent, 0, 0, 0, BAR_H, c);
    lv_obj_set_style_radius(o, R_TILE, 0);
    return o;
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    segs_create(&s.routes, root, SEGS_Y, SEGS_H, &font_label_14, on_route);

    s.hint = theme_label(root, &font_label_14, C_SECOND, 0);
    lv_label_set_long_mode(s.hint, LV_LABEL_LONG_DOT);
    lv_obj_set_size(s.hint, TEXT_W, 2 * LH_12);
    lv_obj_set_pos(s.hint, TEXT_X, HINT_Y);

    /* the button as wide as the longer of its two words, so nothing moves when it changes */
    int bw = text_w(T(MSG_LATENCY_SCR_MEASURE), &font_body_16), cw = text_w(T(MSG_LATENCY_SCR_CANCEL), &font_body_16);
    s.button_w = 2 * BUTTON_PAD + (bw > cw ? bw : cw);
    int bx = UI_W - TEXT_X - s.button_w;
    s.button = theme_box(root, bx, BUTTON_Y, s.button_w, BUTTON_H, C_ACCENT);
    lv_obj_set_style_radius(s.button, R_CARD, 0);
    lv_obj_set_style_border_width(s.button, RING, 0);               /* the MENU knob's ring: MENU press is it */
    lv_obj_set_style_border_color(s.button, rgb(C_PRIMARY), 0);
    gesture_bind(s.button, on_button, 0);
    s.button_text = theme_label(s.button, &font_body_16, C_BG, 0);
    lv_obj_center(s.button_text);
    int seg = (s.button_w - (LAT_RUNS - 1) * RUNS_GAP) / LAT_RUNS;
    for (int i = 0; i < LAT_RUNS; i++) {
        s.runs[i] = theme_box(root, bx + i * (seg + RUNS_GAP), RUNS_Y, seg, RUNS_H, C_RAISED);
        lv_obj_set_style_radius(s.runs[i], 1, 0);
    }

    s.big = theme_label(root, &font_title_40, C_QUIET, 0);
    lv_obj_set_pos(s.big, TEXT_X, MID_C - lv_font_get_line_height(&font_title_40) / 2);
    s.lines = theme_label(root, &font_label_14, C_SECOND, 0);
    lv_label_set_long_mode(s.lines, LV_LABEL_LONG_DOT);
    lv_obj_set_size(s.lines, COL_MIN, COL_LINES * LH_12);
    lv_obj_set_y(s.lines, MID_C - COL_LINES * LH_12 / 2);

    s.track = theme_box(root, UI_GUTTER, BAR_Y, BAR_W, BAR_H, C_SURFACE);
    lv_obj_set_style_radius(s.track, R_TILE, 0);
    s.part_a = part(s.track, C_PART);
    s.part_b = part(s.track, C_ACCENT_INK);
    s.label_a = theme_label(root, &font_label_14, C_SECOND, 0);
    lv_obj_set_pos(s.label_a, TEXT_X, PARTS_Y);
    s.label_b = theme_label(root, &font_label_14, C_ACCENT_INK, 0);
    lv_obj_align(s.label_b, LV_ALIGN_TOP_RIGHT, -TEXT_X, PARTS_Y);
    s.hint_set = s.lines_set = s.a_set = s.b_set = 0;
}

static void enter(struct ui_ctx *ui)
{
    (void)ui;
    struct latency_result r;
    latency_get(&r);
    if (r.status != LAT_IDLE)
        s.route = r.route;
}

static void leave(struct ui_ctx *ui)
{
    (void)ui;
    latency_cancel();
}

static void tick(struct ui_ctx *ui)
{
    struct latency_result r;
    latency_get(&r);
    if (r.seq != s.seen) {
        s.seen = r.seq;
        ui->rev++;
    }
}

/* the bar: part a (grey) then part b (amber), out of their sum; a's words at the left, b's at the right */
static void parts(float a, float b, const char *ta, const char *tb)
{
    float total = a + b;
    int wa = total > 0 ? (int)(BAR_W * a / total + 0.5f) : 0, wb = total > 0 ? BAR_W - wa : 0;
    if (wa && wb) {                                 /* a gap between them */
        wa -= PART_GAP / 2;
        wb -= PART_GAP - PART_GAP / 2;
    }
    lv_obj_set_width(s.part_a, wa);
    lv_obj_set_x(s.part_b, BAR_W - wb);
    lv_obj_set_width(s.part_b, wb);
    show(s.part_a, wa > 0);
    show(s.part_b, wb > 0);
    set_hashed(s.label_a, &s.a_set, ta);
    set_hashed(s.label_b, &s.b_set, tb);
}

/* the figures (40 px when the lines beside them keep COL_MIN, else 26) and the lines in what is left */
static void figures(const char *big, uint32_t colour, const char *lines, uint32_t lines_colour)
{
    int bx = UI_W - TEXT_X - s.button_w;
    const lv_font_t *f = text_w(big, &font_title_40) <= bx - 2 * GAP - COL_MIN - TEXT_X ? &font_title_40
                                                                                     : &font_value_26;
    if (lv_obj_get_style_text_font(s.big, 0) != f) {
        lv_obj_set_style_text_font(s.big, f, 0);
        lv_obj_set_y(s.big, MID_C - lv_font_get_line_height(f) / 2);
    }
    theme_set_text(s.big, big);
    theme_set_color(s.big, colour);
    int x = TEXT_X + text_w(big, f) + GAP, w = bx - GAP - x;
    lv_point_t size;                                /* centred on the figures: as high as its lines */
    lv_text_get_size(&size, lines, &font_label_14, 0, 0, w, LV_TEXT_FLAG_NONE);
    int h = size.y < LH_12 ? LH_12 : size.y > COL_LINES * LH_12 ? COL_LINES * LH_12 : size.y;
    lv_obj_set_pos(s.lines, x, MID_C - h / 2);
    lv_obj_set_size(s.lines, w, h);
    set_hashed(s.lines, &s.lines_set, lines);
    theme_set_color(s.lines, lines_colour);
}

static void show_result(const struct latency_result *r)
{
    char big[48], lines[192], a[16], b[16], c[16], ta[64], tb[64];
    int cable = r->route != LAT_PRESET, measured = r->status == LAT_OK || r->status == LAT_UNSTABLE;
    uint32_t colour = C_ACCENT_INK, lc = C_SECOND;
    lines[0] = ta[0] = tb[0] = 0;
    switch (r->status) {
    case LAT_BUSY:
        lv_snprintf(big, sizeof big, "%s", T(MSG_LATENCY_SCR_MEASURING));
        colour = C_SECOND;
        if (cable)
            lv_snprintf(lines, sizeof lines, T(MSG_LATENCY_SCR_SIGNAL_LEVEL), r->level_db);
        break;
    case LAT_OK:
    case LAT_UNSTABLE: {
        char smp[64], spread[64], match[64];
        decimal(a, sizeof a, to_ms(r->mean), 1);
        lv_snprintf(big, sizeof big, "%s ms", a);
        colour = r->status == LAT_OK ? C_ACCENT_INK : C_CLIP;
        decimal(b, sizeof b, r->mean, 0);
        lv_snprintf(smp, sizeof smp, T(MSG_LATENCY_SCR_SAMPLES), b,
                    r->status == LAT_UNSTABLE ? T(MSG_LATENCY_SCR_UNSTABLE) : "");
        decimal(a, sizeof a, r->min, 0);
        decimal(b, sizeof b, r->max, 0);
        if (strcmp(a, b) == 0)
            lv_snprintf(spread, sizeof spread, T(MSG_LATENCY_SCR_RUNS_SAME), r->runs);
        else
            lv_snprintf(spread, sizeof spread, T(MSG_LATENCY_SCR_RUNS), r->runs, a, b);
        int m = (int)(r->match * 100.0f + 0.5f);
        if (cable)
            lv_snprintf(match, sizeof match, T(MSG_LATENCY_SCR_LEVEL_MATCH), r->level_db, m);
        else
            lv_snprintf(match, sizeof match, T(MSG_LATENCY_SCR_MATCH), m);
        lv_snprintf(lines, sizeof lines, "%s\n%s\n%s", smp, spread, match);
        break;
    }
    case LAT_NO_SIGNAL:
        lv_snprintf(big, sizeof big, "%s", T(MSG_LATENCY_SCR_NO_SIGNAL));
        colour = lc = C_CLIP;
        lv_snprintf(lines, sizeof lines, "%s", T(cable ? MSG_LATENCY_SCR_NOTHING_BACK : MSG_LATENCY_SCR_PRESET_BLOCKED));
        break;
    case LAT_CLIPPED:
        lv_snprintf(big, sizeof big, "%s", T(MSG_LATENCY_SCR_CLIPPED));
        colour = lc = C_CLIP;
        if (r->route != LAT_AUX)                /* AUX IN has one gain only */
            lv_snprintf(lines, sizeof lines, "%s", T(MSG_LATENCY_SCR_USE_LINE));
        break;
    case LAT_CANCELLED:
        lv_snprintf(big, sizeof big, "%s", T(MSG_LATENCY_SCR_CANCELLED));
        colour = C_QUIET;
        break;
    default:
        lv_snprintf(big, sizeof big, "\xE2\x80\x93 ms");
        colour = C_QUIET;
        break;
    }
    figures(big, colour, lines, lc);

    /* with a cable, the buffers and the rest (the converters); through the preset all of it is the preset's */
    if (measured && cable) {
        decimal(a, sizeof a, to_ms(LAT_BUFFERS), 1);
        lv_snprintf(ta, sizeof ta, T(MSG_LATENCY_SCR_BUFFERS), LAT_BUFFERS, a);
        decimal(b, sizeof b, r->mean - LAT_BUFFERS, 0);
        decimal(c, sizeof c, to_ms(r->mean - LAT_BUFFERS), 1);
        lv_snprintf(tb, sizeof tb, T(MSG_LATENCY_SCR_CONVERTERS), b, c);
        parts(LAT_BUFFERS, r->mean > LAT_BUFFERS ? r->mean - LAT_BUFFERS : 0, ta, tb);
    } else if (measured) {
        decimal(c, sizeof c, to_ms(r->mean), 1);
        lv_snprintf(tb, sizeof tb, T(MSG_LATENCY_SCR_PRESET_ADDS), c);
        parts(0, r->mean, "", tb);
    } else if (cable) {
        decimal(a, sizeof a, to_ms(LAT_BUFFERS), 1);
        lv_snprintf(ta, sizeof ta, T(MSG_LATENCY_SCR_BUFFERS_ALONE), LAT_BUFFERS, a);
        parts(0, 0, ta, "");
    } else {
        parts(0, 0, "", "");
    }
}

static void refresh(struct ui_ctx *ui)
{
    (void)ui;
    struct latency_result r;
    latency_get(&r);
    int on = r.status == LAT_BUSY, route = on ? r.route : s.route;
    top_bar_sub_note(T(MSG_LATENCY_SCR_TITLE), T(MSG_MENU_CARD_SETTINGS));
    const char *names[LAT_ROUTES];
    unsigned quiet = 0;
    for (int i = 0; i < LAT_ROUTES; i++) {
        names[i] = T(route_name[order[i]]);
        if (on && order[i] != route)
            quiet |= 1u << i;                   /* not while a test runs */
    }
    segs_fill(&s.routes, names, LAT_ROUTES, 1u << place(route), quiet, UI_GUTTER, UI_W - 2 * UI_GUTTER);
    segs_show(&s.routes, 1);
    set_hashed(s.hint, &s.hint_set, T(hints[route]));
    theme_set_text(s.button_text, T(on ? MSG_LATENCY_SCR_CANCEL : MSG_LATENCY_SCR_MEASURE));
    theme_set_bg(s.button, on ? C_SURFACE : C_ACCENT);
    theme_set_color(s.button_text, C_PRIMARY);
    for (int i = 0; i < LAT_RUNS; i++) {
        int done = (on || r.status == LAT_OK || r.status == LAT_UNSTABLE) && i < r.runs;
        theme_set_bg(s.runs[i], done ? (on ? C_SECOND : C_ACCENT) : on && i == r.runs ? C_QUIET : C_RAISED);
    }
    show_result(&r);
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    for (int k = ENC_KNOB1; !d && k <= ENC_KNOB3; k++)
        d = ui_turned(ev, k);
    if (d) {
        pick(ui, place(s.route) + d);
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        run(ui);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_GLOBAL)) {
        ui_back();
        return 1;
    }
    return 0;
}

const struct screen screen_latency = { create, enter, refresh, input, leave, tick };
