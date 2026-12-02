# Poly Synth (FX › Poly Synth)

A polyphonic synth played by the guitar, chords included. The notes played are found, and each gets a voice of its
own: real waves, a filter and an envelope per voice, a gate that opens and closes with the note. A module of its own
(`src/blocks/poly_synth.c`).

It took the place of an earlier synth whose detector read the bands of a filter bank (the Pitch Pedal's former Poly
engine, removed from the repository), and which had a second, Spectral mode on that bank: "the filter bank's"
below is that block, measured in the same runs before it went. There is no Spectral mode here.

## How

- **The partials** (`shifter/mrn.h`): the input goes down the half-band pyramid of the multi-resolution vocoder
  (`shifter/mrv.h`, docs/poly_shift.md) to five rates, a tier per octave of the input, the lowest holding
  everything under 269 Hz. Every step of the detector (two blocks, 2.9 ms) each tier takes a frame of its newest
  samples under a window and a 256-point FFT. Only the magnitudes are used:
  - a peak is a bin above both its neighbours, in the tier's own octave (50 Hz .. 5 kHz in all);
  - its frequency is the top of the parabola through its three log magnitudes;
  - its amplitude comes from the power of its five bins, the window's main lobe: in the pitchlab prototype of
    this analysis a tone swept from 100 Hz to 6.4 kHz read within 0.2 dB all the way, the tiers' edges included;
  - a partial at an edge is in both tiers: two peaks within 2 % from neighbour tiers are one, the stronger;
  - what is 45 dB under the loudest is left out, and of the rest the strongest 40 go on.
  No phases, no frequency from a bin's turn, nothing kept from one frame to the next but the samples.
- **The windows** (`mrn_tab.h`, tools/gen_mrn.py): a sine rise and a short fall over the newest samples, as the
  vocoder's analysis windows. The three highest tiers look at their 256 samples, the two lowest at their newest
  128 (46 ms and 93 ms). With all 256 an old note stayed in a low tier's frame for some 100 ms after it was
  damped, and the detector went on finding it: 59 ghost notes a minute on the synthetic material against 14 with
  the short windows (the filter bank's detector: 20).
- **The notes** (`shifter/mf0.h`), E2..E6, from those partials. It was researched in pitchlab (`mf0.py`,
  `mf0_real.py`, `mf0n_sweep.py`) on labelled DIs of the user's (chords, power chords, an arpeggio, a scale).
  - Each candidate's salience sums its 16 harmonics' partials (the largest within 3.5 % of each) with Klapuri's
    weights. The best is taken and its partials lowered by the smooth envelope of its harmonics, then the next, up
    to 6.
  - It stops under 0.48 of the first salience. A candidate an octave (or 19, 24, 28 semitones) above a note taken
    needs 0.8, and one 1..2 semitones from it needs 0.7, unless it already sounds.
  - Then the notes are checked again from the lowest up: an octave that is only a bass's 2nd harmonic drops out.
  - **Over time** (every two blocks): a note found counts up, else down. It starts after 8.7 ms and ends after
    17 ms without it. Notes that sound are favoured (their salience x 1.75) and need less to stay (0.22).
  - **A pick** opens a 40 ms window without that favour, where a new note needs 14.5 ms: the errors left on single
    notes were in the attack's first ~75 ms, while the partials settle. At the window's end, what it never found
    ends.
- **The picks** (the Synth's test): the input's first difference peaks 3 times over its 50 ms mean while the level
  rises (1.3 times its 30 ms mean), above -54 dBFS. At most one each 50 ms.
- **The gate:** the notes come only from playing. The detector's tests are relative, so a finger sliding on the
  strings, the pick touching them, or the noise between notes look to it like any other spectrum.
  - The input's peak follower (the pick test's, 150 ms release) must be at Gate or above for a note to start, and
    within 30 dB of the loudest of late (a hold falling 20 dB a second): touches while playing are far under the
    notes.
  - Every note ends 14 dB under Gate.
  - Tests: 25 ms bursts of band-passed noise at -65 dBFS in silence start nothing (with the gate at -90 they do);
    bursts at -55 dBFS under a C chord at -20 add no note.
- **The work is split** over the detector's two blocks: the three lowest tiers' frames and the partials in the
  block where it takes them, the two highest tiers' frames in the other (they are then one block old).
- **The voices:** up to six. A note gone releases its voice; a new note takes a free voice, else the quietest
  releasing one, else the oldest.
  - Oscillators: the Synth's band-limited (PolyBLEP) Saw, Square, Pulse 25 % and Soft (a triangle); a second one
    Detune cents apart; a square Sub an octave below.
  - Filter: the Synth's 4-pole ladder (zero-delay feedback, soft-clipped input) per voice, its cutoff moved every
    16 samples (60 Hz .. 11 kHz), and a filter envelope per voice (Env Amt up to 6 octaves, falling with Decay),
    struck when its note starts and at every pick.
  - Level: the input's level through Sustain (a compressor towards -40 dBFS RMS, up to +24 dB, gated under
    -60 dBFS), the same for all voices.
- **Latency:** a note sounds ~37 ms after its pick (the median on synthetic plucks; nine in ten within 75 ms). The
  signal passes without delay.

## The block

| Knob | Range | Default | |
|---|---|---|---|
| Dry | 0..100 % | 0 | the signal |
| Wave | Saw, Square, Pulse, Soft | Saw | |
| Sub | 0..100 % | 0 | a square an octave below |
| Detune | 0..50 ct | 10 | two oscillators this far apart (0: one) |
| Cutoff | 0..100 % | 30 | 60 Hz .. 11 kHz |
| Resonance | 0..100 % | 40 | |
| Env Amt | 0..100 % | 60 | 0..6 octaves |
| Decay | 10..2000 ms | 300 | the filter's envelope |
| Attack | 0..500 ms | 5 | the voices' swell |
| Release | 10..2000 ms | 150 | |
| Sustain | 0..100 % | 60 | |
| Gate | -90..-30 dB | -60 | the input's peak a note needs to start |
| Level | -20..+20 dB | 0 | the block's output |

- The input is mono (left and right averaged). The synth goes to both sides; the signal keeps its own stereo.
- Bypassed it passes the signal after a 5 ms fade. The analysis and the voices start afresh when it comes back.
- Memory: 36 KB of state (OCRAM: the tiers' samples and windows, the detector's scratch, six voices), no buffer;
  22 KB of code (the filter bank's block: 46 KB).
- Blocks of 64 frames only.

## Against the filter bank's detector

Both detectors in one run (pitchlab `mf0n_sweep.py`: the firmware's headers through `c/mf0c.dll` and a build of
`c/synth2/mf0n_dll.c`), on the user's labelled DIs (precision / recall):

| Recording | The filter bank's detector | Poly Synth |
|---|---|---|
| chords (pitch classes) | 0.972 / 0.845 | 0.975 / 0.855 |
| power chords | 0.959 / 0.978 | 0.967 / 0.970 |
| arpeggio | 0.985 / 0.760 | 0.922 / 0.717 |
| arpeggio, without the low E under the B (below) | 0.987 / 0.760 | 0.993 / 0.717 |
| scale (exact notes) | 0.848 / 0.923 | 0.952 / 0.967 |
| the scale: a held note found after | 71 ms | 62 ms |
| note starts a second / notes under 30 ms a second (mean of the four) | 6.8 / 1.1 | 6.0 / 1.2 |

On the synthetic plucked material (known notes; the mean of three draws of it):

| | The filter bank's | Poly Synth |
|---|---|---|
| exact notes: precision / recall | 0.951 / 0.594 | 0.971 / 0.586 |
| pitch classes: precision / recall | 0.989 / 0.944 | 0.993 / 0.904 |
| a note after its pick: median, 90 % | 39 ms, 73 ms | 37 ms, 74 ms |
| notes never found | 38.0 of 138 | 38.7 of 138 |
| ghost notes a minute | 19 | 9 |

And on 52 plucked chords and notes (the check's seven, major and minor triads and fifths on fifteen roots, single
notes), the share of the time a note that is not played sounds: 3.1 % with the filter bank's detector, 4.1 % here
(an octave under a played note: 0 and 0.9 %); of the notes played, 96 % found by both.

- **The thresholds** (`MF_STOP` 0.48, `MF_KEEP` 0.22, `MF_BONUS` 0.75, `MF_COMP` 0.8 in mf0.h; the ones tuned for
  the filter bank's bands were 0.45, 0.25, 1.0, 0.7): a note is taken down to 0.48 of the first one's salience, one that sounds stays down
  to 0.22 and is favoured by 1.75 instead of 2, and the partials' amplitudes are compressed less. Found by
  sweeps over the DIs and the synthetic material: one threshold at a time, then grids of these four (the counts
  over time, the pick's window, the floor and the other bars were best left alone). The filter bank's values
  were close: with them this front end gave chords 0.967 / 0.853, the scale 0.942 / 0.967, synthetic classes
  0.990 / 0.922, the slowest tenth of the notes after 91 ms, 12 ghosts a minute, 6.9 % of the time a note not
  played on the 52 chords. So the retune buys precision, fewer ghosts and the slow notes' start for a little
  recall (0.904 against 0.922 on the synthetic chords; an open E chord of six strings keeps two of its notes
  where it kept three).
- **The trap in tuning it:** every score but the scale's counts pitch classes, and a lower `MF_STOP` (0.38 .. 0.42,
  the best by those scores) puts a note an octave under the root of a plain triad for most of its length: the
  class is right, the note is not played. The 52 chords are there for that (32 % of the time with 0.38), and the
  exact-note precision.
- **The exact notes on the chord DIs** (their truth is pitch classes only, so the table above cannot tell; pitchlab
  `mf0n_segs.py` lists the notes held in each labelled segment, before and after the retune):
  - gone: a fourth under the root of two of the nine power chords (F#2 under B5, G2 under C5, there 60 % of the
    time before) and a G2 under two C chords (26 %);
  - moved up an octave: the bass of two of the twelve open chords (C3 to C4 in the first C, A2 to A3 in an A),
    where the filter bank's detector has no root in the bass either;
  - new: the open E2 of the E minor chord, 21 % of the time (it is played).
  So the retune also trades two bass roots for the wrong notes under the power chords. Exact-note truth for the
  chord DIs (the shapes are known) would be the next thing to tune on.
- On six recordings that had no part in the tuning (no truth for them): 9.0 note starts and 2.2 notes under 30 ms
  a second, as before the retune (9.2 and 2.2); the filter bank's detector 9.2 and 1.9. The tuning was scored on
  the same four DIs it is reported on.
- **The arpeggio's precision** is lower by one note: under the B arpeggio the low E string still rings from the E
  before it (its fundamental 11 dB under the loudest partial, 21 dB two seconds later), and this detector finds
  it where the filter bank's found it for a moment. The note is in the signal; a voice plays it as loud as the
  others. The user heard it with the first thresholds (2026-12-02) and it does not bother. A voice's level by its
  note's own level would be the remedy, not built.
- The arpeggio's and the power chords' recall stay a little under the filter bank's (0.717 against 0.760, 0.970
  against 0.978).
- **Not solved: close triads on the lowest roots.** A plucked A2 or B flat 2 triad (major or minor) gets a note a
  third or a fourth under its root for 7 to 57 % of its length (before the retune: 21 to 71 %): its partials are
  20 to 30 Hz apart, too close for the lowest tier's short frame. From B2 up no triad of the 26 tried has one.
  The filter bank's detector has wrong notes in four of those 30 triads too (inside the chord, not under it).
- A limit of 72 partials instead of 40 changes nothing; a test of a peak's sharpness against the bins two away
  helped chords and the arpeggio and cost the scale and the starts: left out.
- The output level against the filter bank's block on the same recordings and knobs: within 0.2 dB on the chords, 1.0 dB
  lower on the scale.
## Cost

On the pedal (tools/bench.py, 2000 blocks, the bench's plucked notes), the filter bank's block (its Notes mode)
in the same run:

| Setting | Poly Synth: median | 99th percentile | largest block | The filter bank's: median | largest |
|---|---|---|---|---|---|
| the defaults (Detune 10) | 86.3k (9.9 %) | 146.7k | 159.8k (18.4 %) | 133.7k (15.4 %) | 213.6k (24.5 %) |
| Detune 0 | 82.3k (9.5 %) | 135.2k | 150.3k (17.3 %) | | |
| Sub 50 | 94.9k (10.9 %) | 169.2k | 179.1k (20.6 %) | | |

In a chain on the pedal (the block, an amp and a cab in a preset; 20 s of a guitar DI sent into the chain over
USB; `tools/bench.py --profile`, docs/poly_shift.md), the filter bank's block in the same chain beside it. The
DI keeps all six voices busy, which the bench's single plucked notes do not: a voice with its ladder is the larger
part of the cost here.

| Setting | Poly Synth: mean | largest block | The filter bank's: mean | largest block |
|---|---|---|---|---|
| the defaults (Detune 10) | 168.8k (19.4 %) | 224.3k (25.8 %) | 233.1k (26.8 %) | 290.9k (33.4 %) |
| Detune 0 | 157.6k (18.1 %) | 214.0k (24.6 %) | | |
| Sub 50 | 191.9k (22.0 %) | 247.6k (28.4 %) | 254.9k (29.3 %) | 316.2k (36.3 %) |

`tools/check_poly_synth.py`: the module is the PC build bit for bit (the defaults; Pulse with Sub and resonance;
wave, sub, detune, filter and envelope turned; bypass); a scale of 20 plucked notes comes out on its notes; triads
and open chords put 97..100 % of their output in the chord's pitch classes; 26 triads from B2 up leave nothing
under their lowest note (with `MF_STOP` 0.38 fourteen of them do, up to 46 % of the output's power); touches of
noise at -65 dBFS start nothing, and 35 dB under a ringing chord add nothing; the filter's envelope; the level; the
cost in Unicorn.
