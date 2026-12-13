/* waveod's modulators (engine/modulators.c, model/modulation.c, docs/modulators.md): the shapes and their timing,
   the sequencer, the envelope, the preset chunk, and the routes from the control table moving the chain's knobs. */
#include "engine/modulators.h"
#include "fw/wv_preset.h"
#include "model/control.h"
#include "model/modulation.h"
#include "test.h"
#include <math.h>
#include <string.h>

/* the value after `samples` samples (in blocks of 64), from a reset */
static float after(struct preset_mod *m, int samples, const float *in, uint32_t beat_ms)
{
    struct mod_state s = { 0 };
    mod_reset(&s, m);
    float v = mod_step(&s, m, in, 64, beat_ms);
    for (int done = 64; done <= samples; done += 64)
        v = mod_step(&s, m, in, 64, beat_ms);
    return v;
}

static void test_shapes(void)
{
    struct preset_mod m;
    preset_mod_default(&m, MOD_LFO);                    /* 1 Hz sine */
    CHECK(after(&m, 0, 0, 500) < 1e-6f, "sine starts at its bottom (%g)", after(&m, 0, 0, 500));
    float mid = after(&m, 22050, 0, 500), quarter = after(&m, 11025, 0, 500);
    CHECK(fabsf(mid - 1.0f) < 1e-3f && fabsf(quarter - 0.5f) < 0.01f, "1 Hz sine: top at 0.5 s (%g), half at 0.25 s (%g)",
          mid, quarter);
    m.phase = 50;
    CHECK(fabsf(after(&m, 0, 0, 500) - 1.0f) < 1e-4f, "phase 50%%: starts at the top");
    m.phase = 0;
    m.sync = 5;                                         /* 1/4: a beat */
    float synced = after(&m, 11025, 0, 500);            /* 500 ms per beat: the top at 250 ms */
    CHECK(fabsf(synced - 1.0f) < 1e-3f, "synced to 1/4 at 120 BPM: top at 250 ms (%g)", synced);
    m.sync = 0;
    m.shape = MS_SQUARE;
    CHECK(after(&m, 10000, 0, 500) == 1.0f && after(&m, 30000, 0, 500) == 0.0f, "square: 1 then 0");
    m.shape = MS_TRIANGLE;
    CHECK(fabsf(after(&m, 11025, 0, 500) - 0.5f) < 0.01f, "triangle: half way up at a quarter");
    m.shape = MS_SAW_DOWN;
    CHECK(fabsf(after(&m, 11025, 0, 500) - 0.75f) < 0.01f, "saw down: 0.75 at a quarter");
    m.shape = MS_RANDOM;
    m.rate = 20.0f;
    int in_range = 1, changes = 0;
    struct mod_state s = { 0 };
    mod_reset(&s, &m);
    float last = -1.0f;
    for (int b = 0; b < 2000; b++) {
        float v = mod_step(&s, &m, 0, 64, 500);
        in_range &= v >= 0.0f && v <= 1.0f;
        changes += v != last;
        last = v;
    }
    CHECK(in_range && changes > 50 && changes < 70, "random 20 Hz: in range, a new value per cycle (%d in 2.9 s)",
          changes);

    preset_mod_default(&m, MOD_SEQ);
    m.steps = 4;
    m.rate = 10.0f;                                     /* a step per 4410 samples */
    m.step[0] = 0, m.step[1] = 25, m.step[2] = 50, m.step[3] = 100;
    CHECK(after(&m, 100, 0, 500) == 0.0f && fabsf(after(&m, 6000, 0, 500) - 0.25f) < 1e-6f &&
          fabsf(after(&m, 15000, 0, 500) - 1.0f) < 1e-6f && after(&m, 18000, 0, 500) == 0.0f,
          "sequencer: 4 steps at 10 Hz, then again");
    m.glide = 50;
    float g = after(&m, 4410 + 1100, 0, 500);           /* a quarter into step 2, half way through its glide */
    CHECK(g > 0.08f && g < 0.17f, "sequencer glide: sliding into the step (%g)", g);

    preset_mod_default(&m, MOD_ENV);                    /* 10 / 200 ms */
    static float loud[128], quiet[128];
    for (int i = 0; i < 128; i++)
        loud[i] = (i & 2) ? 0.1f : -0.1f;               /* -20 dB */
    struct mod_state e = { 0 };
    mod_reset(&e, &m);
    float v = 0.0f;
    for (int b = 0; b < 100; b++)
        v = mod_step(&e, &m, loud, 64, 500);
    CHECK(fabsf(v - 40.0f / 60.0f) < 0.01f, "envelope: -20 dB in = %g (want %g)", v, 40.0 / 60.0);
    for (int b = 0; b < 700; b++)
        v = mod_step(&e, &m, quiet, 64, 500);
    CHECK(v < 0.01f, "envelope: silence brings it down (%g)", v);
}

/* an ADSR run for `ms` in blocks of 64 (the value at the end) */
static float run_ms(struct mod_state *s, const struct preset_mod *m, float ms)
{
    float v = s->value;
    for (int n = (int)(ms * 44.1f / 64.0f + 0.5f); n > 0; n--)
        v = mod_step(s, m, 0, 64, 500);
    return v;
}

/* a reset with no trigger counted yet (mod_reset keeps the counts, as mods_run hands them over) */
static void fresh(struct mod_state *s, const struct preset_mod *m)
{
    s->edges = s->taps = 0;
    mod_reset(s, m);
}

static void test_adsr(void)
{
    struct preset_mod m;
    struct mod_state s = { 0 };
    preset_mod_default(&m, MOD_ADSR);                   /* 50 / 250 / 60 % / 400 ms, HOLD, straight */
    m.attack = 100;
    fresh(&s, &m);
    CHECK(run_ms(&s, &m, 200) == 0.0f && s.stage == MST_IDLE, "ADSR: at rest until triggered");
    s.edges++;                                          /* key down */
    float a = run_ms(&s, &m, 50), top = run_ms(&s, &m, 50 + 1.5f);
    float d = run_ms(&s, &m, 125), sus = run_ms(&s, &m, 1000);
    CHECK(fabsf(a - 0.5f) < 0.02f && top > 0.98f && fabsf(d - 0.8f) < 0.02f && fabsf(sus - 0.6f) < 1e-6f,
          "ADSR held: half way up at 50 ms (%g), the top at 100 ms (%g), half way down the decay (%g), sustain %g", a,
          top, d, sus);
    s.edges++;                                          /* key up */
    float r = run_ms(&s, &m, 200), end = run_ms(&s, &m, 202);
    CHECK(fabsf(r - 0.3f) < 0.02f && end == 0.0f && s.stage == MST_IDLE, "ADSR release: half at 200 ms (%g), then 0",
          r);

    m.curve[0] = 100;                                   /* fast start */
    fresh(&s, &m);
    s.edges++;
    float fast = run_ms(&s, &m, 50);
    m.curve[0] = -100;
    fresh(&s, &m);
    s.edges++;
    float slow = run_ms(&s, &m, 50);
    CHECK(fabsf(fast - 0.924f) < 0.02f && fabsf(slow - 0.076f) < 0.02f,
          "ADSR curves at half the attack: +100 -> %g, -100 -> %g", fast, slow);
    m.curve[0] = 0;

    fresh(&s, &m);                                  /* a release in the attack, then again: no jump */
    s.edges++;
    run_ms(&s, &m, 60);
    s.edges++;
    float before = run_ms(&s, &m, 100);
    s.edges++;
    float after1 = mod_step(&s, &m, 0, 64, 500);
    CHECK(before > 0.3f && after1 >= before && after1 - before < 0.02f,
          "ADSR triggered again in the release: from where it is (%g -> %g)", before, after1);
    m.retrig = 1;
    s.edges += 2;
    float zero = mod_step(&s, &m, 0, 64, 500);
    CHECK(zero < 0.02f, "ADSR retrigger from 0: starts again at the bottom (%g)", zero);
    m.retrig = 0;

    fresh(&s, &m);                                  /* a tap plays it through */
    m.hold = 100;
    s.taps++;
    float held = run_ms(&s, &m, 100 + 250 + 50), gone = run_ms(&s, &m, 50 + 400 + 5);
    CHECK(fabsf(held - 0.6f) < 1e-6f && gone == 0.0f, "ADSR tap: A, D, held 100 ms (%g), released to 0 (%g)", held,
          gone);
    m.trig = MT_SHOT;
    fresh(&s, &m);
    s.edges++;
    run_ms(&s, &m, 30);
    s.edges++;                                          /* let go early: plays on */
    held = run_ms(&s, &m, 100 + 250 + 20);
    CHECK(fabsf(held - 0.6f) < 1e-6f && run_ms(&s, &m, 600) == 0.0f, "ADSR SHOT: a press plays it whole");

    m.trig = MT_LATCH;
    fresh(&s, &m);
    s.edges += 2;                                       /* press and release inside one block */
    float on = run_ms(&s, &m, 1000);
    s.edges += 2;
    float off = run_ms(&s, &m, 500);
    CHECK(fabsf(on - 0.6f) < 1e-6f && off == 0.0f, "ADSR LATCH: a press opens it (%g), the next closes it (%g)", on,
          off);
    m.trig = MT_HOLD;
    fresh(&s, &m);
    s.edges += 2;
    CHECK(run_ms(&s, &m, 10) < 0.01f, "ADSR HOLD: a press and release in one block, both seen (back to rest)");

    m.attack = 0;                                       /* stages shorter than a block */
    m.decay = 0;
    fresh(&s, &m);
    s.edges++;
    CHECK(fabsf(mod_step(&s, &m, 0, 64, 500) - 0.6f) < 1e-6f, "ADSR 0 ms attack and decay: at the sustain in a block");
    fresh(&s, &m);
    s.edges++;                                          /* not played yet when the preset loads */
    mod_reset(&s, &m);
    CHECK(s.stage == MST_IDLE && mod_step(&s, &m, 0, 64, 500) == 0.0f, "ADSR reset: triggers from before start nothing");
}

static void test_chunk(void)
{
    static struct preset p, q;
    static uint8_t buf[WVP_MAX];
    preset_clear(&p, "MODS");
    int n0 = wvp_encode(&p, buf, sizeof buf);
    preset_mod_default(&p.mods.m[1], MOD_SEQ);
    p.mods.m[1].steps = 5;
    p.mods.m[1].step[3] = 77;
    p.mods.m[1].glide = 30;
    preset_mod_default(&p.mods.m[3], MOD_LFO);
    p.mods.m[3].shape = MS_SMOOTH;
    p.mods.m[3].sync = 8;
    p.mods.m[3].rate = 3.5f;
    p.mods.m[3].phase = 25;
    int n = wvp_encode(&p, buf, sizeof buf);
    int ok = n > n0 && wvp_decode(buf, (unsigned)n, &q) == 0 && memcmp(&p.mods, &q.mods, sizeof p.mods) == 0;
    CHECK(ok, "modulators kept through waveod's format (%d bytes more)", n - n0);
    CHECK(q.mods.m[0].type == MOD_OFF && q.mods.m[2].type == MOD_OFF, "the unused ones stay off");

    struct preset_mod *a = &p.mods.m[0];
    preset_mod_default(a, MOD_ADSR);
    a->attack = 1234, a->decay = 9999, a->hold = 77, a->release = 4321, a->sustain = 33;
    a->trig = MT_LATCH, a->retrig = 1, a->curve[0] = -100, a->curve[1] = 42, a->curve[2] = 100;
    struct control t = { .key = CK_B, .modes = CM_ALL, .when = CW_MOMENT, .action = CA_MOD, .slot = -1, .arg = 0 };
    preset_control_add(&p.controls, &t);
    n = wvp_encode(&p, buf, sizeof buf);
    ok = n > 0 && wvp_decode(buf, (unsigned)n, &q) == 0 && memcmp(&p.mods, &q.mods, sizeof p.mods) == 0;
    int found = 0;
    for (int i = 0; i < q.controls.count; i++)
        found |= q.controls.c[i].action == CA_MOD && q.controls.c[i].key == CK_B && q.controls.c[i].arg == 0 &&
                 q.controls.c[i].when == CW_MOMENT;
    CHECK(ok && found, "an ADSR and its trigger link kept through waveod's format");

    /* what a build from before the ADSR reads: the entry skipped by type, the link by action (as they test) */
    for (int at = 4; at + 3 <= n;) {
        unsigned len = (unsigned)buf[at + 1] | (unsigned)buf[at + 2] << 8;
        if (buf[at] == 12)                              /* T_MODS */
            for (unsigned e = 0; e + 32 <= len; e += 32)
                if (buf[at + 3 + e] == 0)
                    CHECK(buf[at + 3 + e + 1] == MOD_ADSR && MOD_ADSR == 4, "the ADSR entry has type 4 (old: skipped)");
        at += 3 + (int)len;
    }
    CHECK(CA_MOD == 7, "the trigger link's action is 7 (old builds drop action >= 7)");

    preset_controls_forget(&p, 0, 0);                   /* block slot 0 removed: the trigger stays */
    found = 0;
    for (int i = 0; i < p.controls.count; i++)
        found |= p.controls.c[i].action == CA_MOD;
    CHECK(found, "a trigger link is not a block's: removing slot 0 keeps it");
}

/* a modulator linked to a parameter of preset 01A moves the chain's knob */
static void test_routes(void)
{
    static struct rig r;
    rig_init(&r, RIG_AVOID_NONE);
    int slot = -1, k = -1;
    struct rig_param p;
    for (int s = 0; s < PRESET_SLOTS && slot < 0; s++)          /* a parameter with a wide range */
        for (int i = 0; i < rig_param_count(&r, s) && slot < 0; i++)
            if (rig_param(&r, s, i, &p) == 0 && (p.def.max - p.def.min) / p.def.step >= 50)
                slot = s, k = i;
    if (slot < 0) {
        CHECK(0, "a wide parameter in 01A");
        return;
    }
    rig_param(&r, slot, k, &p);
    int at = control_add_param(&r, CK_MOD1 + 2, CM_ALL, CW_PRESS, slot, k);
    struct mod_route routes[MOD_ROUTES];
    CHECK(at >= 0 && modulation_routes(&r, routes, MOD_ROUTES) == 0, "a link to an off modulator: no route");
    preset_mod_default(&r.preset.mods.m[2], MOD_LFO);
    int n = modulation_routes(&r, routes, MOD_ROUTES);
    CHECK(n == 1 && routes[0].mod == 2 && routes[0].slot == slot && routes[0].knob == p.def.idx &&
          routes[0].off == p.def.min && routes[0].on == p.def.max && routes[0].step == 0.0f,
          "MOD 3 -> %s: one route over the whole range, continuous", p.def.name);

    struct preset_mods mods = r.preset.mods;
    mods.m[2].phase = 50;                                /* starts at the top */
    mods_set(&mods, routes, n);
    mods_restart();
    float in[128] = { 0 };
    mods_run(&r.chain, in, 64, 500);
    float top = r.chain.slot[slot].knobs[p.def.idx];
    mods_run(0, in, 64, 500);                            /* not playing: nothing written */
    r.chain.slot[slot].knobs[p.def.idx] = -1234.0f;
    mods_run(0, in, 64, 500);
    CHECK(fabsf(top - p.def.max) < 1e-3f * (p.def.max - p.def.min) && r.chain.slot[slot].knobs[p.def.idx] == -1234.0f,
          "the knob at the top of its range (%g, max %g); nothing written while the chain does not play", top,
          p.def.max);
    CHECK(fabsf(mods_value(2) - 1.0f) < 1e-3f, "the screens read MOD 3 at %g", mods_value(2));
    {   /* MOD 1 as an ADSR on footswitch A (momentary) and B (press): the key path into the knob */
        static struct preset_controls saved_c;
        static struct preset_mods saved_m;
        saved_c = r.preset.controls;
        saved_m = r.preset.mods;
        struct rig *tp = &r;
#define t (*tp)
        t.preset.mods.m[2].type = MOD_OFF;              /* MOD 3's link above moves the same knob */
        preset_mod_default(&t.preset.mods.m[0], MOD_ADSR);
        t.preset.mods.m[0].attack = 0, t.preset.mods.m[0].decay = 0, t.preset.mods.m[0].sustain = 100;
        t.preset.mods.m[0].release = 100;
        t.preset.mods.m[0].hold = 50;                   /* a tap stays at the top a while */
        struct control ka = { .key = CK_A, .modes = CM_ALL, .when = CW_MOMENT, .action = CA_MOD, .slot = -1 };
        struct control kb = { .key = CK_B, .modes = CM_ALL, .when = CW_PRESS, .action = CA_MOD, .slot = -1 };
        preset_control_add(&t.preset.controls, &ka);
        preset_control_add(&t.preset.controls, &kb);
        control_add_param(&t, CK_MOD1, CM_ALL, CW_PRESS, slot, k);
        CHECK(control_gates(&t, CK_A, CM_PRESET) && control_gates(&t, CK_A, CM_SCENE) &&
              !control_gates(&t, CK_B, CM_PRESET) && !control_gates(&t, CK_C, CM_PRESET),
              "A (momentary trigger) holds a gate: no long press; B (a press trigger) and C keep theirs");
        {
            struct control ga = { .key = CK_A, .modes = CM_PRESET, .when = CW_HOLD, .action = CA_FN, .slot = -1 };
            struct control gb = ga;
            gb.key = CK_B;
            CHECK(!control_acts(&t, &ga, CM_PRESET, 0) && control_acts(&t, &gb, CM_PRESET, 0) &&
                  control_acts(&t, &ga, CM_PRESET, 1),
                  "a long press link of A does not act while A holds a gate (the screens show it off); B's does");
        }
        modulation_update(&t, 1);
        mods_run(&t.chain, in, 64, 500);
        uint8_t was_dirty = t.dirty;
        t.dirty = 0;
        float rest = t.chain.slot[slot].knobs[p.def.idx];
        int n_down = control_moment(&t, CK_A, CM_PRESET, 1, 0, 0);
        mods_run(&t.chain, in, 64, 500);
        float up = t.chain.slot[slot].knobs[p.def.idx];
        CHECK(n_down == 1 && fabsf(rest - p.def.min) < 1e-6f && fabsf(up - p.def.max) < 1e-6f && mods_active(0),
              "footswitch A down: MOD 1 opens, the knob from %g to %g", rest, up);
        control_moment(&t, CK_A, CM_STOMP, 0, 0, 0);    /* let go in another mode (no link there): still closes */
        for (int b = 0; b < 80; b++)
            mods_run(&t.chain, in, 64, 500);
        CHECK(fabsf(t.chain.slot[slot].knobs[p.def.idx] - p.def.min) < 1e-6f && !mods_active(0),
              "footswitch A up: released back to %g", t.chain.slot[slot].knobs[p.def.idx]);
        control_press(&t, CK_B, CM_PRESET, 0, 0, 0);    /* a press link: a tap, plays through */
        mods_run(&t.chain, in, 64, 500);
        float tap = mods_value(0);
        for (int b = 0; b < 110; b++)                   /* 50 ms held + 100 ms release */
            mods_run(&t.chain, in, 64, 500);
        CHECK(tap == 1.0f && mods_value(0) == 0.0f, "footswitch B press: a tap up to %g and back down", tap);
        {   /* a long press trigger (the destination screen leaves one on a Hold link): a tap, no gate */
            struct control kc = { .key = CK_C, .modes = CM_ALL, .when = CW_HOLD, .action = CA_MOD, .slot = -1 };
            preset_control_add(&t.preset.controls, &kc);
            int gates = control_gates(&t, CK_C, CM_PRESET), down = control_moment(&t, CK_C, CM_PRESET, 1, 0, 0);
            int held = control_press(&t, CK_C, CM_PRESET, 1, 0, 0);
            mods_run(&t.chain, in, 64, 500);
            float top = mods_value(0);
            control_moment(&t, CK_C, CM_PRESET, 0, 0, 0);
            for (int b = 0; b < 110; b++)
                mods_run(&t.chain, in, 64, 500);
            CHECK(!gates && down == 0 && held == 1 && top == 1.0f && mods_value(0) == 0.0f,
                  "footswitch C held (a long press trigger): a tap up to %g and back down, no gate (%d %d %d)", top,
                  gates, down, held);
            preset_control_remove(&t.preset.controls, t.preset.controls.count - 1);
        }
        t.preset.controls.c[t.preset.controls.count - 3].key = (uint8_t)(CK_MIDI + 20);    /* A's link -> CC 20 */
        control_midi(&t, 20, 100, 0, 0);
        mods_run(&t.chain, in, 64, 500);
        float cc_on = mods_value(0);
        control_midi(&t, 20, 101, 0, 0);
        control_midi(&t, 20, 10, 0, 0);
        for (int b = 0; b < 80; b++)
            mods_run(&t.chain, in, 64, 500);
        CHECK(cc_on == 1.0f && mods_value(0) == 0.0f, "MIDI CC 20: open from 64 up, closed below");
        CHECK(!t.dirty, "triggering an ADSR (moment, press, MIDI) leaves the preset unedited");
        t.dirty = was_dirty;
        t.preset.mods.m[0].type = MOD_LFO;
        t.preset.controls.c[t.preset.controls.count - 3].key = CK_A;
        CHECK(!control_gates(&t, CK_A, CM_PRESET), "a trigger on a modulator that is not an ADSR keeps the long press");
        CHECK(control_moment(&t, CK_B, CM_PRESET, 1, 0, 0) == 0 && control_press(&t, CK_B, CM_PRESET, 0, 0, 0) == 0,
              "a trigger link to a modulator that is not an ADSR does nothing");
#undef t
        r.preset.controls = saved_c;
        r.preset.mods = saved_m;
        mods_set(&mods, routes, 0);
        mods_restart();
    }

    routes[0].step = 10.0f * p.def.step;                 /* stepped: a value on the grid */
    routes[0].curve = CC_SLOW;
    mods_set(&mods, routes, n);
    mods_run(&r.chain, in, 64, 500);
    float v = r.chain.slot[slot].knobs[p.def.idx], grid = (v - p.def.min) / routes[0].step;
    CHECK(fabsf(grid - floorf(grid + 0.5f)) < 1e-3f, "a stepped route lands on its steps (%g)", v);
    mods_set(&mods, routes, 0);
}

/* the Studio's live edits (0x1F00002A): wvp_live reads a table and modulators, rig_set_controls plays them unstored */
static void test_live(void)
{
    static struct rig r;
    static struct preset p, stored;
    static struct preset_controls c;
    static struct preset_mods m;
    static uint8_t buf[WVP_MAX];
    rig_init(&r, RIG_AVOID_NONE);
    int slot = -1, k = -1;
    struct rig_param prm;
    for (int s = 0; s < PRESET_SLOTS && slot < 0; s++)
        for (int i = 0; i < rig_param_count(&r, s) && slot < 0; i++)
            if (rig_param(&r, s, i, &prm) == 0 && prm.def.max > prm.def.min)
                slot = s, k = i;
    if (slot < 0) {
        CHECK(0, "a parameter in the first preset");
        return;
    }

    /* what the Studio sends: the preset that plays with MOD 1 an LFO on that parameter, footswitch A's mode changed */
    preset_mod_default(&r.preset.mods.m[3], MOD_SEQ);           /* on in the pedal now, left out of the push */
    p = r.preset;
    memset(&p.mods, 0, sizeof p.mods);
    preset_mod_default(&p.mods.m[0], MOD_LFO);
    p.mods.m[0].rate = 2.5f;
    static struct preset_controls before;                    /* control_add_param works on the rig's table */
    before = r.preset.controls;
    CHECK(control_add_param(&r, CK_MOD1, CM_ALL, CW_PRESS, slot, k) >= 0, "a link MOD 1 -> slot %d", slot);
    p.controls = r.preset.controls;
    r.preset.controls = before;
    p.controls.keymode[CK_A] ^= 1;
    int n = wvp_encode(&p, buf, sizeof buf);
    CHECK(n > 0 && wvp_live(buf, (unsigned)n, &c, &m) == 0 && c.count == p.controls.count &&
          memcmp(c.c, p.controls.c, (size_t)c.count * sizeof c.c[0]) == 0 && memcmp(&m, &p.mods, sizeof m) == 0 &&
          m.m[3].type == MOD_OFF, "wvp_live: the table and the modulators (MOD 4 left out = off)");

    r.dirty = 0;
    r.alt_keys = 0x3F;
    memset(r.midi_sent, 7, sizeof r.midi_sent);
    uint32_t gen = r.gen;
    rig_set_controls(&r, &c, &m);
    struct mod_route routes[MOD_ROUTES];
    CHECK(r.dirty && r.gen != gen && r.preset.mods.m[3].type == MOD_OFF && r.preset.mods.m[0].rate == 2.5f &&
          modulation_routes(&r, routes, MOD_ROUTES) == 1 && routes[0].mod == 0 && routes[0].slot == slot,
          "rig_set_controls: modified, told, MOD 4 off, MOD 1 routed to slot %d", slot);
    CHECK(r.alt_keys == (0x3F & ~(1u << CK_A)) && r.midi_sent[0] == 0,
          "footswitch A (mode changed) starts on its first function, the others keep theirs; MIDI values forgotten");
    presets_load(&r.src, r.index, &stored);
    CHECK(stored.mods.m[0].type == MOD_OFF || stored.mods.m[0].rate != 2.5f, "nothing stored");

    /* a push with modulators only: no table, refused (never the original's fields converted) */
    static const uint8_t mods_only[] = { 'W', 'P', 1, 0, 12, 0, 0 };
    c.count = 99;
    CHECK(wvp_live(mods_only, sizeof mods_only, &c, &m) == -1 && c.count == 99, "no control table: refused");
    CHECK(wvp_live(buf, 3, &c, &m) == -1, "not waveod's format: refused");
    mods_set(&m, routes, 0);
}

/* ---------------------------------------------------------------- picks */

/* `ms` of a tone at `db` (a block's peak), in blocks of 64; db <= -120: silence. The value at the end. */
static float play_ms(struct mod_state *s, const struct preset_mod *m, float db, float ms)
{
    static float buf[128];
    float a = db <= -120.0f ? 0.0f : powf(10.0f, db / 20.0f);
    for (int i = 0; i < 128; i++)
        buf[i] = (i & 2) ? a : -a;
    float v = s->value;
    for (int n = (int)(ms * 44.1f / 64.0f + 0.5f); n > 0; n--)
        v = mod_step(s, m, buf, 64, 500);
    return v;
}

static void test_picks(void)
{
    struct preset_mod m;
    struct mod_state s = { 0 };
    preset_mod_default(&m, MOD_PICK);                   /* soft -30, hard -10 dB (picks from -42), slide 10 ms */
    CHECK(m.soft == -30 && m.hard == -10 && m.slide == 10 && PICK_FLOOR_DB == 12, "PICK defaults");
    fresh(&s, &m);
    CHECK(play_ms(&s, &m, -200, 100) == 0.0f, "PICK: 0 before the first pick");
    float early = play_ms(&s, &m, -20, 3), v = play_ms(&s, &m, -20, 20);
    CHECK(early > 0.05f && early < 0.45f && fabsf(v - 0.5f) < 1e-4f && fabsf(s.pick_db + 20.0f) < 0.05f,
          "PICK: a pick at -20 dB slides to 0.5 in 10 ms (%g after 3 ms, %g after 23 ms, heard %g dB)", early, v,
          s.pick_db);
    v = play_ms(&s, &m, -28, 400);                      /* the note dies down: no new pick */
    CHECK(fabsf(v - 0.5f) < 1e-4f, "PICK: the value stays while the note dies down (%g)", v);
    v = play_ms(&s, &m, -200, 200);
    CHECK(fabsf(v - 0.5f) < 1e-4f, "PICK: and in the silence after it (%g)", v);
    v = play_ms(&s, &m, -12, 30);
    CHECK(fabsf(v - 0.9f) < 1e-3f, "PICK: a harder pick at -12 dB = %g (want 0.9)", v);
    play_ms(&s, &m, -200, 200);
    v = play_ms(&s, &m, -45, 30);
    CHECK(fabsf(v - 0.9f) < 1e-3f, "PICK: a pick 15 dB under the softest (-45 dB) changes nothing (%g)", v);
    play_ms(&s, &m, -200, 200);
    v = play_ms(&s, &m, -35, 30);
    CHECK(v == 0.0f, "PICK: a pick 5 dB under the softest: 0 (%g)", v);
    m.soft = -20;                                       /* the floor follows the softest: -32 dB now */
    play_ms(&s, &m, -200, 200);
    play_ms(&s, &m, -3, 30);
    play_ms(&s, &m, -200, 200);
    v = play_ms(&s, &m, -35, 30);
    CHECK(v == 1.0f, "PICK: the floor follows Softest (-35 dB ignored with Softest -20) (%g)", v);
    m.soft = -30;
    play_ms(&s, &m, -200, 200);
    v = play_ms(&s, &m, -3, 30);
    CHECK(v == 1.0f, "PICK: over the hardest: 1 (%g)", v);

    /* a pick on a note that still rings: 6 dB over what it has come down to */
    play_ms(&s, &m, -200, 200);
    play_ms(&s, &m, -20, 30);
    play_ms(&s, &m, -26, 300);
    v = play_ms(&s, &m, -14, 30);
    CHECK(fabsf(v - 0.8f) < 1e-3f, "PICK: picked again while the note rings (%g, want 0.8)", v);
    play_ms(&s, &m, -14, 300);                          /* a steady tone is one pick */
    v = play_ms(&s, &m, -16, 300);
    CHECK(fabsf(v - 0.8f) < 1e-3f, "PICK: a steady tone that drops 2 dB is no new pick (%g)", v);
    m.slide = 0;
    play_ms(&s, &m, -200, 200);
    v = play_ms(&s, &m, -25, 1.5f);
    CHECK(fabsf(v - 0.25f) < 1e-3f, "PICK: slide 0 jumps in the pick's block (%g)", v);

    /* an ADSR in PICK mode: each pick a one shot */
    preset_mod_default(&m, MOD_ADSR);                   /* 50 / 250 / 60 % / 400 ms */
    m.trig = MT_PICK;
    m.thresh = -40;
    m.hold = 100;
    fresh(&s, &m);
    play_ms(&s, &m, -50, 200);
    CHECK(s.stage == MST_IDLE, "ADSR, PICK mode: playing under the pick level starts nothing");
    play_ms(&s, &m, -200, 100);
    v = play_ms(&s, &m, -20, 25);
    CHECK(s.stage == MST_ATTACK && v > 0.4f && v < 0.6f, "ADSR, PICK mode: a pick starts the attack (%g at 25 ms)", v);
    play_ms(&s, &m, -20, 25 + 250 + 100 + 400 + 30);
    CHECK(s.stage == MST_IDLE, "ADSR, PICK mode: plays through as a one shot while the note still rings");
    play_ms(&s, &m, -200, 100);
    play_ms(&s, &m, -20, 200);
    v = play_ms(&s, &m, -8, 10);                        /* picked again in the decay: a new attack */
    CHECK(s.stage == MST_ATTACK, "ADSR, PICK mode: a new pick on a ringing note attacks again (%g)", v);
    fresh(&s, &m);
    s.edges++;                                          /* a footswitch held: a one shot too */
    play_ms(&s, &m, -200, 50 + 250 + 100 + 400 + 30);
    CHECK(s.stage == MST_IDLE, "ADSR, PICK mode: a key plays it as a one shot");
    m.trig = MT_SHOT;
    fresh(&s, &m);
    play_ms(&s, &m, -6, 200);
    CHECK(s.stage == MST_IDLE, "ADSR in another mode: picks start nothing");

    /* through waveod's format */
    static struct preset p, q;
    static uint8_t buf[WVP_MAX];
    preset_clear(&p, "PICKS");
    preset_mod_default(&p.mods.m[0], MOD_PICK);
    p.mods.m[0].soft = -33, p.mods.m[0].hard = -4, p.mods.m[0].slide = 1234;
    preset_mod_default(&p.mods.m[2], MOD_ADSR);
    p.mods.m[2].trig = MT_PICK, p.mods.m[2].thresh = -27, p.mods.m[2].retrig = 1;
    int n = wvp_encode(&p, buf, sizeof buf);
    int ok = n > 0 && wvp_decode(buf, (unsigned)n, &q) == 0 && memcmp(&p.mods, &q.mods, sizeof p.mods) == 0;
    CHECK(ok, "PICK and an ADSR in PICK mode kept through waveod's format");
    CHECK(MOD_PICK == 5 && MOD_TYPES == 6 && MT_PICK == 3, "PICK is type 5, the PICK mode 3 (older builds: skipped, HOLD)");
    for (int at = 4; at + 3 <= n;) {
        unsigned len = (unsigned)buf[at + 1] | (unsigned)buf[at + 2] << 8;
        if (buf[at] == 12)
            for (unsigned e = 0; e + 32 <= len; e += 32) {
                const uint8_t *x = buf + at + 3 + e;
                if (x[0] == 2)
                    CHECK(x[21] == MT_PICK && x[25] == 1 && x[26] == 0 && (int8_t)x[27] == -27,
                          "the ADSR's PICK mode in trig, its level in the spare byte 27");
                if (x[0] == 0)
                    CHECK(x[16] == 0 && (int8_t)x[17] == -33 && (int8_t)x[18] == -4 && x[20] == 0xd2 && x[21] == 4,
                          "PICK's levels and slide where a sequence keeps its steps");
            }
        at += 3 + (int)len;
    }
}

void test_mods(void)
{
    test_shapes();
    test_adsr();
    test_chunk();
    test_picks();
}

void test_mods_rig(void)
{
    test_routes();
    test_live();
}
