/* The CAB capture session, driven one audio block at a time without the audio engine. */
#include "engine/capture.h"
#include "test.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FRAMES 64
#define DELAY 12
#define MAX_BLOCKS 1000

static float send[2 * FRAMES], ret[2 * FRAMES], ir[1024];
static float delayed[DELAY];

/* y[n] = gain x[n - 12], streamed in the same 64-frame blocks as the converters. */
static void system_block(float gain, int *pos)
{
    for (int f = 0; f < FRAMES; f++) {
        float x = send[2 * f];
        float y = delayed[*pos];
        delayed[*pos] = x;
        *pos = (*pos + 1) % DELAY;
        ret[2 * f] = ret[2 * f + 1] = gain * y;
    }
}

static void run_take(float gain, struct capture_info *info)
{
    int pos = 0, blocks = 0, owned = 1;
    memset(delayed, 0, sizeof delayed);
    capture_get(info);
    while (info->phase == CAP_RUN && blocks++ < MAX_BLOCKS) {
        owned &= capture_sweep(send, FRAMES) == 1;
        system_block(gain, &pos);
        capture_audio_return(ret, FRAMES);
        capture_poll();
        capture_get(info);
    }
    CHECK(owned, "the CAB capture owns the send for the sweep and its tail");
    CHECK(blocks < MAX_BLOCKS, "the take ends after the sweep and the response's tail");
    capture_stop();
    capture_poll();
    capture_get(info);
}

void test_capture_flow(void)
{
    struct capture_info info;
    int peak = -1;

    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin a CAB capture");
    run_take(0.5f, &info);
    CHECK(info.phase == CAP_READY && !info.clipped, "a clean take is ready (phase %d)", info.phase);
    CHECK(info.progress == 100, "a finished take reports 100%%, got %u", info.progress);
    CHECK(capture_result_ir(ir, 1024, &peak) == 0, "the CAB result is an IR");
    CHECK(abs(peak - DELAY) <= 1, "the direct sound is at 12 samples, got %d", peak);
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
}
