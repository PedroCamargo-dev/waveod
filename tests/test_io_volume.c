/*
 * The jacks' volumes and what MASTER turns (model/io_volume.c): the gains handed to the audio engine, and that a
 * change of what MASTER turns moves no output's level, the knob held until it is turned to the level it took.
 */
#include "model/io_volume.h"
#include "engine/audio_engine.h"
#include "test.h"
#include <math.h>
#include <string.h>

/* the audio engine, as io_volume.c sees it: what it was told, and how many times */
static struct {
    float ret, out[3], master;
    unsigned knob;
    int jacks_calls, master_calls;
} eng;

void engine_set_jacks(const struct engine_jacks *j)
{
    eng.ret = j->ret;
    memcpy(eng.out, j->out, sizeof eng.out);
    eng.knob = j->knob;
    eng.master = j->master;
    eng.jacks_calls++;
}

void engine_set_master(float linear)
{
    eng.master = linear;
    eng.master_calls++;
}

/* output k's gain now (MASTER squared where it turns it) */
static float gain(int k)
{
    return (eng.knob & 1u << k ? eng.master * eng.master : 1.0f) * eng.out[k];
}

static struct settings fresh(void)
{
    struct settings s;
    memset(&s, 0, sizeof s);
    for (int j = 0; j < SETTINGS_JACKS; j++)
        s.io_vol[j] = 100;
    s.master_out = MASTER_LR;
    return s;
}

/* each output's level (the square root of its gain) moved by no more than the volumes' 1 % rounding */
static int steady(const float before[3])
{
    for (int k = 0; k < 3; k++)
        if (fabsf(sqrtf(gain(k)) - sqrtf(before[k])) > 0.006f)
            return 0;
    return 1;
}

static void take(float g[3])
{
    for (int k = 0; k < 3; k++)
        g[k] = gain(k);
}

void test_io_volume(void)
{
    struct settings s = fresh();
    float g[3];

    /* as the pedal comes: every gain 1, MASTER on L and R, the original's */
    io_volume_apply(&s);
    io_volume_knob(&s, 0.5f);
    CHECK(eng.ret == 1.0f, "the return not at 1");
    CHECK(eng.out[0] == 1.0f && eng.out[1] == 1.0f && eng.out[2] == 1.0f, "outputs not at 1");
    CHECK(eng.knob == 3u && eng.master == 0.5f, "MASTER not on L and R (%u, %f)", eng.knob, (double)eng.master);

    /* the volumes' curve: 50 = a quarter of the gain (-12 dB) */
    s.io_vol[JACK_RETURN] = 50;
    s.io_vol[JACK_SEND] = 0;
    io_volume_apply(&s);
    CHECK(fabsf(eng.ret - 0.25f) < 1e-6f && eng.out[2] == 0.0f, "curve (%f, %f)", (double)eng.ret,
          (double)eng.out[2]);
    s.io_vol[JACK_RETURN] = 100;
    s.io_vol[JACK_SEND] = 100;
    io_volume_apply(&s);

    /* L + R -> L alone, knob at 0.5: R leaves the knob at the level it had (50), L stays at the knob's */
    take(g);
    CHECK(io_volume_target(&s, MASTER_L) == 1, "change refused");
    CHECK(s.io_vol[JACK_OUT_R] == 50 && s.io_vol[JACK_SEND] == 100, "R %d, send %d", s.io_vol[JACK_OUT_R],
          s.io_vol[JACK_SEND]);
    CHECK(eng.knob == 1u && !io_volume_held(&s, 0), "L alone, not held");
    CHECK(steady(g), "a level jumped going to L alone");
    CHECK(io_volume_level(&s, JACK_OUT_L) == 50, "L shows the knob (%d)", io_volume_level(&s, JACK_OUT_L));
    CHECK(io_volume_target(&s, MASTER_L) == 0, "the same again changed something");

    /* the knob turns L only now */
    io_volume_knob(&s, 0.3f);
    CHECK(fabsf(gain(0) - 0.09f) < 1e-6f && fabsf(gain(1) - 0.25f) < 1e-6f && gain(2) == 1.0f, "L alone gains");

    /* L -> FX send alone: L keeps 0.3 (volume 30), the send was at 1: the knob is held there until turned up */
    take(g);
    eng.jacks_calls = eng.master_calls = 0;
    io_volume_target(&s, MASTER_SEND);
    /* the volumes, the mask and the held level reach the engine in one update (the interrupt takes it whole) */
    CHECK(eng.jacks_calls == 1 && eng.master_calls == 0 && eng.knob == 4u && eng.master == 1.0f,
          "a change of target in one update (%d jacks, %d master, knob %u, master %f)", eng.jacks_calls,
          eng.master_calls, eng.knob, (double)eng.master);
    int at = -1;
    CHECK(s.io_vol[JACK_OUT_L] == 30, "L leaves at %d", s.io_vol[JACK_OUT_L]);
    CHECK(io_volume_held(&s, &at) && at == 100, "held at %d", at);
    CHECK(steady(g), "a level jumped going to the send alone");
    io_volume_knob(&s, 0.6f);                   /* turned towards it: still held */
    CHECK(io_volume_held(&s, 0) && gain(2) == 1.0f, "took over before reaching the level");
    io_volume_knob(&s, 0.985f);                 /* within 2 %: it takes over */
    CHECK(!io_volume_held(&s, 0) && fabsf(eng.master - 0.985f) < 1e-6f, "did not take over");

    /* a hold below the knob takes over when the knob crosses it going down */
    io_volume_knob(&s, 1.0f);
    take(g);
    io_volume_target(&s, MASTER_R);         /* R was at 50 on the screen, the knob at 1: held at 0.5 */
    CHECK(io_volume_held(&s, &at) && at == 50 && steady(g), "R alone: held at %d", at);
    io_volume_knob(&s, 0.9f);
    CHECK(io_volume_held(&s, 0), "took over too early");
    io_volume_knob(&s, 0.4f);                   /* past the level in one move: it takes over */
    CHECK(!io_volume_held(&s, 0) && eng.master == 0.4f, "did not take over past the level");

    /* R alone -> L + R: L (30) and R (the knob's 0.4) keep their levels, the knob held at the louder */
    take(g);
    io_volume_target(&s, MASTER_LR);
    CHECK(eng.knob == 3u, "back on L and R");
    CHECK(s.io_vol[JACK_OUT_L] == 75 && s.io_vol[JACK_OUT_R] == 100, "L %d R %d", s.io_vol[JACK_OUT_L],
          s.io_vol[JACK_OUT_R]);
    CHECK(steady(g), "a level jumped going back to L + R");
    CHECK(s.io_vol[JACK_SEND] == 100, "the send leaves the knob at %d", s.io_vol[JACK_SEND]);

    /* L + R (L 75, R 100, knob 0.4) -> L = R: one level for both, held at the quieter (0.3); the volumes kept */
    io_volume_knob(&s, 0.4f);
    float lr[3];
    take(lr);
    CHECK(io_volume_target(&s, MASTER_LR_SAME) == 1, "L = R refused");
    CHECK(eng.knob == 3u && eng.out[0] == 1.0f && eng.out[1] == 1.0f, "L = R: the knob's level only");
    CHECK(io_volume_held(&s, &at) && at == 30, "L = R held at %d", at);
    CHECK(fabsf(sqrtf(gain(0)) - 0.3f) < 0.006f && fabsf(sqrtf(gain(1)) - 0.3f) < 0.006f, "L = R levels");
    CHECK(gain(1) <= lr[1] + 1e-6f && gain(0) <= lr[0] + 1e-6f, "an output got louder going to L = R");
    CHECK(s.io_vol[JACK_OUT_L] == 75 && s.io_vol[JACK_OUT_R] == 100, "L = R lost the volumes");
    CHECK(io_volume_knob_only(&s, JACK_OUT_L) && io_volume_knob_only(&s, JACK_OUT_R) &&
          !io_volume_knob_only(&s, JACK_SEND), "L = R: L and R are the knob's only");
    io_volume_knob(&s, 0.3f);
    CHECK(!io_volume_held(&s, 0), "L = R did not take over");
    io_volume_knob(&s, 0.6f);
    CHECK(io_volume_level(&s, JACK_OUT_L) == 60 && io_volume_level(&s, JACK_OUT_R) == 60, "L = R shows the knob");
    CHECK(fabsf(gain(0) - 0.36f) < 1e-6f && fabsf(gain(1) - 0.36f) < 1e-6f, "L = R gains");

    /* L = R -> L + R: the volumes come back, the louder (R) at the knob's level, L at 75 % of it */
    take(g);
    io_volume_target(&s, MASTER_LR);
    CHECK(s.io_vol[JACK_OUT_L] == 75 && s.io_vol[JACK_OUT_R] == 100, "L + R volumes back: L %d R %d",
          s.io_vol[JACK_OUT_L], s.io_vol[JACK_OUT_R]);
    CHECK(!io_volume_held(&s, 0) && fabsf(sqrtf(gain(1)) - 0.6f) < 0.006f && fabsf(sqrtf(gain(0)) - 0.45f) < 0.006f,
          "L + R from L = R levels");

    /* L = R -> L alone: R leaves at the knob's level */
    io_volume_target(&s, MASTER_LR_SAME);
    io_volume_knob(&s, 0.45f);                  /* held at L's 0.45: within 2 %, taken over */
    take(g);
    io_volume_target(&s, MASTER_L);
    CHECK(s.io_vol[JACK_OUT_R] == 45 && steady(g), "R leaves L = R at %d", s.io_vol[JACK_OUT_R]);

    /* out of range */
    CHECK(io_volume_target(&s, SETTINGS_MASTER_OUTS) == 0 && io_volume_target(&s, -1) == 0, "bad target taken");
}
