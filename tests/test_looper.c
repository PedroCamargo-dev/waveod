/* The looper: record, play back at unity (levels 100 / 100), overdub, undo / redo, stop, erase; then waveod's
   reverse, half speed and tempo sync (free, and with the drums). */
#include "engine/drums.h"
#include "engine/looper.h"
#include "test.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static void test_looper_modes(void);
static void test_looper_sync(void);
static void test_looper_drums(void);

#define N      64
#define BLOCKS 100
#define LEN    (BLOCKS * N)

static int at;                              /* the loop position the next block plays (frames) */

static float sine(int i)
{
    return 0.4f * sinf(6.2831853f * 220.0f * (float)(i % LEN) / 44100.0f);
}

static float twice(int i) { return 2.0f * sine(i); }

/* `blocks` blocks with the sine as input (or silence); the largest |output - expect(position)|, leaving out the
   loop's first block (recording and playback start with a fade in, like the original's gain ramps) */
static float run(int blocks, int input, int place, float (*expect)(int))
{
    float err = 0;
    for (int b = 0; b < blocks; b++) {
        float io[2 * N];
        for (int f = 0; f < N; f++)
            io[2 * f] = io[2 * f + 1] = input ? sine(at + f) : 0.0f;
        looper_block(io, N);
        looper_process(io, N, place);
        for (int f = 0; f < N && expect && at >= N; f++) {
            float e = expect(at + f) + (input ? sine(at + f) : 0.0f);
            err = fmaxf(err, fabsf(io[2 * f] - e));
        }
        at = (at + N) % LEN;
    }
    return err;
}

void test_looper(void)
{
    struct looper_status st;
    looper_init();
    looper_set(100, 100, 0, 1);

    looper_command(LOOP_CMD_REC);
    at = 0;
    run(BLOCKS, 1, LOOP_PRE, 0);
    looper_status(&st);
    CHECK(st.state == LOOP_REC && st.pos == LEN, "recording (%u frames)", (unsigned)st.pos);

    looper_command(LOOP_CMD_PLAY);                  /* taken at the next block: the loop plays from its start */
    float err = run(BLOCKS, 0, LOOP_PRE, sine);
    looper_status(&st);
    CHECK(st.state == LOOP_PLAY && st.len == LEN, "playing a %u-frame loop", (unsigned)st.len);
    CHECK(err < 2e-4f, "plays back what went in at 100 / 100 (%g)", err);

    looper_command(LOOP_CMD_DUB);                   /* the same sine once more: the loop doubles */
    run(BLOCKS, 1, LOOP_PRE, 0);
    looper_command(LOOP_CMD_PLAY);
    err = run(BLOCKS, 0, LOOP_PRE, twice);
    CHECK(err < 4e-4f, "overdub adds (%g)", err);

    looper_undo();
    err = run(BLOCKS, 0, LOOP_PRE, sine);
    looper_status(&st);
    CHECK(err < 2e-4f && st.layer == 2, "undo takes the overdub back (%g)", err);
    looper_undo();
    err = run(BLOCKS, 0, LOOP_PRE, twice);
    CHECK(err < 4e-4f, "redo puts it back (%g)", err);

    /* an overdub after an undone one drops it: the loop is the first take plus the new one */
    looper_undo();
    run(1, 0, LOOP_PRE, 0);
    looper_command(LOOP_CMD_DUB);
    run(BLOCKS, 1, LOOP_PRE, 0);
    looper_command(LOOP_CMD_PLAY);
    err = run(2 * BLOCKS, 0, LOOP_PRE, twice);      /* twice round: the background merge has finished */
    CHECK(err < 4e-4f, "the undone overdub is dropped (%g)", err);

    looper_command(LOOP_CMD_STOP);
    run(1, 0, LOOP_PRE, 0);
    float silent = run(10, 0, LOOP_PRE, sine);            /* an error the size of the sine: nothing comes out */
    looper_status(&st);
    CHECK(st.state == LOOP_STOPPED && silent > 0.3f, "stopped: silent");
    looper_command(LOOP_CMD_CLEAR);
    run(1, 0, LOOP_PRE, 0);
    looper_status(&st);
    CHECK(st.state == LOOP_EMPTY && st.len == 0, "erased");

    /* POST is stereo; auto record waits for the guitar */
    looper_set(100, 100, 1, 0);
    looper_arm(1);
    run(5, 0, LOOP_POST, 0);
    looper_status(&st);
    CHECK(st.state == LOOP_EMPTY && st.armed && st.place == LOOP_POST && st.max == LOOPER_SAMPLES / 2,
          "armed and waiting (POST without undo: %u frames)", (unsigned)st.max);
    run(5, 1, LOOP_POST, 0);
    looper_status(&st);
    CHECK(st.state == LOOP_REC && !st.armed, "the guitar starts the recording");
    looper_command(LOOP_CMD_CLEAR);
    run(1, 0, LOOP_POST, 0);

    /* stopping or erasing gives the wait up: the guitar no longer starts anything; arming again waits again */
    for (int k = 0; k < 2; k++) {
        looper_arm(1);
        run(2, 0, LOOP_POST, 0);
        looper_command(k ? LOOP_CMD_CLEAR : LOOP_CMD_STOP);
        run(1, 0, LOOP_POST, 0);
        looper_status(&st);
        int off = !st.armed;
        run(5, 1, LOOP_POST, 0);
        looper_status(&st);
        CHECK(off && st.state == LOOP_EMPTY && !st.armed, "%s ends the wait of auto record: the guitar starts nothing",
              k ? "erasing" : "stopping");
    }
    looper_arm(1);
    run(5, 1, LOOP_POST, 0);
    looper_status(&st);
    CHECK(st.state == LOOP_REC, "armed again after that: the guitar starts the recording");
    looper_command(LOOP_CMD_CLEAR);
    run(1, 0, LOOP_POST, 0);

    test_looper_modes();
    test_looper_sync();
    test_looper_drums();
}

/* ---------------------------------------------------------------- waveod's */

static long now;                            /* frames since the recording started */
static int beat_block;                      /* the drums' clock said "beat" for the last block */

static float wave(long i)
{
    long j = ((i % LEN) + LEN) % LEN;
    return 0.4f * sinf(6.2831853f * 220.0f * (float)j / 44100.0f);
}

/* the loop's frame i holds wave(i), but for its first block, recorded fading in: NAN = not compared */
static float cell(long i)
{
    long j = ((i % LEN) + LEN) % LEN;
    return j < N ? NAN : wave(j);
}

static float dc(long i) { (void)i; return 0.1f; }

/* one block of input x (0 = silence) through the looper (PRE) and, when asked, the drums; the looper's output */
static void tick(float (*x)(long), int drums, float *out)
{
    float io[2 * N], d[2 * N];
    for (int f = 0; f < N; f++)
        io[2 * f] = io[2 * f + 1] = x ? x(now + f) : 0.0f;
    struct drum_clock c;
    drums_clock(&c);
    beat_block = drums && c.running && c.beat;
    looper_block(io, N);
    looper_process(io, N, LOOP_PRE);
    if (drums) {
        memset(d, 0, sizeof d);
        drums_process(d, N);
    }
    if (out)
        memcpy(out, io, sizeof io);
    now += N;
}

/* a LEN-frame loop of wave() recorded and playing (sync off, undo on), the position at its start */
static void fresh_loop(void)
{
    looper_command(LOOP_CMD_CLEAR);
    tick(0, 0, 0);
    looper_set(100, 100, 0, 1);
    looper_set_sync(0);
    looper_command(LOOP_CMD_REC);
    now = 0;
    for (int b = 0; b < BLOCKS; b++)
        tick(wave, 0, 0);
    looper_command(LOOP_CMD_PLAY);
    tick(0, 0, 0);                          /* the playback's fade in */
}

/* largest |output - expect(t)| over `blocks` silent blocks, t = frames from now */
static float follow(int blocks, float (*expect)(long t, long p0), long p0)
{
    float err = 0, out[2 * N];
    for (int b = 0; b < blocks; b++) {
        tick(0, 0, out);
        for (int f = 0; f < N; f++) {
            float e = expect((long)b * N + f, p0);
            if (!isnan(e))
                err = fmaxf(err, fabsf(out[2 * f] - e));
        }
    }
    return err;
}

static float backwards(long t, long p0) { return cell(p0 - t); }
static float forwards_dc(long t, long p0) { return cell(p0 + t) + 0.1f; }
static float halved(long t, long p0)
{
    long k = p0 + t / 2;
    return t % 2 ? 0.5f * (cell(k) + cell(k + 1)) : cell(k);
}

static void test_looper_modes(void)
{
    struct looper_status st;
    fresh_loop();
    looper_status(&st);
    looper_reverse(1);
    float err = follow(BLOCKS + 10, backwards, st.pos);
    looper_status(&st);
    CHECK(err < 2e-4f && st.rev, "reverse plays the loop backwards from where it is (%g)", err);

    looper_reverse(0);
    looper_half(1);
    long p = st.pos;
    uint16_t c0 = st.cycle;
    err = follow(2 * BLOCKS, halved, p);
    looper_status(&st);
    CHECK(err < 2e-4f, "half speed: an octave down, between frames the mean (%g)", err);
    CHECK(st.cycle == (uint16_t)(c0 + 1) && st.pos == (uint32_t)p, "half speed: a pass takes twice as long");

    /* overdubs: backwards over a pass, then at half speed over a pass; each frame gets the input once */
    fresh_loop();
    looper_reverse(1);
    tick(0, 0, 0);
    looper_command(LOOP_CMD_DUB);
    for (int b = 0; b < BLOCKS; b++)
        tick(dc, 0, 0);
    looper_command(LOOP_CMD_PLAY);
    looper_reverse(0);
    tick(0, 0, 0);
    looper_status(&st);
    err = follow(BLOCKS, forwards_dc, st.pos);
    CHECK(err < 4e-4f, "an overdub backwards lands on the frames heard (%g)", err);

    fresh_loop();
    looper_half(1);
    tick(0, 0, 0);
    looper_command(LOOP_CMD_DUB);
    for (int b = 0; b < 2 * BLOCKS; b++)
        tick(dc, 0, 0);
    looper_command(LOOP_CMD_PLAY);
    looper_half(0);
    tick(0, 0, 0);
    looper_status(&st);
    err = follow(BLOCKS, forwards_dc, st.pos);
    CHECK(err < 4e-4f, "an overdub at half speed: once per frame, the mean of the two (%g)", err);

    /* recording straight into an overdub: the overdub is heard and can be taken back */
    looper_command(LOOP_CMD_CLEAR);
    tick(0, 0, 0);
    looper_command(LOOP_CMD_REC);
    now = 0;
    for (int b = 0; b < BLOCKS; b++)
        tick(wave, 0, 0);
    looper_command(LOOP_CMD_DUB);
    for (int b = 0; b < BLOCKS; b++)
        tick(wave, 0, 0);
    looper_command(LOOP_CMD_PLAY);
    tick(0, 0, 0);
    looper_status(&st);
    p = st.pos;
    float two = 0, out[2 * N];
    for (int b = 0; b < BLOCKS; b++) {
        tick(0, 0, out);
        for (int f = 0; f < N; f++) {
            float e = 2.0f * cell(p + (long)b * N + f);
            if (!isnan(e))
                two = fmaxf(two, fabsf(out[2 * f] - e));
        }
    }
    looper_status(&st);
    CHECK(two < 4e-4f && st.layer == 1, "record -> overdub: the overdub is heard, and can be undone (%g)", two);
    looper_command(LOOP_CMD_CLEAR);
    tick(0, 0, 0);
    looper_status(&st);
    CHECK(!st.rev && !st.half, "erasing the loop: forwards at full speed again");
}

/* sync on the effects' tempo: 126 BPM = 21000 frames a beat */
static void test_looper_sync(void)
{
    struct looper_status st;
    looper_set_sync(1);
    looper_set_tempo(126);
    looper_command(LOOP_CMD_REC);
    tick(0, 0, 0);
    for (int b = 0; b < 853; b++)           /* 54656 frames in all: 2.6 beats */
        tick(wave, 0, 0);
    looper_command(LOOP_CMD_PLAY);
    int blocks = 0;
    do {
        tick(wave, 0, 0);
        looper_status(&st);
        blocks++;
    } while (st.state == LOOP_REC && blocks < 1000);
    CHECK(st.state == LOOP_PLAY && st.beats == 3 && st.len == 63000 && st.pos == 40 && blocks == 131,
          "closed early: recording on to the 3rd beat, then playing from the frame after (len %u, pos %u)",
          (unsigned)st.len, (unsigned)st.pos);

    looper_command(LOOP_CMD_CLEAR);
    tick(0, 0, 0);
    looper_command(LOOP_CMD_REC);
    tick(0, 0, 0);
    for (int b = 0; b < 754; b++)           /* 48320 frames in all: 2.3 beats */
        tick(wave, 0, 0);
    looper_command(LOOP_CMD_PLAY);
    tick(0, 0, 0);
    looper_status(&st);
    CHECK(st.state == LOOP_PLAY && st.beats == 2 && st.len == 42000 && st.pos == 48320 - 42000 + N,
          "closed late: 2 beats, the frames past them already the next pass (pos %u)", (unsigned)st.pos);

    /* reverse on a synced loop waits for its next beat */
    while (st.pos < 5000 || st.pos > 5100) {
        tick(0, 0, 0);
        looper_status(&st);
    }
    long p0 = st.pos;
    looper_reverse(1);
    for (int b = 0; b < 300; b++)
        tick(0, 0, 0);
    looper_status(&st);
    CHECK(st.pos == (uint32_t)(42000 - p0 - 300 * N), "reverse on the next beat (pos %u, want %ld)", (unsigned)st.pos,
          42000 - p0 - 300 * N);
    looper_reverse(0);

    /* 130 BPM: 20353.85 frames a beat; 1000 passes of a 3-beat loop end where 3 x 1000 beats do */
    looper_command(LOOP_CMD_CLEAR);
    tick(0, 0, 0);
    looper_set_tempo(130);
    looper_command(LOOP_CMD_REC);
    tick(0, 0, 0);
    long t0 = now - N;                      /* recording started with the block before */
    for (int b = 0; b < 950; b++)
        tick(wave, 0, 0);
    looper_command(LOOP_CMD_PLAY);
    double exact = 3 * 44100.0 * 60.0 / 130.0, worst = 0;
    uint16_t seen = 0;
    int passes = 0;
    looper_status(&st);
    seen = st.cycle;
    while (passes < 1000) {
        tick(0, 0, 0);
        looper_status(&st);
        if (st.cycle != seen && st.state == LOOP_PLAY) {
            seen = st.cycle;
            passes++;
            double w = (double)(now - (long)st.pos - t0), d = fabs(w - passes * exact);
            worst = d > worst ? d : worst;
        }
    }
    CHECK(st.beats == 3 && worst <= 0.5, "1000 passes: on the beat within %.2f frames", worst);
    looper_command(LOOP_CMD_CLEAR);
    tick(0, 0, 0);
}

/* a drum pack of one click and one pattern: a hit every beat */
static struct {
    struct drum_pack h;
    uint8_t s[12 + 128];
    uint8_t p[8 + 6];
} pack;

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++)
        p[i] = (uint8_t)(v >> (8 * i));
}

static long beats_at[4000], wraps_at[1200];

static void test_looper_drums(void)
{
    struct looper_status st;
    memset(&pack, 0, sizeof pack);
    pack.h.magic = DRUM_PACK_MAGIC;
    pack.h.version = 1;
    pack.h.samples = (uint32_t)((uint8_t *)pack.s - (uint8_t *)&pack);
    pack.h.samples_size = sizeof pack.s;
    pack.h.patterns = (uint32_t)((uint8_t *)pack.p - (uint8_t *)&pack);
    pack.h.patterns_size = sizeof pack.p;
    put32(pack.s, 1);
    put32(pack.s + 4, 12);
    put32(pack.s + 8, 2);                   /* 2 ms: one 64-sample chunk */
    for (int i = 0; i < 64; i++) {
        pack.s[12 + 2 * i] = 0x10;
        pack.s[13 + 2 * i] = 0x27;
    }
    put32(pack.p, 1);
    put32(pack.p + 4, 8);
    const uint16_t ev[3] = { DRUM_HIT | 100, 120, DRUM_LOOP };
    memcpy(pack.p + 8, ev, sizeof ev);
    CHECK(drums_init(&pack.h) == 0, "a drum pack of one click");
    drums_set_bpm(130);
    drums_set_volume(80);
    drums_play(1);
    looper_set_sync(1);
    looper_set_tempo(90);                   /* not the drums': they decide while they play */

    long last_beat = -1;
    for (int b = 0; b < 1000 || now - last_beat != 100 * N; b++) {    /* 100 blocks past a beat: too late */
        tick(0, 1, 0);
        if (beat_block)
            last_beat = now - N;
    }
    looper_command(LOOP_CMD_REC);
    tick(0, 1, 0);
    looper_status(&st);
    CHECK(st.state == LOOP_EMPTY && st.wait, "recording waits for the drums' next beat");
    long started = -1;
    for (int b = 0; b < 400 && st.state == LOOP_EMPTY; b++) {
        tick(wave, 1, 0);
        looper_status(&st);
        if (st.state == LOOP_REC)
            started = beat_block ? now - N : -2;
    }
    CHECK(started >= 0 && st.pos == N, "it starts on the beat's block (%ld)", started);

    /* a press two blocks after a beat counts from the beat, the frames since from the pre-roll */
    looper_command(LOOP_CMD_CLEAR);
    tick(wave, 1, 0);
    while (!beat_block)
        tick(wave, 1, 0);
    tick(wave, 1, 0);
    looper_command(LOOP_CMD_REC);
    tick(wave, 1, 0);
    looper_status(&st);
    CHECK(st.state == LOOP_REC && st.pos == 3 * N, "a press 2 blocks late: recording from the beat (pos %u)",
          (unsigned)st.pos);

    /* 4.2 beats -> a 4-beat loop; 30 minutes on, its passes still start on the drums' beats */
    looper_command(LOOP_CMD_CLEAR);
    tick(0, 1, 0);
    while (!beat_block)
        tick(0, 1, 0);
    long t0 = now - N;                      /* a block late: the loop starts on this beat */
    int nb = 0, nw = 0;
    beats_at[nb++] = t0;
    looper_command(LOOP_CMD_REC);
    for (int b = 0; b < (int)(4.2 * 20353.85 / N); b++) {
        tick(wave, 1, 0);
        if (beat_block)
            beats_at[nb++] = now - N;
    }
    looper_command(LOOP_CMD_PLAY);
    looper_status(&st);
    uint16_t seen = st.cycle;
    wraps_at[nw++] = t0;
    long minutes30 = 30L * 60 * 44100;
    while (now - t0 < minutes30) {
        tick(0, 1, 0);
        if (beat_block && nb < 4000)
            beats_at[nb++] = now - N;
        looper_status(&st);
        if (st.cycle != seen) {
            seen = st.cycle;
            if (nw < 1200)
                wraps_at[nw++] = now - (long)st.pos;
        }
    }
    long worst = 0;
    for (int w = 0, b = 0; w < nw; w++) {
        while (b + 1 < nb && beats_at[b + 1] <= wraps_at[w])
            b++;
        long d = labs(wraps_at[w] - beats_at[b]);
        if (b + 1 < nb && labs(beats_at[b + 1] - wraps_at[w]) < d)
            d = labs(beats_at[b + 1] - wraps_at[w]);
        worst = d > worst ? d : worst;
    }
    CHECK(st.beats == 4 && nw > 900 && worst <= N + 1,
          "30 minutes with the drums: %d passes, each within %ld frames of a beat", nw - 1, worst);
    looper_command(LOOP_CMD_CLEAR);
    tick(0, 1, 0);
    drums_play(0);
    looper_set_sync(0);
    tick(0, 1, 0);
}
