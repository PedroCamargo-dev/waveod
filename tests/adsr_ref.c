/* The engine's ADSR (src/engine/modulators.c) on scripted triggers, block by block, as JSON: the reference
   studio/ui/src/lib/adsr.ts is compared with (tools/check_adsr_ts.py; not part of waveod-tests). The scripts are
   tests/adsr_ts.mjs's. */
#include "engine/modulators.c"
#include <stdio.h>

struct ev { int block; char kind; };            /* 'd' down, 'u' up, 't' tap */

static void run(const char *name, struct preset_mod m, const struct ev *evs, int n_ev, int blocks, int first)
{
    struct mod_state s;
    memset(&s, 0, sizeof s);
    mod_reset(&s, &m);
    printf("%s\"%s\": [", first ? "" : ",\n", name);
    int e = 0;
    for (int b = 0; b < blocks; b++) {
        for (; e < n_ev && evs[e].block == b; e++) {
            if (evs[e].kind == 't')
                s.taps++;
            else
                s.edges++;
        }
        float v = mod_step(&s, &m, 0, 64, 500);
        printf("%s%.6f", b ? "," : "", v);
    }
    printf("]");
}

static struct preset_mod base(int a, int d, int sus, int r, int hold, int trig, int c0, int c1, int c2, int retrig)
{
    struct preset_mod m;
    memset(&m, 0, sizeof m);
    m.type = MOD_ADSR;
    m.attack = (uint16_t)a, m.decay = (uint16_t)d, m.sustain = (uint8_t)sus, m.release = (uint16_t)r;
    m.hold = (uint16_t)hold, m.trig = (uint8_t)trig;
    m.curve[0] = (int8_t)c0, m.curve[1] = (int8_t)c1, m.curve[2] = (int8_t)c2;
    m.retrig = (uint8_t)retrig;
    return m;
}

int main(void)
{
    struct ev held[] = { { 0, 'd' }, { 300, 'u' } };
    struct ev again[] = { { 0, 'd' }, { 100, 'u' }, { 150, 'd' }, { 400, 'u' } };
    struct ev latch[] = { { 0, 'd' }, { 50, 'u' }, { 200, 'd' }, { 210, 'u' } };
    struct ev tap[] = { { 0, 't' } };
    struct ev blip[] = { { 10, 'd' }, { 10, 'u' } };
    printf("{\n");
    run("hold_linear", base(100, 200, 50, 300, 0, MT_HOLD, 0, 0, 0, 0), held, 2, 600, 1);
    run("hold_curves", base(100, 200, 50, 300, 0, MT_HOLD, -100, 60, 100, 0), held, 2, 600, 0);
    run("shot", base(80, 120, 40, 250, 150, MT_SHOT, 50, -50, 20, 0), held, 2, 600, 0);
    run("again_here", base(300, 100, 70, 400, 0, MT_HOLD, 30, 0, -30, 0), again, 4, 800, 0);
    run("again_zero", base(300, 100, 70, 400, 0, MT_HOLD, 30, 0, -30, 1), again, 4, 800, 0);
    run("latch", base(50, 50, 80, 200, 0, MT_LATCH, 0, 0, 0, 0), latch, 4, 500, 0);
    run("tap_in_hold", base(40, 60, 60, 100, 200, MT_HOLD, 0, 0, 0, 0), tap, 1, 400, 0);
    run("zero_times", base(0, 0, 30, 0, 0, MT_HOLD, 0, 0, 0, 0), held, 2, 320, 0);
    run("blip", base(20, 20, 50, 60, 0, MT_HOLD, 0, 0, 0, 0), blip, 2, 120, 0);
    printf("\n}\n");
    return 0;
}
