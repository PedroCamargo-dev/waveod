# Scale Harmony (FX › Scale Harmony)

Two voices a third, a fifth, ... above or below the note played, in a key and scale: the interval follows the
scale, so a third up from C in C major is E (+4) and from D it is F (+3). For single-note lines; Poly Harmony
(docs/poly_harmony.md) is the one for chords, at fixed intervals. A module like the other own blocks
(`src/blocks/scale_harmony.c`), in the update file by default (docs/blocks.md).

## How

- **The note:** the Synth's tracker (`synth/track.h`, docs/synth.md) at 1/8 of the rate (5512 Hz, lags 4..90:
  1378..61 Hz). That is a quarter of its cost at the Synth's 1/4; the voices need the note's semitone, not its
  cents. The tracker's constants can be set by the block that includes it; the Synth keeps its own.
  - A note is the nearest semitone of a clear estimate (clarity 0.7, above -70 dBFS RMS).
  - A new note is taken after two agreeing estimates (~3 ms), 0.25 st past the half-way to it (bends and vibrato
    do not flicker).
  - Only the pitch class matters, so the tracker's octave errors do not change the interval.
  - Without a clear pitch (between notes, a chord, the noise of a pick) the last interval holds. Until the first
    note the voices are silent.
- **The interval:** the note's place in the scale, moved by the voice's steps. A note outside the scale (a passing
  note, a blue note) is moved by as much as the scale's note below it. A new interval glides over ~5 ms.
- **The voices:** a splice shifter each (`shifter/splice.h`, the Pitch Pedal's Mono, docs/pitch_pedal.md), on its
  own lines. A voice at Level 0 rests, and starts afresh when it comes back.

## The block

| Knob | Values | Default | |
|---|---|---|---|
| Dry | 0..100 % | 100 | the signal |
| Key | C .. B | C | |
| Scale | Major, Minor, Dorian, Phrygian, Lydian, Mixolydian, Locrian, Harm Minor, Mel Minor | Major | Minor is the natural minor, Mel Minor the ascending melodic |
| V1 Interval | -Oct, -7th .. -2nd, +2nd .. +7th, +Oct | +3rd | scale steps |
| V1 Level | 0..100 % | 70 | 0 = off |
| V1 Pan | -100..+100 | 0 | balance: 0 is both sides at full level |
| V2 Interval | as V1 | +5th | |
| V2 Level | 0..100 % | 0 | off |
| V2 Pan | -100..+100 | 0 | |
| Level | -20..+20 dB | 0 | the block's output |

- The input is mono (left and right averaged). The signal keeps its own stereo; the voices are panned.
- Bypassed it passes the signal after a 5 ms fade. The tracker and the voices start afresh when it comes back.
- Memory: 31 KB state (OCRAM: the tracker, the splices, their decimated lines), 32 KB buffer (the two lines).

## Measured

- **Intervals:** melodies of plucked tones in six keys, scales and intervals (C Major +3rd with a C# passing,
  A Minor -3rd with a G#, G Mixolydian +5th, D Harm Minor +6th, E Major -Oct, F Lydian +Oct): every note's voice
  within 4 cents of the scale's note.
- **After a note change** the voice is on the new note (within 40 cents) after 11 ms (median), 23 ms at most:
  the tracker's estimates plus the glide.
- **On recordings** (a YIN judge on the dry signal and on the voice, Dry 0): the voice is the scale's note in
  96..99.7 % of the frames with a clear pitch, 99..100 % within held notes. The rest is the start of a note.
  - Violin, E Major +3rd: 99.7 %.
  - Blues solo, G Mixolydian +3rd: 99.3 %.
  - A clean guitar line, D Minor +3rd / -3rd: 96.2 / 97.1 %.

Cost on the pedal (tools/bench.py, its plucked test notes):

| Voices | Median | 99th percentile | Max | CPU (median) |
|---|---|---|---|---|
| none (the tracker) | 23k | 23k | 23k | 2.6 % |
| V1 +3rd | 41k | 133k | 137k | 4.7 % |
| V1 +3rd, V2 +5th | 61k | 169k | 262k | 7.0 % |
| V1 +3rd, V2 -Oct | 60k | 165k | 239k | 6.9 % |

The largest blocks are the splices' searches for a jump, both voices' in the same block at worst.

`tools/check_scale_harmony.py` checks the module against its PC build bit for bit (the defaults, two panned
voices in A Minor, key, scale, intervals and voices turned, bypass), the intervals and the time to a new note on
the melodies above, and the cost in Unicorn.
