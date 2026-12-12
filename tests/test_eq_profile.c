/*
 * The global EQ as the engine plays it (dsp/global_eq.c global_eq_run): held still it gives the original's bits,
 * a change glides with no step, the outputs it is on (L, R, FX send) and the fade of one coming in, the EQ off
 * resting with the signal untouched. Then the profiles (model/eq_profile.c) in waveod's store and the preset's
 * profile in its format (fw/wv_preset.c).
 */
#include "dsp/global_eq.h"
#include "fw/wv_preset.h"
#include "fw/wv_store.h"
#include "model/eq_profile.h"
#include "model/globals.h"
#include "test.h"
#include <math.h>
#include <string.h>

/* what eq_profile.c calls of the rest (globals.c, not linked here) */
static int applied;
void globals_apply(const struct globals *g)
{
    (void)g;
    applied++;
}

#define FRAMES 64

static void factory(float *p)
{
    for (int k = 0; k < EQ_PARAMS; k++)
        p[k] = eq_param_ranges[k].def;
}

/* a test signal: two sines, different on each channel */
static void signal(float *io, float *send, int blk)
{
    for (int f = 0; f < FRAMES; f++) {
        float t = (float)(blk * FRAMES + f) / 44100.0f;
        io[2 * f] = 0.5f * sinf(6.2831853f * 220.0f * t) + 0.2f * sinf(6.2831853f * 3100.0f * t);
        io[2 * f + 1] = 0.4f * sinf(6.2831853f * 330.0f * t) + 0.2f * sinf(6.2831853f * 5200.0f * t);
        if (send) {
            send[2 * f] = 0.3f * sinf(6.2831853f * 150.0f * t);
            send[2 * f + 1] = 0.0f;
        }
    }
}

/* a smooth one (200 Hz): what a step would stand out of */
static void smooth(float *io, float *send, int blk)
{
    for (int f = 0; f < FRAMES; f++) {
        float v = 0.5f * sinf(6.2831853f * 200.0f * (float)(blk * FRAMES + f) / 44100.0f);
        io[2 * f] = io[2 * f + 1] = v;
        if (send)
            send[2 * f] = v, send[2 * f + 1] = 0.0f;
    }
}

static float largest_step(const float *x, int stride, int n, float *last)
{
    float worst = 0;
    for (int i = 0; i < n; i++) {
        float d = fabsf(x[stride * i] - *last);
        worst = d > worst ? d : worst;
        *last = x[stride * i];
    }
    return worst;
}

static void test_run(void)
{
    static struct global_eq a, b;
    float p[EQ_PARAMS];
    factory(p);
    p[EQ_LOSHELF_ON] = 1, p[EQ_LOSHELF_G] = 6;
    p[EQ_B2_ON] = 1, p[EQ_B2_F] = 800, p[EQ_B2_G] = -9, p[EQ_B2_Q] = 2;
    p[EQ_HICUT_ON] = 1, p[EQ_HICUT_F] = 6000;
    p[EQ_LEVEL] = 60;

    /* held still on L + R: the original's bits. Once the glide in from nothing has ended (and the level got
       there), the original's EQ takes over from the same state, and the two go on alike. */
    global_eq_init(&a);
    global_eq_init(&b);
    static float x[2 * FRAMES], y[2 * FRAMES], s[2 * FRAMES], s0[2 * FRAMES];
    int same = 1;
    for (int blk = 0; blk < 200; blk++) {
        signal(x, s, blk);
        memcpy(y, x, sizeof y);
        memcpy(s0, s, sizeof s0);
        if (blk == 100)
            memcpy(&a, &b, sizeof a);
        global_eq_process(&a, x, FRAMES, p, 1);
        global_eq_run(&b, y, s, FRAMES, p, 1, GEQ_OUT_DEFAULT);
        if (blk >= 100)
            same &= memcmp(x, y, sizeof x) == 0;
        if (blk == 199)
            CHECK(memcmp(s, s0, sizeof s) == 0, "the FX send untouched while the EQ is on L and R only");
    }
    CHECK(same, "held still on L + R: global_eq_process's bits");

    /* a profile with another EQ: no step on the way (the original's jumps), and there in GEQ_GLIDE blocks */
    float q[EQ_PARAMS];
    factory(q);
    q[EQ_LOCUT_ON] = 1, q[EQ_LOCUT_F] = 400;
    q[EQ_B3_ON] = 1, q[EQ_B3_F] = 2500, q[EQ_B3_G] = 12;
    q[EQ_LEVEL] = 40;
    float last_a = x[2 * FRAMES - 2], last_b = y[2 * FRAMES - 2], step_a = 0, step_b = 0;
    for (int blk = 200; blk < 260; blk++) {
        signal(x, 0, blk);
        memcpy(y, x, sizeof y);
        global_eq_process(&a, x, FRAMES, q, 1);
        global_eq_run(&b, y, 0, FRAMES, q, 1, GEQ_OUT_DEFAULT);
        float sa = largest_step(x, 2, FRAMES, &last_a), sb = largest_step(y, 2, FRAMES, &last_b);
        if (blk < 205) {
            step_a = sa > step_a ? sa : step_a;
            step_b = sb > step_b ? sb : step_b;
        }
    }
    CHECK(step_b < step_a, "the new profile glides: largest sample step %.3f (the original jumps %.3f)", step_b,
          step_a);
    CHECK(memcmp(b.cur, b.to, sizeof b.cur) == 0 && !b.left, "the glide ends on the new parameters exactly");

    /* only L: R untouched, L as the stereo EQ's left */
    static struct global_eq c;
    global_eq_init(&c);
    global_eq_init(&a);
    int r_same = 1, l_same = 1;
    for (int blk = 0; blk < 200; blk++) {
        signal(x, 0, blk);
        memcpy(y, x, sizeof y);
        float r[FRAMES];
        for (int f = 0; f < FRAMES; f++)
            r[f] = x[2 * f + 1];
        global_eq_run(&a, x, 0, FRAMES, p, 1, GEQ_OUT_DEFAULT);
        global_eq_run(&c, y, 0, FRAMES, p, 1, GEQ_OUT_L);
        for (int f = 0; f < FRAMES; f++) {
            r_same &= y[2 * f + 1] == r[f];
            if (blk >= 120)
                l_same &= y[2 * f] == x[2 * f];
        }
    }
    CHECK(r_same, "EQ on L only: R untouched");
    CHECK(l_same, "EQ on L only: L as the stereo EQ's left, bit for bit");

    /* the FX send: its left channel through the EQ, as L would be; the right channel left alone */
    static struct global_eq d;
    global_eq_init(&d);
    global_eq_init(&a);
    int send_same = 1, send_r = 1;
    for (int blk = 0; blk < 200; blk++) {
        signal(x, s, blk);
        for (int f = 0; f < FRAMES; f++)
            x[2 * f] = s[2 * f];            /* L carries what the send does */
        memcpy(y, x, sizeof y);
        global_eq_run(&a, x, 0, FRAMES, p, 1, GEQ_OUT_L);
        global_eq_run(&d, y, s, FRAMES, p, 1, GEQ_OUT_SEND);
        for (int f = 0; f < FRAMES; f++) {
            send_r &= s[2 * f + 1] == 0.0f;
            if (blk >= 120)
                send_same &= s[2 * f] == x[2 * f];
        }
    }
    CHECK(send_same && send_r, "EQ on the FX send: its channel as L's, the other one left alone");

    /* R comes under the EQ: a fade, no step */
    smooth(x, s, 199);
    float last = x[2 * FRAMES - 1], worst = 0;
    for (int blk = 200; blk < 230; blk++) {
        smooth(x, s, blk);
        global_eq_run(&d, x, s, FRAMES, p, 1, GEQ_OUT_SEND | GEQ_OUT_R);
        float st = largest_step(x + 1, 2, FRAMES, &last);
        worst = st > worst ? st : worst;
    }
    CHECK(worst < 0.1f && d.wet[1] == 1.0f, "R comes in with a fade (largest step %.3f)", worst);

    /* the EQ off: glides out, then rests and leaves the signal as it is */
    int rests = 0, untouched = 1;
    for (int blk = 230; blk < 400; blk++) {
        signal(x, s, blk);
        memcpy(y, x, sizeof y);
        memcpy(s0, s, sizeof s0);
        global_eq_run(&d, x, s, FRAMES, p, 0, GEQ_OUT_SEND | GEQ_OUT_R);
        if (blk >= 330) {
            rests |= !d.running;
            untouched &= memcmp(x, y, sizeof x) == 0 && memcmp(s, s0, sizeof s) == 0;
        }
    }
    CHECK(rests && untouched, "off: the EQ rests and the signal is untouched");
}

static void forget_all(void)
{
    for (int i = 0; i < EQ_PROFILES; i++)
        wvs_put(WVS_MAP, WVS_EQ_PROFILES + i, 0, 0);
}

static void test_profiles(void)
{
    static struct globals g;
    static struct settings st;
    static struct preset_source src;
    wvs_open();
    forget_all();
    memset(&g, 0, sizeof g);
    memset(&st, 0, sizeof st);
    factory(g.eq);
    g.eq_on = 1;
    g.eq[EQ_B1_ON] = 1, g.eq[EQ_B1_G] = 5;           /* the EQ of a pedal from before the profiles */
    eq_profile_init(&g, &st, &src);
    char name[EQ_PROFILE_NAME + 1];
    eq_profile_name(0, name);
    CHECK(eq_profile_active() == 0 && g.eq[EQ_B1_G] == 5 && strcmp(name, "EQ 1") == 0,
          "before any profile: the settings' EQ is profile 1");
    eq_profile_name(9, name);
    CHECK(strcmp(name, "EQ 10") == 0, "default names: EQ 1 .. EQ 10");

    CHECK(eq_profile_select(3) == 1 && st.eq_profile == 3, "profile 4 plays");
    CHECK(g.eq[EQ_B1_G] == 0 && g.eq_on == 1, "a profile never stored: the factory EQ, on");
    float eq[EQ_PARAMS];
    uint8_t on;
    eq_profile_get(0, eq, &on);
    CHECK(eq[EQ_B1_G] == 5, "profile 1 was written before profile 4 took its place");

    g.eq[EQ_HICUT_ON] = 1, g.eq[EQ_HICUT_F] = 7000;     /* edited on the EQ screen */
    CHECK(eq_profile_select(0) == 1 && g.eq[EQ_B1_G] == 5 && g.eq[EQ_HICUT_F] != 7000, "back to profile 1");
    eq_profile_get(3, eq, &on);
    CHECK(eq[EQ_HICUT_F] == 7000, "profile 4 kept its edit");

    CHECK(eq_profile_rename(3, "FRFR") == 0, "renamed");
    eq_profile_name(3, name);
    CHECK(strcmp(name, "FRFR") == 0, "the name read back");
    CHECK(eq_profile_rename(3, "A NAME FAR TOO LONG") == 0, "a long name is cut");
    eq_profile_name(3, name);
    CHECK(strlen(name) == EQ_PROFILE_NAME, "cut to %d characters", EQ_PROFILE_NAME);

    CHECK(eq_profile_copy(7) == 0, "the EQ playing copied into profile 8");
    eq_profile_get(7, eq, &on);
    eq_profile_name(7, name);
    CHECK(eq[EQ_B1_G] == 5 && strcmp(name, "EQ 8") == 0 && eq_profile_active() == 0, "copied, its name kept");

    CHECK(eq_profile_step(-1) == 1 && eq_profile_active() == 9, "previous from profile 1: profile 10");
    CHECK(eq_profile_step(1) == 1 && eq_profile_active() == 0, "next from profile 10: profile 1");
    eq_profile_follow(-1);
    CHECK(eq_profile_active() == 0, "a preset that names none: the profile stays");
    eq_profile_follow(3);
    CHECK(eq_profile_active() == 3 && g.eq[EQ_HICUT_F] == 7000, "a preset that names profile 4");

    /* after a restart: the profile playing comes back from its record, over record 0 */
    static struct globals g2;
    memcpy(&g2, &g, sizeof g2);
    factory(g2.eq);
    wvs_open();
    eq_profile_init(&g2, &st, &src);
    CHECK(g2.eq[EQ_HICUT_F] == 7000, "after a restart, profile 4's EQ plays");
    forget_all();
}

static void test_preset_chunk(void)
{
    static struct preset p, q;
    static uint8_t buf[WVP_MAX];
    preset_clear(&p, "EQ TEST");
    CHECK(p.eq_profile == 0, "a new preset names no profile");
    int n = wvp_encode(&p, buf, sizeof buf);
    CHECK(n > 0 && wvp_decode(buf, (unsigned)n, &q) == 0 && q.eq_profile == 0, "none: read back as none");
    p.eq_profile = 5;
    int m = wvp_encode(&p, buf, sizeof buf);
    CHECK(m == n + 4, "the profile takes a chunk of its own (%d bytes more)", m - n);
    CHECK(wvp_decode(buf, (unsigned)m, &q) == 0 && q.eq_profile == 5, "profile 5 read back");
}

void test_eq_profile(void)
{
    test_run();
    test_profiles();
    test_preset_chunk();
}
