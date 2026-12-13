#include "model/io_volume.h"
#include "engine/audio_engine.h"
#include "platform/sdram_code.h"           /* main-loop code: SDRAM, not ITCM */

#define CATCH 0.02f                         /* the held knob takes over this close to its level */

static struct {
    float knob;                             /* where MASTER is */
    float hold;                             /* the level it is held at */
    int8_t side;                            /* the knob was above (1) or below (-1) it when the hold began */
    uint8_t held;
} iv = { 0.5f, 0.0f, 0, 0 };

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

static float knob_now(void)
{
    return iv.held ? iv.hold : iv.knob;
}

void io_volume_apply(const struct settings *s)
{
    float in[3], out[JACK_OUTS];
    for (int j = 0; j < 3; j++) {
        float x = vol(s->io_vol[j]);
        in[j] = x * x;
    }
    unsigned mask = knob_mask(s->master_out);
    for (int k = 0; k < JACK_OUTS; k++) {
        float x = vol(s->io_vol[JACK_OUT_L + k]);
        out[k] = s->master_out != MASTER_LR && (mask & 1u << k) ? 1.0f : x * x;     /* alone: the knob's only */
    }
    engine_set_jacks(in, out, mask);
}

void io_volume_knob(float master)
{
    iv.knob = master;
    if (iv.held) {
        float d = master - iv.hold;
        if ((d < CATCH && d > -CATCH) || (d > 0.0f ? 1 : -1) != iv.side)
            iv.held = 0;
    }
    engine_set_master(knob_now());
}

int io_volume_target(struct settings *s, int out)
{
    int old = s->master_out;
    if (out < 0 || out >= SETTINGS_MASTER_OUTS || out == old)
        return 0;
    float m = knob_now(), level[JACK_OUTS], h = 0.0f;
    unsigned was = knob_mask(old), now = knob_mask(out);
    for (int k = 0; k < JACK_OUTS; k++) {          /* each output's level now (the square root of its gain) */
        float v = vol(s->io_vol[JACK_OUT_L + k]);
        level[k] = !(was & 1u << k) ? v : old == MASTER_LR ? m * v : m;
        if ((now & 1u << k) && level[k] > h)
            h = level[k];
    }
    for (int k = 0; k < JACK_OUTS; k++) {
        if (!(now & 1u << k))
            s->io_vol[JACK_OUT_L + k] = (uint8_t)pct(level[k]);
        else if (out == MASTER_LR && h > 0.0f)
            s->io_vol[JACK_OUT_L + k] = (uint8_t)pct(level[k] / h);
    }
    s->master_out = (uint8_t)out;
    float d = iv.knob - h;
    iv.held = !(d < CATCH && d > -CATCH);
    iv.hold = h;
    iv.side = (int8_t)(d > 0.0f ? 1 : -1);
    io_volume_apply(s);
    engine_set_master(knob_now());
    return 1;
}

int io_volume_held(int *at)
{
    if (at)
        *at = pct(iv.hold);
    return iv.held;
}

int io_volume_on_knob(const struct settings *s, int jack)
{
    int k = jack - JACK_OUT_L;
    return k >= 0 && k < JACK_OUTS && (knob_mask(s->master_out) & 1u << k);
}

int io_volume_level(const struct settings *s, int jack)
{
    if (s->master_out != MASTER_LR && io_volume_on_knob(s, jack))
        return pct(knob_now());
    return s->io_vol[jack] > 100 ? 100 : s->io_vol[jack];
}
