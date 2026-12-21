/*
 * Output EQ (from the settings), in the rounded style (ui/theme.h): the original's post-chain EQ, shared with the
 * stock firmware (record 0). The response on a sunk card (the curve, a handle per stage at its frequency and gain,
 * the level at the top right), the selected stage's parameters on the knob dock; the bar says whether the stage is
 * on, its pills flatten the EQ, show the spectrum and switch the whole EQ.
 *
 * Behind the curve, the spectrum of what is playing (on by default): the EQ's input as a grey line, its output as a
 * grey area, drawn by the spectrum panel's backdrop (widgets/analyzer.h, its pixels and its analysis: no second
 * buffer), -90 .. 0 dB of full scale over the card's height but 10 px at its top and bottom.
 *
 * Handles that would cover each other (the defaults put the low cut on the low shelf, the high shelf on the high
 * cut) show side by side (spread()); only where they show moves, the stages keep their frequency and gain.
 *
 * Hold to flatten (the bar's first pill): every gain to 0 dB, both cuts off, the level to 50; the frequencies,
 * widths and switches stay. The pill then reads Undo, which puts the EQ back as it was (until the next change).
 *
 * The profiles (model/eq_profile.h): a chip at the card's top left names the one playing ("3 · FRFR", and the
 * outputs when they are not L + R); a tap on it (or SAVE) raises a sheet with the ten profiles (a tap plays one; the
 * EQ glides there), the outputs the EQ is on (L, R, Send: any of them, at least one; with Send an amber note says
 * it is meant for a Send used as an output, as an FX loop's send it would colour the loop), and Rename (the
 * keyboard) and Copy to... (the EQ playing into the profile tapped next, its name kept). The sheet: MENU turns and
 * presses, EXIT or SAVE = Close. Without touch: MENU onto the chip and press it, or SAVE.
 *
 * Controls: MENU turns = stage (and, after Level, the profile chip), knobs 1-3 = frequency / width (Q) / gain (the
 * level on the last stage), MENU press = stage on / off (on the chip: the profiles), EFX = whole EQ on / off, CTRL = spectrum on / off, SAVE = the profiles, EXIT or GLOBAL = back.
 * Touch: tap a handle or the level = select it, hold a handle = that stage on / off; drag a handle = frequency
 * sideways, gain up / down (a stage that is off comes on); the bar's pills: hold the first to flatten (tap it for
 * Undo), tap Spectrum, tap EQ on / off; drag a dock card sideways = turn its knob; ‹ = back. Changes are heard at
 * once and written to the flash when the screen is left.
 */
#include "dsp/fmath.h"
#include "dsp/global_eq.h"
#include "dsp/pitch.h"
#include "model/eq_profile.h"
#include "model/globals.h"
#include "model/rig.h"
#include "ui/i18n.h"
#include "ui/images/icons.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/analyzer.h"
#include "ui/widgets/dock.h"
#include "ui/widgets/segs.h"
#include "ui/widgets/sheet.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define GRAPH_X   UI_GUTTER
#define GRAPH_Y   (UI_TOPBAR_H + 2)
#define GRAPH_W   (UI_W - 2 * UI_GUTTER)
#define GRAPH_H   (UI_H - UI_DOCK_H - 8 - GRAPH_Y)
#define POINTS    114
#define DB_RANGE  18.0f                     /* the curve: +-18 dB */
#define DRAG_PX   12                        /* finger travel per step (dock) */
#define HANDLE    22                        /* handle diameter */
#define MARGIN    (HANDLE / 2 + 5)          /* 20 Hz and 20 kHz this far inside, so their handles show whole */
#define AXIS_W    (GRAPH_W - 2 * MARGIN)
#define HIT_PX    28                        /* a tap this close to a handle selects it */
#define PAD       10                        /* the texts from the card's edges */
#define LH_12     14
#define LEVEL_H   22
#define LEVEL_PAD 9
#define RING      2
#define BD_TOP    10                        /* the spectrum's picture from the card's top and bottom (138 rows) */
#define C_HANDLE  C_PICKED_BG               /* a stage that is on */
#define STAGES    9
#define CHIP_X    6                         /* the profile chip, at the card's top left */
#define P_COLS    5                         /* the sheet: profiles in 2 rows of 5 */
#define P_GAP     6
#define P_W       ((UI_W - 2 * SHEET_PAD - (P_COLS - 1) * P_GAP) / P_COLS)
#define P_H       40
#define OUT_Y     (SHEET_BODY_Y + 2 * P_H + P_GAP + 10)
#define OUT_H     34
#define NOTE_Y    (OUT_Y + OUT_H + 6)
#define ACT_Y     (NOTE_Y + 18 + 6)
#define ACT_H     36
#define SHEET_H   (ACT_Y + ACT_H + SHEET_BOTTOM)
#define ACTS      2
/* the sheet's cursor (MENU) and tap tags: the profiles, the outputs, the actions, Close */
enum { SC_PROFILE = 0, SC_OUT = EQ_PROFILES, SC_ACT = SC_OUT + GEQ_OUTS, SC_CLOSE = SC_ACT + ACTS, SC_ITEMS };
enum { ACT_RENAME, ACT_COPY };
#define T_OUTSIDE 100
#define BANDS     8                         /* stages with a handle (not the level) */

struct stage {
    const char *mark;                       /* on the handle */
    uint16_t name;                          /* message id */
    int8_t on, f, q, g;                     /* parameter indexes (enum eq_param), -1 = none */
};

static const struct stage stages[STAGES] = {
    { "LC", MSG_EQ_LOW_CUT,    EQ_LOCUT_ON,   EQ_LOCUT_F,   EQ_LOCUT_Q,   -1 },
    { "LS", MSG_EQ_LOW_SHELF,  EQ_LOSHELF_ON, EQ_LOSHELF_F, EQ_LOSHELF_Q, EQ_LOSHELF_G },
    { "1",  MSG_EQ_BAND_1,     EQ_B1_ON,      EQ_B1_F,      EQ_B1_Q,      EQ_B1_G },
    { "2",  MSG_EQ_BAND_2,     EQ_B2_ON,      EQ_B2_F,      EQ_B2_Q,      EQ_B2_G },
    { "3",  MSG_EQ_BAND_3,     EQ_B3_ON,      EQ_B3_F,      EQ_B3_Q,      EQ_B3_G },
    { "4",  MSG_EQ_BAND_4,     EQ_B4_ON,      EQ_B4_F,      EQ_B4_Q,      EQ_B4_G },
    { "HS", MSG_EQ_HIGH_SHELF, EQ_HISHELF_ON, EQ_HISHELF_F, EQ_HISHELF_Q, EQ_HISHELF_G },
    { "HC", MSG_EQ_HIGH_CUT,   EQ_HICUT_ON,   EQ_HICUT_F,   EQ_HICUT_Q,   -1 },
    { "",   MSG_EQ_LEVEL,      -1,            EQ_LEVEL,     -1,           -1 },
};

/* the frequencies named under the curve */
static const struct { uint16_t hz; const char *text; } names_hz[] = {
    { 100, "100 Hz" }, { 1000, "1 kHz" }, { 10000, "10 kHz" },
};
#define NAMES_HZ (int)(sizeof names_hz / sizeof names_hz[0])

static struct {
    int sel;
    lv_obj_t *graph, *level, *level_text;
    struct dock dock;
    int drag_start;
    int drag_stage, drag_x, drag_y;         /* the handle dragged, where it was when the drag began */
    int16_t y[POINTS];                      /* the curve, pixel rows in the graph */
    int16_t rx[BANDS], ry[BANDS];           /* where the stages are in the graph (frequency, gain) */
    int16_t hx[BANDS], hy[BANDS];           /* where their handles show: apart, inside the card (spread()) */
    float undo[EQ_PARAMS];                  /* the EQ before flattening */
    int undo_ok;
    int fft;                                /* the spectrum is shown */
    /* what the graph shows now: redrawn only when one of these moves */
    float drawn[EQ_PARAMS];
    int drawn_on, drawn_sel, drawn_ok;
    int profile;                            /* the profile the undo belongs to */
    /* the profiles' chip and sheet */
    lv_obj_t *chip, *chip_text;
    struct sheet sh;
    lv_obj_t *pcard[EQ_PROFILES], *pname[EQ_PROFILES];
    lv_obj_t *out_label, *note, *act[ACTS], *act_text[ACTS];
    struct segs outs;
    int cursor, copying, reopen;
    uint32_t reopen_tabs;                   /* ui->tabs when the name screen opened: unchanged = came back from it */
    int on_chip;                            /* MENU's cursor is on the profile chip (between Level and Low cut) */
} s SDRAM_BSS;

static int knob_param(int stage, int knob)
{
    const struct stage *st = &stages[stage];
    return knob == 0 ? st->f : knob == 1 ? st->q : st->g;
}

static int stage_on(const struct globals *g, int stage)
{
    return stages[stage].on < 0 || g->eq[stages[stage].on] != 0.0f;
}

static void changed(struct ui_ctx *ui)
{
    globals_apply(ui->globals);
    ui->rev++;
}

static void toggle_stage(struct ui_ctx *ui, int stage)
{
    int k = stages[stage].on;
    if (k < 0)
        return;
    float *v = &ui->globals->eq[k];
    *v = *v != 0.0f ? 0.0f : 1.0f;
    s.undo_ok = 0;
    changed(ui);
}

static void toggle_eq(struct ui_ctx *ui)
{
    ui->globals->eq_on = !ui->globals->eq_on;
    changed(ui);
}

static void set_fft(struct ui_ctx *ui, int on)
{
    s.fft = on;
    analyzer_backdrop_fft(on);
    ui->rev++;
}

static void nudge(struct ui_ctx *ui, int knob, int steps)
{
    int k = knob_param(s.sel, knob);
    if (k < 0 || !steps)
        return;
    /* the high shelf / high cut frequencies have a negative step in the original's table: same direction here */
    globals_eq_nudge(ui->globals, k, steps);
    s.undo_ok = 0;
    changed(ui);
}

/* parameter k to v, within its range (whole Hz, whole dB, like the knobs' steps) */
static void set_param(struct ui_ctx *ui, int k, float v)
{
    const struct eq_param_range *r = &eq_param_ranges[k];
    v = (float)(int)(v + (v >= 0 ? 0.5f : -0.5f));
    v = v < r->min ? r->min : v > r->max ? r->max : v;
    if (ui->globals->eq[k] != v) {
        ui->globals->eq[k] = v;
        s.undo_ok = 0;
        changed(ui);
    }
}

/* flat: no gain, no cut, unity level; Undo: as it was */
static void flatten(struct ui_ctx *ui)
{
    float *eq = ui->globals->eq;
    memcpy(s.undo, eq, sizeof s.undo);
    static const int8_t gains[] = { EQ_LOSHELF_G, EQ_B1_G, EQ_B2_G, EQ_B3_G, EQ_B4_G, EQ_HISHELF_G };
    for (unsigned i = 0; i < sizeof gains; i++)
        eq[gains[i]] = 0.0f;
    eq[EQ_LOCUT_F] = eq_param_ranges[EQ_LOCUT_F].min;      /* 19 Hz: off */
    eq[EQ_HICUT_F] = eq_param_ranges[EQ_HICUT_F].max;      /* 20001 Hz: off */
    eq[EQ_LEVEL] = 50.0f;
    s.undo_ok = 1;
    changed(ui);
    ui_toast(T(MSG_EQ_FLATTENED));
}

static void restore(struct ui_ctx *ui)
{
    memcpy(ui->globals->eq, s.undo, sizeof s.undo);
    s.undo_ok = 0;
    changed(ui);
}

/* ---------------------------------------------------------------- text */

static void param_text(const struct globals *g, int k, char *out, unsigned size)
{
    float v = g->eq[k];
    if (k == EQ_LEVEL) {
        lv_snprintf(out, size, "%d", (int)(v + 0.5f));
    } else if ((k == EQ_LOCUT_F && v <= 19.0f) || (k == EQ_HICUT_F && v >= 20001.0f)) {
        lv_snprintf(out, size, "%s", T(MSG_FSKEYS_OFF));
    } else if (k == stages[s.sel].f) {
        int hz = (int)(v + 0.5f);
        if (hz >= 1000)
            lv_snprintf(out, size, "%d.%d kHz", hz / 1000, hz % 1000 / 100);
        else
            lv_snprintf(out, size, "%d Hz", hz);
    } else if (k == stages[s.sel].q) {
        int t = (int)(v * 100.0f + 0.5f);
        lv_snprintf(out, size, "%d.%02d", t / 100, t % 100);
    } else {
        int db = (int)(v + (v >= 0 ? 0.5f : -0.5f));
        lv_snprintf(out, size, "%s%d dB", db > 0 ? "+" : db < 0 ? "\xE2\x88\x92" : "", db < 0 ? -db : db);
    }
}

static float frac_of(int k, float v)
{
    const struct eq_param_range *r = &eq_param_ranges[k];
    if (r->max - r->min > 1000.0f)          /* frequencies on a log scale: 20 Hz .. 20 kHz */
        return pitch_log2(v / 20.0f) / pitch_log2(1000.0f);
    return (v - r->min) / (r->max - r->min);
}

/* ---------------------------------------------------------------- graph geometry (20 Hz .. 20 kHz, +-18 dB) */

static int x_of_hz(float hz)
{
    float f = pitch_log2(hz / 20.0f) / pitch_log2(1000.0f);
    f = f < 0 ? 0 : f > 1 ? 1 : f;
    return MARGIN + (int)((AXIS_W - 1) * f + 0.5f);
}

static float hz_of_x(int x)
{
    return 20.0f * fm_pow10(3.0f * (float)(x - MARGIN) / (float)(AXIS_W - 1));
}

static int y_of_db(float db)
{
    db = db > DB_RANGE ? DB_RANGE : db < -DB_RANGE ? -DB_RANGE : db;
    return (int)((GRAPH_H - 1) * 0.5f * (1.0f - db / DB_RANGE) + 0.5f);
}

static float db_of_y(int y)
{
    return DB_RANGE * (1.0f - 2.0f * (float)y / (float)(GRAPH_H - 1));
}

/* Where the handles show (display only: what a stage is set to, and what a drag sets, is rx / ry). Handles whose
   circles would touch (closer than STEP sideways and HANDLE up / down) make a group, laid side by side STEP apart in
   the stages' order of frequency (then of the stages), centred on where they are, kept inside the card; groups that
   then touch merge and are laid again. Up / down they stay, inside the card. Run when the EQ changes, never idle. */
#define STEP      (HANDLE + 2)
#define HX_LO     (HANDLE / 2 + 1)
#define HX_HI     (GRAPH_W - 1 - HX_LO)

static int touching(int a, int b)
{
    int dx = s.hx[a] - s.hx[b], dy = s.hy[a] - s.hy[b];
    return dx <= STEP && dx >= -STEP && dy < HANDLE && dy > -HANDLE;   /* side by side counts: a group stays one */
}

static void spread(void)
{
    int order[BANDS];
    for (int i = 0; i < BANDS; i++) {               /* by frequency, the stages' own order on a tie */
        int b = i, k = i;
        while (k > 0 && s.rx[order[k - 1]] > s.rx[b])
            order[k] = order[k - 1], k--;
        order[k] = b;
    }
    for (int b = 0; b < BANDS; b++) {
        int y = s.ry[b];
        s.hx[b] = s.rx[b];
        s.hy[b] = (int16_t)(y < HX_LO ? HX_LO : y > GRAPH_H - 1 - HX_LO ? GRAPH_H - 1 - HX_LO : y);
    }
    for (int pass = 0; pass < BANDS; pass++) {
        int moved = 0;
        for (int i = 0; i < BANDS;) {
            int j = i + 1;                          /* the group order[i .. j-1] */
            for (int in = 1; in && j < BANDS;) {
                in = 0;
                for (int k = i; k < j && !in; k++)
                    in = touching(order[j], order[k]);
                j += in;
            }
            if (j - i > 1) {
                int sum = 0;
                for (int k = i; k < j; k++)
                    sum += s.rx[order[k]];
                int w = (j - i - 1) * STEP, left = sum / (j - i) - w / 2;
                left = left < HX_LO ? HX_LO : left + w > HX_HI ? HX_HI - w : left;
                for (int k = i; k < j; k++) {
                    int x = left + (k - i) * STEP;
                    moved |= s.hx[order[k]] != x;
                    s.hx[order[k]] = (int16_t)x;
                }
            }
            i = j;
        }
        if (!moved)
            break;
    }
}

/* The curve and the handles from the EQ; the card redrawn only when the EQ, its switch or the selection moved. */
static void graph_update(const struct globals *g)
{
    if (s.drawn_ok && s.drawn_on == g->eq_on && s.drawn_sel == s.sel && !memcmp(s.drawn, g->eq, sizeof s.drawn))
        return;
    int moved = !s.drawn_ok || memcmp(s.drawn, g->eq, sizeof s.drawn);
    memcpy(s.drawn, g->eq, sizeof s.drawn);
    s.drawn_on = g->eq_on;
    s.drawn_sel = s.sel;
    s.drawn_ok = 1;
    if (moved) {
        for (int i = 0; i < POINTS; i++)
            s.y[i] = (int16_t)y_of_db(global_eq_response_db(g->eq, hz_of_x(MARGIN + (AXIS_W - 1) * i / (POINTS - 1))));
        for (int b = 0; b < BANDS; b++) {
            const struct stage *st = &stages[b];
            float hz = g->eq[st->f];
            s.rx[b] = (int16_t)x_of_hz(hz);
            /* a stage with gain sits at its gain; a cut on the curve, where its slope is */
            s.ry[b] = (int16_t)(st->g >= 0 ? y_of_db(g->eq[st->g]) : y_of_db(global_eq_response_db(g->eq, hz)));
        }
        spread();
    }
    lv_obj_invalidate(s.graph);
}

static void text_at(lv_layer_t *layer, const char *text, int x, int y, uint32_t colour, int w)
{
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = &font_label_14;
    d.color = rgb(colour);
    d.text = text;
    d.align = LV_TEXT_ALIGN_CENTER;
    lv_area_t a = { x, y, x + w - 1, y + LH_12 };
    lv_draw_label(layer, &d, &a);
}

/* over the backdrop: the curve, then the handles (the selected one last, on top) */
static void graph_draw(lv_event_t *e)
{
    struct ui_ctx *ui = lv_event_get_user_data(e);
    const struct globals *g = ui->globals;
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(s.graph, &a);
    int on = g->eq_on;

    lv_draw_line_dsc_t d;                   /* from edge to edge */
    lv_draw_line_dsc_init(&d);
    d.color = rgb(on ? C_ACCENT_INK : C_QUIET);
    d.width = 2;
    d.round_start = d.round_end = 1;
    for (int i = 1; i < POINTS; i++) {
        d.p1.x = a.x1 + (GRAPH_W - 1) * (i - 1) / (POINTS - 1);
        d.p2.x = a.x1 + (GRAPH_W - 1) * i / (POINTS - 1);
        d.p1.y = a.y1 + s.y[i - 1];
        d.p2.y = a.y1 + s.y[i];
        lv_draw_line(layer, &d);
    }

    for (int n = 0; n <= BANDS; n++) {
        int b = n < BANDS ? n : s.sel;
        if (b >= BANDS || (n < BANDS && b == s.sel))
            continue;
        int cur = b == s.sel, live = stage_on(g, b);
        lv_area_t h = { a.x1 + s.hx[b] - HANDLE / 2, a.y1 + s.hy[b] - HANDLE / 2, 0, 0 };
        h.x2 = h.x1 + HANDLE - 1;
        h.y2 = h.y1 + HANDLE - 1;
        lv_draw_rect_dsc_t r;
        lv_draw_rect_dsc_init(&r);
        r.radius = LV_RADIUS_CIRCLE;
        /* the cursor: the white ring; amber only for a stage that is heard */
        uint32_t fill = cur && live && on ? C_ACCENT_INK : live ? C_HANDLE : C_SURFACE;
        r.bg_color = rgb(fill);
        r.border_width = cur ? RING : 0;
        r.border_color = rgb(C_PRIMARY);
        lv_draw_rect(layer, &r, &h);
        text_at(layer, stages[b].mark, h.x1, h.y1 + (HANDLE - LH_12) / 2, fill == C_ACCENT_INK ? C_BG : live ? C_PRIMARY : C_QUIET,
                HANDLE);
    }
}

/* ---------------------------------------------------------------- the profiles */

static void sheet_fill(struct ui_ctx *ui);

/* "3 · FRFR", then the outputs when they are not L + R ("3 · FRFR · L Send") */
static void outs_text(unsigned outs, char *out, unsigned size)
{
    const char *const names[GEQ_OUTS] = { "L", "R", T(MSG_VOLUMES_SEND_SHORT) };
    out[0] = 0;
    for (int c = 0; c < GEQ_OUTS; c++)
        if (outs & (1u << c))
            lv_snprintf(out + strlen(out), size - (unsigned)strlen(out), "%s%s", out[0] ? " " : "", names[c]);
}

static void chip_refresh(struct ui_ctx *ui)
{
    char name[EQ_PROFILE_NAME + 1], text[64], outs[16];
    int p = eq_profile_active();
    eq_profile_name(p, name);
    lv_snprintf(text, sizeof text, "%d \xC2\xB7 %s", p + 1, name);
    if (ui->settings->eq_outs != GEQ_OUT_DEFAULT) {
        outs_text(ui->settings->eq_outs, outs, sizeof outs);
        lv_snprintf(text + strlen(text), sizeof text - strlen(text), " \xC2\xB7 %s", outs);
    }
    theme_set_text(s.chip_text, text);
    int w = lv_text_get_width(text, (uint32_t)strlen(text), &font_label_14, 0) + 2 * LEVEL_PAD + 2 * RING;
    lv_obj_set_width(s.chip, w);
    theme_set_border(s.chip, s.on_chip ? C_PRIMARY : C_SURFACE);
}

static void open_sheet(struct ui_ctx *ui)
{
    s.copying = 0;
    s.cursor = SC_PROFILE + eq_profile_active();
    sheet_fill(ui);
    sheet_open(&s.sh);
}

static void close_sheet(void)
{
    s.copying = 0;
    sheet_close(&s.sh);
}

static void pick_profile(struct ui_ctx *ui, int i)
{
    char name[EQ_PROFILE_NAME + 1], text[64];
    if (s.copying) {
        s.copying = 0;
        if (i == eq_profile_active())
            return;
        eq_profile_name(i, name);
        lv_snprintf(text, sizeof text, T(eq_profile_copy(i) ? MSG_EQ_SAVE_FAILED : MSG_EQ_COPIED), name);
        ui_toast(text);
        return;
    }
    if (eq_profile_select(i) < 0)
        ui_toast(T(MSG_EQ_SAVE_FAILED));
}

static void toggle_out(struct ui_ctx *ui, int c)
{
    unsigned outs = ui->settings->eq_outs ^ (1u << c);
    if (!(outs & GEQ_OUT_ALL)) {
        ui_toast(T(MSG_EQ_OUTS_ONE));       /* the EQ off is its own switch */
        return;
    }
    ui->settings->eq_outs = (uint8_t)outs;
    settings_apply(ui->settings);
    settings_touch();
}

static void act(struct ui_ctx *ui, int a)
{
    if (a == ACT_RENAME) {
        close_sheet();
        s.reopen = 1;
        s.reopen_tabs = ui->tabs;
        ui_name_eq(eq_profile_active());
    } else {
        s.copying = !s.copying;
    }
}

/* item i of the sheet (the cursor's MENU press, or a tap) */
static void sheet_do(struct ui_ctx *ui, int i)
{
    if (i == SC_CLOSE || i == T_OUTSIDE) {
        close_sheet();
    } else if (i >= SC_ACT) {
        act(ui, i - SC_ACT);
    } else if (i >= SC_OUT) {
        s.copying = 0;
        toggle_out(ui, i - SC_OUT);
    } else {
        pick_profile(ui, i - SC_PROFILE);
    }
    ui->rev++;
}

static void on_sheet(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_TAP || !sheet_shown(&s.sh))
        return;
    if (g->tag != T_OUTSIDE && g->tag != SC_CLOSE)
        s.cursor = g->tag;
    sheet_do(ui, g->tag);
}

static void on_out(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_TAP || !sheet_shown(&s.sh))
        return;
    s.cursor = SC_OUT + g->tag;
    sheet_do(ui, SC_OUT + g->tag);
}

static void on_chip(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        open_sheet(ui);
}

/* the sheet as the profiles, the outputs and the cursor are now */
static void sheet_fill(struct ui_ctx *ui)
{
    char name[EQ_PROFILE_NAME + 1], title[64];
    int on = eq_profile_active();
    for (int i = 0; i < EQ_PROFILES; i++) {
        eq_profile_name(i, name);
        theme_set_text(s.pname[i], name);
        sheet_card_paint(s.pcard[i], i == on ? C_PICKED_BG : C_RAISED, s.cursor == SC_PROFILE + i);
        theme_set_color(s.pname[i], i == on ? C_ACCENT : C_PRIMARY);
    }
    const char *const outs[GEQ_OUTS] = { "L", "R", T(MSG_VOLUMES_SEND_SHORT) };    /* as Volumes names them */
    theme_set_text(s.out_label, T(MSG_EQ_OUTPUTS));     /* here: the language may have changed since */
    segs_lay(&s.outs, outs, GEQ_OUTS, ui->settings->eq_outs, 0, UI_W - SHEET_PAD, 16);
    segs_cursor(&s.outs, s.cursor >= SC_OUT && s.cursor < SC_ACT ? s.cursor - SC_OUT : -1);
    segs_show(&s.outs, 1);
    int send = (ui->settings->eq_outs & GEQ_OUT_SEND) != 0;
    theme_set_text(s.note, T(s.copying ? MSG_EQ_COPY_NOTE : send ? MSG_EQ_SEND_NOTE : MSG_EQ_PROFILES_NOTE));
    theme_set_color(s.note, s.copying || send ? C_WARN : C_QUIET);
    const uint16_t words[ACTS] = { MSG_EQ_RENAME, MSG_EQ_COPY };
    int lit[ACTS] = { 0, s.copying };
    for (int a = 0; a < ACTS; a++) {
        theme_set_text(s.act_text[a], T(words[a]));
        lv_obj_center(s.act_text[a]);
        sheet_card_paint(s.act[a], lit[a] ? C_PICKED_BG : C_RAISED, s.cursor == SC_ACT + a);
        theme_set_color(s.act_text[a], lit[a] ? C_ACCENT : C_PRIMARY);
    }
    eq_profile_name(on, name);
    lv_snprintf(title, sizeof title, T(MSG_EQ_PROFILES_TITLE), on + 1, name);
    sheet_set(&s.sh, SHEET_H, title, T(MSG_EQ_CLOSE), s.cursor == SC_CLOSE);
}

static int sheet_input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        s.cursor = ((s.cursor + d) % SC_ITEMS + SC_ITEMS) % SC_ITEMS;
        ui->rev++;
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        sheet_do(ui, s.cursor);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_SAVE)) {
        close_sheet();
        ui->rev++;
        return 1;
    }
    /* the knobs and the other buttons wait; the footswitches play on */
    return ev->type == IN_TURN || ui_pressed(ev, BTN_EFX) || ui_pressed(ev, BTN_CTRL) || ui_pressed(ev, BTN_GLOBAL);
}

static void sheet_create_once(void)
{
    if (s.sh.dim)
        return;                             /* on the top layer: made once */
    sheet_create(&s.sh, on_sheet, T_OUTSIDE);
    for (int i = 0; i < EQ_PROFILES; i++) {
        int x = SHEET_PAD + (i % P_COLS) * (P_W + P_GAP), y = SHEET_BODY_Y + (i / P_COLS) * (P_H + P_GAP);
        s.pcard[i] = sheet_card(s.sh.box, x, y, P_W, P_H, R_TILE);
        gesture_bind(s.pcard[i], on_sheet, SC_PROFILE + i);
        s.pname[i] = theme_label(s.pcard[i], &font_label_14, C_PRIMARY, 0);
        theme_one_line(s.pname[i], P_W - 12);
        lv_obj_center(s.pname[i]);
        lv_obj_set_style_text_align(s.pname[i], LV_TEXT_ALIGN_CENTER, 0);
    }
    s.out_label = theme_label(s.sh.box, &font_body_16, C_SECOND, 0);
    lv_label_set_text(s.out_label, T(MSG_EQ_OUTPUTS));
    lv_obj_set_pos(s.out_label, SHEET_PAD + 2, OUT_Y + (OUT_H - 18) / 2);
    segs_create(&s.outs, s.sh.box, OUT_Y, OUT_H, &font_label_14, on_out);
    s.note = theme_label(s.sh.box, &font_label_14, C_QUIET, 0);
    theme_one_line(s.note, UI_W - 2 * SHEET_PAD - 4);
    lv_obj_set_pos(s.note, SHEET_PAD + 2, NOTE_Y);
    int aw = (UI_W - 2 * SHEET_PAD - (ACTS - 1) * P_GAP) / ACTS;
    for (int a = 0; a < ACTS; a++) {
        s.act[a] = sheet_card(s.sh.box, SHEET_PAD + a * (aw + P_GAP), ACT_Y, aw, ACT_H, R_CARD);
        gesture_bind(s.act[a], on_sheet, SC_ACT + a);
        s.act_text[a] = theme_label(s.act[a], &font_label_14, C_PRIMARY, 0);
        lv_obj_center(s.act_text[a]);
    }
}

/* ---------------------------------------------------------------- touch */

static void on_pill(int i, int held)
{
    struct ui_ctx *ui = ui_context();
    if (i == 0) {                           /* hold: flat; tap: Undo, or how to flatten */
        if (held && !s.undo_ok)
            flatten(ui);
        else if (!held && s.undo_ok)
            restore(ui);
        else if (!held)
            ui_toast(T(MSG_EQ_HOLD_FLAT));
    } else if (i == 1) {
        set_fft(ui, !s.fft);
    } else {
        toggle_eq(ui);
    }
}

/* the handle nearest to (x, y) in the graph, -1 = none close enough */
static int handle_at(int x, int y)
{
    int best = -1, best_d = HIT_PX * HIT_PX;
    for (int b = 0; b < BANDS; b++) {
        int dx = x - s.hx[b], dy = y - s.hy[b], d2 = dx * dx + dy * dy;
        if (d2 < best_d || (d2 == best_d && b == s.sel)) {
            best = b;
            best_d = d2;
        }
    }
    return best;
}

static void on_graph(struct ui_ctx *ui, const struct gesture *g)
{
    lv_area_t a;
    lv_obj_get_coords(s.graph, &a);
    if (g->kind == GESTURE_TAP || g->kind == GESTURE_LONG) {
        int b = handle_at(g->x - a.x1, g->y - a.y1);
        if (b < 0)
            return;
        if (b != s.sel) {
            s.sel = b;
            s.on_chip = 0;
            ui->rev++;
        }
        if (g->kind == GESTURE_LONG)
            toggle_stage(ui, b);
        return;
    }
    if (g->kind != GESTURE_DRAG)
        return;
    if (g->first) {                         /* the handle under the finger where it went down */
        s.drag_stage = handle_at(g->x - g->dx - a.x1, g->y - g->dy - a.y1);
        if (s.drag_stage < 0)
            return;
        s.sel = s.drag_stage;
        s.on_chip = 0;
        s.drag_x = s.rx[s.sel];             /* from the stage's own place: a handle shown aside moves no setting */
        s.drag_y = s.ry[s.sel];
        if (!stage_on(ui->globals, s.sel))
            toggle_stage(ui, s.sel);
    }
    if (s.drag_stage < 0)
        return;
    const struct stage *st = &stages[s.drag_stage];
    int x = s.drag_x + g->dx, y = s.drag_y + g->dy;
    x = x < 0 ? 0 : x > GRAPH_W - 1 ? GRAPH_W - 1 : x;
    y = y < 0 ? 0 : y > GRAPH_H - 1 ? GRAPH_H - 1 : y;
    float hz = hz_of_x(x);
    if (st->f == EQ_LOCUT_F && x <= MARGIN)
        hz = 19.0f;                         /* the far left: the low cut off, as on the stock editor */
    if (st->f == EQ_HICUT_F && x >= GRAPH_W - 1 - MARGIN)
        hz = 20001.0f;
    set_param(ui, st->f, hz);
    if (st->g >= 0)
        set_param(ui, st->g, db_of_y(y));
    ui->rev++;
}

static void on_level(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP && s.sel != STAGES - 1) {
        s.sel = STAGES - 1;
        s.on_chip = 0;
        ui->rev++;
    }
}

static void on_cell(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_DRAG || g->vertical)
        return;
    if (g->first)
        s.drag_start = 0;
    int steps = g->dx / DRAG_PX;
    if (steps != s.drag_start) {
        nudge(ui, g->tag, steps - s.drag_start);
        s.drag_start = steps;
    }
}

/* ---------------------------------------------------------------- drawing */

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    /* the card: the backdrop (the dB lines at +-9 and 0, the spectrum), the texts, the level; the rest drawn over it */
    s.graph = theme_box(root, GRAPH_X, GRAPH_Y, GRAPH_W, GRAPH_H, C_SUNK);
    lv_obj_set_style_radius(s.graph, R_CARD, 0);
    const int16_t rows[] = { (int16_t)(y_of_db(9.0f) - BD_TOP), (int16_t)(y_of_db(0.0f) - BD_TOP),
                             (int16_t)(y_of_db(-9.0f) - BD_TOP) };
    analyzer_backdrop_create(s.graph, GRAPH_W, GRAPH_H - 2 * BD_TOP, BD_TOP, MARGIN, AXIS_W, rows, 3);
    lv_obj_t *top = theme_label(s.graph, &font_label_14, C_SECOND, 0);
    lv_label_set_text(top, "+18 dB");
    lv_obj_set_pos(top, PAD, 4 + LEVEL_H + 4);     /* under the profile chip */
    for (int i = 0; i < NAMES_HZ; i++) {
        lv_obj_t *l = theme_label(s.graph, &font_label_14, C_QUIET, 0);
        lv_label_set_text(l, names_hz[i].text);
        int w = lv_text_get_width(names_hz[i].text, (uint32_t)strlen(names_hz[i].text), &font_label_14, 0);
        lv_obj_set_pos(l, x_of_hz(names_hz[i].hz) - w / 2, GRAPH_H - 5 - LH_12);
    }
    s.level = theme_box(s.graph, 0, 4, 10, LEVEL_H, C_SURFACE);
    lv_obj_set_style_radius(s.level, LEVEL_H / 2, 0);
    lv_obj_set_style_border_width(s.level, RING, 0);
    lv_obj_set_style_border_color(s.level, rgb(C_SURFACE), 0);
    s.level_text = theme_label(s.level, &font_label_14, C_SECOND, 0);
    lv_obj_center(s.level_text);
    gesture_bind(s.level, on_level, 0);
    s.chip = theme_box(s.graph, CHIP_X, 4, 10, LEVEL_H, C_SURFACE);
    lv_obj_set_style_radius(s.chip, LEVEL_H / 2, 0);
    lv_obj_set_style_border_width(s.chip, RING, 0);
    lv_obj_set_style_border_color(s.chip, rgb(C_SURFACE), 0);
    s.chip_text = theme_label(s.chip, &font_label_14, C_PRIMARY, 0);
    lv_obj_center(s.chip_text);
    gesture_bind(s.chip, on_chip, 0);
    sheet_create_once();
    lv_obj_add_event_cb(s.graph, graph_draw, LV_EVENT_DRAW_POST, ui);
    gesture_bind(s.graph, on_graph, 0);
    s.drag_stage = -1;
    s.drawn_ok = 0;
    s.fft = 1;

    dock_create(&s.dock, root);
    for (int i = 0; i < DOCK_CELLS; i++)
        gesture_bind(s.dock.cell[i].box, on_cell, i);
}

static void enter(struct ui_ctx *ui)
{
    s.undo_ok = 0;
    s.drawn_ok = 0;
    s.profile = eq_profile_active();
    /* back from naming a profile; not when the name screen went home (EXIT held) and the EQ is opened again later */
    int reopen = s.reopen && s.reopen_tabs == ui->tabs;
    s.reopen = 0;
    if (reopen) {
        s.copying = 0;
        sheet_fill(ui);
        sheet_open(&s.sh);
    }
    analyzer_backdrop_enter(s.fft);
    graph_update(ui->globals);
}

static void leave(struct ui_ctx *ui)
{
    if (sheet_shown(&s.sh))
        sheet_close(&s.sh);
    analyzer_backdrop_leave();
    if (globals_save(ui->globals, &ui->rig->src))
        ui_toast(T(MSG_EQ_SAVE_FAILED));
}

static void tick(struct ui_ctx *ui)
{
    (void)ui;
    analyzer_backdrop_tick();
}

static void refresh(struct ui_ctx *ui)
{
    const struct globals *g = ui->globals;
    const struct stage *st = &stages[s.sel];
    if (s.profile != eq_profile_active()) {     /* another profile plays: the undo was the other one's */
        s.profile = eq_profile_active();
        s.undo_ok = 0;
    }
    chip_refresh(ui);
    if (sheet_shown(&s.sh))
        sheet_fill(ui);

    char note[96];
    if (s.on_chip)
        lv_snprintf(note, sizeof note, "%s", T(MSG_EQ_CHIP_NOTE));
    else if (st->on >= 0)
        lv_snprintf(note, sizeof note, T(stage_on(g, s.sel) ? MSG_EQ_STAGE_ON : MSG_EQ_STAGE_OFF), T(st->name));
    else
        lv_snprintf(note, sizeof note, "%s", T(MSG_EQ_LEVEL_NOTE));
    top_bar_sub_note(T(MSG_MENU_CARD_EQ), note);
    const struct top_pill pills[3] = {
        { s.undo_ok ? T(MSG_EQ_UNDO) : T(MSG_EQ_FLAT), 0, s.undo_ok ? TOP_PILL_PLAIN : TOP_PILL_QUIET },
        { T(MSG_EQ_SPECTRUM), 0, s.fft ? TOP_PILL_LIT : TOP_PILL_QUIET },
        { T(g->eq_on ? MSG_EQ_EQ_ON : MSG_EQ_EQ_OFF), &icon_power, g->eq_on ? TOP_PILL_LIT : TOP_PILL_QUIET },
    };
    top_bar_pills(pills, 3, on_pill);

    /* the level, at the card's top right: ringed when it is the stage */
    char level[24];
    lv_snprintf(level, sizeof level, T(MSG_EQ_LEVEL_VALUE), (int)(g->eq[EQ_LEVEL] + 0.5f));
    theme_set_text(s.level_text, level);
    int w = lv_text_get_width(level, (uint32_t)strlen(level), &font_label_14, 0) + 2 * LEVEL_PAD + 2 * RING;
    lv_obj_set_width(s.level, w);
    lv_obj_set_x(s.level, GRAPH_W - 6 - w);   /* its text stays centred (aligned in create) */
    theme_set_border(s.level, s.sel == STAGES - 1 ? C_PRIMARY : C_SURFACE);
    theme_set_color(s.level_text, s.sel == STAGES - 1 ? C_PRIMARY : C_SECOND);

    int live = g->eq_on && stage_on(g, s.sel);
    for (int i = 0; i < DOCK_CELLS; i++) {
        int k = knob_param(s.sel, i);
        if (k < 0) {
            dock_empty(&s.dock, i);
            continue;
        }
        char v[24];
        param_text(g, k, v, sizeof v);
        const char *label = k == EQ_LEVEL ? T(MSG_EQ_LEVEL) : T(i == 0 ? MSG_EQ_FREQUENCY : i == 1 ? MSG_EQ_WIDTH : MSG_EQ_GAIN);
        dock_set(&s.dock, i, label, "", v, frac_of(k, g->eq[k]), C_ACCENT_INK, !live);
    }
    graph_update(g);
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    if (sheet_shown(&s.sh))
        return sheet_input(ui, ev);
    if (ui_pressed(ev, BTN_SAVE)) {
        open_sheet(ui);
        return 1;
    }
    int d = ui_turned(ev, ENC_MENU);
    if (d) {                                /* the stages and, after Level, the profile chip */
        int at = ((s.on_chip ? STAGES : s.sel) + d) % (STAGES + 1);
        at = at < 0 ? at + STAGES + 1 : at;
        s.on_chip = at == STAGES;
        if (!s.on_chip)
            s.sel = at;
        ui->rev++;
        return 1;
    }
    for (int k = ENC_KNOB1; k <= ENC_KNOB3; k++) {
        if (ev->type == IN_TURN && ev->id == k) {
            nudge(ui, k - ENC_KNOB1, k == ENC_KNOB1 ? ev->fast : ev->delta);   /* frequencies accelerate */
            return 1;
        }
    }
    if (ui_pressed(ev, BTN_MENU)) {
        if (s.on_chip)
            open_sheet(ui);
        else
            toggle_stage(ui, s.sel);
        return 1;
    }
    if (ui_pressed(ev, BTN_EFX)) {
        toggle_eq(ui);
        return 1;
    }
    if (ui_pressed(ev, BTN_CTRL)) {
        set_fft(ui, !s.fft);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT) || ui_pressed(ev, BTN_GLOBAL)) {
        ui_back();
        return 1;
    }
    return 0;
}

const struct screen screen_eq = { create, enter, refresh, input, leave, tick };
