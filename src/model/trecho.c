#include "model/trecho.h"
#include <string.h>
#include "ui/sdram_code.h"           /* last: the main loop's, runs from SDRAM */

static float clamp1(float v)
{
    return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
}

static float level(int att)
{
    return att <= 0 ? 1.0f : att >= 100 ? 0.0f : (float)(100 - att) * 0.01f;
}

int tr_lane(const struct tr_route *r, int cell)
{
    if (cell < 0 || cell >= 2 * r->cols)
        return -1;
    int row = cell / r->cols, col = cell % r->cols;
    for (int i = 0; i < r->ntrecho; i++)
        if (col >= r->t[i].start && col < r->t[i].end)
            return (int)(row ? 2 + 2 * i : 1 + 2 * i);
    return row ? -1 : 0;
}

int tr_path(const struct tr_route *r, int8_t out[TR_CELLS])
{
    int n = 0;
    for (int c = 0; c < r->cols; c++) {
        out[n++] = (int8_t)c;                       /* the line's cell */
        for (int i = 0; i < r->ntrecho; i++)
            if (r->t[i].end == c + 1)
                for (int k = r->t[i].start; k <= c; k++)
                    out[n++] = (int8_t)(r->cols + k);   /* its lane B, right after the A run */
    }
    return n;
}

/* the blocks of the cells [from, to) */
static int blocks(const struct preset *p, const struct tr_route *r, int from, int to)
{
    int n = 0;
    for (int s = 0; s < PRESET_SLOTS; s++) {
        int c = r->cell[s];
        if (p->slot[s].menu >= 0 && c >= from && c < to)
            n++;
    }
    return n;
}

static void out_gains(struct chain_op *op, int att, int pan)
{
    float lv = level(att);
    op->g[0] = lv * clamp1((100.0f - (float)pan) / 50.0f);
    op->g[1] = lv * clamp1((float)pan / 50.0f);
}

int tr_program(const struct preset *p, const struct tr_route *r, struct chain_prog *out)
{
    memset(out, 0, sizeof *out);
    if (r->cols < ROUTE_COLS || r->cols > TR_COLS_MAX || r->ntrecho > TR_TRECHOS)
        return 0;
    int prev = 0;
    for (int i = 0; i < r->ntrecho; i++) {
        const struct tr_trecho *t = &r->t[i];
        if (t->start < prev || t->end > r->cols || t->start >= t->end)
            return 0;
        if (t->type != TR_PARALLEL && i != r->ntrecho - 1)
            return 0;                               /* a split or a dual one ends the chain */
        prev = t->end;
    }
    int n = 0, at = 0;
#define OP(k) (memset(&out->op[n], 0, sizeof out->op[n]), out->op[n].kind = (k), &out->op[n++])
    struct chain_op *op = OP(COP_SRC);
    op->b = CSRC_IN;
    op->g[0] = level(p->route.in[0].att);
    out->sources |= 1u << CSRC_IN;
    for (int i = 0; i < r->ntrecho && n < CHAIN_OPS - 3; i++) {
        const struct tr_trecho *t = &r->t[i];
        op = OP(COP_RUN);                           /* the line up to the trecho */
        op->n = (uint8_t)blocks(p, r, at, t->start);
        op = OP(COP_TAP);                           /* the signal forks into lane B */
        op->b = 1;
        op->g[0] = clamp1((100.0f - (float)t->bal) / 50.0f) * level(t->att_a);
        op->g[1] = clamp1((float)t->bal / 50.0f) * level(t->att_b);
        op = OP(COP_RUN);                           /* lane A, on the line */
        op->n = (uint8_t)blocks(p, r, t->start, t->end);
        op = OP(COP_RUN);                           /* lane B, the row below */
        op->a = 1;
        op->n = (uint8_t)blocks(p, r, r->cols + t->start, r->cols + t->end);
        at = t->end;
        if (t->type == TR_PARALLEL) {
            float mix = (float)t->mix * 0.01f;
            op = OP(COP_MIX);
            op->b = 1;
            op->g[0] = (1.0f - mix) * clamp1((100.0f - (float)t->pan_a) / 50.0f);
            op->g[1] = (1.0f - mix) * clamp1((float)t->pan_a / 50.0f);
            op->g[2] = mix * clamp1((100.0f - (float)t->pan_b) / 50.0f);
            op->g[3] = mix * clamp1((float)t->pan_b / 50.0f);
        } else if (t->type == TR_SPLIT) {
            op = OP(COP_OUT);                       /* both lanes to the OUT, each with its level and pan */
            out_gains(op, t->att_a, t->pan_a);
            op = OP(COP_OUT);
            op->a = 1;
            out_gains(op, t->att_b, t->pan_b);
        } else {
            op = OP(COP_OUT);                       /* dual: each lane to its side */
            op->g[0] = level(t->att_a);
            op = OP(COP_OUT);
            op->a = 1;
            op->g[1] = level(t->att_b);
        }
    }
    if (n < CHAIN_OPS && (r->ntrecho == 0 || r->t[r->ntrecho - 1].type == TR_PARALLEL)) {
        op = OP(COP_RUN);                           /* the rest of the line */
        op->n = (uint8_t)blocks(p, r, at, r->cols);
        op = OP(COP_OUT);
        out_gains(op, p->route.out[0].att, 50);     /* centred: the trecho's OUT pan comes later */
    }
#undef OP
    out->n = (uint8_t)n;
    return 1;
}
