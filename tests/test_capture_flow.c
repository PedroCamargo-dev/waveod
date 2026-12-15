/* The CAB capture session, driven one audio block at a time without the audio engine; its IR in a user IR slot
   and the loopback calibration. */
#include "engine/capture.h"
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
#include "engine/looper.h"
#endif
#include "dsp/deconv.h"
#include "fw/bytes.h"
#include "fw/flash_map.h"
#include "fw/ir_fs.h"
#include "fw/ir_store.h"
#include "fw/tcap_store.h"
#include "host/host.h"
#include "platform/audio.h"
#include "platform/flash.h"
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

/* |H| of `h[0..n)` at hz, in dB (a direct DFT: the test is not in a hurry). */
static double ir_power_at(const float *h, int n, double hz)
{
    double re = 0.0, im = 0.0;
    for (int i = 0; i < n; i++) {
        double a = 2.0 * 3.14159265358979 * hz * (double)i / (double)AUDIO_RATE;
        re += h[i] * cos(-a);
        im += h[i] * sin(-a);
    }
    return re * re + im * im;
}

/* The mean power over a third of an octave around hz, in dB: five points across the band. */
static float third_octave_db(const float *h, int n, float hz)
{
    double p = 0.0;
    for (int j = 0; j < 5; j++) {
        double f = hz * pow(2.0, ((double)j / 4.0 - 0.5) / 3.0);
        p += ir_power_at(h, n, f);
    }
    return (float)(10.0 * log10(p / 5.0 + 1e-300));
}

/* The 22 third-octave bands from 100 Hz to 12.8 kHz: the worst deviation from their mean, in dB. */
static float third_octave_spread(const float *h, int n)
{
    float db[22], sum = 0.0f, worst = 0.0f;
    for (int k = 0; k < 22; k++) {
        db[k] = third_octave_db(h, n, 100.0f * powf(2.0f, (float)k / 3.0f));
        sum += db[k];
    }
    for (int k = 0; k < 22; k++) {
        float d = fabsf(db[k] - sum / 22.0f);
        if (d > worst)
            worst = d;
    }
    return worst;
}

/* The calibration payload in the bank, decoded as engine/capture.h documents it. */
static void decode_cal(const uint8_t *p, float *out)
{
    struct capture_cal h;
    memcpy(&h, p, sizeof h);
    for (int i = 0; i < CAP_CAL_TAPS; i++) {
        const uint8_t *q = p + CAP_CAL_HEADER + 3 * i;
        uint32_t u = (uint32_t)q[0] | (uint32_t)q[1] << 8 | (uint32_t)q[2] << 16;
        int32_t v = (int32_t)(u << 8) >> 8;
        out[i] = (float)v * (1.0f / 8388608.0f) * h.scale;
    }
}

/* The same format, written by the test (so the persisted-bank path starts from a known payload). */
static void encode_cal(const float *ir, int peak_lag, uint8_t *out)
{
    float amax = 0.0f;
    for (int i = 0; i < CAP_CAL_TAPS; i++)
        amax = fabsf(ir[i]) > amax ? fabsf(ir[i]) : amax;
    float norm = amax > 1e-6f ? 0.95f / amax : 1.0f;
    struct capture_cal h;
    memset(&h, 0, sizeof h);
    memcpy(h.magic, CAP_CAL_MAGIC, 4);
    h.version = CAP_CAL_VERSION;
    h.taps_log2 = 10;
    h.sample_rate = AUDIO_RATE;
    h.peak = peak_lag;
    h.scale = 1.0f / norm;
    memcpy(out, &h, sizeof h);
    for (int i = 0; i < CAP_CAL_TAPS; i++) {
        long q = lrintf(ir[i] * norm * 8388608.0f);
        q = q > 0x7fffff ? 0x7fffff : q < -0x800000 ? -0x800000 : q;
        uint8_t *p = out + CAP_CAL_HEADER + 3 * i;
        p[0] = (uint8_t)q;
        p[1] = (uint8_t)((unsigned long)q >> 8);
        p[2] = (uint8_t)((unsigned long)q >> 16);
    }
}

/* A ready CAB capture goes to a user IR slot: 1024 int32 of 24 bits, scale 2^-23, peak 0.95, and the name. */
static void test_ir_slot(void)
{
    struct capture_info info;
    uint8_t *img = host_flash_image();
    memset(img + FLASH_USER_IR_FS, 0xff, FLASH_USER_IR_FS_SIZE);
    irfs_mount();
    char name[18];

    CHECK(capture_ir_to_slot(3, "Test IR") != 0, "an idle session writes no IR slot");
    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin the take saved as a user IR");
    CHECK(capture_ir_to_slot(3, "Test IR") != 0, "a running take writes no IR slot");
    run_take(0.5f, &info);
    CHECK(info.phase == CAP_READY, "the take saved as a user IR is ready");
    static float ref[DECONV_BLOCK];
    int peak = -1;
    CHECK(capture_result_ir(ref, DECONV_BLOCK, &peak) == 0, "the result of the take saved as a user IR");

    CHECK(capture_ir_to_slot(-1, "x") != 0 && capture_ir_to_slot(IR_USER_COUNT, "x") != 0 &&
          capture_ir_to_slot(3, 0) != 0, "a bad slot or a null name is refused");
    CHECK(capture_ir_to_slot(3, "Test IR") == 0, "the ready IR goes to user IR slot 4");
    uint32_t at = ir_user_data(3);
    CHECK(at != 0, "slot 4 holds data");
    const uint8_t *p = at ? flash_ptr(at, IRFS_USER_DATA) : 0;
    CHECK(p != 0, "the slot's data reads from the flash");
    CHECK(ir_fs_name(0, 3, name) == 0 && strcmp(name, "Test IR") == 0, "the slot's name reads back (%s)", name);

    /* the window saved starts CAP_IR_PRE taps before the direct sound (at 12), so the direct sound lands at 8 */
    int start = peak > CAP_IR_PRE ? peak - CAP_IR_PRE : 0;
    float amax = 0.0f;
    for (int i = 0; i < 1024; i++) {
        int k = start + i;
        float a = k < DECONV_BLOCK ? fabsf(ref[k]) : 0.0f;
        amax = a > amax ? a : amax;
    }
    float scale = 0.95f / amax;
    float qpeak = 0.0f;
    int arg = 0, bad = 0;
    for (int i = 0; p && i < 1024; i++) {
        int k = start + i;
        float want_f = k < DECONV_BLOCK ? ref[k] * scale : 0.0f;
        int32_t v = (int32_t)rd32(p + 4 * i), want = (int32_t)lrintf(want_f * 8388608.0f);
        if (abs((int)(v - want)) > 1)
            bad++;
        float f = (float)v * (1.0f / 8388608.0f);
        if (fabsf(f) > qpeak) {
            qpeak = fabsf(f);
            arg = i;
        }
        if (fabsf(f - want_f) > 1.0f / 8388608.0f)
            bad++;
    }
    CHECK(bad == 0, "the 1024 int32 are the windowed result within one LSB (%d outside)", bad);
    CHECK(arg == CAP_IR_PRE, "the saved direct sound is at tap %d, want %d", arg, CAP_IR_PRE);
    CHECK(fabsf(qpeak - 0.95f) < 1e-3f, "the stored IR peaks at 0.95, got %.6f", qpeak);

    capture_cancel();

    /* a silent take is no cabinet: the slot stays as it is */
    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin a silent take");
    run_take(0.0f, &info);
    CHECK(info.phase == CAP_READY, "the silent take is ready");
    CHECK(capture_ir_to_slot(4, "Silent") != 0, "a silent result writes no slot");
    CHECK(ir_user_data(4) == 0, "the silent result left slot 5 empty");
    capture_cancel();

    CHECK(capture_ir_to_slot(3, "Again") != 0, "a cancelled take writes no IR slot");
}

/* The loopback calibration: SEND -> RETURN, stored in the bank, divided out of the next capture. */
static void test_calibration(void)
{
    struct capture_info info;
    static float caldec[CAP_CAL_TAPS];
    static float synth[CAP_CAL_TAPS];
    static uint8_t enc[CAP_CAL_BYTES];
    memset(host_flash_image() + FLASH_TCAP, 0xff, FLASH_TCAP_SIZE);
    tcap_open();
    uint32_t len = 0xdeadbeefu;
    CHECK(!tcap_cal_get(&len) && len == 0, "no calibration in the bank: *len = 0, got %u", (unsigned)len);
    CHECK(capture_cal_save() != 0, "there is no calibration to save yet");
    CHECK(capture_apply_calibration(1) != 0, "a calibration that does not exist cannot be enabled");
    CHECK(capture_apply_calibration(0) == 0, "disabling one is always allowed");

    /* the cable the other tests use, as the calibration itself: 0.5 at 12 samples */
    memset(synth, 0, sizeof synth);
    synth[12] = 0.5f;

    /* a payload that fails its own header is refused, even though its record's CRC is fine */
    encode_cal(synth, 12, enc);
    enc[0] = 'X';
    CHECK(tcap_cal_put(enc, CAP_CAL_BYTES) == 0, "a corrupted calibration is put in the bank");
    CHECK(capture_apply_calibration(1) != 0, "a corrupted calibration is refused");
    CHECK(capture_apply_calibration(0) == 0, "the refused calibration stays off");

    /* a valid payload in the bank with no capture in RAM (as after a reboot): enabling decodes and uses it */
    encode_cal(synth, 12, enc);
    CHECK(tcap_cal_put(enc, CAP_CAL_BYTES) == 0, "a valid calibration is put in the bank");
    CHECK(capture_apply_calibration(1) == 0, "the bank's calibration is enabled without a capture in RAM");
    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin the loopback corrected by the bank's calibration");
    run_take(0.5f, &info);
    CHECK(info.phase == CAP_READY, "the persisted-calibration take is ready (phase %d)", info.phase);
    int peak = -1;
    CHECK(capture_result_ir(ir, 1024, &peak) == 0, "the persisted-calibration take has an IR");
    float spread = third_octave_spread(ir, 1024);
    CHECK(spread <= 0.5f, "the bank's calibration flattens the loopback: worst %.2f dB", spread);
    CHECK(peak >= 0 && peak < 1024 && fabsf(ir[peak] - 1.0f) < 0.1f,
          "the bank's calibration makes the loopback a unit impulse, got %.3f", peak >= 0 ? ir[peak] : 0.0f);
    capture_cancel();

    /* now the real loopback take: its IR goes to the bank */
    CHECK(capture_apply_calibration(0) == 0, "the bank's calibration is disabled");
    CHECK(capture_calibrate() == 0, "begin the loopback calibration");
    run_take(0.5f, &info);
    CHECK(info.phase == CAP_READY, "the calibration take is ready (phase %d)", info.phase);
    CHECK(capture_cal_save() == 0, "the calibration goes to the bank");
    const uint8_t *p = tcap_cal_get(&len);
    CHECK(p && len == CAP_CAL_BYTES, "the bank holds the calibration: %u bytes, want %u", (unsigned)len,
          (unsigned)CAP_CAL_BYTES);
    if (!p || len != CAP_CAL_BYTES) {
        capture_cancel();
        return;
    }
    struct capture_cal h;
    memcpy(&h, p, sizeof h);
    CHECK(memcmp(h.magic, CAP_CAL_MAGIC, 4) == 0 && h.version == CAP_CAL_VERSION && h.taps_log2 == 10,
          "the calibration's header (%.4s, %u, %u)", h.magic, h.version, h.taps_log2);
    decode_cal(p, caldec);
    capture_cancel();                           /* the calibration take is done; the calibration stays available */
    CHECK(capture_cal_save() != 0, "an idle session saves no calibration");

    CHECK(capture_apply_calibration(1) == 0, "the stored calibration is enabled");

    /* a second loopback take, now corrected: the calibration divided by itself, a unit impulse */
    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin the corrected loopback take");
    run_take(0.5f, &info);
    CHECK(info.phase == CAP_READY, "the corrected loopback take is ready");
    CHECK(capture_result_ir(ir, 1024, &peak) == 0, "the corrected loopback take has an IR");
    spread = third_octave_spread(ir, 1024);
    CHECK(spread <= 0.5f, "the corrected loopback is flat within 0.5 dB in 1/3 octave: worst %.2f dB", spread);
    CHECK(peak >= 0 && peak < 1024 && fabsf(ir[peak]) > 0.95f,
          "the corrected loopback is a unit impulse, got %.3f at %d", peak >= 0 && peak < 1024 ? ir[peak] : 0.0f,
          peak);
    CHECK(capture_cal_save() != 0, "a capture that is not the calibration saves nothing");
    capture_cancel();

    /* with the calibration off the same take returns exactly the calibration's curve */
    CHECK(capture_apply_calibration(0) == 0, "the calibration is disabled");
    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin the uncorrected loopback take");
    run_take(0.5f, &info);
    CHECK(info.phase == CAP_READY, "the uncorrected loopback take is ready");
    static float raw[1024];
    CHECK(capture_result_ir(raw, 1024, &peak) == 0, "the uncorrected loopback take has an IR");
    float err = 0.0f;
    for (int i = 0; i < 1024; i++) {
        float e = fabsf(raw[i] - caldec[i]);
        if (e > err)
            err = e;
    }
    CHECK(err < 1e-4f, "uncorrected, the loopback is the calibration curve, worst %.2e", err);
    CHECK(peak >= 0 && peak < 1024 && fabsf(raw[peak] - 0.5f) < 0.02f,
          "uncorrected, the loopback keeps the cable's 0.5, got %.3f", peak >= 0 && peak < 1024 ? raw[peak] : 0.0f);
    capture_cancel();
}

/* The Stomp/Amp EQ match end to end: the source slot's noise and the return through y = x - 0.5 x[n-1] (a +6.4 dB
   tilt from 500 Hz to 10 kHz), 512 blocks through the hooks, then the correction and its 512-tap FIR. */
static float eq_noise(uint32_t *s)
{
    *s = *s * 1664525u + 1013904223u;
    return (float)(int32_t)*s * (1.0f / 2147483648.0f);
}

static void eq_take(uint32_t s1, uint32_t s2, int same_side, struct capture_info *info)
{
    static float src[2 * FRAMES], tgt[2 * FRAMES];
    float prev = 0.0f;
    capture_get(info);
    for (int b = 0; b < 512 && info->phase == CAP_RUN; b++) {
        for (int f = 0; f < FRAMES; f++) {
            float x = 0.2f * eq_noise(&s1);
            src[2 * f] = src[2 * f + 1] = x;
            if (!same_side)
                x = 0.2f * eq_noise(&s2);
            float y = x - 0.5f * prev;
            prev = x;
            tgt[2 * f] = tgt[2 * f + 1] = y;
        }
        capture_audio_slot(3, src, FRAMES);
        capture_audio_return(tgt, FRAMES);
        capture_poll();
        capture_get(info);
    }
    capture_stop();
    capture_poll();
    capture_get(info);
}

static void test_eq_take(void)
{
    struct capture_info info;
    static float fir[512];
    float level = 0.0f;

    CHECK(capture_begin(CAP_AMP, 3) == 0, "begin an amp take");
    eq_take(1, 0, 1, &info);
    CHECK(info.phase == CAP_READY, "the amp take is ready (phase %d)", info.phase);
    CHECK(capture_result_fir(fir, 512, &level) == 0, "the EQ-match FIR");
    CHECK(capture_result_fir(fir, 513, &level) != 0, "refuse more than the 512 taps");
    float lo = third_octave_db(fir, 512, 500.0f), hi = third_octave_db(fir, 512, 10000.0f);
    CHECK(fabsf((hi - lo) - 6.4f) < 1.5f, "the FIR carries the tilt: %+.2f dB from 500 Hz to 10 kHz, want 6.4",
          hi - lo);
    /* the trim is 10 log10 of the power ratio: y = x - 0.5 x[n-1] is 1.25x the source's power over the whole
       spectrum, but the band 30 Hz-18 kHz leaves out the top where the filter boosts it, so +0.135 dB */
    CHECK(fabsf(level - 0.135f) < 0.03f, "the level trim (10 log10 of power) over 30 Hz-18 kHz: %+.3f dB, "
          "want +0.135", level);
    CHECK(info.coherence >= 0.0f && info.coherence <= 1.0f, "the coherence proxy is a 0..1 diagnostic: %.3f",
          info.coherence);
    float coh_same = info.coherence;
    CHECK(info.max_boost_db > 0.5f && info.max_cut_db < -0.5f, "the correction's extremes: %+.1f / %+.1f dB",
          info.max_boost_db, info.max_cut_db);
    CHECK(info.max_boost_db <= 24.0f && info.max_cut_db >= -24.0f, "inside the +-24 dB limit");
    capture_cancel();

    /* two unrelated performances: the proxy scores lower, but it does not refuse the take (Task 13's gate does) */
    CHECK(capture_begin(CAP_AMP, 3) == 0, "begin an unrelated take");
    eq_take(7, 8, 0, &info);
    CHECK(info.phase == CAP_READY, "an unrelated take still finishes (phase %d)", info.phase);
    CHECK(info.coherence < coh_same, "its coherence proxy is lower: %.3f vs %.3f", info.coherence, coh_same);
    CHECK(capture_result_fir(fir, 512, &level) == 0, "its FIR is available (Task 13's gate decides)");
    capture_cancel();

    /* no complete window on either side: no take */
    CHECK(capture_begin(CAP_AMP, 3) == 0, "begin a silent take");
    capture_stop();
    capture_poll();
    capture_get(&info);
    CHECK(info.phase == CAP_FAIL, "a take with no windows fails");
    capture_cancel();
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

    test_ir_slot();
    test_calibration();
    test_eq_take();
}
