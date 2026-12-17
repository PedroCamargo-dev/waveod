/*
 * The audio path with the real engine (engine/audio_engine.c engine_audio, the converter words in and out), which
 * the unit tests (waveod-tests) replace with fakes: the MASTER hold from the settings record through a power cycle
 * (model/settings.c, model/io_volume.c).
 *
 *   build/host/waveod-engine-tests
 *
 * The chain is a stand-in FX loop (chain_process below): the guitar goes out of the FX send and the FX return comes
 * back on L and R, so each jack's gain shows on a converter word of its own.
 */
#include "engine/audio_engine.h"
#include "engine/chain.h"
#include "fw/settings_record.h"
#include "model/io_volume.h"
#include "model/settings.h"
#include "platform/audio.h"
#include "usb/usb_audio.h"
#include "test.h"
#include <math.h>
#include <string.h>

int test_failures, test_checks;
uint32_t test_now;

#define FRAMES AUDIO_FRAMES
#define GUITAR 268435456.0f                 /* the converters' words: 2^28, 18 dB under their full scale */
#define RETURN 134217728.0f

/* ---------------------------------------------------------------- what the engine and the settings call */

void chain_process(struct chain *c, float *io, float *aux, float **extra, int frames, int no_cab)
{
    (void)c, (void)aux, (void)no_cab;
    for (int f = 0; f < frames; f++) {     /* an FX loop: the guitar to the send, the return to the outputs */
        extra[0][2 * f] = extra[0][2 * f + 1] = io[2 * f];
        io[2 * f] = io[2 * f + 1] = extra[1][2 * f];
    }
}

void chain_bypass_all(struct chain *c) { (void)c; }
int audio_streaming(void) { return 0; }    /* the blocks run when the test asks */
uint32_t time_ms(void) { return test_now; }
uint32_t time_cycles(void) { return 0; }
int usb_audio_play(float *frames, int n)
{
    memset(frames, 0, sizeof(float) * USB_PLAY_CHANNELS * (unsigned)n);
    return 0;
}
void usb_audio_record(const float *frames, int n) { (void)frames, (void)n; }
void display_backlight(unsigned percent) { (void)percent; }
void cabir_set_in_use(int on) { (void)on; }
void safety_note_clock(int choice) { (void)choice; }
uint32_t plat_set_core_mhz(uint32_t mhz, void (*running)(uint32_t hz))
{
    (void)running;
    return mhz * 1000000u;
}

/* the settings record (fw/settings_record.h) in RAM: the flash as settings_save leaves it */
static uint8_t record[SETTINGS_RECORD_MAX];
static int record_len = -1, record_writes;

int settings_record_read(const struct preset_source *src, void *out, unsigned len)
{
    (void)src;
    memset(out, 0, len);
    if (record_len < 0)
        return -1;
    memcpy(out, record, (unsigned)record_len < len ? (unsigned)record_len : len);
    return record_len;
}

int settings_record_write(struct preset_source *src, const void *data, unsigned len)
{
    (void)src;
    memcpy(record, data, len);
    record_len = (int)len;
    record_writes++;
    return 0;
}

/* ---------------------------------------------------------------- the audio */

static struct chain chain;
static int32_t in_words[FRAMES * AUDIO_IN_WORDS], out_words[FRAMES * AUDIO_OUT_WORDS];
static int blk;

/* one block of input: a 441 Hz sine on the guitar, 1 kHz on the FX return, AUX IN silent */
static void fill(void)
{
    for (int f = 0; f < FRAMES; f++) {
        float t = (float)(blk * FRAMES + f) / (float)AUDIO_RATE;
        int32_t g = (int32_t)(GUITAR * sinf(6.2831853f * 441.0f * t));
        int32_t r = (int32_t)(RETURN * sinf(6.2831853f * 1000.0f * t));
        int32_t *w = in_words + f * AUDIO_IN_WORDS;
        w[0] = -g, w[3] = g;                /* differential: ADC0 R - ADC0 L */
        w[1] = -r, w[4] = r;
        w[2] = w[5] = 0;
    }
    blk++;
}

/* a fresh engine, playing, at block 0 */
static void boot(void)
{
    engine_init(&chain, 600000000u);
    engine_resume();
    blk = 0;
}

static struct settings fresh(void)
{
    struct settings s;
    record_len = -1;
    settings_load(&s, 0);                   /* nothing stored: the defaults */
    return s;
}

/* ---------------------------------------------------------------- the tests */

/* the loudest output word of each output (L, R, send) over n blocks, in units of the reference's peak */
static void peaks(int n, const double ref[3], double out[3])
{
    static const int word[3] = { 0, 2, 1 };
    double p[3] = { 0, 0, 0 };
    for (int b = 0; b < n; b++) {
        fill();
        engine_audio(in_words, out_words, FRAMES);
        for (int f = 0; f < FRAMES; f++)
            for (int k = 0; k < 3; k++) {
                double x = fabs((double)out_words[f * AUDIO_OUT_WORDS + word[k]]);
                p[k] = x > p[k] ? x : p[k];
            }
    }
    for (int k = 0; k < 3; k++)
        out[k] = p[k] / ref[k];
}

/* power off and on: the stored record loaded, applied, the knob read at `knob`, as app_init does */
static int power_cycle(struct settings *s, float knob)
{
    boot();
    settings_load(s, 0);
    settings_apply(s);
    return io_volume_knob(s, knob);
}

static void test_hold(void)
{
    double ref[3], p[3];
    struct settings s = fresh();

    /* the reference peaks: the defaults, MASTER at 1 */
    boot();
    io_volume_apply(&s);
    io_volume_knob(&s, 1.0f);
    peaks(40, (const double[3]){ 1, 1, 1 }, ref);

    /* the record: older records (no hold byte) read as no hold; level 0 is a hold of its own */
    s = fresh();
    s.master_hold = 1;                      /* held at 0 */
    s.master_out = MASTER_SEND;
    settings_save(&s, 0);
    struct settings t;
    settings_load(&t, 0);
    CHECK(t.master_hold == 1 && t.master_out == MASTER_SEND, "the hold at 0 read back as %d", t.master_hold);
    int hold_at = 26;                       /* after the 26 bytes of the first builds (a pad byte follows) */
    CHECK(record[hold_at] == 1 && record_len == 28, "the hold not at byte 26 of %d", record_len);
    record_len = 26;                        /* a record of the first builds of the volumes */
    settings_load(&t, 0);
    CHECK(t.master_hold == 0 && t.master_out == MASTER_SEND, "an older record held at %d", t.master_hold);
    record[hold_at] = 102;                  /* out of range */
    record_len = 28;
    settings_load(&t, 0);
    CHECK(t.master_hold == 0, "a hold out of range read as %d", t.master_hold);

    /* the example: the knob at 90, the FX send at 20, MASTER moved to Send, then the power cycled without turning
       the knob: the send stays at 20 (it would jump to 90, about +26 dB, without the hold) */
    s = fresh();
    s.io_vol[JACK_SEND] = 20;
    boot();
    settings_apply(&s);
    io_volume_knob(&s, 0.9f);
    CHECK(io_volume_target(&s, MASTER_SEND) == 1 && s.master_hold == 21, "held at %d", s.master_hold - 1);
    settings_save(&s, 0);
    int writes = record_writes;
    CHECK(power_cycle(&s, 0.9f) == 0 && s.master_hold == 21, "the hold lost in the power cycle");
    peaks(1, ref, p);                       /* the very first block: no louder than the stored state */
    CHECK(p[2] <= 0.04 * 1.001, "the send's first block at %.4f (0.04 stored)", p[2]);
    peaks(30, ref, p);
    CHECK(p[2] <= 0.04 * 1.001 && p[2] > 0.035, "the send at %.4f after the power cycle (0.04 stored)", p[2]);
    int ends = 0;
    for (float k = 0.9f; k > 0.25f; k -= 0.01f)  /* turned down towards it: still held */
        ends += io_volume_knob(&s, k);
    CHECK(ends == 0 && s.master_hold == 21, "taken over at the wrong place");
    ends += io_volume_knob(&s, 0.21f);      /* within 2 %: taken over, once */
    for (int i = 0; i < 200; i++)           /* the knob's noise around there */
        ends += io_volume_knob(&s, 0.21f + 0.03f * (float)((i * 7919) % 11 - 5) / 5.0f);
    CHECK(ends == 1 && s.master_hold == 0, "the hold ended %d times", ends);
    CHECK(record_writes == writes, "written while the knob was read");

    /* a stored hold with the knob already at that level: taken over at the first reading */
    s.master_hold = 21;
    settings_save(&s, 0);
    CHECK(power_cycle(&s, 0.205f) == 1 && s.master_hold == 0, "a hold the knob stands at kept");

    /* the knob below the hold at power on: held until turned up to it */
    s.master_hold = 51;
    settings_save(&s, 0);
    CHECK(power_cycle(&s, 0.1f) == 0, "taken over below the hold");
    CHECK(io_volume_knob(&s, 0.3f) == 0 && io_volume_knob(&s, 0.6f) == 1, "not taken over turning up past it");

    /* quiet L + R to L = R, the default: held at the quieter, and still after a power cycle */
    s = fresh();
    s.master_out = MASTER_LR;
    s.io_vol[JACK_OUT_L] = 30;
    s.io_vol[JACK_OUT_R] = 40;
    boot();
    settings_apply(&s);
    io_volume_knob(&s, 0.9f);
    io_volume_target(&s, MASTER_LR_SAME);
    CHECK(s.master_hold == 28, "L = R held at %d (0.27)", s.master_hold - 1);
    settings_save(&s, 0);
    CHECK(power_cycle(&s, 0.9f) == 0, "L = R: the hold lost");
    double lr = 0.27 * 0.27 * 1.001;
    peaks(1, ref, p);
    CHECK(p[0] <= lr && p[1] <= lr, "L = R: the first block at %.4f / %.4f", p[0], p[1]);
    peaks(30, ref, p);
    CHECK(p[0] <= lr && p[1] <= lr && p[0] > 0.0729 * 0.9, "L = R after the power cycle: %.4f / %.4f", p[0], p[1]);

    /* held at 0: silent until the knob comes down to it */
    s.master_hold = 1;
    settings_save(&s, 0);
    power_cycle(&s, 0.5f);
    peaks(10, ref, p);
    CHECK(p[0] == 0 && p[1] == 0, "held at 0: L %.4f R %.4f", p[0], p[1]);
    CHECK(io_volume_knob(&s, 0.01f) == 1, "held at 0: not taken over at the bottom");
}

int main(void)
{
    test_hold();
    printf("%d checks, %d failed\n", test_checks, test_failures);
    return test_failures ? 1 : 0;
}
