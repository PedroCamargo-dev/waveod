#include "model/io_volume.h"
#include "engine/audio_engine.h"
#include "platform/sdram_code.h"           /* main-loop code: SDRAM, not ITCM */

#define CATCH 0.02f                         /* the held knob takes over this close to its level */

/* the hold itself is s->master_hold (stored); here only what is not */
static struct {
    float knob;                             /* where MASTER is (as last read) */
    int8_t side;                            /* the knob was above (1) or below (-1) the hold when it began; 0 = not
                                               known yet (a hold from the stored settings): the next reading says */
} iv = { 0.5f, 0 };

static int pct(float x)
{
    int v = (int)(x * 100.0f + 0.5f);
    return v < 0 ? 0 : v > 100 ? 100 : v;
}

static float vol(int v)
{
    return (float)(v > 100 ? 100 : v) * 0.01f;
}

/* the outputs MASTER turns: bit k = JACK_OUT_L + k */
static unsigned knob_mask(int out)
{
    switch (out) {
    case MASTER_L:    return 1u;
    case MASTER_R:    return 2u;
    case MASTER_SEND: return 4u;
    default:          return 3u;
    }
}

/* the outputs MASTER turns take the knob's level only, not their volume on the screen */
static int knob_only(int out)
{
    return out != MASTER_LR;
}

/* the level the knob is held at (0..1), or -1 when it is not held */
static float hold_of(const struct settings *s)
{
    return s->master_hold ? vol(s->master_hold - 1) : -1.0f;
}

static float knob_now(const struct settings *s)
{
    float h = hold_of(s);
    return h >= 0.0f ? h : iv.knob;
}

void io_volume_apply(const struct settings *s)
{
    float ret = vol(s->io_vol[JACK_RETURN]);
    unsigned mask = knob_mask(s->master_out);
    struct engine_jacks j = { .master = knob_now(s), .ret = ret * ret, .knob = (uint8_t)mask };
    for (int k = 0; k < JACK_OUTS; k++) {
        float x = vol(s->io_vol[JACK_OUT_L + k]);
        j.out[k] = knob_only(s->master_out) && (mask & 1u << k) ? 1.0f : x * x;    /* the knob's only */
    }
    engine_set_jacks(&j);                   /* with MASTER: the engine takes them together */
}

int io_volume_knob(struct settings *s, float master)
{
    float h = hold_of(s);
    int ended = 0;
    iv.knob = master;
    if (h >= 0.0f) {
        float d = master - h;
        int side = d > 0.0f ? 1 : -1;
        if ((d < CATCH && d > -CATCH) || (iv.side && side != iv.side)) {
            s->master_hold = 0;             /* reached or crossed: the knob takes over */
            iv.side = 0;
            ended = 1;
        } else if (!iv.side) {
            iv.side = (int8_t)side;         /* a stored hold: the first reading says from which side */
        }
    }
    engine_set_master(knob_now(s));
    return ended;
}

int io_volume_target(struct settings *s, int out)
{
    int old = s->master_out;
    if (out < 0 || out >= SETTINGS_MASTER_OUTS || out == old)
        return 0;
    float m = knob_now(s), level[JACK_OUTS], h = -1.0f;
    unsigned was = knob_mask(old), now = knob_mask(out);
    float lr = vol(s->io_vol[JACK_OUT_L]) > vol(s->io_vol[JACK_OUT_R]) ? vol(s->io_vol[JACK_OUT_L])
                                                                       : vol(s->io_vol[JACK_OUT_R]);
    for (int k = 0; k < JACK_OUTS; k++) {          /* each output's level now (the square root of its gain) */
        float v = vol(s->io_vol[JACK_OUT_L + k]);
        level[k] = !(was & 1u << k) ? v : old == MASTER_LR ? m * v : m;
        /* L = R back to L + R: the volumes kept come back, the louder at the knob's level */
        if (old == MASTER_LR_SAME && out == MASTER_LR && (now & 1u << k) && lr > 0.0f)
            level[k] = m * v / lr;
        /* the outputs coming under the knob: held at the louder of their levels, or for L = R (one level for
           both) at the quieter, so that neither gets louder */
        if ((now & 1u << k) && (h < 0.0f || (out == MASTER_LR_SAME ? level[k] < h : level[k] > h)))
            h = level[k];
    }
    /* the hold in whole percents, as it is stored, rounded down: never louder than the level it keeps */
    int held_at = h > 0.0f ? (int)(h * 100.0f + 0.001f) : 0;
    h = vol(held_at > 100 ? 100 : held_at);
    for (int k = 0; k < JACK_OUTS; k++) {
        if (!(now & 1u << k))
            s->io_vol[JACK_OUT_L + k] = (uint8_t)pct(level[k]);
        else if (out == MASTER_LR && h > 0.0f)
            s->io_vol[JACK_OUT_L + k] = (uint8_t)pct(level[k] / h);
    }
    s->master_out = (uint8_t)out;
    float d = iv.knob - h;
    int held = !(d < CATCH && d > -CATCH);
    s->master_hold = (uint8_t)(held ? pct(h) + 1 : 0);
    iv.side = (int8_t)(held ? (d > 0.0f ? 1 : -1) : 0);
    io_volume_apply(s);                     /* the volumes, the mask and the knob's level in one update */
    return 1;
}

int io_volume_held(const struct settings *s, int *at)
{
    float h = hold_of(s);
    if (at)
        *at = h >= 0.0f ? pct(h) : 0;
    return h >= 0.0f;
}

int io_volume_on_knob(const struct settings *s, int jack)
{
    int k = jack - JACK_OUT_L;
    return k >= 0 && k < JACK_OUTS && (knob_mask(s->master_out) & 1u << k);
}

int io_volume_knob_only(const struct settings *s, int jack)
{
    return knob_only(s->master_out) && io_volume_on_knob(s, jack);
}

int io_volume_level(const struct settings *s, int jack)
{
    if (io_volume_knob_only(s, jack))
        return pct(knob_now(s));
    return s->io_vol[jack] > 100 ? 100 : s->io_vol[jack];
}
