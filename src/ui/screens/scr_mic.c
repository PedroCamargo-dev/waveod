/*
 * Microphone (from the edit screen of a Cab or User IR block, waveod's engine), in the rounded style (ui/theme.h):
 * where the virtual mic stands in front of the speaker (engine/cabmic.h).
 *
 *   left:   "Front", the speaker from the front (surround, cone, dust cap) and the mics on it as lettered discs: the
 *           distance from the centre is POSITION (the dust cap's centre .. the edge of the cone);
 *   middle: "Side", the cone behind the grille and the mic at its DISTANCE from the grille, at the height of its
 *           position, tilted by its ANGLE, drawn as its type;
 *   right:  A | B (B "off" when MIC B is off), the type's card ("Original" = the mic the IR was captured with) with
 *           the change in the response (+-12 dB, 50 Hz .. 16 kHz) against the IR as captured, which is where the
 *           mic stands at 0 / 0 / 0 (the dust cap's edge, close, on axis) with the type Original; "Put it back";
 *   dock:   the three values.
 *
 * Two mics (engine/cabir.h): the screen sets one, A or B; the other is drawn dimmed beside it (B starts on the left
 * of the cone, A on the right). MIC B's cab, the A/B mix, B's delay and phase are on the edit screen.
 *
 * Controls: knobs 1-3 = position / distance / angle, MENU turns = mic type (the ringed card), EFX = the mic back to
 * where the IR was captured (the type stays), MENU press = the other mic, EXIT = back.
 * Touch: a mic moves only when the finger goes down on it, so a tap that misses a button moves nothing. Drag the
 * mic on the front view = position (it follows the finger round the cone); drag it in the side view = distance
 * (sideways) and position (up / down: past the axis it carries on to the other half, the front view's mic with
 * it); drag the back of its body = angle; tap the dimmed mic or A / B = that mic; tap the type = the next one;
 * hold the mic or tap "Put it back" = back to where the IR was captured; ‹ = back.
 * The views are drawn again only when what they show changes.
 */
#include "dsp/fmath.h"
#include "engine/cabir.h"
#include "engine/cabmic.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/dock.h"
#include "ui/widgets/top_bar.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define VIEW_Y      (UI_TOPBAR_H + 2)
#define VIEW_H      (UI_H - UI_DOCK_H - 8 - VIEW_Y)  /* down to the dock */
#define FRONT_X     UI_GUTTER
#define FRONT_W     150
#define RIGHT_W     118
#define RIGHT_X     (UI_W - UI_GUTTER - RIGHT_W)
#define SIDE_X      (FRONT_X + FRONT_W + UI_GAP)
#define SIDE_W      (RIGHT_X - UI_GAP - SIDE_X)
#define AXIS_Y      85                          /* the speaker's centre (and the side view's axis) in the views */
#define SEG_H       30                          /* A | B */
#define SEG_A_W     36                          /* A's part when B's text needs more than half */
#define PUT_H       36
#define TYPE_Y      (VIEW_Y + SEG_H + UI_GAP)
#define TYPE_H      (VIEW_H - SEG_H - PUT_H - 2 * UI_GAP)
#define RING        2
#define CURVE_X     8                           /* in the type card, inside its ring */
#define CURVE_Y     40
#define CURVE_W     (RIGHT_W - 2 * RING - 2 * CURVE_X)
#define CURVE_H     (TYPE_H - 2 * RING - CURVE_Y - 6)
#define R_SURROUND  56
#define R_CONE      50
#define R_CAP       13
#define R_MARK      10                          /* a mic on the front view */
#define GRILLE_DX   36                          /* the grille's x in the side view */
#define MIC_LEN     44
#define DIST_PX0    8                           /* mic tip from the grille at the first distance step */
#define DIST_PX     (SIDE_W - GRILLE_DX - MIC_LEN - 24)   /* ... and the extra at the last */
#define POINTS      64
#define DB_RANGE    12.0f
#define PI_F        3.14159265f
#define GRAB_R      22                          /* px around a mic (front) or its body (side) that pick it up */
#define TAIL_R      14                          /* px around the back of its body that take the angle */
#define C_STROKE    C_EDGE                      /* the speaker's lines */
#define C_CAP       C_DEEP  
#define C_OTHER     C_PICKED_BG                 /* the other mic */

enum { GRAB_NONE, GRAB_MIC, GRAB_TAIL };

/* what the views show: drawn again when it changes */
struct look {
    float mic[2][CABMIC_PARAMS];                /* A and B: position, distance, angle, type */
    float dir[2];                               /* where on the cone each mic is drawn (only the look) */
    int up[2];                                  /* the side view's half for each mic: 1 above the axis, -1 below */
    int b;                                      /* the mic the screen sets: 0 = A, 1 = B (ui->mic_b) */
    int b_on;                                   /* MIC B not off */
};

static struct {
    lv_obj_t *front, *side, *curve, *type, *type_name, *put, *put_text;
    lv_obj_t *seg, *ab[2], *ab_text[2];
    struct dock dock;
    struct look v, drawn;
    int drawn_ok;                               /* drawn holds what was drawn last */
    int grab;                                   /* what the finger holds (GRAB_*) */
    int16_t y[POINTS];
} s SDRAM_BSS;

static const uint16_t names[3] = { MSG_MIC_POSITION, MSG_MIC_DISTANCE, MSG_MIC_ANGLE };

static int slot_of(const struct ui_ctx *ui)
{
    return ui->sel < ui->topo.count ? ui->topo.node[ui->sel].slot : -1;
}

/* index of the first mic parameter of the slot, or -1 */
static int first_param(const struct ui_ctx *ui, int slot)
{
    return slot < 0 ? -1 : rig_mic_first(ui->rig, slot);
}

/* parameter index (from the first mic parameter) of setting i (0..3) of mic b */
static int param_of(int b, int i)
{
    return b ? CABIR_P_B_MIC + i : i;
}

static int type_of(int b)
{
    return cabmic_type_of(s.v.mic[b][3]);
}

/* radius on the front view (and height on the side view) of a position step: the cap's edge at step 1 */
static float step_radius(float st)
{
    return st <= 1.0f ? st * R_CAP : R_CAP + (st - 1.0f) * 0.5f * (R_CONE - R_CAP);
}

static float radius_step(float r)
{
    float st = r <= R_CAP ? r / R_CAP : 1.0f + (r - R_CAP) / (0.5f * (R_CONE - R_CAP));
    return st < 0 ? 0 : st > CABMIC_POSITIONS - 1 ? (float)(CABMIC_POSITIONS - 1) : st;
}

static float dist_px(float sd)
{
    return DIST_PX0 + sd / (CABMIC_DISTANCES - 1) * DIST_PX;
}

static int rnd(float v)
{
    return (int)(v + (v < 0 ? -0.5f : 0.5f));
}

/* atan2 to about 0.004 rad (0.25 degrees): enough for a drawing and a whole-degree angle (no libm here) */
static float angle_of(float y, float x)
{
    float ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    if (ax == 0 && ay == 0)
        return 0.0f;
    float z = ax > ay ? ay / ax : ax / ay;
    float a = z * (PI_F / 4) + 0.273f * z * (1.0f - z);
    if (ay > ax)
        a = PI_F / 2 - a;
    if (x < 0)
        a = PI_F - a;
    return y < 0 ? -a : a;
}

/* the other mic is drawn (and can be tapped): A always plays, B when it is on */
static int other_shown(void)
{
    return s.v.b || s.v.b_on;
}

/* where mic b stands on the front view, the cone's centre at (cx, cy) */
static void front_pos(int b, int cx, int cy, int *x, int *y)
{
    float r = step_radius(cabmic_step(s.v.mic[b][0], CABMIC_POSITIONS));
    *x = cx + rnd(r * cosf(s.v.dir[b]));
    *y = cy + rnd(r * sinf(s.v.dir[b]));
}

/* mic b in the side view, the grille at gx and the axis at cy: its tip at (distance, height), the body away from
   the speaker, tilted away from the axis; its length and width are those of its type */
struct side_mic_at {
    int tx, ty, ex, ey, w, t;
    float ux, uy;
};

static void side_at(int b, int gx, int cy, struct side_mic_at *m)
{
    float st = cabmic_step(s.v.mic[b][0], CABMIC_POSITIONS), sd = cabmic_step(s.v.mic[b][1], CABMIC_DISTANCES);
    float an = s.v.mic[b][2] * PI_F / 180.0f;
    int t = type_of(b);
    int len = t == 1 ? MIC_LEN + 8 : t == 3 || t == 4 ? MIC_LEN - 12 : t == 5 ? MIC_LEN + 4 : MIC_LEN;
    m->t = t;
    m->w = t == 1 ? 9 : t == 2 ? 13 : t == 3 || t == 4 ? 15 : t == 5 ? 16 : 11;
    m->ux = cosf(an);
    m->uy = -(float)s.v.up[b] * sinf(an);
    m->tx = gx + rnd(dist_px(sd));
    m->ty = cy - s.v.up[b] * rnd(step_radius(st));
    m->ex = m->tx + rnd(len * m->ux);
    m->ey = m->ty + rnd(len * m->uy);
}

static int near(int x, int y, int px, int py, int r)
{
    int dx = x - px, dy = y - py;
    return dx * dx + dy * dy <= r * r;
}

/* (x, y) on the side view's mic: within GRAB_R of its body */
static int side_hit(const struct side_mic_at *m, int x, int y)
{
    float vx = (float)(m->ex - m->tx), vy = (float)(m->ey - m->ty), l2 = vx * vx + vy * vy;
    float u = l2 > 0 ? ((float)(x - m->tx) * vx + (float)(y - m->ty) * vy) / l2 : 0.0f;
    u = u < 0 ? 0 : u > 1 ? 1 : u;
    return near(x, y, rnd((float)m->tx + u * vx), rnd((float)m->ty + u * vy), GRAB_R);
}

/* setting i (0..3) of the mic the screen sets */
static void set_param(struct ui_ctx *ui, int i, float v)
{
    int slot = slot_of(ui), k = first_param(ui, slot);
    if (k < 0)
        return;
    rig_param_set(ui->rig, slot, k + param_of(s.v.b, i), v);
    ui_changed();
}

/* the mic back to where the IR was captured; its type stays */
static void neutral(struct ui_ctx *ui)
{
    for (int i = 0; i < 3; i++)
        set_param(ui, i, 0.0f);
}

static void on_type(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        set_param(ui, 3, (float)((type_of(s.v.b) + 1) % (CABMIC_TYPES + 1)));
}

static void on_put(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        neutral(ui);
}

static void other_mic(struct ui_ctx *ui)
{
    ui->mic_b = !ui->mic_b;
    ui_changed();
}

static void on_ab(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP && g->tag != (ui->mic_b ? 1 : 0))
        other_mic(ui);
}

/* ---------------------------------------------------------------- touch: a mic moves only from a press on it */

static void on_front(struct ui_ctx *ui, const struct gesture *g)
{
    int cx = FRONT_X + FRONT_W / 2, cy = VIEW_Y + AXIS_Y, x0 = g->x - g->dx, y0 = g->y - g->dy, mx, my;
    int b = s.v.b;
    front_pos(b, cx, cy, &mx, &my);
    if (g->kind == GESTURE_TAP || g->kind == GESTURE_LONG) {
        if (near(x0, y0, mx, my, GRAB_R)) {
            if (g->kind == GESTURE_LONG)
                neutral(ui);
        } else if (g->kind == GESTURE_TAP && other_shown()) {
            front_pos(!b, cx, cy, &mx, &my);
            if (near(x0, y0, mx, my, GRAB_R))
                other_mic(ui);
        }
        return;
    }
    if (g->kind == GESTURE_DRAG_END) {
        s.grab = GRAB_NONE;
        return;
    }
    if (g->first)
        s.grab = near(x0, y0, mx, my, GRAB_R) ? GRAB_MIC : GRAB_NONE;
    if (s.grab != GRAB_MIC)
        return;
    float dx = (float)(g->x - cx), dy = (float)(g->y - cy), r = (float)sqrt((double)(dx * dx + dy * dy));
    if (r >= 2.0f)
        s.v.dir[b] = angle_of(dy, dx);
    if (dy > 1.0f || dy < -1.0f)
        s.v.up[b] = dy < 0 ? 1 : -1;
    set_param(ui, 0, cabmic_knob(radius_step(r), CABMIC_POSITIONS));
}

static void on_side(struct ui_ctx *ui, const struct gesture *g)
{
    int gx = SIDE_X + GRILLE_DX, cy = VIEW_Y + AXIS_Y, x0 = g->x - g->dx, y0 = g->y - g->dy, b = s.v.b;
    struct side_mic_at m;
    side_at(b, gx, cy, &m);
    if (g->kind == GESTURE_TAP || g->kind == GESTURE_LONG) {
        if (side_hit(&m, x0, y0)) {
            if (g->kind == GESTURE_LONG)
                neutral(ui);
        } else if (g->kind == GESTURE_TAP && other_shown()) {
            struct side_mic_at o;
            side_at(!b, gx, cy, &o);
            if (side_hit(&o, x0, y0))
                other_mic(ui);
        }
        return;
    }
    if (g->kind == GESTURE_DRAG_END) {
        s.grab = GRAB_NONE;
        return;
    }
    if (g->first)
        s.grab = near(x0, y0, m.ex, m.ey, TAIL_R) ? GRAB_TAIL : side_hit(&m, x0, y0) ? GRAB_MIC : GRAB_NONE;
    if (s.grab == GRAB_TAIL) {                              /* the back of the body: the angle */
        float deg = angle_of(-(float)s.v.up[b] * (float)(g->y - m.ty), (float)(g->x - m.tx)) * 180.0f / PI_F;
        set_param(ui, 2, (float)rnd(deg < 0 ? 0 : deg > 45 ? 45 : deg));
        return;
    }
    if (s.grab != GRAB_MIC)
        return;
    float sd = ((float)(g->x - gx) - DIST_PX0) / DIST_PX * (CABMIC_DISTANCES - 1);
    sd = sd < 0 ? 0 : sd > CABMIC_DISTANCES - 1 ? (float)(CABMIC_DISTANCES - 1) : sd;
    int dy = g->y - cy;
    if ((dy > 1 || dy < -1) && (dy < 0 ? 1 : -1) != s.v.up[b]) {
        s.v.up[b] = -s.v.up[b];                             /* past the axis: on to the other half, */
        s.v.dir[b] = -s.v.dir[b];                           /* the front view's mic with it */
    }
    set_param(ui, 1, cabmic_knob(sd, CABMIC_DISTANCES));
    set_param(ui, 0, cabmic_knob(radius_step((float)(dy < 0 ? -dy : dy)), CABMIC_POSITIONS));
}

/* ---------------------------------------------------------------- drawing */

static void disc(lv_layer_t *layer, int cx, int cy, int r, uint32_t fill, lv_opa_t opa, uint32_t border, int bw)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = LV_RADIUS_CIRCLE;
    d.bg_color = rgb(fill);
    d.bg_opa = opa;
    d.border_color = rgb(border);
    d.border_width = bw;
    lv_area_t a = { cx - r, cy - r, cx + r, cy + r };
    lv_draw_rect(layer, &d, &a);
}

static void line(lv_layer_t *layer, int x1, int y1, int x2, int y2, int w, uint32_t colour)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.width = w;
    d.color = rgb(colour);
    d.round_start = d.round_end = 1;
    d.p1.x = x1, d.p1.y = y1, d.p2.x = x2, d.p2.y = y2;
    lv_draw_line(layer, &d);
}

/* the front view's mic b: a disc with its letter; the one set in amber (grey while B is off) */
static void front_mic(lv_layer_t *layer, int cx, int cy, int b)
{
    int x, y, set = b == s.v.b, off = b && !s.v.b_on;
    front_pos(b, cx, cy, &x, &y);
    disc(layer, x, y, R_MARK, set && !off ? C_ACCENT : C_OTHER, LV_OPA_COVER, C_SUNK, 2);
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = &font_tag_15;
    d.color = rgb(set && !off ? C_SUNK : set ? C_PRIMARY : C_SECOND);
    d.align = LV_TEXT_ALIGN_CENTER;
    d.text = b ? "B" : "A";
    int lh = lv_font_get_line_height(&font_tag_15);
    lv_area_t a = { x - R_MARK, y - lh / 2, x + R_MARK, y - lh / 2 + lh - 1 };
    lv_draw_label(layer, &d, &a);
}

static void front_draw(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(s.front, &a);
    int cx = a.x1 + FRONT_W / 2, cy = a.y1 + AXIS_Y;
    disc(layer, cx, cy, R_SURROUND, C_SUNK, LV_OPA_TRANSP, C_STROKE, 1);
    disc(layer, cx, cy, R_CONE, C_SUNK, LV_OPA_TRANSP, C_STROKE, 1);
    disc(layer, cx, cy, (R_CONE + R_CAP) / 2, C_SUNK, LV_OPA_TRANSP, C_STROKE, 1);  /* a ring of the cone */
    disc(layer, cx, cy, R_CAP, C_CAP, LV_OPA_COVER, C_STROKE, 1);
    if (other_shown())                                      /* the other mic under the one set */
        front_mic(layer, cx, cy, !s.v.b);
    front_mic(layer, cx, cy, s.v.b);
}

/* the side view's mic b (side_at), drawn as its type (the 57 slim, the 421 thick, the ribbons short and wide, the
   414 a large body) */
static void side_mic(lv_layer_t *layer, int gx, int cy, int b, int dim)
{
    struct side_mic_at m;
    side_at(b, gx, cy, &m);
    int tx = m.tx, ty = m.ty, t = m.t, w = m.w;
    float ux = m.ux, uy = m.uy;
    uint32_t body = dim ? C_OTHER : C_SECOND, head = dim ? C_STROKE : C_PRIMARY, tip = dim ? C_STROKE : C_ACCENT;
    line(layer, tx, ty, m.ex, m.ey, w, body);
    if (t == 1) {                                           /* the 57's grille, a dark band where it screws on */
        int gx2 = tx + (int)(16 * ux + 0.5f), gy2 = ty + (int)(16 * uy + 0.5f);
        line(layer, tx, ty, gx2, gy2, 11, head);
        line(layer, gx2, gy2, gx2 + (int)(3 * ux), gy2 + (int)(3 * uy), 9, C_SUNK);
        line(layer, tx, ty, tx + (int)(4 * ux), ty + (int)(4 * uy), 11, tip);
        return;
    }
    if (t == 3 || t == 4 || t == 5)                         /* ribbons and the condenser: a grille along the head */
        line(layer, tx, ty, tx + (int)(14 * ux), ty + (int)(14 * uy), w - 4, head);
    line(layer, tx, ty, tx + (int)(5 * ux), ty + (int)(5 * uy), w + 2, tip);
}

static void side_draw(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(s.side, &a);
    int gx = a.x1 + GRILLE_DX, cy = a.y1 + AXIS_Y;
    /* the cone behind the grille, the dust cap, the grille */
    line(layer, gx - 4, cy - R_SURROUND, gx - 26, cy - R_CAP, 1, C_STROKE);
    line(layer, gx - 4, cy + R_SURROUND, gx - 26, cy + R_CAP, 1, C_STROKE);
    line(layer, gx - 26, cy - R_CAP, gx - 26, cy + R_CAP, 1, C_STROKE);
    line(layer, gx - 26, cy - R_CAP, gx - 19, cy, 1, C_STROKE);
    line(layer, gx - 19, cy, gx - 26, cy + R_CAP, 1, C_STROKE);
    for (int y = cy - R_SURROUND - 6; y < cy + R_SURROUND + 6; y += 6)
        line(layer, gx, y, gx, y + 2, 1, C_STROKE);
    for (int x = gx + DIST_PX0; x < a.x2 - 8; x += 6)      /* the speaker's axis */
        line(layer, x, cy, x + 2, cy, 1, C_STROKE);
    if (other_shown())
        side_mic(layer, gx, cy, !s.v.b, 1);
    side_mic(layer, gx, cy, s.v.b, s.v.b && !s.v.b_on);
}

static void curve_draw(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(s.curve, &a);
    int w = lv_area_get_width(&a), h = lv_area_get_height(&a);
    line(layer, a.x1, a.y1 + (h - 1) / 2, a.x2, a.y1 + (h - 1) / 2, 1, C_RAISED);   /* 0 dB */
    for (int dec = 1; dec <= 2; dec++) {                                            /* 500 Hz, 5 kHz */
        int x = a.x1 + (w - 1) * dec * 2 / 5;
        line(layer, x, a.y1, x, a.y2, 1, C_RAISED);
    }
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.width = 2;
    d.round_start = d.round_end = 1;
    d.color = rgb(s.v.b && !s.v.b_on ? C_QUIET : C_ACCENT);
    for (int i = 1; i < POINTS; i++) {
        d.p1.x = a.x1 + (w - 1) * (i - 1) / (POINTS - 1);
        d.p2.x = a.x1 + (w - 1) * i / (POINTS - 1);
        d.p1.y = a.y1 + s.y[i - 1];
        d.p2.y = a.y1 + s.y[i];
        lv_draw_line(layer, &d);
    }
}

/* the response change of the mic the screen sets on POINTS frequencies, 50 Hz .. 16 kHz (2.5 decades) */
static void curve_update(void)
{
    const float *v = s.v.mic[s.v.b];
    struct cabmic_mic m = { v[0], v[1], v[2], v[3] };
    float db[CABMIC_BANDS];
    cabmic_mic_curve(&m, db);
    for (int i = 0; i < POINTS; i++) {
        float hz = 50.0f * fm_pow10(2.5f * (float)i / (float)(POINTS - 1));
        float x = cabmic_db_at(db, hz);
        x = x > DB_RANGE ? DB_RANGE : x < -DB_RANGE ? -DB_RANGE : x;
        s.y[i] = (int16_t)((CURVE_H - 1) * 0.5f * (1.0f - x / DB_RANGE) + 0.5f);
    }
}

static const char *position_word(float st)
{
    return T(st < 0.5f ? MSG_MIC_POS_CENTER : st < 1.5f ? MSG_MIC_POS_CAP : st < 2.5f ? MSG_MIC_POS_CONE
                                                                                      : MSG_MIC_POS_EDGE);
}

static const char *distance_word(float sd)
{
    return T(sd < 0.5f ? MSG_MIC_DIST_TOUCHING : sd < 1.5f ? MSG_MIC_DIST_CLOSE : sd < 3.0f ? MSG_MIC_DIST_MID
                                                                                          : MSG_MIC_DIST_FAR);
}

/* a view: a sunk card with its name at the top left */
static lv_obj_t *view(lv_obj_t *root, int x, int w, uint16_t name, lv_event_cb_t draw)
{
    lv_obj_t *o = theme_box(root, x, VIEW_Y, w, VIEW_H, C_SUNK);
    lv_obj_set_style_radius(o, R_CARD, 0);
    lv_obj_add_event_cb(o, draw, LV_EVENT_DRAW_MAIN_END, 0);
    lv_obj_t *l = theme_label(o, &font_label_14, C_SECOND, 0);
    theme_set_text(l, T(name));
    lv_obj_set_pos(l, 8, 6);
    return o;
}

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    s.front = view(root, FRONT_X, FRONT_W, MSG_MIC_FRONT, front_draw);
    gesture_bind(s.front, on_front, 0);
    s.side = view(root, SIDE_X, SIDE_W, MSG_MIC_SIDE, side_draw);
    gesture_bind(s.side, on_side, 0);

    /* A | B */
    s.seg = theme_box(root, RIGHT_X, VIEW_Y, RIGHT_W, SEG_H, C_SURFACE);
    lv_obj_set_style_radius(s.seg, R_CARD, 0);
    for (int b = 0; b < 2; b++) {
        int bw = (RIGHT_W - 4) / 2;
        s.ab[b] = theme_box(s.seg, 2 + b * bw, 2, bw, SEG_H - 4, C_SURFACE);
        lv_obj_set_style_radius(s.ab[b], R_TILE, 0);
        gesture_bind(s.ab[b], on_ab, b);
        s.ab_text[b] = theme_label(s.ab[b], &font_body_16, C_SECOND, 0);
        theme_set_text(s.ab_text[b], b ? "B" : "A");
        if (b) {                                            /* "B · off": one line, centred, cut if it must */
            theme_one_line(s.ab_text[b], bw - 8);
            lv_obj_set_style_text_align(s.ab_text[b], LV_TEXT_ALIGN_CENTER, 0);
        }
        lv_obj_center(s.ab_text[b]);
    }

    /* the type: the MENU knob's (ringed), its response change inside */
    s.type = theme_box(root, RIGHT_X, TYPE_Y, RIGHT_W, TYPE_H, C_SURFACE);
    lv_obj_set_style_radius(s.type, R_CARD, 0);
    lv_obj_set_style_border_width(s.type, RING, 0);
    lv_obj_set_style_border_color(s.type, rgb(C_PRIMARY), 0);
    gesture_bind(s.type, on_type, 0);
    lv_obj_t *l = theme_label(s.type, &font_label_14, C_SECOND, 0);
    theme_set_text(l, T(MSG_MIC_TYPE));
    lv_obj_set_pos(l, CURVE_X, 4);
    s.type_name = theme_label(s.type, &font_body_16, C_PRIMARY, 0);
    theme_one_line(s.type_name, CURVE_W);
    lv_obj_set_pos(s.type_name, CURVE_X, 18);
    s.curve = theme_box(s.type, CURVE_X, CURVE_Y, CURVE_W, CURVE_H, C_SURFACE);
    lv_obj_clear_flag(s.curve, LV_OBJ_FLAG_CLICKABLE);      /* the card takes the taps */
    lv_obj_add_event_cb(s.curve, curve_draw, LV_EVENT_DRAW_MAIN_END, 0);

    s.put = theme_box(root, RIGHT_X, TYPE_Y + TYPE_H + UI_GAP, RIGHT_W, PUT_H, C_SURFACE);
    lv_obj_set_style_radius(s.put, R_CARD, 0);
    gesture_bind(s.put, on_put, 0);
    s.put_text = theme_label(s.put, &font_body_16, C_PRIMARY, 0);
    theme_set_text(s.put_text, T(MSG_MIC_PUT_BACK));
    lv_obj_center(s.put_text);

    dock_create(&s.dock, root);
    s.v.dir[0] = 0.0f, s.v.dir[1] = PI_F;                   /* A on the right of the centre, B on the left */
    s.v.up[0] = s.v.up[1] = 1;
    s.grab = GRAB_NONE;
    s.drawn_ok = 0;
}

static void refresh(struct ui_ctx *ui)
{
    int slot = slot_of(ui), k = first_param(ui, slot);
    char title[48], name[32], text[48];
    struct rig_param p;
    s.v.b = ui->mic_b ? 1 : 0;
    for (int b = 0; b < 2; b++)
        for (int i = 0; i < CABMIC_PARAMS; i++)
            s.v.mic[b][i] = k >= 0 && rig_param(ui->rig, slot, k + param_of(b, i), &p) == 0 ? p.value : 0.0f;
    int source = k >= 0 && rig_param(ui->rig, slot, k + CABIR_P_B_SOURCE, &p) == 0 ? (int)(p.value + 0.5f) : 0;
    s.v.b_on = source != CABIR_B_OFF;
    ui_slot_name(ui, slot, name, sizeof name);
    if (s.v.b && source >= CABIR_B_FIRST)                   /* mic B on another cab: its name */
        lv_snprintf(name, sizeof name, "%s", p.text);
    lv_snprintf(title, sizeof title, T(MSG_MIC_TITLE), s.v.b ? "B" : "A");
    top_bar_sub_note(title, name);
    top_bar_scene();

    /* A | B: halves, or "B · off" the room it needs (in 14 px when 16 does not fit) */
    const char *bt = s.v.b_on ? "B" : T(MSG_MIC_B_OFF);
    int room = RIGHT_W - 4, bw = room / 2, tw = lv_text_get_width(bt, (uint32_t)strlen(bt), &font_body_16, 0);
    const lv_font_t *bf = &font_body_16;
    if (tw + 16 > bw) {
        bw = room - SEG_A_W;
        if (tw + 12 > bw)
            bf = &font_label_14;
    }
    lv_obj_set_width(s.ab[0], room - bw);
    lv_obj_set_x(s.ab[1], 2 + room - bw);
    lv_obj_set_width(s.ab[1], bw);
    lv_obj_set_width(s.ab_text[1], bw - 8);
    if (lv_obj_get_style_text_font(s.ab_text[1], 0) != bf)
        lv_obj_set_style_text_font(s.ab_text[1], bf, 0);
    for (int b = 0; b < 2; b++) {
        int on = b == s.v.b;
        theme_set_bg(s.ab[b], on ? C_RAISED : C_SURFACE);
        theme_set_text(s.ab_text[b], b ? bt : "A");
        theme_set_color(s.ab_text[b], on ? C_PRIMARY : C_SECOND);
    }
    int t = type_of(s.v.b);
    theme_set_text(s.type_name, t ? cabmic_type_names[t - 1] : T(MSG_MIC_ORIGINAL));

    /* the dock: position, distance, angle of the mic set, as the words of their places */
    const float *m = s.v.mic[s.v.b];
    uint32_t tint = slot >= 0 ? theme_menu_color(ui->rig->preset.slot[slot].menu) : C_ACCENT;
    for (int i = 0; i < 3; i++) {
        float frac = k >= 0 && rig_param(ui->rig, slot, k + param_of(s.v.b, i), &p) == 0 ? ui_param_frac(&p) : -1;
        int iv = rnd(m[i]);
        if (i == 0)
            lv_snprintf(text, sizeof text, "%s %s%d", position_word(cabmic_step(m[0], CABMIC_POSITIONS)),
                        iv > 0 ? "+" : "", iv);
        else if (i == 1)
            lv_snprintf(text, sizeof text, "%s %s%d", distance_word(cabmic_step(m[1], CABMIC_DISTANCES)),
                        iv > 0 ? "+" : "", iv);
        else
            lv_snprintf(text, sizeof text, "%d\xC2\xB0", (int)(m[2] + 0.5f));
        dock_set(&s.dock, i, T(names[i]), "", text, frac, tint, k < 0);
    }

    /* the views: drawn again only when what they show changed */
    int views = !s.drawn_ok || memcmp(&s.v, &s.drawn, sizeof s.v) != 0;
    int curve = !s.drawn_ok || s.v.b != s.drawn.b || s.v.b_on != s.drawn.b_on ||
                memcmp(s.v.mic[s.v.b], s.drawn.mic[s.v.b], sizeof s.v.mic[0]) != 0;
    if (curve) {
        curve_update();
        lv_obj_invalidate(s.curve);
    }
    if (views) {
        lv_obj_invalidate(s.front);
        lv_obj_invalidate(s.side);
    }
    s.drawn = s.v;
    s.drawn_ok = 1;
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int slot = slot_of(ui), k = first_param(ui, slot), b = ui->mic_b ? 1 : 0;
    for (int i = 0; i < 3; i++)
        if (ev->type == IN_TURN && ev->id == ENC_KNOB1 + i) {
            if (k >= 0) {
                rig_param_nudge(ui->rig, slot, k + param_of(b, i), ev->fast);
                ui_changed();
            }
            return 1;
        }
    if (ev->type == IN_TURN && ev->id == ENC_MENU) {
        if (k >= 0) {
            rig_param_nudge(ui->rig, slot, k + param_of(b, 3), ev->delta);
            ui_changed();
        }
        return 1;
    }
    if (ui_pressed(ev, BTN_EFX)) {
        neutral(ui);
        return 1;
    }
    if (ui_pressed(ev, BTN_MENU)) {
        other_mic(ui);
        return 1;
    }
    if (ui_pressed(ev, BTN_EXIT)) {
        ui_back();
        return 1;
    }
    return 0;
}

const struct screen screen_mic = { create, 0, refresh, input, 0, 0 };
