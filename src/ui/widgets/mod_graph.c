#include "ui/widgets/mod_graph.h"
#include "engine/modulators.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: drawn from SDRAM like the screens */

#define CYCLES 2                    /* LFO cycles drawn */
#define C_STEP C_PICKED_BG          /* a sequence's steps */
#define MARGIN 2                    /* redrawn around the point (its edge is smoothed) */

struct area { int l, r, t, b; };

static const struct preset_mod *mod_of(const struct mod_graph *g)
{
    return &g->ui->rig->preset.mods.m[g->mod & 3];
}

/* a shape whose drawing is the shape itself (not what it did: the random ones) */
static int drawn_shape(const struct preset_mod *m)
{
    return m->type == MOD_LFO && m->shape != MS_RANDOM && m->shape != MS_SMOOTH;
}

/* an LFO shape at p (0..1 of a cycle), as engine/modulators.c plays it */
static float shape_at(int shape, float p)
{
    switch (shape) {
    case MS_TRIANGLE: return p < 0.5f ? 2.0f * p : 2.0f - 2.0f * p;
    case MS_SQUARE:   return p < 0.5f ? 1.0f : 0.0f;
    case MS_SAW_UP:   return p;
    case MS_SAW_DOWN: return 1.0f - p;
    default:                                    /* a sine from its bottom */
        return 0.5f - 0.5f * (float)lv_trigo_cos((int16_t)(p * 360.0f)) / (float)LV_TRIGO_SIN_MAX;
    }
}

/* the corners of one cycle of the straight shapes, (p, value) pairs; 0 = the shape is curved (sampled) */
static int corners(int shape, const float **out)
{
    static const float tri[] = { 0, 0, 0.5f, 1, 1, 0 };
    static const float square[] = { 0, 1, 0.5f, 1, 0.5f, 0, 1, 0 };
    static const float up[] = { 0, 0, 1, 1 };
    static const float down[] = { 0, 1, 1, 0 };
    switch (shape) {
    case MS_TRIANGLE: *out = tri; return 3;
    case MS_SQUARE:   *out = square; return 4;
    case MS_SAW_UP:   *out = up; return 2;
    case MS_SAW_DOWN: *out = down; return 2;
    default:          return 0;
    }
}

static int ypos(const struct area *a, float v)
{
    v = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
    return a->b - (int)(v * (float)(a->b - a->t) + 0.5f);
}

static void line(lv_layer_t *layer, int x1, int y1, int x2, int y2, int w, uint32_t colour, lv_opa_t opa)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.width = w;
    d.color = rgb(colour);
    d.opa = opa;
    d.round_start = d.round_end = 1;
    d.p1.x = x1, d.p1.y = y1, d.p2.x = x2, d.p2.y = y2;
    lv_draw_line(layer, &d);
}

static void rect(lv_layer_t *layer, int x1, int y1, int x2, int y2, uint32_t fill, uint32_t border, int radius)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = radius;
    d.bg_color = rgb(fill);
    d.bg_opa = fill == 0 ? LV_OPA_TRANSP : LV_OPA_COVER;
    d.border_color = rgb(border);
    d.border_width = border ? 1 : 0;
    lv_area_t a = { x1, y1, x2, y2 };
    lv_draw_rect(layer, &d, &a);
}

static int dot_r(const struct mod_graph *g)
{
    return g->small ? 3 : 4;
}

/* the point, plain amber, where tick last put it (what it invalidated) */
static void dot(const struct mod_graph *g, lv_layer_t *layer, int x, int y)
{
    int r = dot_r(g);
    if (g->dot_set)
        x = g->dot_x, y = g->dot_y;
    rect(layer, x - r, y - r, x + r, y + r, C_ACCENT, 0, LV_RADIUS_CIRCLE);
}

/* where an LFO's point is now on its two cycles */
static void lfo_point(const struct mod_graph *g, const struct area *a, int *x, int *y)
{
    int w = a->r - a->l;
    float pos = ((float)(mods_cycle(g->mod) % CYCLES) + mods_phase(g->mod)) / (float)CYCLES;
    *x = a->l + (int)(pos * (float)w + 0.5f);
    *y = ypos(a, mods_value(g->mod));
}

static void draw_lfo(const struct mod_graph *g, lv_layer_t *layer, const struct area *a, const struct preset_mod *m)
{
    int w = a->r - a->l, px = 0, py = 0, first = 1, lw = g->small ? 1 : 2;
    const float *c;
    int nc = corners(m->shape, &c);
    if (nc) {                                   /* the corners, cycle after cycle (the jumps drawn upright) */
        for (int cy = 0; cy < CYCLES; cy++)
            for (int k = 0; k < nc; k++) {
                int x = a->l + (int)(((float)cy + c[2 * k]) * (float)w / (float)CYCLES + 0.5f);
                int y = ypos(a, c[2 * k + 1]);
                if (!first)
                    line(layer, px, py, x, y, lw, C_ACCENT, LV_OPA_COVER);
                px = x, py = y, first = 0;
            }
    } else {                                    /* the sine, a point every 3 px */
        int n = w / 3;
        px = a->l, py = ypos(a, shape_at(m->shape, 0.0f));
        for (int i = 1; i <= n; i++) {
            float t = (float)i * (float)CYCLES / (float)n, p = t - (float)(int)t;
            int x = a->l + i * w / n, y = ypos(a, shape_at(m->shape, p));
            line(layer, px, py, x, y, lw, C_ACCENT, LV_OPA_COVER);
            px = x, py = y;
        }
    }
    if (m->phase) {                             /* where it starts when the preset loads */
        int x = a->l + (int)((float)m->phase * 0.01f * (float)w / (float)CYCLES);
        line(layer, x, a->b - 6, x, a->b + 3, 2, C_QUIET, LV_OPA_COVER);
    }
    int x, y;
    lfo_point(g, a, &x, &y);
    dot(g, layer, x, y);
}

/* what the modulator did over the last seconds, the newest on the right */
static void draw_history(const struct mod_graph *g, lv_layer_t *layer, const struct area *a)
{
    if (g->hist_n < 1)
        return;
    int w = a->r - a->l, px = 0, py = 0, lw = g->small ? 1 : 2;
    for (int k = 0; k < g->hist_n; k++) {
        float v = g->hist[(g->hist_at + MOD_GRAPH_HIST - g->hist_n + k) % MOD_GRAPH_HIST];
        int x = a->r - (g->hist_n - 1 - k) * w / (MOD_GRAPH_HIST - 1), y = ypos(a, v);
        if (k)
            line(layer, px, py, x, y, lw, C_ACCENT, LV_OPA_COVER);
        px = x, py = y;
    }
    dot(g, layer, px, py);
}

static int seq_steps(const struct preset_mod *m)
{
    return m->steps >= 1 && m->steps <= MOD_STEPS ? m->steps : 1;
}

/* step i's column, the gap between columns left out */
static void seq_column(const struct mod_graph *g, const struct area *a, int n, int i, int *x1, int *x2)
{
    int w = a->r - a->l, gap = g->small && n > 8 ? 1 : 2;
    *x1 = a->l + i * w / n + gap;
    *x2 = a->l + (i + 1) * w / n - gap;
}

/* a bar per step from the bottom, the one playing amber (tick's), the outlined one in a white ring, the glides as
   ramps over them */
static void draw_seq(const struct mod_graph *g, lv_layer_t *layer, const struct area *a, const struct preset_mod *m)
{
    int n = seq_steps(m), w = a->r - a->l;
    for (int i = 0; i < n; i++) {
        int x1, x2, y = ypos(a, (float)(m->step[i] > 100 ? 100 : m->step[i]) * 0.01f);
        seq_column(g, a, n, i, &x1, &x2);
        rect(layer, x1, y < a->b - 2 ? y : a->b - 2, x2, a->b, i == g->play ? C_ACCENT : C_STEP, 0, 2);
        if (i == g->outline_step) {
            lv_draw_rect_dsc_t d;
            lv_draw_rect_dsc_init(&d);
            d.radius = R_TILE;
            d.bg_opa = LV_OPA_TRANSP;
            d.border_color = rgb(C_PRIMARY);
            d.border_width = 2;
            lv_area_t r = { x1 - 3, a->t - 3, x2 + 3, a->b + 3 };
            lv_draw_rect(layer, &d, &r);
        }
    }
    if (m->glide) {
        float gl = (float)(m->glide > 100 ? 100 : m->glide) * 0.01f;
        for (int i = 0; i < n; i++) {
            int x0 = a->l + i * w / n, x1 = a->l + (i + 1) * w / n;
            int xg = x0 + (int)(gl * (float)(x1 - x0));
            int yu = ypos(a, (float)m->step[(i + n - 1) % n] * 0.01f), yv = ypos(a, (float)m->step[i] * 0.01f);
            line(layer, x0, yu, xg, yv, 1, C_PRIMARY, LV_OPA_70);
            line(layer, xg, yv, x1, yv, 1, C_PRIMARY, LV_OPA_70);
        }
    }
}

/* where along a stage (0..1) its bend reaches y (bisection: the bend only rises) */
static float bend_at(int c, float y)
{
    float lo = 0.0f, hi = 1.0f;
    for (int k = 0; k < 14; k++) {
        float mid = 0.5f * (lo + hi);
        if (mod_bend(c, mid) < y)
            lo = mid;
        else
            hi = mid;
    }
    return 0.5f * (lo + hi);
}

/* one stage from (x0, v0) to (x1, v1) along its bend, a point every 3 px */
static void adsr_stage(const struct mod_graph *g, lv_layer_t *layer, const struct area *a, int x0, int x1, float v0,
                       float v1, int c)
{
    int n = (x1 - x0) / 3 > 1 ? (x1 - x0) / 3 : 1, px = x0, py = ypos(a, v0), lw = g->small ? 1 : 2;
    for (int i = 1; i <= n; i++) {
        float u = (float)i / (float)n;
        int x = x0 + (int)(u * (float)(x1 - x0) + 0.5f), y = ypos(a, v0 + (v1 - v0) * mod_bend(c, u));
        line(layer, px, py, x, y, lw, C_ACCENT, LV_OPA_COVER);
        px = x, py = y;
    }
}

/* the ADSR's shape, the stages as wide as their times (each at least a little; the sustain a fifth when the key
   holds it, as long as `hold` on a SHOT), the point where it is now on it */
/* the stages' ends along the plot */
static void adsr_ends(const struct area *a, const struct preset_mod *m, int x[5])
{
    int w = a->r - a->l, shot = m->trig == MT_SHOT || m->trig == MT_PICK;
    float t[4] = { (float)m->attack, (float)m->decay, shot ? (float)m->hold : 0.0f, (float)m->release };
    float sum = t[0] + t[1] + t[2] + t[3], fixed = shot ? 0.0f : 0.2f * (float)w, wd[4], total = 0.0f;
    for (int k = 0; k < 4; k++) {
        wd[k] = k == 2 && !shot ? fixed : (sum > 0.0f ? ((float)w - fixed) * t[k] / sum : 0.0f);
        if (wd[k] < 0.06f * (float)w)
            wd[k] = 0.06f * (float)w;
        total += wd[k];
    }
    x[0] = a->l;
    for (int k = 0; k < 4; k++)
        x[k + 1] = k == 3 ? a->r : x[k] + (int)(wd[k] * (float)w / total + 0.5f);
}

/* where the ADSR is now on its shape; returns its stage */
static int adsr_point(const struct mod_graph *g, const struct area *a, const struct preset_mod *m, const int x[5],
                      int *px_out, int *py_out)
{
    float sus = (float)(m->sustain > 100 ? 100 : m->sustain) * 0.01f;
    float v = mods_value(g->mod), u = 0.0f;
    int st = mods_stage(g->mod), px = a->l;
    if (st == MST_ATTACK) {
        u = bend_at(m->curve[0], v);
        px = x[0] + (int)(u * (float)(x[1] - x[0]));
    } else if (st == MST_DECAY) {
        u = sus < 1.0f ? bend_at(m->curve[1], (1.0f - v) / (1.0f - sus)) : 1.0f;
        px = x[1] + (int)(u * (float)(x[2] - x[1]));
    } else if (st == MST_SUSTAIN) {
        px = (x[2] + x[3]) / 2;
    } else if (st == MST_RELEASE) {
        u = sus > 0.0f && v < sus ? bend_at(m->curve[2], 1.0f - v / sus) : 0.0f;
        px = x[3] + (int)(u * (float)(x[4] - x[3]));
    }
    *px_out = px;
    *py_out = ypos(a, v);
    return st;
}

static void draw_adsr(const struct mod_graph *g, lv_layer_t *layer, const struct area *a, const struct preset_mod *m)
{
    int shot = m->trig == MT_SHOT || m->trig == MT_PICK, x[5];
    adsr_ends(a, m, x);
    float sus = (float)(m->sustain > 100 ? 100 : m->sustain) * 0.01f;
    adsr_stage(g, layer, a, x[0], x[1], 0.0f, 1.0f, m->curve[0]);
    adsr_stage(g, layer, a, x[1], x[2], 1.0f, sus, m->curve[1]);
    line(layer, x[2], ypos(a, sus), x[3], ypos(a, sus), g->small ? 1 : 2, C_ACCENT, shot ? LV_OPA_COVER : LV_OPA_60);
    adsr_stage(g, layer, a, x[3], x[4], sus, 0.0f, m->curve[2]);
    for (int k = 1; k < 4 && !g->small; k++)        /* the stages' ends */
        line(layer, x[k], a->b - 3, x[k], a->b + 2, 1, C_QUIET, LV_OPA_COVER);

    int px, py;
    adsr_point(g, a, m, x, &px, &py);
    dot(g, layer, px, py);
}

/* ---------------------------------------------------------------- PICK: its levels in dB, upright */

/* a level's height: MOD_DB_MIN at the bottom, 0 dB at the top */
static int db_y(const struct area *a, float db)
{
    return ypos(a, (db - (float)MOD_DB_MIN) / (float)-MOD_DB_MIN);
}

static void text_at(lv_layer_t *layer, const char *text, int x, int y, int w, uint32_t colour, lv_text_align_t al)
{
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = &font_label_14;
    d.color = rgb(colour);
    d.text = text;
    d.text_local = 1;
    d.align = al;
    lv_area_t r = { x, y, x + w - 1, y + 16 };
    lv_draw_label(layer, &d, &r);
}

/* the meter's column at the right: the input's level now, and the last pick's peak held on it */
#define METER_W 10

/* the range from Softest to Hardest shaded, their lines (named on the big drawing), the input's level now as a bar
   at the right and the last pick as an amber line across, its point on the bar */
static void draw_pick(const struct mod_graph *g, lv_layer_t *layer, const struct area *a, const struct preset_mod *m)
{
    int ys = db_y(a, (float)m->soft), yh = db_y(a, (float)m->hard), lw = g->small ? 1 : 2;
    int mr = a->r, ml = a->r - (g->small ? 6 : METER_W), lr = ml - (g->small ? 4 : 8);
    rect(layer, a->l, yh, lr, ys, C_PICKED_BG, 0, 0);
    float pk = mods_pick_db(g->mod);
    int py = pk > (float)MOD_DB_MIN - 20.0f ? db_y(a, pk) : -1;
    if (py >= 0)
        line(layer, a->l, py, lr, py, 1, C_ACCENT, LV_OPA_70);
    int sx = a->l, hx = a->l;                       /* where each line starts: after its name on the big drawing */
    if (!g->small) {
        /* each name sits on its line at the left, pushed apart (Hardest up, Softest down) when the lines are close */
        enum { TH = 16, GAP = 6 };
        char th[40], ts[40];
        lv_snprintf(th, sizeof th, "%s %d dB", T(MSG_MODS_SET_HARD), m->hard);
        lv_snprintf(ts, sizeof ts, "%s %d dB", T(MSG_MODS_SET_SOFT), m->soft);
        int top = a->t - 4, bot = a->b + 4;
        int lh = yh - TH / 2, ls = ys - TH / 2, pushed = ls - lh < TH;
        if (pushed) {
            int mid = (lh + ls) / 2;
            lh = mid - TH / 2;
            ls = lh + TH;
        }
        if (lh < top) {
            ls += top - lh;
            lh = top;
        }
        if (ls + TH > bot) {
            lh -= ls + TH - bot;
            ls = bot - TH;
        }
        hx = a->l + lv_text_get_width(th, (uint32_t)strlen(th), &font_label_14, 0) + GAP;
        sx = a->l + lv_text_get_width(ts, (uint32_t)strlen(ts), &font_label_14, 0) + GAP;
        text_at(layer, th, a->l, lh, lr - a->l, C_PRIMARY, LV_TEXT_ALIGN_LEFT);
        text_at(layer, ts, a->l, ls, lr - a->l, C_SECOND, LV_TEXT_ALIGN_LEFT);
        if (pushed)                                 /* the names off their lines: neither line under a name */
            hx = sx = hx > sx ? hx : sx;
    }
    line(layer, sx, ys, lr, ys, lw, C_SECOND, LV_OPA_COVER);
    line(layer, hx, yh, lr, yh, lw, C_PRIMARY, LV_OPA_COVER);
    rect(layer, ml, a->t, mr, a->b, C_BG, 0, 2);                      /* the meter */
    float now = mods_level_db(g->mod);
    if (now > (float)MOD_DB_MIN)
        rect(layer, ml, db_y(a, now), mr, a->b, C_QUIET, 0, 2);
    if (py >= 0) {
        int r = dot_r(g), x = (ml + mr) / 2;
        rect(layer, x - r, py - r, x + r, py + r, C_ACCENT, 0, LV_RADIUS_CIRCLE);
    }
}

static void area_of(const struct mod_graph *g, struct area *out);

int mod_graph_db_at(const struct mod_graph *g, int y)
{
    struct area a;
    area_of(g, &a);
    float v = (float)(a.b - y) / (float)(a.b - a.t);
    int db = MOD_DB_MIN + (int)(v * (float)-MOD_DB_MIN + (v < 0.0f ? -0.5f : 0.5f));
    return db < MOD_DB_MIN ? MOD_DB_MIN : db > 0 ? 0 : db;
}

static void area_of(const struct mod_graph *g, struct area *out)
{
    lv_area_t a;
    lv_obj_get_coords(g->box, &a);
    out->l = a.x1 + g->side;
    out->r = a.x2 - g->side;
    out->t = a.y1 + g->top;
    out->b = a.y2 - g->bottom;
}

static void draw(lv_event_t *e)
{
    const struct mod_graph *g = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    const struct preset_mod *m = mod_of(g);
    if (m->type == MOD_OFF)
        return;
    struct area a;
    area_of(g, &a);
    if (m->type == MOD_SEQ)
        draw_seq(g, layer, &a, m);
    else if (m->type == MOD_ADSR)
        draw_adsr(g, layer, &a, m);
    else if (m->type == MOD_PICK)
        draw_pick(g, layer, &a, m);
    else if (drawn_shape(m))
        draw_lfo(g, layer, &a, m);
    else
        draw_history(g, layer, &a);
}

void mod_graph_create(struct mod_graph *g, lv_obj_t *parent, int x, int y, int w, int h, struct ui_ctx *ui, int mod,
                      int top, int small)
{
    g->box = theme_box(parent, x, y, w, h, C_BG);
    lv_obj_set_style_bg_opa(g->box, LV_OPA_TRANSP, 0);
    g->ui = ui;
    g->mod = mod & 3;
    g->small = small;
    g->outline_step = -1;
    g->hist_n = g->hist_at = 0;
    lv_obj_add_event_cb(g->box, draw, LV_EVENT_DRAW_MAIN, g);
    mod_graph_insets(g, 0, top, 0);
}

void mod_graph_insets(struct mod_graph *g, int side, int top, int bottom)
{
    g->side = side;
    g->top = top;
    g->bottom = bottom;
    g->dot_set = 0;
    g->play = -1;
    g->same = 0;
    g->drawn_outline = -1;
    memset(&g->drawn, 0xFF, sizeof g->drawn);       /* nothing drawn yet: the first sync draws */
}

/* where the point is now (LFO shapes, ADSR); 0 = none of those */
static int point_now(const struct mod_graph *g, const struct preset_mod *m, int *x, int *y)
{
    struct area a;
    area_of(g, &a);
    if (m->type == MOD_ADSR) {
        int ends[5];
        adsr_ends(&a, m, ends);
        adsr_point(g, &a, m, ends, x, y);
        return 1;
    }
    if (drawn_shape(m)) {
        lfo_point(g, &a, x, y);
        return 1;
    }
    return 0;
}

static void invalidate_dot(struct mod_graph *g, int x, int y)
{
    int r = dot_r(g) + MARGIN;
    lv_area_t a = { x - r, y - r, x + r, y + r };
    lv_obj_invalidate_area(g->box, &a);
}

/* a sequence's step lit now */
static int seq_play(const struct mod_graph *g, const struct preset_mod *m)
{
    return (int)(mods_cycle(g->mod) % (uint32_t)seq_steps(m));
}

/* the point, a sequence's lit step, where they are now (before a whole redraw) */
static void take_now(struct mod_graph *g, const struct preset_mod *m)
{
    g->dot_set = point_now(g, m, &g->dot_x, &g->dot_y);
    g->play = m->type == MOD_SEQ ? seq_play(g, m) : -1;
}

/* the settings a drawing shows (a rate, a sensitivity, an envelope's times move the point or the history only) */
static int drawn_same(const struct preset_mod *a, const struct preset_mod *b)
{
    if (a->type != b->type)
        return 0;
    switch (a->type) {
    case MOD_LFO: return a->shape == b->shape && a->phase == b->phase;
    case MOD_SEQ: return a->steps == b->steps && a->glide == b->glide && !memcmp(a->step, b->step, sizeof a->step);
    case MOD_PICK: return a->soft == b->soft && a->hard == b->hard;
    case MOD_ADSR:
        return (a->trig >= MT_SHOT) == (b->trig >= MT_SHOT) && a->attack == b->attack && a->decay == b->decay && a->sustain == b->sustain &&
               a->hold == b->hold && a->release == b->release && !memcmp(a->curve, b->curve, sizeof a->curve);
    default:      return 1;
    }
}

void mod_graph_sync(struct mod_graph *g)
{
    const struct preset_mod *m = mod_of(g);
    if (drawn_same(&g->drawn, m) && g->drawn_outline == g->outline_step)
        return;
    g->drawn = *m;
    g->drawn_outline = g->outline_step;
    take_now(g, m);
    lv_obj_invalidate(g->box);
}

void mod_graph_set_mod(struct mod_graph *g, int mod)
{
    if ((mod & 3) != g->mod)
        g->hist_n = 0;
    g->mod = mod & 3;
    memset(&g->drawn, 0xFF, sizeof g->drawn);       /* the next sync draws it */
    g->same = 0;
}

/* what moved since the last tick */
static void tick_moved(struct mod_graph *g, const struct preset_mod *m, float v)
{
    struct area a;
    area_of(g, &a);
    if (m->type == MOD_SEQ) {                       /* the lit step: its old and new column */
        int cur = seq_play(g, m), x1, x2;
        if (cur == g->play)
            return;
        int n = seq_steps(m);
        for (int k = 0; k < 2; k++) {
            int i = k ? cur : g->play;
            if (i < 0 || i >= n)
                continue;
            seq_column(g, &a, n, i, &x1, &x2);
            lv_area_t c = { x1 - 4, a.t - 4, x2 + 4, a.b + 4 };
            lv_obj_invalidate_area(g->box, &c);
        }
        g->play = cur;
        return;
    }
    if (m->type == MOD_PICK) {                      /* the meter and the last pick: while they move */
        int now = (int)mods_level_db(g->mod), pk = (int)mods_pick_db(g->mod);
        if (now == g->lvl_now && pk == g->lvl_pick)
            return;
        g->lvl_now = now, g->lvl_pick = pk;
        int r = dot_r(g) + MARGIN;
        lv_area_t c = { a.l - r, a.t - r, a.r + r, a.b + r };
        lv_obj_invalidate_area(g->box, &c);
        return;
    }
    int x, y;
    if (point_now(g, m, &x, &y)) {                  /* a shape: the point, from where it was to where it is */
        if (g->dot_set && x == g->dot_x && y == g->dot_y)
            return;
        if (g->dot_set)
            invalidate_dot(g, g->dot_x, g->dot_y);
        invalidate_dot(g, x, y);
        g->dot_x = x, g->dot_y = y, g->dot_set = 1;
        return;
    }
    /* a history: all of it moves on, unless it is full of one value (a flat line, as drawn) */
    float last = g->hist[(g->hist_at + MOD_GRAPH_HIST - 2) % MOD_GRAPH_HIST];
    g->same = g->hist_n > 1 && v == last ? g->same + 1 : 0;
    if (g->hist_n == MOD_GRAPH_HIST && g->same >= MOD_GRAPH_HIST)
        return;
    int r = dot_r(g) + MARGIN;
    lv_area_t c = { a.l - r, a.t - r, a.r + r, a.b + r };
    lv_obj_invalidate_area(g->box, &c);
}

void mod_graph_tick(struct mod_graph *g)
{
    const struct preset_mod *m = mod_of(g);
    if (m->type != g->hist_type || m->shape != g->hist_shape) {
        g->hist_type = m->type;
        g->hist_shape = m->shape;
        g->hist_n = 0;
        g->same = 0;
    }
    if (m->type == MOD_OFF)
        return;
    float v = mods_value(g->mod);
    g->hist[g->hist_at] = v;
    g->hist_at = (g->hist_at + 1) % MOD_GRAPH_HIST;
    if (g->hist_n < MOD_GRAPH_HIST)
        g->hist_n++;
    tick_moved(g, m, v);
}

int mod_graph_step_at(const struct mod_graph *g, int x)
{
    const struct preset_mod *m = mod_of(g);
    struct area a;
    area_of(g, &a);
    if (m->type != MOD_SEQ || x < a.l || x > a.r)
        return -1;
    int n = m->steps >= 1 && m->steps <= MOD_STEPS ? m->steps : 1;
    int i = (x - a.l) * n / (a.r - a.l + 1);
    return i < 0 ? 0 : i >= n ? n - 1 : i;
}

int mod_graph_value_at(const struct mod_graph *g, int y)
{
    struct area a;
    area_of(g, &a);
    float v = (float)(a.b - y) / (float)(a.b - a.t);
    int pc = (int)(v * 20.0f + 0.5f) * 5;
    return pc < 0 ? 0 : pc > 100 ? 100 : pc;
}
