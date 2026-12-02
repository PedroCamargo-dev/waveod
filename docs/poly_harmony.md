# Poly Harmony (FX › Poly Harmony)

Two voices at fixed intervals over the signal, which follow chords as well as single notes, on the
multi-resolution vocoder of Poly Shift (`shifter/mrv.h`, docs/poly_shift.md). A module of its own
(`src/blocks/poly_harmony.c`).

It took the place of an earlier harmonizer built on a filter bank (the Pitch Pedal's former Poly engine, removed
from the repository): "the filter bank's" below is that block, measured in the same runs before it went.

## How

- **Voices:** the engine analyses the input once; each voice is one more copy of every partial's bins into the
  tier's output spectrum, moved by its own ratio and turned by its own angle (`MV_VOICES` 2). A voice at 0 % is
  not made.
- **Left and right** (`MV_CH` 2): a voice has a level in each output. While the voices' left and right levels
  are the same (both in the middle, the default), one output is made and goes to both sides. A voice panned
  away needs a second one. The engine starts it as a copy of the first (`mv_set_channels`: until then the two
  were the same, so nothing steps), and the block stops it 186 ms after the voices came back to the middle, when
  the two are the same once more.
  - While the voices that sound sit at the same place (one voice, or two with the same Pan), the two outputs
    are one synthesis at that place's two levels (`share`): a frame's inverse transform serves both, and each
    output overlaps it at its level. Two voices at different places need an inverse transform per output.
- **Formant (On)** (`MV_FORMANT`): a shifted partial carries the input's spectral envelope from where it was (f)
  to where it lands (r f). Each region of a voice gets sqrt(E(r f) / E(f)), within ±12 dB, so the resonances stay
  where they were and only the partials move: a fifth up does not sound smaller, a fourth down not boomy.
  - The envelope: the power of 46 bands, six to the octave from 42 Hz (the tiers' edges are band edges; each
    tier gives its own bands at its frames), smoothed over 30 ms, then averaged over the bands within
    max(200 Hz, 0.16 f) either side. Silence (60 dB under its top) does not steer it.
  - The correction shapes, it does not scale: each voice's gain is normalised by the power it would have had
    without it (over ~150 ms).
- **Output rates:** as in Poly Octave, the tiers' rates follow the highest voice that sounds (any shift up: the
  highest tier at twice its rate; above an octave: the other four) and change while it plays.
- **Glide:** an Interval or a Fine turned glides over ~5 ms; a frame takes the ratio of its block.
- **Level:** the voices' sum, both sides, is matched to what their levels ask of the input's power (150 ms
  envelopes, within -6 .. +4 dB).
- **Latency:** the voices come 6 ms (above 2.2 kHz) to 23 / 35 / 48 ms (below 270 Hz, by Response) after the
  signal, which passes without delay.

## The block

| Knob | Range | Default | |
|---|---|---|---|
| Dry | 0..100 % | 100 | the signal |
| V1 Interval | -24..+24 st | +7 | voice 1 |
| V1 Fine | -50..+50 ct | 0 | 0 st and a few cents doubles the signal |
| V1 Level | 0..100 % | 70 | |
| V1 Pan | -100..+100 | 0 | balance: 0 is both sides at full level |
| V2 Interval | -24..+24 st | +12 | voice 2 |
| V2 Fine | -50..+50 ct | 0 | |
| V2 Level | 0..100 % | 0 | off |
| V2 Pan | -100..+100 | 0 | |
| Formant | Off / On | On | the correction above |
| Level | -20..+20 dB | 0 | the block's output |
| Response | Fast / Medium / Smooth | Medium | the low tiers' fall, as in Poly Shift |

- The input is mono (left and right averaged). The signal keeps its own stereo; the voices are panned.
- Bypassed it passes the signal after a 5 ms fade and the engine rests; switched on, it starts from silence.
- Memory: 49 KB of state (OCRAM), no buffer; 32 KB of code. Blocks of 64 frames only.

## Measured

On the pitchlab bench (`mrc_harm.py`, outside this repository):

- **Left and right:** with the same levels the two outputs and the single one are the same, sample for sample;
  with the voices panned hard apart each side is its voice alone, sample for sample. The second output started
  and stopped while it plays leaves no step larger than the signal's own.
- **Formant:** a harmonic tone of 110 Hz through resonances at 800 and 2400 Hz (its envelope peaks at 751 and
  2421 Hz).

  | Interval | Off: the envelope's peaks | On |
  |---|---|---|
  | a fifth up | 1151, 3533 Hz | 729, 2441 Hz |
  | a fourth down | 546, 1729 Hz | 658 Hz |
  | an octave up | 1552 Hz | 681, 2513 Hz |

  The level with the correction on is within 0.8 dB of off.
- **Purity of a voice:** the engine's at that ratio (docs/poly_shift.md, docs/poly_octave.md).
- **One synthesis for two outputs:** against a transform per output, the same sound within -138 dB (one voice
  panned, two at the same place, and voices coming in elsewhere and leaving while it plays).

Cost on the pedal (tools/bench.py, 1000 blocks, the bench's signal), against the filter bank's in the same run:

| | Median | Largest block | Cold: median | Cold: largest | The filter bank's |
|---|---|---|---|---|---|
| one voice (the defaults) | 95.6k (11.0 %) | 126.6k (14.5 %) | 103.8k (11.9 %) | 132.6k (15.2 %) | 142.6k (16.4 %), cold 166.8k (19.2 %) |
| one voice, panned | 104.3k (12.0 %) | 133.8k (15.4 %) | 112.8k (13.0 %) | 142.0k (16.3 %) | |
| two voices, the middle | 101.8k (11.7 %) | 139.2k (16.0 %) | 109.9k (12.6 %) | 145.6k (16.7 %) | cold 228.5k (26.2 %) |
| two voices, left and right | 135.2k (15.5 %) | 178.0k (20.4 %) | 143.2k (16.4 %) | 186.3k (21.4 %) | |
| the same, Formant Off | 126.7k (14.6 %) | 163.0k (18.7 %) | 134.8k (15.5 %) | 169.7k (19.5 %) | |

The filter bank's blocks all cost the same; the vocoder's follow the frames (docs/poly_shift.md), which is why its
largest block stands out: with one voice it is 11 % under the filter bank's every block, and the larger gain is in
the average and with two voices.

In a chain on the pedal (the block, an amp and a cab in a preset; 20 s of a guitar DI sent into the chain over
USB; `tools/bench.py --profile`, docs/poly_shift.md), the filter bank's in the same chain beside it:

| | Poly Harmony: mean | largest block | The filter bank's: mean | largest block |
|---|---|---|---|---|
| one voice (the defaults) | 115.8k (13.3 %) | 146.7k (16.9 %) | 164.2k (18.9 %) | 176.8k (20.3 %) |
| one voice, panned | 125.6k (14.4 %) | 159.0k (18.3 %) | | |
| two voices, the middle | 123.9k (14.2 %) | 158.5k (18.2 %) | 228.7k (26.3 %) | 241.3k (27.7 %) |
| two voices, left and right | 161.1k (18.5 %) | 201.4k (23.1 %) | 228.4k (26.2 %) | 241.0k (27.7 %) |
| the same, Formant Off | 150.5k (17.3 %) | 189.4k (21.8 %) | | |

`tools/check_poly_harmony.py`: the module is the PC build bit for bit (the defaults, voices panned apart and
back, one voice panned with the other coming in elsewhere and leaving, the Response changed, two panned voices, intervals turned with voices and Formant switched, doubling,
bypass); the intervals within 3 cents; the formant correction (the envelope's peak of a fifth up stays under
950 Hz with it, moves above 1050 Hz without).
