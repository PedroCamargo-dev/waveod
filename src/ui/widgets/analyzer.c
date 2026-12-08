#include "ui/widgets/analyzer.h"
#include "dsp/spectrum.h"
#include "engine/scope.h"
#include "platform/sdram.h"
#include "platform/time.h"
#include "ui/gesture.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

#define MAX_W    (UI_W - 2 * UI_GUTTER)  /* the edit screen's plot: its pixels are the buffer below */
#define AXIS_H   18                  /* the frequencies' line under the plot, out of the curves' way */
#define MAX_H    (122 - AXIS_H)      /* the plot */
#define TOP_DB   0.0f
#define BOT_DB   (-90.0f)
#define FALL_DB_S 30.0f              /* the curves' fall per second */
#define RISE     0.7f                /* the part of a rise taken per frame */
#define QUIET_MS 150                 /* no samples this long: the curves fall to the floor */
#define CHUNK    512
#define F_LO     20.0f
#define F_HI     20000.0f
#define RADIUS   R_CARD              /* the panel's corners, painted into the pixels */
#define PAD      10                  /* the texts from the panel's edges */
#define LH_12    14
#define DOT      8
#define C_GRID   0x232325
#define C_BEFORE 0x8E8E93

static const float grid_db[] = {-20.0f, -40.0f, -60.0f};
static const struct { float hz; const char *text; } grid_hz[] = {
    {100, "100 Hz"}, {1000, "1 kHz"}, {10000, "10 kHz"},
};
#define GRID_DB (int)(sizeof grid_db / sizeof grid_db[0])
#define GRID_HZ (int)(sizeof grid_hz / sizeof grid_hz[0])

static struct {
    lv_obj_t *box, *canvas, *dot_b, *dot_a, *legend_b, *legend_a, *readout;
    lv_obj_t *db_lbl[GRID_DB], *hz_lbl[GRID_HZ];
    int w, h, shown;
    const struct chain *chain;
    int slot;
    enum analyzer_mode mode;
    uint32_t color;
    int legend_mode;                            /* the legend as last laid out: mode, -1 none yet */
    uint32_t legend_color;
    int cursor;                                 /* column, -1 = none */
    int frozen;
    int drawn_empty;                            /* the last frame drawn had no curve: silence draws no more */
    uint32_t last_frame, last_data;
    int fresh;                                  /* samples since the last analysis */
    uint32_t head;                              /* the history rings' next sample */
    uint8_t row_grid[MAX_H];                    /* 1 = a dB line */
    uint8_t corner[RADIUS][RADIUS];             /* how much of the panel covers each corner pixel (0..255) */
    float hist_b[SPEC_N], hist_a[SPEC_N];       /* rings of the last SPEC_N samples */
    float lin[SPEC_N], in_b[CHUNK], in_a[CHUNK];
    float new_b[SPEC_MAX_COLS], new_a[SPEC_MAX_COLS];
    float show_b[SPEC_MAX_COLS], show_a[SPEC_MAX_COLS];
    struct spectrum sp;
    uint32_t px[MAX_W * MAX_H] __attribute__((aligned(8)));
} a SDRAM_BSS;

static uint32_t mix(uint32_t c1, uint32_t c2, float t)     /* t of c1 over c2 */
{
    uint32_t out = 0;
    for (int sh = 0; sh <= 16; sh += 8) {
        float v = (float)((c1 >> sh) & 0xff) * t + (float)((c2 >> sh) & 0xff) * (1.0f - t);
        out |= (uint32_t)(v + 0.5f) << sh;
    }
    return out;
}

static inline uint32_t px32(uint32_t rgb)   /* XRGB8888 in memory: B, G, R, X */
{
    return 0xff000000u | rgb;
}

static int y_of(float db)
{
    float t = (TOP_DB - db) / (TOP_DB - BOT_DB);
    int y = (int)(t * (float)(a.h - 1) + 0.5f);
    return y < 0 ? 0 : y > a.h - 1 ? a.h - 1 : y;
}

static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;                             /* as it is: no redraw */
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static int text_w(const char *t)
{
    return lv_text_get_width(t, (uint32_t)strlen(t), &font_label_12, 0);
}

/* ---------------------------------------------------------------- drawing */

static int above_floor(void);

/* the panel's top corners: the screen's ground outside the curve, blended on its edge (the box rounds the bottom,
   under the frequencies' line) */
static void corners(void)
{
    const uint32_t bg = C_BG;
    for (int y = 0; y < RADIUS; y++)
        for (int x = 0; x < RADIUS; x++) {
            int c = a.corner[y][x];
            if (c == 255)
                continue;
            uint32_t *p[2] = { &a.px[y * a.w + x], &a.px[y * a.w + a.w - 1 - x] };
            for (int i = 0; i < 2; i++)
                *p[i] = px32(c ? mix(*p[i] & 0xffffff, bg, (float)c / 255.0f) : bg);
        }
}

/* Row by row the background and the dB lines (contiguous stores); column by column the
   "after" area (copied from a column of fill colours), the cursor and both curves on top; last the corners. */
static void draw(void)
{
    const uint32_t bg = px32(C_SUNK), grid = px32(C_GRID), cur = px32(C_SECOND);
    const uint32_t fill = px32(mix(a.color, C_SUNK, 0.22f)), fill_grid = px32(mix(a.color, C_SUNK, 0.30f));
    const uint32_t line = px32(a.color), before = px32(C_BEFORE);
    uint32_t fill_col[MAX_H];
    for (int y = 0; y < a.h; y++) {
        uint32_t v = a.row_grid[y] ? grid : bg, *row = a.px + y * a.w;
        for (int x = 0; x < a.w; x++)
            row[x] = v;
        fill_col[y] = a.row_grid[y] ? fill_grid : fill;
    }

    int pa = y_of(a.show_a[0]), pb = y_of(a.show_b[0]);
    for (int x = 0; x < a.w; x++) {
        int ya = y_of(a.show_a[x]), yb = y_of(a.show_b[x]);
        uint32_t *col = a.px + x;
        if (a.show_a[x] > BOT_DB)
            for (int y = ya; y < a.h; y++)
                col[y * a.w] = fill_col[y];
        if (x == a.cursor)
            for (int y = 0; y < a.h; y += 2)
                col[y * a.w] = cur;
        /* "before": a line from the last column's height to this one's */
        if (a.show_b[x] > BOT_DB || a.show_b[x > 0 ? x - 1 : 0] > BOT_DB) {
            int y0 = pb < yb ? pb : yb, y1 = pb < yb ? yb : pb;
            for (int y = y0; y <= y1; y++)
                col[y * a.w] = before;
        }
        /* "after": its top edge, two pixels thick */
        if (a.show_a[x] > BOT_DB || a.show_a[x > 0 ? x - 1 : 0] > BOT_DB) {
            int y0 = pa < ya ? pa : ya, y1 = pa < ya ? ya : pa;
            for (int y = y0; y <= y1 + 1 && y < a.h; y++)
                col[y * a.w] = line;
        }
        pa = ya;
        pb = yb;
    }
    corners();
    a.drawn_empty = !above_floor();
    lv_obj_invalidate(a.canvas);
}

/* at the top left: a dot and the name of each curve, "after" in the block's colour; laid out when it changes */
static void legend(void)
{
    if (a.legend_mode == (int)a.mode && a.legend_color == a.color)
        return;
    a.legend_mode = (int)a.mode;
    a.legend_color = a.color;
    const char *b = T(a.mode == ANALYZER_PRESET ? MSG_WIDGET_INPUT : MSG_WIDGET_BEFORE);
    const char *af = T(a.mode == ANALYZER_PRESET ? MSG_WIDGET_OUTPUT : MSG_WIDGET_AFTER);
    theme_set_text(a.legend_b, b);
    theme_set_text(a.legend_a, af);
    theme_set_color(a.legend_a, a.color);
    theme_set_bg(a.dot_a, a.color);
    int x = PAD + DOT + 5 + text_w(b) + 12;
    lv_obj_set_x(a.dot_a, x);
    lv_obj_set_x(a.legend_a, x + DOT + 5);
}

static void readout(void)
{
    if (a.cursor < 0 && !a.frozen) {
        show(a.readout, 0);
        return;
    }
    char text[64], hz[16] = "";
    if (a.cursor >= 0) {
        float f = spectrum_hz(&a.sp, (float)a.cursor + 0.5f);
        if (f >= 1000.0f)
            lv_snprintf(hz, sizeof hz, "%d.%02d kHz", (int)(f / 1000.0f), (int)(f / 10.0f) % 100);
        else
            lv_snprintf(hz, sizeof hz, "%d Hz", (int)(f + 0.5f));
        int lb = (int)(a.show_b[a.cursor] - 0.5f), la = (int)(a.show_a[a.cursor] - 0.5f);
        lv_snprintf(text, sizeof text, "%s%s%s  %d / %d dB", a.frozen ? T(MSG_WIDGET_PAUSED) : "",
                    a.frozen ? " \xC2\xB7 " : "", hz,
                    lb < (int)BOT_DB ? (int)BOT_DB : lb, la < (int)BOT_DB ? (int)BOT_DB : la);
    } else {
        lv_snprintf(text, sizeof text, "%s", T(MSG_WIDGET_PAUSED));
    }
    theme_set_text(a.readout, text);
    show(a.readout, 1);
}

/* ---------------------------------------------------------------- set-up */

static lv_obj_t *dot(int x, uint32_t color)
{
    lv_obj_t *d = theme_box(a.box, x, 7 + (LH_12 - DOT) / 2, DOT, DOT, color);
    lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    return d;
}

lv_obj_t *analyzer_create(lv_obj_t *parent, int x, int y, int w, int h)
{
    a.w = w > MAX_W ? MAX_W : w;
    h -= AXIS_H;
    a.h = h > MAX_H ? MAX_H : h;
    a.slot = -100;
    a.cursor = -1;
    a.legend_mode = -1;
    spectrum_init(&a.sp, a.w, F_LO, F_HI, 44100.0f);
    a.box = theme_box(parent, x, y, a.w, a.h + AXIS_H, C_SUNK);
    lv_obj_set_style_radius(a.box, R_CARD, 0);
    a.canvas = lv_canvas_create(a.box);
    lv_canvas_set_buffer(a.canvas, a.px, a.w, a.h, LV_COLOR_FORMAT_XRGB8888);
    lv_obj_set_pos(a.canvas, 0, 0);
    lv_obj_remove_flag(a.canvas, LV_OBJ_FLAG_CLICKABLE);
    for (int cy = 0; cy < RADIUS; cy++)             /* 4 x 4 samples per pixel against the corner's circle */
        for (int cx = 0; cx < RADIUS; cx++) {
            int in = 0;
            for (int sy = 0; sy < 4; sy++)
                for (int sx = 0; sx < 4; sx++) {
                    float dx = (float)RADIUS - ((float)cx + (sx + 0.5f) / 4.0f);
                    float dy = (float)RADIUS - ((float)cy + (sy + 0.5f) / 4.0f);
                    in += dx * dx + dy * dy <= (float)(RADIUS * RADIUS);
                }
            a.corner[cy][cx] = (uint8_t)(in * 255 / 16);
        }
    memset(a.row_grid, 0, sizeof a.row_grid);
    for (int i = 0; i < GRID_DB; i++) {             /* the dB lines, their values at the right under them */
        int gy = y_of(grid_db[i]);
        a.row_grid[gy] = 1;
        char t[8];
        lv_snprintf(t, sizeof t, "%d", (int)grid_db[i]);
        a.db_lbl[i] = theme_label(a.box, &font_label_12, C_QUIET, 0);
        theme_set_text(a.db_lbl[i], t);
        lv_obj_set_pos(a.db_lbl[i], a.w - PAD - text_w(t), gy + 1);
    }
    for (int i = 0; i < GRID_HZ; i++) {             /* 100 Hz, 1 kHz, 10 kHz under the plot */
        int gx = (int)(spectrum_x(&a.sp, grid_hz[i].hz) + 0.5f), tw = text_w(grid_hz[i].text);
        gx -= tw / 2;
        gx = gx < PAD ? PAD : gx > a.w - PAD - tw ? a.w - PAD - tw : gx;
        a.hz_lbl[i] = theme_label(a.box, &font_label_12, C_QUIET, 0);
        theme_set_text(a.hz_lbl[i], grid_hz[i].text);
        lv_obj_set_pos(a.hz_lbl[i], gx, a.h + (AXIS_H - LH_12) / 2 - 1);
    }
    a.dot_b = dot(PAD, C_BEFORE);
    a.legend_b = theme_label(a.box, &font_label_12, C_SECOND, 0);
    lv_obj_set_pos(a.legend_b, PAD + DOT + 5, 7);
    a.dot_a = dot(PAD, C_ACCENT);
    a.legend_a = theme_label(a.box, &font_label_12, C_ACCENT, 0);
    lv_obj_set_y(a.legend_a, 7);
    a.readout = theme_label(a.box, &font_label_12, C_PRIMARY, 0);
    lv_obj_align(a.readout, LV_ALIGN_TOP_RIGHT, -PAD, 7);
    for (int c = 0; c < a.w; c++)
        a.show_a[c] = a.show_b[c] = SPEC_FLOOR_DB;
    a.color = C_ACCENT;
    legend();
    readout();
    draw();
    show(a.box, 0);
    a.shown = 0;
    return a.box;
}

void analyzer_show(int on)
{
    a.shown = on;
    show(a.box, on);
}

static void clear(void)
{
    memset(a.hist_b, 0, sizeof a.hist_b);
    memset(a.hist_a, 0, sizeof a.hist_a);
    for (int c = 0; c < a.w; c++)
        a.show_a[c] = a.show_b[c] = SPEC_FLOOR_DB;
    a.fresh = 0;
    a.frozen = 0;
}

void analyzer_watch(const struct chain *c, int slot, enum analyzer_mode mode, uint32_t color)
{
    int moved = c != a.chain || mode != a.mode || (mode == ANALYZER_BLOCK && slot != a.slot);
    if (!moved && color == a.color)
        return;                                     /* as it is: the next frame draws what comes */
    a.color = color;
    if (moved) {
        a.chain = c;
        a.slot = slot;
        a.mode = mode;
        scope_watch(c, mode == ANALYZER_PRESET ? SCOPE_PRESET : slot);
        clear();
        a.last_data = time_ms();
        readout();
    }
    legend();
    draw();
}

void analyzer_stop(void)
{
    scope_watch(0, SCOPE_OFF);
    a.chain = 0;
    a.slot = -100;
}

/* ---------------------------------------------------------------- running */

static void analyse(void)
{
    for (int pass = 0; pass < 2; pass++) {
        const float *ring = pass ? a.hist_a : a.hist_b;
        for (int i = 0; i < SPEC_N; i++)            /* oldest first */
            a.lin[i] = ring[(a.head + (uint32_t)i) & (SPEC_N - 1)];
        spectrum_run(&a.sp, a.lin, pass ? a.new_a : a.new_b);
    }
}

static void settle(const float *nb, const float *na, float dt)
{
    float fall = FALL_DB_S * dt;
    for (int c = 0; c < a.w; c++) {
        float *s[2] = {&a.show_b[c], &a.show_a[c]};
        float n[2] = {nb ? nb[c] : SPEC_FLOOR_DB, na ? na[c] : SPEC_FLOOR_DB};
        for (int k = 0; k < 2; k++) {
            if (n[k] > *s[k])
                *s[k] += RISE * (n[k] - *s[k]);
            else
                *s[k] = *s[k] - fall > n[k] ? *s[k] - fall : n[k];
        }
    }
}

static int above_floor(void)
{
    for (int c = 0; c < a.w; c++)
        if (a.show_a[c] > BOT_DB || a.show_b[c] > BOT_DB)
            return 1;
    return 0;
}

void analyzer_tick(void)
{
    if (!a.shown || !a.chain)
        return;
    uint32_t now = time_ms();
    int n;
    while ((n = scope_read(a.in_b, a.in_a, CHUNK)) > 0) {
        for (int i = 0; i < n; i++, a.head++) {
            a.hist_b[a.head & (SPEC_N - 1)] = a.in_b[i];
            a.hist_a[a.head & (SPEC_N - 1)] = a.in_a[i];
        }
        a.fresh += n;
        a.last_data = now;
    }
    if (a.frozen || now - a.last_frame < ANALYZER_FRAME_MS)
        return;
    float dt = (float)(now - a.last_frame) * 0.001f;
    if (dt > 0.1f)
        dt = 0.1f;
    if (a.fresh >= ANALYZER_HOP) {
        analyse();
        settle(a.new_b, a.new_a, dt);
        a.fresh = 0;
    } else if (now - a.last_data > QUIET_MS && above_floor()) {
        settle(0, 0, dt);                           /* nothing comes: down to the floor */
    } else {
        return;
    }
    a.last_frame = now;
    if (a.drawn_empty && !above_floor())
        return;                                     /* silence on a silent plot: nothing to draw */
    draw();
    if (a.cursor >= 0)
        readout();
}

int analyzer_touch(const struct gesture *g)
{
    int x = g->x - lv_obj_get_x(a.box), y = g->y - lv_obj_get_y(a.box);
    if (g->kind == GESTURE_LONG) {
        a.frozen = !a.frozen;
        readout();
        return 0;
    }
    if (g->kind != GESTURE_TAP)
        return 0;
    lv_area_t r;
    lv_obj_get_coords(a.legend_a, &r);
    if (y < 28 && g->x <= r.x2 + 8)                /* the legend: the other mode */
        return 1;
    if (x < 0 || x >= a.w)
        return 0;
    a.cursor = a.cursor >= 0 && (x - a.cursor < 12 && a.cursor - x < 12) ? -1 : x;
    readout();
    draw();
    return 0;
}
