/* The CAB capture session, driven one audio block at a time without the audio engine. */
#include "engine/capture.h"
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
#include "engine/looper.h"
#endif
#include "test.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FRAMES 64
#define DELAY 12
#define MAX_BLOCKS 1000

static float send[2 * FRAMES], pending[2 * FRAMES], ret[2 * FRAMES], ir[1024];
static float delayed[DELAY];

/* y[n] = gain x[n - 12], streamed in the same 64-frame blocks as the converters. */
static void system_block(const float *in, float gain, int *pos)
{
    for (int f = 0; f < FRAMES; f++) {
        float x = in[2 * f];
        float y = delayed[*pos];
        delayed[*pos] = x;
        *pos = (*pos + 1) % DELAY;
        ret[2 * f] = ret[2 * f + 1] = gain * y;
    }
}

/* Model the hardware order: the return read at the start of a block answers the send produced at the end of the
   previous block. The first return therefore precedes the first sweep block and must not enter the deconvolution. */
static int run_blocks(float gain, struct capture_info *info, int limit, int *owned)
{
    int pos = 0, blocks = 0;
    memset(delayed, 0, sizeof delayed);
    memset(pending, 0, sizeof pending);         /* the send before capture_begin: silence */
    capture_get(info);
    while (info->phase == CAP_RUN && blocks < limit) {
        system_block(pending, gain, &pos);
        capture_audio_return(ret, FRAMES);
        int owns = capture_sweep(send, FRAMES);
        if (!owns)
            memset(send, 0, sizeof send);       /* no chain in this test: an unowned send is silent */
        memcpy(pending, send, sizeof pending);
        capture_poll();
        capture_get(info);
        *owned &= info->phase == CAP_RUN ? owns : !owns;
        blocks++;
    }
    return blocks;
}

static void run_take(float gain, struct capture_info *info)
{
    int owned = 1;
    int blocks = run_blocks(gain, info, MAX_BLOCKS, &owned);
    CHECK(owned, "the CAB capture owns the send only while taking the sweep and its aligned tail");
    CHECK(blocks < MAX_BLOCKS, "the take ends after the sweep and the response's tail");
    capture_stop();
    capture_poll();
    capture_get(info);
}

void test_capture_flow(void)
{
    struct capture_info info;
    int peak = -1, owned = 1;
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
    looper_init();                              /* an empty scratch owner for the first capture */
#endif

    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin a CAB capture");
    run_take(0.5f, &info);
    CHECK(info.phase == CAP_READY && !info.clipped, "a clean take is ready (phase %d)", info.phase);
    CHECK(info.progress == 100, "a finished take reports 100%%, got %u", info.progress);
    CHECK(capture_result_ir(ir, 1024, &peak) == 0, "the CAB result is an IR");
    CHECK(abs(peak - DELAY) <= 1, "transport alignment: the direct sound is at 12 samples, got %d", peak);
    CHECK(peak >= 0 && peak < 1024 && fabsf(ir[peak] - 0.5f) < 0.02f,
          "the IR keeps the system's 0.5 gain, got %.5f at %d", peak >= 0 && peak < 1024 ? ir[peak] : 0.0f,
          peak);
    capture_cancel();
    capture_get(&info);
    CHECK(info.phase == CAP_IDLE, "cancel restores the idle state");
    CHECK(capture_result_ir(ir, 1024, &peak) != 0, "an idle session has no result");

    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin the clipping capture");
    run_take(4.0f, &info);
    CHECK(info.phase == CAP_FAIL && info.clipped, "a return over full scale fails and is marked clipped");
    CHECK(capture_result_ir(ir, 1024, &peak) != 0, "a clipped take has no IR");
    capture_cancel();

    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin a take to stop manually");
    run_blocks(0.5f, &info, 8, &owned);         /* much less than the 0.5 s sweep */
    CHECK(info.phase == CAP_RUN, "the short take is still running");
    capture_stop();
    capture_get(&info);
    CHECK(info.phase == CAP_ANALYZE, "manual stop enters analysis");
    capture_poll();
    capture_get(&info);
    CHECK(info.phase == CAP_FAIL, "a take shorter than the sweep is refused");
    CHECK(capture_result_ir(ir, 1024, &peak) != 0, "the short take has no IR");
    capture_cancel();

#ifdef WAVEOD_ENABLE_LOOPER_DRUM
    /* A stopped recording still owns its samples: capture must not silently erase it. */
    float io[2 * FRAMES] = { 0 };
    struct looper_status ls;
    looper_command(LOOP_CMD_REC);
    looper_block(io, FRAMES);
    looper_process(io, FRAMES, LOOP_PRE);
    looper_command(LOOP_CMD_STOP);
    looper_block(io, FRAMES);
    looper_status(&ls);
    CHECK(ls.state == LOOP_STOPPED && ls.len != 0, "test fixture: the looper holds a stopped recording");
    CHECK(capture_begin(CAP_CAB, -1) != 0, "capture refuses to overwrite a recorded loop");
    capture_cancel();
    looper_command(LOOP_CMD_CLEAR);
    looper_block(io, FRAMES);

    /* The scratch stays leased for the whole session, so a later footswitch/command cannot start the looper. */
    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin with an empty looper");
    looper_command(LOOP_CMD_REC);
    looper_block(io, FRAMES);
    looper_status(&ls);
    CHECK(ls.state == LOOP_EMPTY && ls.len == 0, "the looper cannot start while capture owns its scratch");
    capture_cancel();
    looper_command(LOOP_CMD_CLEAR);
    looper_block(io, FRAMES);
#endif
}
