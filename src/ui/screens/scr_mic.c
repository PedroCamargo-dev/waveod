/*
 * MIC (from the edit screen of a Cab or User IR block, waveod's engine): where the virtual mic stands in front
 * of the speaker (engine/cabmic.h). Not in the design; built from its parts.
 *
 *   left:   the speaker from the front (surround, cone, dust cap) and the mic on it: its distance from the
 *           centre is POSITION (the dust cap's centre .. the edge of the cone);
 *   right:  from the side (the grille, the cone behind it): the mic at its DISTANCE from the grille, at the
 *           height of its position, tilted by its ANGLE;
 *           Its corner names the mic type (ORIGINAL = the mic the IR was captured with), drawn as that mic;
 *   below:  the three values, and the change in the response (+-12 dB, 50 Hz .. 16 kHz) against the IR as
 *           captured, which is where the mic stands at 0 / 0 / 0 (the dust cap's edge, close, on axis) with
 *           the type ORIGINAL.
 *
 * Two mics (engine/cabir.h): the screen sets one, A or B (the two buttons left of the views); the other is drawn
 * dimmed beside it (B starts on the left of the cone, A on the right). MIC B's cab, the A/B mix, B's delay and
 * phase are on the edit screen.
 *
 * Controls: knobs 1-3 = position / distance / angle, MENU turns = mic type, EFX = the mic back to where the IR
 * was captured (the type stays), MENU press = the other mic, EXIT = back.
 * Touch: a mic moves only when the finger goes down on it, so a tap that misses a button moves nothing. Drag the
 * mic on the front view = position (it follows the finger round the cone); drag it in the side view = distance
 * (sideways) and position (up / down: past the axis it carries on to the other half, the front view's mic with
 * it); drag the back of its body = angle; tap the dimmed mic or the A / B buttons = that mic; tap the type = the
 * next one; hold the mic = back to where the IR was captured; ‹ = back.
 */
#include "dsp/fmath.h"
#include "engine/cabir.h"
#include "engine/cabmic.h"
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/top_bar.h"
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* last: this screen runs from SDRAM */

#define VIEW_Y      (UI_TOPBAR_H + 4)
#define VIEW_H      144
#define AB_X        UI_PAD                      /* the A / B buttons, one above the other */
#define AB_W        44
#define AB_GAP      4
#define AB_H        ((VIEW_H - AB_GAP) / 2)
#define FRONT_X     (AB_X + AB_W + 6)
#define FRONT_W     146
#define SIDE_X      (FRONT_X + FRONT_W + 8)
#define SIDE_W      (UI_W - UI_PAD - SIDE_X)
#define TEXT_Y      (VIEW_Y + VIEW_H + 2)
#define CURVE_Y     (TEXT_Y + 24)
#define CURVE_H     (UI_H - CURVE_Y - 4)
#define R_SURROUND  70
#define R_CONE      62
#define R_CAP       20
#define GRILLE_DX   44                          /* the grille's x in the side view */
#define DIST_PX0    8                           /* mic tip from the grille at the first distance step */
#define DIST_PX     (SIDE_W - GRILLE_DX - 64)   /* ... and the extra at the last */
#define MIC_LEN     52
#define POINTS      96
#define DB_RANGE    12.0f
#define PI_F        3.14159265f
#define GRAB_R      22                          /* px around a mic (front) or its body (side) that pick it up */
#define TAIL_R      14                          /* px around the back of its body that take the angle */

enum { GRAB_NONE, GRAB_MIC, GRAB_TAIL };

static struct {
    lv_obj_t *front, *side, *curve, *type, *pwr, *pwr_lbl;
    lv_obj_t *ab[2], *ab_letter[2], *ab_tag[2];
    lv_obj_t *name[3], *value[3];
    float mic[2][CABMIC_PARAMS];                /* A and B: position, distance, angle, type */
    float dir[2];                               /* where on the cone each mic is drawn (only the look) */
    int up[2];                                  /* the side view's half for each mic: 1 above the axis, -1 below */
    int grab;                                   /* what the finger holds (GRAB_*) */
    int b;                                      /* the mic the screen sets: 0 = A, 1 = B (ui->mic_b) */
    int a_on, b_on;                             /* MIC A / MIC B active state */
    int last_b_src;                             /* remembered MIC B cab source when toggled off */
    float last_mix;                             /* remembered A/B mix when MIC A is muted */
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
    return cabmic_type_of(s.mic[b][3]);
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

/* the other mic is drawn (and can be tapped) when it is active */
static int other_shown(void)
{
    return s.b ? s.a_on : s.b_on;
}

/* where mic b stands on the front view, the cone's centre at (cx, cy) */
static void front_pos(int b, int cx, int cy, int *x, int *y)
{
    float r = step_radius(cabmic_step(s.mic[b][0], CABMIC_POSITIONS));
    *x = cx + rnd(r * cosf(s.dir[b]));
    *y = cy + rnd(r * sinf(s.dir[b]));
}

/* mic b in the side view, the grille at gx and the axis at cy: its tip at (distance, height), the body away from
   the speaker, tilted away from the axis; its length and width are those of its type */
struct side_mic_at {
    int tx, ty, ex, ey, w, t;
    float ux, uy;
};

static void side_at(int b, int gx, int cy, struct side_mic_at *m)
{
    float st = cabmic_step(s.mic[b][0], CABMIC_POSITIONS), sd = cabmic_step(s.mic[b][1], CABMIC_DISTANCES);
    float an = s.mic[b][2] * PI_F / 180.0f;
    int t = type_of(b);
    int len = t == 1 ? MIC_LEN + 8 : t == 3 || t == 4 ? MIC_LEN - 14 : t == 5 ? MIC_LEN + 4 : MIC_LEN;
    m->t = t;
    m->w = t == 1 ? 9 : t == 2 ? 14 : t == 3 || t == 4 ? 16 : t == 5 ? 18 : 12;
    m->ux = cosf(an);
    m->uy = -(float)s.up[b] * sinf(an);
    m->tx = gx + rnd(dist_px(sd));
    m->ty = cy - s.up[b] * rnd(step_radius(st));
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
    rig_param_set(ui->rig, slot, k + param_of(s.b, i), v);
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
        set_param(ui, 3, (float)((type_of(s.b) + 1) % (CABMIC_TYPES + 1)));
}

static void other_mic(struct ui_ctx *ui)
{
    ui->mic_b = !ui->mic_b;
    ui_changed();
}

static void toggle_mic(struct ui_ctx *ui, int which)
{
    int slot = slot_of(ui), k = first_param(ui, slot);
    if (slot < 0 || k < 0)
        return;
    struct rig_param ps, pm;
    int src = rig_param(ui->rig, slot, k + CABIR_P_B_SOURCE, &ps) == 0 ? (int)(ps.value + 0.5f) : 0;
    float mix = rig_param(ui->rig, slot, k + CABIR_P_MIX, &pm) == 0 ? pm.value : 0.0f;
    int blk_on = ui->rig->preset.slot[slot].on;
    int a_on = blk_on && !(src != CABIR_B_OFF && mix >= 99.5f);
    int b_on = blk_on && (src != CABIR_B_OFF && mix > -99.5f);

    if (which == 1) {                           /* MIC B On / Off */
        if (b_on) {
            if (src != CABIR_B_OFF)
                s.last_b_src = src;
            if (mix > -99.5f && mix < 99.5f)
                s.last_mix = mix;
            if (a_on) {
                rig_param_set(ui->rig, slot, k + CABIR_P_B_SOURCE, (float)CABIR_B_OFF);
                if (mix >= 99.5f)
                    rig_param_set(ui->rig, slot, k + CABIR_P_MIX, s.last_mix);
            } else {
                rig_set_on(ui->rig, slot, 0);
            }
        } else {
            if (!blk_on)
                rig_set_on(ui->rig, slot, 1);
            int next_src = s.last_b_src > 0 ? s.last_b_src : CABIR_B_SAME;
            rig_param_set(ui->rig, slot, k + CABIR_P_B_SOURCE, (float)next_src);
            if (mix <= -99.5f)
                rig_param_set(ui->rig, slot, k + CABIR_P_MIX, s.last_mix);
        }
    } else {                                    /* MIC A On / Off */
        if (a_on) {
            if (b_on) {
                if (mix < 99.5f)
                    s.last_mix = mix;
                rig_param_set(ui->rig, slot, k + CABIR_P_MIX, 100.0f);
            } else {
                rig_set_on(ui->rig, slot, 0);
            }
        } else {
            if (!blk_on)
                rig_set_on(ui->rig, slot, 1);
            if (src != CABIR_B_OFF && mix >= 99.5f)
                rig_param_set(ui->rig, slot, k + CABIR_P_MIX, s.last_mix < 99.5f ? s.last_mix : 0.0f);
        }
    }
    ui_changed();
}

static void on_pwr(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP)
        toggle_mic(ui, ui->mic_b ? 1 : 0);
}

static void on_ab(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind != GESTURE_TAP)
        return;
    if (g->tag != (ui->mic_b ? 1 : 0))
        other_mic(ui);
    else
        toggle_mic(ui, g->tag);
}

/* ---------------------------------------------------------------- touch: a mic moves only from a press on it */

static void on_front(struct ui_ctx *ui, const struct gesture *g)
{
    int cx = FRONT_X + FRONT_W / 2, cy = VIEW_Y + VIEW_H / 2, x0 = g->x - g->dx, y0 = g->y - g->dy, mx, my;
    front_pos(s.b, cx, cy, &mx, &my);
    if (g->kind == GESTURE_TAP || g->kind == GESTURE_LONG) {
        if (near(x0, y0, mx, my, GRAB_R)) {
            if (g->kind == GESTURE_LONG)
                neutral(ui);
        } else if (g->kind == GESTURE_TAP && other_shown()) {
            front_pos(!s.b, cx, cy, &mx, &my);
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
        s.dir[s.b] = angle_of(dy, dx);
    if (dy > 1.0f || dy < -1.0f)
        s.up[s.b] = dy < 0 ? 1 : -1;
    set_param(ui, 0, cabmic_knob(radius_step(r), CABMIC_POSITIONS));
}

static void on_side(struct ui_ctx *ui, const struct gesture *g)
{
    int gx = SIDE_X + GRILLE_DX, cy = VIEW_Y + VIEW_H / 2, x0 = g->x - g->dx, y0 = g->y - g->dy;
    struct side_mic_at m;
    side_at(s.b, gx, cy, &m);
    if (g->kind == GESTURE_TAP || g->kind == GESTURE_LONG) {
        if (side_hit(&m, x0, y0)) {
            if (g->kind == GESTURE_LONG)
                neutral(ui);
        } else if (g->kind == GESTURE_TAP && other_shown()) {
            struct side_mic_at o;
            side_at(!s.b, gx, cy, &o);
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
        float deg = angle_of(-(float)s.up[s.b] * (float)(g->y - m.ty), (float)(g->x - m.tx)) * 180.0f / PI_F;
        set_param(ui, 2, (float)rnd(deg < 0 ? 0 : deg > 45 ? 45 : deg));
        return;
    }
    if (s.grab != GRAB_MIC)
        return;
    float sd = ((float)(g->x - gx) - DIST_PX0) / DIST_PX * (CABMIC_DISTANCES - 1);
    sd = sd < 0 ? 0 : sd > CABMIC_DISTANCES - 1 ? (float)(CABMIC_DISTANCES - 1) : sd;
    int dy = g->y - cy;
    if ((dy > 1 || dy < -1) && (dy < 0 ? 1 : -1) != s.up[s.b]) {
        s.up[s.b] = -s.up[s.b];                             /* past the axis: on to the other half, */
        s.dir[s.b] = -s.dir[s.b];                           /* the front view's mic with it */
    }
    set_param(ui, 1, cabmic_knob(sd, CABMIC_DISTANCES));
    set_param(ui, 0, cabmic_knob(radius_step((float)(dy < 0 ? -dy : dy)), CABMIC_POSITIONS));
}

/* ---------------------------------------------------------------- drawing */

static void disc(lv_layer_t *layer, int cx, int cy, int r, uint32_t fill, uint32_t border, int bw)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = LV_RADIUS_CIRCLE;
    d.bg_color = rgb(fill);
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


/* the front view: the mic on the cone at its position, in its direction */
static void front_mic(lv_layer_t *layer, int cx, int cy, int b, int dim)
{
    int x, y;
    front_pos(b, cx, cy, &x, &y);
    line(layer, cx, cy, x, y, 1, C_OFF);
    disc(layer, x, y, dim ? 7 : 9, dim ? C_OFF : C_ACCENT, C_BG, 2);
    disc(layer, x, y, dim ? 2 : 3, C_BG, C_BG, 0);
}

static void front_draw(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(s.front, &a);
    int cx = (a.x1 + a.x2) / 2, cy = (a.y1 + a.y2) / 2;
    disc(layer, cx, cy, R_SURROUND, C_LINE, C_WIRE, 2);
    disc(layer, cx, cy, R_CONE, C_TRACK, C_BORDER_OFF, 1);
    for (int r = R_CONE - 14; r > R_CAP; r -= 14)          /* the cone's rings, outer first */
        disc(layer, cx, cy, r, C_TRACK, C_LINE, 1);
    disc(layer, cx, cy, R_CAP, C_BORDER_OFF, C_WIRE, 1);
    if (other_shown())                                      /* the other mic, dimmed */
        front_mic(layer, cx, cy, !s.b, 1);
    front_mic(layer, cx, cy, s.b, !(s.b ? s.b_on : s.a_on));
}

/* the side view's mic b (side_at), drawn as its type (the 57 slim, the 421 thick, the ribbons short and wide, the
   414 a large body) */
static void side_mic(lv_layer_t *layer, int gx, int cy, int b, int dim)
{
    struct side_mic_at m;
    side_at(b, gx, cy, &m);
    int tx = m.tx, ty = m.ty, t = m.t, w = m.w;
    float ux = m.ux, uy = m.uy;
    uint32_t body = dim ? C_LINE : C_LABEL, head = dim ? C_OFF : C_TEXT, tip = dim ? C_OFF : C_ACCENT;
    line(layer, tx, ty, m.ex, m.ey, w, body);
    if (t == 1) {                                           /* the 57's grille, a dark band where it screws on */
        int gx2 = tx + (int)(18 * ux + 0.5f), gy2 = ty + (int)(18 * uy + 0.5f);
        line(layer, tx, ty, gx2, gy2, 12, head);
        line(layer, gx2, gy2, gx2 + (int)(3 * ux), gy2 + (int)(3 * uy), 10, C_BG);
        line(layer, tx, ty, tx + (int)(4 * ux), ty + (int)(4 * uy), 12, tip);
        return;
    }
    if (t == 3 || t == 4 || t == 5)                         /* ribbons and the condenser: a grille along the head */
        line(layer, tx, ty, tx + (int)(16 * ux), ty + (int)(16 * uy), w - 4, head);
    line(layer, tx, ty, tx + (int)(6 * ux), ty + (int)(6 * uy), w + 2, tip);
}

static void side_draw(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(s.side, &a);
    int gx = a.x1 + GRILLE_DX, cy = (a.y1 + a.y2) / 2;
    /* the cone behind the grille, the dust cap, the grille */
    line(layer, gx - 4, cy - R_SURROUND, gx - 30, cy - R_CAP, 2, C_WIRE);
    line(layer, gx - 4, cy + R_SURROUND, gx - 30, cy + R_CAP, 2, C_WIRE);
    line(layer, gx - 30, cy - R_CAP, gx - 30, cy + R_CAP, 2, C_WIRE);
    line(layer, gx - 30, cy - R_CAP, gx - 22, cy, 2, C_BORDER_OFF);
    line(layer, gx - 22, cy, gx - 30, cy + R_CAP, 2, C_BORDER_OFF);
    for (int y = a.y1 + 4; y < a.y2 - 4; y += 6)
        line(layer, gx, y, gx, y + 3, 2, C_OFF);
    line(layer, gx + DIST_PX0, cy, a.x2, cy, 1, C_LINE);      /* the speaker's axis */
    if (other_shown())
        side_mic(layer, gx, cy, !s.b, 1);
    side_mic(layer, gx, cy, s.b, !(s.b ? s.b_on : s.a_on));
}

static void curve_draw(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(s.curve, &a);
    int w = lv_area_get_width(&a), h = lv_area_get_height(&a);
    line(layer, a.x1, a.y1 + (h - 1) / 2, a.x2, a.y1 + (h - 1) / 2, 1, C_WIRE);   /* 0 dB */
    for (int dec = 1; dec <= 2; dec++) {                                          /* 500 Hz, 5 kHz */
        int x = a.x1 + (w - 1) * dec * 2 / 5;
        line(layer, x, a.y1, x, a.y2, 1, C_LINE);
    }
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.width = 2;
    d.round_start = d.round_end = 1;
    d.color = rgb(!(s.b ? s.b_on : s.a_on) ? C_OFF : C_ACCENT);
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
    struct cabmic_mic m = { s.mic[s.b][0], s.mic[s.b][1], s.mic[s.b][2], s.mic[s.b][3] };
    float db[CABMIC_BANDS];
    cabmic_mic_curve(&m, db);
    for (int i = 0; i < POINTS; i++) {
        float hz = 50.0f * fm_pow10(2.5f * (float)i / (float)(POINTS - 1));
        float v = cabmic_db_at(db, hz);
        v = v > DB_RANGE ? DB_RANGE : v < -DB_RANGE ? -DB_RANGE : v;
        s.y[i] = (int16_t)((CURVE_H - 1) * 0.5f * (1.0f - v / DB_RANGE) + 0.5f);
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

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    s.front = theme_box(root, FRONT_X, VIEW_Y, FRONT_W, VIEW_H, C_BG);
    lv_obj_add_event_cb(s.front, front_draw, LV_EVENT_DRAW_MAIN, ui);
    gesture_bind(s.front, on_front, 0);
    s.side = theme_box(root, SIDE_X, VIEW_Y, SIDE_W, VIEW_H, C_BG);
    lv_obj_add_event_cb(s.side, side_draw, LV_EVENT_DRAW_MAIN, ui);
    gesture_bind(s.side, on_side, 0);
    for (int b = 0; b < 2; b++) {                           /* A / B: big targets away from the mics */
        s.ab[b] = theme_box(root, AB_X, VIEW_Y + b * (AB_H + AB_GAP), AB_W, AB_H, C_TRACK);
        lv_obj_set_style_radius(s.ab[b], 6, 0);
        gesture_bind(s.ab[b], on_ab, b);
        s.ab_letter[b] = theme_label(s.ab[b], &font_letter_26, C_LABEL, 0);
        theme_set_text(s.ab_letter[b], b ? "B" : "A");
        lv_obj_align(s.ab_letter[b], LV_ALIGN_CENTER, 0, -7);
        s.ab_tag[b] = theme_label(s.ab[b], &font_tag_12, C_LABEL, 0);
        lv_obj_align(s.ab_tag[b], LV_ALIGN_CENTER, 0, 17);
    }
    s.dir[0] = 0.0f, s.dir[1] = PI_F;                       /* A on the right of the centre, B on the left */
    s.up[0] = s.up[1] = 1;
    s.grab = GRAB_NONE;
    s.type = theme_label(root, &font_tag_12, C_LABEL, 2);
    lv_obj_set_pos(s.type, SIDE_X + SIDE_W - 166, VIEW_Y + 6);
    lv_obj_set_size(s.type, 108, 18);
    lv_obj_set_style_text_align(s.type, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_add_flag(s.type, LV_OBJ_FLAG_CLICKABLE);
    gesture_bind(s.type, on_type, 0);

    s.pwr = theme_box(root, SIDE_X + SIDE_W - 50, VIEW_Y + 2, 48, 24, C_RAISED);
    lv_obj_set_style_radius(s.pwr, 5, 0);
    lv_obj_set_style_border_width(s.pwr, 1, 0);
    lv_obj_set_style_border_color(s.pwr, rgb(C_BORDER_OFF), 0);
    lv_obj_add_flag(s.pwr, LV_OBJ_FLAG_CLICKABLE);
    gesture_bind(s.pwr, on_pwr, 0);
    s.pwr_lbl = theme_label(s.pwr, &font_tag_12, C_TEXT, 1);
    lv_obj_center(s.pwr_lbl);
    theme_box(root, 0, TEXT_Y - 1, UI_W, 1, C_LINE);
    for (int i = 0; i < 3; i++) {
        s.name[i] = theme_label(root, &font_label_12, C_LABEL, 1);
        theme_set_text(s.name[i], T(names[i]));
        lv_obj_set_pos(s.name[i], UI_PAD + i * (UI_W - 2 * UI_PAD) / 3, TEXT_Y + 5);
        s.value[i] = theme_label(root, &font_body_14, C_TEXT, 0);
    }
    s.curve = theme_box(root, UI_PAD, CURVE_Y, UI_W - 2 * UI_PAD, CURVE_H, C_BG);
    lv_obj_add_event_cb(s.curve, curve_draw, LV_EVENT_DRAW_MAIN, ui);
}

static void refresh(struct ui_ctx *ui)
{
    int slot = slot_of(ui), k = first_param(ui, slot);
    char title[64], name[32], text[40];
    struct rig_param p;
    s.b = ui->mic_b ? 1 : 0;
    for (int b = 0; b < 2; b++)
        for (int i = 0; i < CABMIC_PARAMS; i++)
            s.mic[b][i] = k >= 0 && rig_param(ui->rig, slot, k + param_of(b, i), &p) == 0 ? p.value : 0.0f;
    int source = k >= 0 && rig_param(ui->rig, slot, k + CABIR_P_B_SOURCE, &p) == 0 ? (int)(p.value + 0.5f) : 0;
    struct rig_param pm;
    float mix = k >= 0 && rig_param(ui->rig, slot, k + CABIR_P_MIX, &pm) == 0 ? pm.value : 0.0f;
    int blk_on = slot >= 0 ? ui->rig->preset.slot[slot].on : 1;
    s.a_on = blk_on && !(source != CABIR_B_OFF && mix >= 99.5f);
    s.b_on = blk_on && (source != CABIR_B_OFF && mix > -99.5f);
    ui_slot_name(ui, slot, name, sizeof name);
    if (s.b && source >= CABIR_B_FIRST)                     /* mic B on another cab: its name */
        lv_snprintf(name, sizeof name, "%s", p.text);
    lv_snprintf(title, sizeof title, "MIC %s \xC2\xB7 %s", s.b ? "B" : "A", name);
    top_bar_sub(title);
    top_bar_scene();
    for (int b = 0; b < 2; b++) {
        int sel = b == s.b, active = b ? s.b_on : s.a_on;
        uint32_t ink = sel ? (active ? C_BG : C_TEXT) : active ? C_ACCENT : C_OFF;
        theme_set_bg(s.ab[b], sel ? (active ? C_ACCENT : C_ELEVATED) : C_TRACK);
        theme_set_color(s.ab_letter[b], ink);
        theme_set_text(s.ab_tag[b], active ? "ON" : "OFF");
        theme_set_color(s.ab_tag[b], sel ? ink : active ? C_TUNED : C_OFF);
    }
    int cur_on = s.b ? s.b_on : s.a_on;
    theme_set_bg(s.pwr, cur_on ? C_TUNED : C_SURFACE);
    theme_set_border(s.pwr, cur_on ? C_TUNED : C_BORDER_OFF);
    theme_set_text(s.pwr_lbl, cur_on ? "ON" : "OFF");
    theme_set_color(s.pwr_lbl, cur_on ? C_BG : C_OFF);
    int t = type_of(s.b);
    theme_set_text(s.type, t ? cabmic_type_names[t - 1] : "Original");
    theme_set_color(s.type, t ? C_ACCENT : C_LABEL);
    const float *m = s.mic[s.b];
    float st = cabmic_step(m[0], CABMIC_POSITIONS), sd = cabmic_step(m[1], CABMIC_DISTANCES);
    int pv = (int)(m[0] + (m[0] < 0 ? -0.5f : 0.5f)), dv = (int)(m[1] + (m[1] < 0 ? -0.5f : 0.5f));
    lv_snprintf(text, sizeof text, "%s %s%d", position_word(st), pv > 0 ? "+" : "", pv);
    theme_set_text(s.value[0], text);
    lv_snprintf(text, sizeof text, "%s %s%d", distance_word(sd), dv > 0 ? "+" : "", dv);
    theme_set_text(s.value[1], text);
    lv_snprintf(text, sizeof text, "%d\xC2\xB0", (int)(m[2] + 0.5f));
    theme_set_text(s.value[2], text);
    for (int i = 0; i < 3; i++) {
        lv_obj_update_layout(s.name[i]);
        lv_obj_set_pos(s.value[i], UI_PAD + i * (UI_W - 2 * UI_PAD) / 3 + lv_obj_get_width(s.name[i]) + 8, TEXT_Y + 2);
    }
    curve_update();
    lv_obj_invalidate(s.front);
    lv_obj_invalidate(s.side);
    lv_obj_invalidate(s.curve);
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
        toggle_mic(ui, b);
        return 1;
    }
    if (ui_pressed(ev, BTN_CTRL)) {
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