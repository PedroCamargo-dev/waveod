#include "model/tuner.h"
#include "dsp/pitch.h"
#include "dsp/polytune.h"
#include "engine/audio_engine.h"
#include "platform/time.h"
#include <string.h>
#include "platform/sdram.h"

#define HOP          256                    /* new samples between estimates */
#define MIN_CLARITY  0.80f
#define HOLD_MS      400
#define SMOOTH       0.35f                  /* weight of a new estimate while the note holds */
#define STRUM_EVERY  4                      /* the strummed reading is given every so many estimates (46 ms) */

static struct {
    int running;
    float a4;
    float buf[PITCH_N];
    int fresh;                              /* samples received since the last estimate */
    int candidate, candidate_count;         /* a different note waiting for confirmation (midi number) */
    int shown_midi;
    uint32_t seen_at;
    struct tuner_reading r;
    struct polytune strings;
    struct tuner_view_state view;           /* the strummed / one-note view and its hysteresis */
    int strum_tick;
    int strummed_on;                        /* the six strings are analysed (tuner_start) */
} t SDRAM_BSS;

static const char *const names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

const char *tuner_note_name(int note)
{
    return note >= 0 && note < 12 ? names[note] : "-";
}

void tuner_start(uint16_t a4_hz, int mute, int strummed)
{
    memset(&t, 0, sizeof t);
    t.a4 = a4_hz ? (float)a4_hz : 440.0f;
    t.running = 1;
    t.strummed_on = strummed != 0;
    t.shown_midi = -1;
    polytune_init(&t.strings, t.a4);
    engine_set_mute(mute);
    engine_tuner_feed(1);
}

void tuner_stop(void)
{
    engine_tuner_feed(0);
    engine_set_mute(0);
    t.running = 0;
}

int tuner_running(void)
{
    return t.running;
}

static int analyse_note(const struct pitch_result *pr, uint32_t now);

static int round_int(float v)
{
    return (int)(v >= 0 ? v + 0.5f : v - 0.5f);
}

/* The strummed reading. clear: this estimate found one clear pitch (a string alone: the one-note reading is the
   one to show). Which view to show is tuner_view_step's (model/tuner.h): it trusts the four lower strings, not
   every string, so a lone string's harmonics on the B and the high E do not pass for a strum. */
static int analyse_strings(int clear)
{
    struct polytune_string s[POLYTUNE_STRINGS];
    int low = polytune_get(&t.strings, s);
    tuner_view_step(&t.view, clear, low);
    int strummed = t.view.strummed, changed = strummed != t.r.strummed;
    t.r.strummed = strummed;
    if (!strummed)
        return changed;
    if (!changed && ++t.strum_tick < STRUM_EVERY)
        return 0;
    t.strum_tick = 0;
    for (int i = 0; i < POLYTUNE_STRINGS; i++) {
        t.r.string[i].valid = s[i].valid;
        t.r.string[i].cents = s[i].cents;
    }
    return 1;
}

static int analyse(void)
{
    struct pitch_result p;
    pitch_detect(t.buf, &p);
    uint32_t now = time_ms();
    int clear = p.hz > 0 && p.clarity >= MIN_CLARITY;
    if (t.strummed_on && analyse_strings(clear))
        return 1 | analyse_note(&p, now);
    return analyse_note(&p, now);
}

static int analyse_note(const struct pitch_result *pr, uint32_t now)
{
    struct pitch_result p = *pr;
    if (p.hz <= 0 || p.clarity < MIN_CLARITY) {
        if (t.r.valid && now - t.seen_at > HOLD_MS) {
            t.r.valid = 0;
            t.shown_midi = -1;
            return 1;
        }
        return 0;
    }
    float midi = 69.0f + 12.0f * pitch_log2(p.hz / t.a4);
    int n = round_int(midi);
    float cents = (midi - (float)n) * 100.0f;
    if (n != t.shown_midi) {
        /* a new note: show it once it is seen twice in a row (or at once when nothing is shown) */
        if (t.shown_midi >= 0 && (n != t.candidate || ++t.candidate_count < 2)) {
            if (n != t.candidate) {
                t.candidate = n;
                t.candidate_count = 1;
            }
            return 0;
        }
        t.shown_midi = n;
        t.r.cents = cents;
        t.r.hz = p.hz;
    } else {
        t.r.cents += SMOOTH * (cents - t.r.cents);
        t.r.hz += SMOOTH * (p.hz - t.r.hz);
    }
    t.candidate_count = 0;
    t.seen_at = now;
    t.r.valid = 1;
    t.r.note = ((n % 12) + 12) % 12;
    t.r.octave = n / 12 - 1;
    return 1;
}

int tuner_poll(void)
{
    if (!t.running)
        return 0;
    float in[HOP];
    int changed = 0, n;
    while ((n = engine_tuner_read(in, HOP)) > 0) {
        if (engine_tuner_gap() && t.strummed_on)
            polytune_reset(&t.strings);         /* samples were lost: the frames before them do not go on */
        if (t.strummed_on)
            polytune_feed(&t.strings, in, n);   /* off: the strings cost nothing */
        memmove(t.buf, t.buf + n, sizeof(float) * (PITCH_N - n));
        memcpy(t.buf + PITCH_N - n, in, sizeof(float) * n);
        t.fresh += n;
        if (t.fresh >= HOP) {
            t.fresh = 0;
            changed |= analyse();
        }
    }
    if (t.r.valid && time_ms() - t.seen_at > HOLD_MS) {
        t.r.valid = 0;
        t.shown_midi = -1;
        changed = 1;
    }
    return changed;
}

void tuner_get(struct tuner_reading *out)
{
    *out = t.r;
}
