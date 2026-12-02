# Poly Octave (FX › Poly Octave)

Octaves below and above the signal that follow chords, on the multi-resolution vocoder of Poly Shift
(`shifter/mrv.h`, docs/poly_shift.md). A module of its own (`src/blocks/poly_octave.c`).

It took the place of an earlier octaver built on a filter bank (the Pitch Pedal's former Poly engine, removed
from the repository): "the filter bank's" below is that block, measured in the same runs before it went.

## How

The engine analyses the input once: five tiers, each with its frames, its peaks and their regions. A voice is one
more copy of every region into the tier's output spectrum, moved by its own ratio and turned by its own angle
(`MV_VOICES` 4: -2, -1, +1 and +2 octaves, at the levels of the knobs). The four copies add up in the same
spectrum, so the voices share the inverse transform, the overlap and the pyramid on the way up. With the filter
bank every voice had a synthesis of its own.

- **A voice at 0 %** is not made: no copy, no angle kept.
- **Output rates:** a tier's shifted band must stay under half its rate (docs/poly_shift.md). With Up 1 the
  highest tier comes out at twice its rate; with Up 2 the other four do, and the highest stops at 10 kHz. The
  block follows the knobs, and the engine changes over while it plays (`mv_set_mul`): the frames' overlap and
  what is queued are brought to the new rate (a line between the samples, or every other one), the analysis goes
  on. Switching Up 1 or Up 2 in and out leaves no step larger than the signal's own.
- **Level:** the voices' sum is matched to what their levels ask of the input's power (150 ms envelopes, within
  -6 .. +4 dB). The engine alone comes out 0.3 to 2 dB low on chords, the octaves below most (their regions are
  squeezed with the spectrum).
- **Latency:** the voices come 6 ms (above 2.2 kHz) to 23 / 35 / 48 ms (below 270 Hz, by Response) after the
  signal, which passes without delay.

## The block

| Knob | Range | Default | |
|---|---|---|---|
| Dry | 0..100 % | 100 | the signal |
| Sub 2 | 0..100 % | 0 | two octaves below |
| Sub 1 | 0..100 % | 100 | one octave below |
| Up 1 | 0..100 % | 0 | one octave above |
| Up 2 | 0..100 % | 0 | two octaves above |
| Level | -20..+20 dB | 0 | the block's output |
| Response | Fast / Medium / Smooth | Medium | the low tiers' fall, as in Poly Shift |

- The input is mono (left and right averaged). The voices go to both sides; the signal keeps its own.
- Bypassed it passes the signal after a 5 ms fade and the engine rests; switched on, it starts from silence.
- Memory: 45 KB of state (OCRAM: the engine's 40 KB and three more voices' angles), no buffer; 25.7 KB of code.
- Blocks of 64 frames only.

## Measured

On the pitchlab bench (bench2's signals, each voice alone; the energy off the expected partials, dB;
`mrc_oct.py`):

| Signal | Sub 2 | Sub 1 | Up 1 | Up 2 |
|---|---|---|---|---|
| single notes (E2, G3, E4) | -26..-32 | -32..-35 | -29..-41 | -28..-43 |
| E5 power chord | -15 | -20 | -19 | -18 |
| open G | -14 | -16 | -16 | -12 |
| Em7 | -14 | -15 | -13 | -12 |
| A minor, 5th fret | -19 | -21 | -19 | -18 |
| D, high | -14 | -18 | -17 | -16 |

Four voices at once against the sum of each alone: within -38 dB (the hold of a partial past a tier's top
follows the largest ratio that sounds).

Cost on the pedal (tools/bench.py, 1000 blocks, the bench's signal), against the filter bank's in the same run:

| Voices | Poly Octave: median | largest block | The filter bank's |
|---|---|---|---|
| Sub 1 (the defaults) | 78.2k (9.0 %) | 102.9k (11.8 %) | 124.0k (14.2 %) |
| Sub 1 + Up 1 | 94.4k (10.8 %) | 123.3k (14.2 %) | 183.7k (21.1 %) |
| all four | 100.7k (11.6 %) | 141.7k (16.3 %) | 270.1k (31.0 %) |

With a cold cache: 85.7k / 102.6k / 108.5k (medians), the largest block 110.7k / 130.3k / 150.0k (17.2 %). The
filter bank's blocks all cost the same; the vocoder's follow the frames (docs/poly_shift.md), which is why its
largest block stands out.

In a chain on the pedal (the block, an amp and a cab in a preset; 20 s of a guitar DI sent into the chain over
USB; `tools/bench.py --profile`, docs/poly_shift.md), the filter bank's in the same chain beside it:

| Voices | Poly Octave: mean | largest block | The filter bank's: mean | largest block |
|---|---|---|---|---|
| Sub 1 (the defaults) | 95.6k (11.0 %) | 124.1k (14.3 %) | 146.9k (16.9 %) | 159.9k (18.4 %) |
| Sub 1 + Up 1 | 113.8k (13.1 %) | 144.0k (16.5 %) | 209.2k (24.0 %) | 220.9k (25.4 %) |
| all four | 124.2k (14.3 %) | 163.3k (18.8 %) | 299.4k (34.4 %) | 313.1k (36.0 %) |

`tools/check_poly_octave.py`: the module is the PC build bit for bit (the defaults, all voices, voices switched
on and off while it plays, the Response changed, bypass); each voice of a 220 Hz tone within 0.01 cents and
0.01 dB.
