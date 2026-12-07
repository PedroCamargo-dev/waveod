# Poly Shift (FX › Poly Shift)

A pitch shifter for chords on an expression pedal, 100 % wet by default. A module like the other own blocks
(`src/blocks/poly_shift.c`, the engine in `src/blocks/shifter/mrv.h`, its tables from `tools/gen_mrv.py`). It
shares nothing with the Pitch Pedal's engine (the splice): a block of its own, 24.8 KB of code.

"The filter bank" in the comparisons below is the engine this one took the place of: a bank of 58 band filters,
each band shifted on its own, which the Pitch Pedal had as its Poly mode and four other blocks were built on. It
was removed from the repository; the numbers are from the same runs, before it went.

## The engine: a multi-resolution vocoder (`shifter/mrv.h`)

Telling the notes of a chord apart takes a long look at the signal: two partials 20 Hz apart need about 100 ms.
A phase vocoder with a symmetric window pays that as delay. This one looks at the past instead: its analysis
window rises slowly over most of the frame and falls over its last few milliseconds only, and the output is taken
from that last part. The delay is the short fall, the resolution is the long rise.

- **The pyramid:** half-band filters (two paths of first-order all-passes, 70 dB) take the input down to five
  rates, 44100 / 2 .. / 32. One tier per octave of the input: a tier at the rate R takes what lies below 0.2 R.

  | Tier | Input | Rate | The frame's memory | Fall M → delay 2M |
  |---|---|---|---|---|
  | 0 | 2.2 .. 9 kHz | 22050 Hz | 11.6 ms | 64 → 5.8 ms |
  | 1 | 1.1 .. 2.2 kHz | 11025 Hz | 23 ms | 64 → 11.6 ms |
  | 2 | 540 Hz .. 1.1 kHz | 5512 Hz | 46 ms | 32 → 11.6 ms |
  | 3 | 270 .. 540 Hz | 2756 Hz | 93 ms | 16 / 24 / 24 → 11.6 / 18.9 / 17.4 ms |
  | 4 | below 270 Hz | 1378 Hz | 186 ms | 16 / 24 / 32 → 23 / 35 / 48 ms |

  The last two tiers' falls are the Response knob (Fast / Medium / Smooth). The edges sit between C and C# (269.3 Hz
  and its octaves), a quarter tone from the nearest notes. One block (1.5 ms) of tier 3's delay with Medium and of
  tier 4's with Smooth is not the window's: that tier's output is held a block (Cost, below).
- **A frame** (256 samples at the tier's rate, every M / 2):
  - the window: a sine rise over 256 - M samples, a fall of cosine^0.7 over the last M (half a dB cleaner on the
    bench's chords than a Hann rise and a cosine fall);
  - a real FFT of 256 points (radix 4, the bins left in the order the inverse takes them);
  - the peaks of the power spectrum (above -70 dB of the frame's largest) and their regions: the bins around a
    peak down to the lowest point towards its neighbours, ten bins at most;
  - a peak's frequency: its bin's turn since the last frame;
  - each region moved by a whole number of bins, (r - 1) x the peak's frequency, and turned by an angle that grows
    by (r - 1) x the peak's turn every frame. The bins of a region keep their relative phases (the partial's
    shape, its beats with a close neighbour). The angle is kept by region of the input, not read back from the
    output's bins: with a window like this one the phase across a peak is steep, and an angle read one bin off is
    wrong by most of a half turn;
  - a region whose peak rose by 9 dB in one frame starts at angle zero: the partials of an attack stay in step;
  - going down, the regions are squeezed with the spectrum (to a half at most), so that they do not pile up;
  - the inverse FFT; its last 2M samples under the synthesis window (analysis x synthesis = a Hann window of
    2M) are added to the output.
- **Whose partial:** a tier works on the peaks whose frequency falls in its band. One it holds stays with it up to
  two semitones above the band's top (1.65 with the pitch an octave up, where the shifted band has less room
  under the pyramid's filter), and one the neighbour tier still holds is left to it: a whole-step bend, or a
  vibrato at an edge, does not change tiers. Downwards it stays a third of a semitone only: the tier below has
  the finer bins, and holding more cost 1 dB on the bench's chords. A new partial is taken in the tier's band
  only: letting a tier also take one just above its band (when the tier above did not play it yet) gave 0.2 dB
  on the chords, and put a note that starts just above an edge into the slower tier for good, where a vibrato
  made its level dip by 3 to 7 dB.
- **From one tier to the next:** a partial that does go further (a bend of a step and a half, a dive of the
  vibrato bar) is handed over in step.
  - A tier knows the phase of its own output of a partial: the phase of the region's sum (the partial at the
    frame's centre; a peak bin's own phase would not do, it turns with the bin's distance from the partial), plus
    the region's angle, plus the phase the pyramid's half-bands add on the way up (a table of the half-band's
    phase by frequency, `MV_HBP`), at the time the frame's centre goes out. Measured against the output, that
    prediction is right within 0.002 turns in every tier, shift and set-up (pitchlab `mrc_phase.py`).
  - The tier that lets go leaves what it knows in a record of the edge (four per edge); the tier that takes the
    partial sets its region's angle so that its output goes on where the other's is.
  - The two tiers' delays differ, so the higher tier (the shorter delay) waits before it takes a partial from
    below, and goes on for a while after the tier below took one from it: the two outputs cross at the same
    moment. Their fades have the tiers' own lengths, which leaves up to 2 to 4 dB of wobble for some 20 ms.
  - A tier leaves a peak to its neighbour whenever the neighbour holds one there, wherever in its band: on a
    moving partial the two tiers' frequencies differ by a few Hz (their frames look at different stretches of
    it), and with a narrow zone both played it for a moment.
  - A record is found by its frequency (within 3 %), which may also fit the neighbour of the partial that was
    let go (an onset's side lobe let go beside the note itself). So the neighbour's flags come first: a tier
    takes from below only what the tier below does not play, and from above only what the tier above marked as
    offered. Without that both tiers went on playing the note (+6 dB, or a hole, for as long as it rang).
- **Shifts up:** a tier's band moved up must stay below half its rate. The highest tier, for any shift up, and the
  others for shifts above an octave, use an inverse FFT of 512 points and come out one rate higher. Above an
  octave the highest tier stays at its own rate: what would land above 10 kHz is left out.
- **Voices:** the engine can make several shifts of one analysis (`MV_VOICES`, each with its ratio and level):
  every voice is one more copy of the regions into the same output spectrum, so they share the inverse
  transform. Poly Shift uses one; Poly Octave four (docs/poly_octave.md); Poly Harmony two, with a left
  and a right output (`MV_CH`) and the formant correction (`MV_FORMANT`, docs/poly_harmony.md); Poly Organ
  nine, its drawbars, with a gain per partial (`MV_PGAIN`: swell, fall and a roll-off by frequency) and the
  tiers below the highest at up to four times their rates (`MV_MUL4`: an inverse FFT of 1024 points, for
  copies at up to eight times a partial's frequency; docs/poly_organ.md). Both are compiled in only there. And
  the tiers' output rates can change while it plays (`mv_set_mul`).
- **Memory:** a block's state is fast RAM (OCRAM, 272 KB for a whole preset and the one ringing out before it),
  so the engine keeps little. A slow tier's frame waits between its two halves as its 65 input bins, not as
  its output bins; the tiers below the highest keep 66 bins of everything (their octave and the margin); the
  three lowest a 128-sample overlap. The tables it reads every frame are in the state all the same (below).
- **Nothing is synthesised from estimates:** the output is the input's own spectrum, moved and turned, through an
  inverse transform. This is the phase vocoder with peak shifting of Laroche and Dolson (1999). It does estimate
  each peak's frequency from its bin's phase advance.

## The block

| Knob | Range | Default | |
|---|---|---|---|
| Pedal | 0..100 % | 0 | Heel to Toe; link it to the EXP pedal or a footswitch (CONTROLS) |
| Toe | -24..+24 st | +12 | |
| Heel | -24..+24 st | 0 | |
| Rise | 0..2000 ms | 0 | the time the pitch takes for the whole way up, however fast the pedal moves |
| Fall | 0..2000 ms | 0 | the same, down |
| Mix | 0..100 % | 100 | 0 = the signal, 50 = both, 100 = only the shifted signal |
| Level | -20..+20 dB | 0 | the block's output |
| Response | Fast / Medium / Smooth | Medium | the low tiers' fall: the delay of the low notes against how well close low notes are told apart |

- The pitch is smoothed over 5 ms after Rise / Fall. A frame takes the ratio of the block it is made in.
- The input is mono (left and right averaged); the shifted signal goes to both sides.
- The shifted signal's level is matched to the input's (150 ms power envelopes, within ±6 dB), as the Pitch
  Pedal's Poly is. Without it the engine comes out 0.4 to 2.2 dB below the input on guitar DIs (the peaks under
  its floor, the skirts beyond a region's reach), and within 0.5 dB on a steady tone.
- Bypassed, the block passes the signal after a 5 ms fade and the engine rests; switched on, it starts from
  silence, so the shifted signal comes 6 to 48 ms after the switch (by the note and Response). Changing Response,
  or Toe / Heel across 0 or +12 (which tiers come out at twice their rate), sets the engine up again: the windows
  are copied from the module's constants in that block, more than a block's usual work.
- Memory: 40 KB of state (OCRAM), no buffer; 15 KB of constants. The roots of unity and the windows are copied
  into the state: read from the module's constants (SDRAM) they cost 12 % more cycles, 32 % with a cold cache.
- Blocks of 64 frames only.

## Measured

On the pitchlab bench (realistic synthetic chords and notes with known partials, outside this repository; energy
off the expected partials, dB), against the filter bank:

| | Notes | Chords (median / worst) | Onset delay (median / largest) |
|---|---|---|---|
| Fast | -33.0 | -16.0 / -11.3 | 13.4 / 27 ms |
| Medium | -33.3 | -18.6 / -12.9 | 15.3 / 40 ms |
| Smooth | -33.3 | -18.9 / -13.9 | 15.8 / 49 ms |
| the filter bank | -33.0 | -17.5 / -12.2 | 17.2 / 34 ms |

- By chord, Medium against the bank: 1 to 7 dB cleaner on a power chord, an open C and an A minor; 2 to 3 dB
  behind on an open G and an Em7 (their close low partials); a low E's onset 35 to 38 ms against 22 to 34.
- A pedal sweep (-12..+12): 0.6 cents of median error (the bank: 3.8).
- A steady tone, 82 Hz .. 4 kHz, at -24 .. +24: the input's level within 0.5 dB (Fast at -12 and -24, the notes
  below 550 Hz: 0.7 to 1 dB low). A C#4 with vibrato (40 cents, 5 Hz; it sits just above an edge): within 0.6 dB.
- A second pick over a ringing Em7, the 0.6 s after it (Medium, at -5 / +7 / -12): -18.6 / -17.3 / -19.3 dB (the
  bank: -20.3 / -20.6 / -26.2). The long frames need their time to tell a new partial from the ringing ones.
- A steady tone every 15 cents within three semitones of each edge, at -5 / +7 / +19, the three Responses (492
  tones each): the input's level within 0.4 dB. No partial is played by two tiers or by none.
- A tone gliding three semitones up or down through each edge, slow and fast, eight start phases, at -5 / 0 /
  +7 / +12 / +19 (640 runs): its 10 ms level stays within +1.9 / -2.9 dB (before the hand-over in step: +6 /
  -20 dB; with the two lowest tiers' frames going out a block apart: +2.9 / -4.6 dB).
- The same glide through the lowest edge alone, started at each of 24 consecutive blocks (every place of the
  tiers' cycle; 1152 runs a Response): Medium +1.8 / -3.5 dB (the median dip -1.4), Fast +4.2 / -5.5 (-2.1),
  Smooth +6.2 / -14.3 (-3.0; one run in twenty dips more than 6.3 dB).
- **Not solved:** with Smooth, a note gliding through 270 Hz can lose its level for a moment (above): the two
  lowest tiers' frames come every 3 and every 8 blocks there and cannot go out in step, as they do with Medium.
  Falls that make one a multiple of the other would allow it.
- **Not solved:** a fast bend makes a partial's level wobble, by 2 dB typically and 11 dB at worst for a moment,
  wherever it is (not at the edges only): a frame takes one frequency for the whole of it, and the low tiers'
  frames are long.

`tools/check_poly_shift.py`: the module is the PC build bit for bit (three set-ups of the engine, sweeps, Response
changed while playing, bypass); a tone of 220 Hz comes out within 0.01 cents and 0.3 dB at -24 .. +24.

**Cost** on the pedal (tools/bench.py, 1000 blocks; `--cold`: the data cache emptied before every block):

| | Median | Largest block | Cold: median | Cold: largest |
|---|---|---|---|---|
| -12 st | 77.2k (8.9 %) | 98.7k (11.3 %) | 85.3k (9.8 %) | 107.2k (12.3 %) |
| +12 st | 88.1k (10.1 %) | 110.4k (12.7 %) | 96.8k (11.1 %) | 119.2k (13.7 %) |
| +24 st | 92.0k (10.6 %) | 120.6k (13.8 %) | 99.7k (11.5 %) | 127.8k (14.7 %) |
| +12 st, Fast | 93.8k (10.8 %) | 123.1k (14.1 %) | 101.7k (11.7 %) | 130.8k (15.0 %) |
| +24 st, Fast | 102.0k (11.7 %) | 130.9k (15.0 %) | 108.7k (12.5 %) | 139.3k (16.0 %) |
| +24 st, Smooth | 89.6k (10.3 %) | 127.4k (14.6 %) | 97.9k (11.2 %) | 134.7k (15.5 %) |

(The bench loads the module beside the preset that plays, and where the pools put it moves these numbers by a few
per cent from one preset to another: two builds are compared in the same run.)

The largest block is the one where the slow tiers' frames meet, a fixed place in their cycle (6 blocks with
Medium, 4 with Fast, 24 with Smooth). What each part costs at +12 st, Medium (the module built with parts left
out, on the pedal): the block's own work and the pyramid 13.6k; the highest tier 39k, every block (its spectrum 8k,
the peaks and their regions 14k, the inverse of 512 points and the overlap 17k); tiers 1 and 2, which turn about,
23.5k per block; a frame of tier 3 or 4 some 7.6k for its first half and 13k (tier 3) or 15 to 17k (the lowest)
for its second, 21k and 28k above an octave. So the frames are laid out to keep those second halves apart:

- Tier 2's frames come between tier 1's, and tier 3's with them when it also comes every other block (Fast).
- **Medium** (tier 3 every 3 blocks, the lowest every 6): the lowest's second half is done on the block tier 3
  leaves free. That alone costs sound: a partial passing from one of the two tiers to the other keeps its level
  best when a frame of each goes out at the same moment (a glide through 270 Hz dips 4.6 dB at worst with the two
  a block apart, 2.9 dB in step), and frames that go out together are made in the same block. So what tier 3
  finishes waits a block before it goes out (`hold`): the two go out together and are made a block apart.
- **Smooth** (every 3 and every 8 blocks): the two meet now and then. The lowest's output is the one held, and its
  second half waits a block whenever tier 3's is due; what it finishes then goes out at once, at the same delay.

Against the frames as they were before (the same run): the largest block 5 % lower at +12, 7 % at -12, 4 % at
+24, 6 % with Smooth at +24 (its 99th percentile 10 %); Fast is as it was. Keeping a slow tier's frame as its
input bins (the memory, above) had put more of its work into the second half: before that the largest blocks
were 3 % lower (10 % with Smooth) and the state 12 KB larger.

**In a chain** on the pedal (Poly Shift, an amp and a cab in a preset; 20 s of a guitar DI, ten of single notes and
ten of chords, sent into the chain over USB; each slot timed in the audio interrupt, Studio's Performance /
`tools/bench.py --profile`):

| | Mean | Largest block |
|---|---|---|
| -12 st | 93.9k (10.8 %) | 119.9k (13.8 %) |
| +12 st | 105.8k (12.2 %) | 132.8k (15.2 %) |
| +24 st | 110.3k (12.7 %) | 142.2k (16.3 %) |
| +12 st, Fast | 112.8k (13.0 %) | 142.4k (16.4 %) |
| +24 st, Fast | 119.5k (13.7 %) | 153.0k (17.6 %) |
| +24 st, Smooth | 108.6k (12.5 %) | 151.3k (17.4 %) |
| the filter bank, +12 st | 148.1k (17.0 %) | 163.0k (18.7 %) |

- A block costs about two points more there than alone in the bench, the filter bank's too: the amp and the cab
  take the data cache between two of its blocks, and a guitar has more peaks than the bench's signal.
- Before the frames were laid out as they are (above), the same chain and signal: the same means, the largest
  block 139.4k at +12, 132.9k at -12, 151.9k at +24, 163.2k at +24 with Smooth. And before the memory was cut:
  133.5k, 122.6k, 143.3k and 151.1k, so the layout gave back what that had cost.
- With the guitar played by hand for 15 s in another preset, an earlier build: 84k on average (9.7 %), the
  largest block 119k (13.7 %).
- A stored preset with Poly Shift, an amp, a cab and Poly Octave, the same signal: Poly Shift 108.3k (12.4 %)
  and 137.0k (15.7 %), Poly Octave 128.4k (14.7 %) and 170.3k (19.6 %); the whole audio block 0.64 ms on average
  and 0.74 ms at worst, of 1.45 ms.

The table is the bench's signal (plucked notes of six harmonics). The work of a frame follows the number of peaks, so
real playing spreads the blocks more: in the emulator on a guitar DI the largest block is 1.4 to 1.6 times the
median, against 1.3 here. A frame with more than 24 peaks (the noise of a pick) keeps the stronger ones as peaks
and leaves the others to their neighbours' regions, which bounds it. The number that tells is the Studio's
Performance tab with the block in a preset.

The same bench, +12 st: the filter bank 128.7k (14.8 %), every block.

What made the cost: a slow tier's frame done in two halves (the analysis at the end of one block, the synthesis at
the start of the next; nothing is delayed, the output is not due before) and those halves kept apart (above); the
tables in fast memory; copies and
clears by words (a module's `memcpy` goes byte by byte); the second tier at half the frames (fall 64).
