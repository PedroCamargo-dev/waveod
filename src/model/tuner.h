/*
 * Tuner: pitch of the guitar input as note, octave and cents against the A4 reference.
 *
 * While running, the engine hands over the decimated input (and mutes the output when asked); every 256
 * new samples (~12 ms) the newest are analysed (below). The cents are smoothed while the note holds; a new note
 * must be seen twice before it is shown; the display goes blank 400 ms after the last clear pitch.
 *
 * The six open strings (E2 A2 D3 G3 B3 E4 against the reference) are read together and given every so many
 * estimates (dsp/polytune.h); the screen shows them when the tuner's view is TUNER_POLY, or the one note when it
 * is TUNER_NEEDLE / TUNER_STROBE (model/settings.h). The reading does not decide the view, and the strings cost
 * nothing while a one-note view is up.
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
    struct {
        int valid;                          /* this string sounds */
        float cents;                        /* against its open pitch, -65 .. +65 */
    } string[TUNER_STRINGS];                /* E2 A2 D3 G3 B3 E4 */
};

void tuner_start(uint16_t a4_hz, int mute, int view);    /* view: TUNER_NEEDLE / TUNER_STROBE / TUNER_POLY */
void tuner_set_view(int view);              /* the screen's view changed while the tuner is open */
void tuner_set_mute(int mute);              /* silence (or pass) the output while the tuner is open */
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

/* "C", "C#", ... */
const char *tuner_note_name(int note);
