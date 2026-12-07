/* The routing's steps for the audio engine (engine/chain.h, struct chain_prog): model/route.h's plan with the
   blocks counted and the parameters as gains. */
#include "model/route.h"
#include "engine/chain.h"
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

void route_program(const struct preset *p, struct chain_prog *out)
{
    const struct preset_route *r = &p->route;
    struct route_plan pl;
    memset(out, 0, sizeof *out);
    if (!route_plan(r, &pl) || pl.series)
        return;
    uint8_t counts[ROUTE_LANES];
    route_counts(p, counts);
    for (int i = 0; i < pl.nop && out->n < CHAIN_OPS; i++) {
        const struct route_op *in = &pl.op[i];
        struct chain_op *op = &out->op[out->n++];
        /* a joint's parameters: balance and pans 50 = both sides full, towards one end the other side fades out */
        const uint8_t *joint = in->row == 2 ? r->joint3 : r->joint;
        op->a = in->a;
        op->b = in->b;
        switch (in->kind) {
        case ROP_SRC:
            op->kind = COP_SRC;
            op->b = (uint8_t)(in->b == RSRC_RTN ? CSRC_RTN : in->b == RSRC_AUX ? CSRC_AUX : CSRC_IN);
            op->g[0] = level(r->in[in->row].att);
            out->sources |= (uint8_t)(1u << op->b);
            break;
        case ROP_RUN:
            op->kind = COP_RUN;
            op->b = 0;
            op->n = counts[in->b];
            break;
        case ROP_TAP: {
            float bal = joint[JOINT_BALANCE];
            op->kind = COP_TAP;
            op->g[0] = clamp1((100.0f - bal) / 50.0f) * joint[JOINT_LEVEL_A] * 0.01f;
            op->g[1] = clamp1(bal / 50.0f) * joint[JOINT_LEVEL_B] * 0.01f;
            break;
        }
        case ROP_MIX: {
            float mix = joint[JOINT_MIX] * 0.01f, pa = joint[JOINT_PAN_A], pb = joint[JOINT_PAN_B];
            op->kind = COP_MIX;
            op->g[0] = (1.0f - mix) * clamp1((100.0f - pa) / 50.0f);
            op->g[1] = (1.0f - mix) * clamp1(pa / 50.0f);
            op->g[2] = mix * clamp1((100.0f - pb) / 50.0f);
            op->g[3] = mix * clamp1(pb / 50.0f);
            break;
        }
        case ROP_OUT: {
            float lv = level(r->out[in->row].att), pan = (float)route_out_pan(r, in->row);
            op->kind = COP_OUT;
            op->b = 0;
            op->g[0] = lv * clamp1((100.0f - pan) / 50.0f);
            op->g[1] = lv * clamp1(pan / 50.0f);
            break;
        }
        default:
            op->kind = COP_SND;
            op->b = 0;
            op->g[0] = level(r->out[in->row].att);
            out->sends = 1;
            break;
        }
    }
}
