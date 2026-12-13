/*
 * Tuner: pitch of the guitar input as note, octave and cents against the A4 reference.
 *
 * While running, the engine hands over the decimated input (and mutes the output when asked); every 256
 * new samples (~12 ms) the newest are analysed (below). The cents are smoothed while the note holds; a new note
 * must be seen twice before it is shown; the display goes blank 400 ms after the last clear pitch.
 *
 * Strummed: when no single pitch is clear and several of the open strings sound (E2 A2 D3 G3 B3 E4 against the
 * reference), the reading is the six strings' (dsp/polytune.h), each with its cents. One string plucked alone is a
 * clear pitch again, and the reading goes back to the one note.
 *
 * The strummed reading can be turned off (Settings > Tuner > Six-string view, settings.tuner_mono): the strings are then
 * not analysed at all and the reading is always the one note.
 *
 * The one note reaches down to 25 Hz, a bass's lowest strings too: the input is halved again to 11.025 kHz and
 * analysed there over the last 81 ms down to 25 Hz, besides the analysis of the last 46 ms at 22.05 kHz down to
 * 52 Hz, so only the notes under 52 Hz (a bass's lowest) take longer to show (docs/tuner_low.md).
 */
#pragma once

#include <stdint.h>

#define TUNER_STRINGS 6

struct tuner_reading {
    int valid;                              /* a note is shown */
    int note;                               /* 0 = C .. 11 = B */
    int octave;                             /* scientific pitch notation: A4 = 440 Hz */
    float cents;                            /* -50 .. +50 */
    float hz;
    int strummed;                           /* several open strings sound: string[] is what to show */
    struct {
        int valid;                          /* this string sounds */
        float cents;                        /* against its open pitch, -65 .. +65 */
    } string[TUNER_STRINGS];                /* E2 A2 D3 G3 B3 E4 */
};

/* strummed: 0 leaves the six strings out (the one-note reading only) */
void tuner_start(uint16_t a4_hz, int mute, int strummed);
void tuner_stop(void);
int tuner_running(void);

/* Collect input and analyse when enough arrived; returns 1 when the reading changed. */
int tuner_poll(void);
void tuner_get(struct tuner_reading *out);

/* The in-tune light: green under 3 cents, and it stays green until the note is 6 cents off, so a reading that
   jitters around the threshold does not blink. Pass the previous result, returns the new one. */
#define TUNER_IN_TUNE   3.0f
#define TUNER_OUT_TUNE  6.0f
static inline int tuner_tuned(int tuned, float cents)
{
    float off = cents < 0.0f ? -cents : cents;
    if (off < TUNER_IN_TUNE)
        return 1;
    if (off >= TUNER_OUT_TUNE)
        return 0;
    return tuned;
}

/* The strummed view's state: one estimate at a time. `low` is polytune_get's count of the four lower
   strings, the tell that separates a strum from one string (its harmonics can light the B and the high E).
   It enters after TUNER_STRUM_IN estimates with no clear pitch and two lower strings, and leaves after as
   many with fewer than two. While two lower strings still sound it never leaves, so a strum whose strings
   decay unevenly (one momentarily clear) does not flip to the one-note view and back. */
#define TUNER_STRUM_IN 3
struct tuner_view_state {
    int strummed;
    int count;                              /* estimates in a row that say "a strum" */
    int out;                                /* and, while the strings show, in a row that say "fewer than two" */
};
static inline void tuner_view_step(struct tuner_view_state *v, int clear, int low)
{
    int sounding = low >= 2;
    if (!clear && sounding) {
        if (v->count < TUNER_STRUM_IN)
            v->count++;
        v->out = 0;
    } else if (sounding && v->strummed) {
        v->out = 0;                         /* still several strings: a momentarily clear one does not leave */
    } else if (!v->strummed || ++v->out >= TUNER_STRUM_IN) {
        v->count = 0;
        v->out = 0;
    }
    v->strummed = v->count >= TUNER_STRUM_IN;
}

/* "C", "C#", ... */
const char *tuner_note_name(int note);
