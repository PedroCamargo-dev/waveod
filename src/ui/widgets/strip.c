#include "ui/widgets/strip.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/sdram_code.h"           /* last: main-loop code, SDRAM */

#define TILE_H     26               /* series blocks */
#define LANE_H     19               /* two rows of tiles: lanes A and B, or two rows of their own */
#define LANE_GAP   4
#define ROW3_H     15               /* three rows */
#define ROW3_GAP   3
#define GAP        4
#define DIVIDER    2
#define MAX_W      64
#define AVAIL      (UI_W - 2 * UI_GUTTER)

/* a tile, tag = chain position: tap = edit that block, hold = on/off */
static void on_block(struct ui_ctx *ui, const struct gesture *g)
{
    if (g->kind == GESTURE_TAP) {
        ui_edit(g->tag);
    } else if (g->kind == GESTURE_LONG) {
        rig_toggle(ui->rig, ui->rig->preset.order[g->tag]);
        ui_changed();
    }
}

void strip_create(struct strip *s, lv_obj_t *parent, int y, int h)
{
    s->row = theme_box(parent, 0, y, UI_W, h, C_BG);
    for (int i = 0; i < 2; i++)
        s->dividers[i] = theme_box(s->row, 0, 0, DIVIDER, h, C_RAISED);
    for (int i = 0; i < PRESET_SLOTS; i++) {
        tile_create(&s->tiles[i], s->row);
        gesture_bind_hold(s->tiles[i].box, on_block, i, s->tiles[i].track);
    }
}

/* shown or hidden only when that changes: a refresh that changes nothing redraws nothing */
static void show(lv_obj_t *o, int on)
{
    if (on == !lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN))
        return;
    if (on)
        lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

/* (not inlined: three callers, its copies would take SDRAM) */
__attribute__((noinline)) static void place_block(struct strip *s, struct ui_ctx *ui, int pos, int x, int y, int w, int h)
{
    const struct preset *p = &ui->rig->preset;
    struct tile *t = &s->tiles[pos];
    int slot = p->order[pos];
    tile_place(t, x, y, w, h);
    tile_set(t, ui_slot_tag(ui, slot), p->slot[slot].menu, p->slot[slot].on);
}

/* left to right, h high: a few blocks from the left, not stretched; many edge to edge (the pixels left over go
   between them) */
static void place_line(struct strip *s, struct ui_ctx *ui, int n, int h)
{
    int w = n ? (AVAIL - (n - 1) * GAP) / n : 0;
    for (int i = 0; i < n; i++) {
        if (w > MAX_W) {
            place_block(s, ui, i, UI_GUTTER + i * (MAX_W + GAP), 0, MAX_W, h);
        } else {
            int x = i * (AVAIL + GAP) / n;
            place_block(s, ui, i, UI_GUTTER + x, 0, (i + 1) * (AVAIL + GAP) / n - GAP - x, h);
        }
    }
}

static int lay(struct strip *s, struct ui_ctx *ui, int line_h)
{
    const struct topology *t = &ui->topo;
    show(s->dividers[0], !line_h && !t->rows && t->parallel);
    show(s->dividers[1], !line_h && !t->rows && t->parallel && !t->dual);   /* dual L/R: the lanes end at the outputs */

    if (line_h) {                                   /* one line in chain order, whatever the layout */
        place_line(s, ui, t->count, line_h);
        return line_h;
    }

    if (t->rows) {                                  /* rows with ends of their own: a line of tiles per row */
        int most = 1, h = t->rows == 3 ? ROW3_H : t->rows == 2 ? LANE_H : TILE_H;
        int gap = t->rows == 3 ? ROW3_GAP : LANE_GAP;
        for (int r = 0; r < t->rows; r++)
            if (t->row_cols[r] > most)
                most = t->row_cols[r];
        int w = (AVAIL - (most - 1) * GAP) / most;
        w = w > MAX_W ? MAX_W : w;
        for (int i = 0; i < t->count; i++) {
            const struct topo_node *n = &t->node[i];
            place_block(s, ui, i, UI_GUTTER + n->col * (w + GAP), n->row * (h + gap), w, h);
        }
        return t->rows * h + (t->rows - 1) * gap;
    }

    if (!t->parallel) {                             /* one row, left to right */
        place_line(s, ui, t->count, TILE_H);
        return TILE_H;
    }

    /* PRE | lane A over lane B | POST, all tiles one width; the marks stand for Split and Merge */
    int pre = t->cols[LANE_PRE], post = t->cols[LANE_POST];
    int lane = t->cols[LANE_A] > t->cols[LANE_B] ? t->cols[LANE_A] : t->cols[LANE_B];
    if (lane < 1)
        lane = 1;
    int cols = pre + lane + post;
    int gaps = (cols - 1) * GAP + 2 * (DIVIDER + GAP);
    int w = (AVAIL - gaps) / cols;
    w = w > MAX_W ? MAX_W : w;
    int height = 2 * LANE_H + LANE_GAP;
    int x_lane = UI_GUTTER + pre * (w + GAP) + DIVIDER + GAP;
    int x_post = x_lane + lane * (w + GAP) + DIVIDER + GAP;
    for (int i = 0; i < 2; i++)
        lv_obj_set_height(s->dividers[i], height);
    lv_obj_set_x(s->dividers[0], x_lane - GAP - DIVIDER);
    lv_obj_set_x(s->dividers[1], x_post - GAP - DIVIDER);
    for (int i = 0; i < t->count; i++) {
        const struct topo_node *n = &t->node[i];
        if (n->lane == LANE_PRE)
            place_block(s, ui, i, UI_GUTTER + n->col * (w + GAP), (height - TILE_H) / 2, w, TILE_H);
        else if (n->lane == LANE_POST)
            place_block(s, ui, i, x_post + n->col * (w + GAP), (height - TILE_H) / 2, w, TILE_H);
        else
            place_block(s, ui, i, x_lane + n->col * (w + GAP), n->lane == LANE_A ? 0 : LANE_H + LANE_GAP, w, LANE_H);
    }
    return height;
}

int strip_refresh(struct strip *s, struct ui_ctx *ui, int line_h)
{
    int h = lay(s, ui, line_h);
    for (int i = 0; i < PRESET_SLOTS; i++)          /* placed above: the chain's blocks; the rest hidden */
        show(s->tiles[i].box, i < ui->topo.count);
    return h;
}
