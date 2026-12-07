# Pitch Pedal (FX › Pitch Pedal)

A pitch shifter for an expression pedal: the pedal moves the pitch from Heel to Toe, 100 % wet by default.
A module like the other own blocks (`src/blocks/pitch_pedal.c`, the engine in `src/blocks/shifter/splice.h`),
in the update file by default (docs/blocks.md).

## Why a new engine

Every shifter of the original (Pitch, Pitch S, Dual Melody, Octaver, Harmony D, the Shimmer: `blocks/fx/shift.h`)
reads a 4096-sample line with two taps half a line apart, each under a sine window, rotating at a fixed rate.
The two taps hold copies of the input a few milliseconds apart and their sum combs: the metallic sound, and a
warble at the rotation rate. The ports keep that, bit for bit (tools/check_stock.py).

## The splice engine (`shifter/splice.h`)

One read head. Its delay d moves 1 - r per sample, so what it reads plays at exactly r times the pitch. When d
runs out of its range the head jumps by T samples:
- **Where:** T is where the signal repeats. It is the best normalised cross-correlation between the last 512
  samples the head read and the 512 samples T earlier (going up) or later (going down).
- **How:** the old and the new path are crossfaded with a raised cosine over F = T / 2 samples (64..256).
  Since T is whole periods of what plays, both paths are in phase and nothing combs.
- **Up** (r > 1, the delay shrinks): the smallest T within 0.9 of the best correlation, for the lowest latency.
  - The floor of the delay leaves the old path room for its fade.
  - Above r = 2 the fade is at most 256 / (r - 1) samples and 0.8 T / (r - 1), so every jump gains more delay
    than its fade spends.
  - While going up the head never jumps back down. A chord's jump is long (its notes' common period: a power
    chord's is two periods of its root), and a short jump back down would put the fifth out of phase.
- **Down:** the largest T that fits in the delay.
  - When the signal clearly repeats (correlation ≥ 0.8) over a longer period than the delay allows, the jump
    waits until the delay has grown to it.
  - A chord then jumps by its common period too, at up to ~25 ms of delay.
- **At rest** (r = 1) the delay comes back to 52 samples or less.
- **Attacks, going down:** the delay has grown to as much as 600 samples, or 25 ms for a chord, so a new note
  would come out that late. An attack detector (the fast 0.26 ms envelope of the input's first difference above
  6x its slow 10 ms one, at most one per 50 ms) brings the head back to 52 samples with a 96-sample fade. There
  is no search: nothing before an attack continues it, and the attack masks the fade.
  - On guitar DIs the median attack latency going down drops from 9..13 ms to 1.7..7 ms.
  - The detector also fires about once per file without a real attack, on the DIs tried.
  - It runs once per block, before the per-sample loop, in the same pass that fills the lines.

**The search**, at each jump:
1. 1/8 rate (5512 Hz, 64 samples): the lags from 32 to 1100 samples; the pick by the rules above, on peaks
   interpolated between lags.
2. 1/4 rate (11025 Hz, 128 samples) within ±8 samples of the pick.
3. Full rate (512 samples) within ±4.

The jump is the full rate's pick plus a fraction of a sample: where its correlation peaks between two lags (a
parabola through the pick and its neighbours). With whole samples the two paths of a fade were up to half a
sample apart, which is 20° of phase at 5 kHz; now they are within a hundredth of a sample.

The lines at 1/4 and 1/8 come from two 4th-order Butterworth low passes (3.5 kHz at 44.1 kHz, 2 kHz at 11025 Hz),
updated with every sample.

**What a search costs.** Going up the jumps come one after the other (about 240 a second at +12 st on a lead
line), and a whole search in a jump's block was the block's peak: 90k cycles on the pedal, three times the rest
of the block. Four things brought it down. The picks are the same on tones; on guitar DIs a pick between two
lags that were nearly as good can fall on the other one (the integer windows alone left the output the same in
20 of 25 runs, the early exit moves a few more), with the same correlation at the picks overall:
- **Integer windows.** The windows are converted to 15-bit integers, scaled to their own peak, and the sums are
  exact 64-bit ones. The M7 multiplies and adds two pairs per instruction (SMLALD), about 2 cycles a product
  where the float sum took 6.5. The PC build sums the same integers, so both still give the same bits.
- **Early exit.** The 1/8 line's lags are taken from the end the pick prefers (the shortest going up, the longest
  going down). The first peak of 0.95 or more ends the search: the rule above would pick it anyway unless a
  better one further on beat it by more than a tenth, which 0.95 leaves no room for.
- **A block ahead.** Going up, the 1/8 line's part of a jump runs at the start of the block before the jump's, as
  if the jump were at that block's end; the jump's block runs only the two refines. Going down, the period check
  (whether to wait for a chord's longer period) runs a block ahead the same way, so no block runs two searches
  there.
- **One pass, one ratio.** The input goes into the three lines, the attack detector and the windows' scale in
  one pass. A block at one ratio (the pedal at rest) takes a short way through the samples where no jump, fade
  end or attack can happen, and the block computes the ratio once.

A jump that nothing announced still searches whole in its block: the first after silence, the pedal moving,
jumps in consecutive blocks. That is the largest block left (the table below).

Tried and dropped: choosing the moment of a jump within 256..512 samples before the limit, by its correlation.
On a real sustained chord the correlation is the chord's (0.59..0.65 median), not the moment's, and nothing
changed.

## Chords

The splice needs a period that the whole input shares. A chord whose notes have no simple common period (an
Am7, or any sustained chord with real strings) never repeats, so its jumps wobble and click: -2.5..-7 dB off the
expected partials on an Am7, where single notes give -45..-61 dB and a power chord -38..-42. For those there is
FX › Poly Shift (docs/poly_shift.md), which shifts chords. For single notes and power chords this block is
cleaner and faster (2..10 ms on a plucked E2).

The block had a Poly mode for that, a bank of 58 band filters with each band shifted on its own. It was
removed, with the blocks built on that bank; presets that had Mode on Poly play the splice.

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

- The pitch is smoothed over 5 ms after Rise / Fall: this hides the pedal's 1 % steps.
- The input is mono (left and right averaged); the shifted signal goes to both sides.
- Bypassed, the block passes the signal after a 5 ms fade. The lines keep listening, so switching it back on
  plays nothing stale.
- Memory: 9.2 KB state (OCRAM: the decimated lines, the search's scratch), 16 KB buffer (SDRAM: the line).

## Measured

On the pitchlab bench (synthetic tones and chords with known partials; outside this repository):

- **Single notes**, E2 to E5, -24..+24 st: the energy off the expected partials is -30..-55 dB. The stock
  heads give -2..-23 dB.
  - That measurement's window bottoms near -32 dB on low notes. With a Blackman-Harris window the mean over the
    same notes and intervals is -71 dB (-52 dB before the jumps had a fraction of a sample), -69 dB from +3 to
    +12 st (-49 dB before).
  - At +24 st three of the high notes (E4, A4, A5) stay at -21..-31 dB: the head reads the line 4 times as
    fast with no low pass before it, so what the input has above 5.5 kHz folds back. With the test tone limited
    to 5 kHz the same notes give -78..-85 dB.
- **Power chords:** -32..-37 dB, the measurement's floor.
- **Major triads:** -11 dB (-12 st) to -23 dB (going up).
- **Chords with less simple ratios** (an Am7): about -2 dB. No single common period fits them.
- **Latency:** 3.5..13 ms, by the note and the interval.
- **Tracking** (a pitch tracker judging the output against the input on guitar DIs): 95..99.8 % of frames
  within 25 cents.

`tools/check_pitch_pedal.py` checks the module against its PC build bit for bit (intervals ±5..±24, sweeps,
Rise / Fall, Mix / Level, bypass). It also checks the pitch of a tone at every interval (within 3 cents) and
the cost in Unicorn.

**Cost** on the pedal (tools/bench.py, its plucked test notes; cycles per block of 64 samples, of the 871k a
block has):

| Interval | Median | 99th percentile | Max | CPU (median) | Before: median / 99th / max |
|---|---|---|---|---|---|
| +5 st | 17k | 43k | 77k | 1.9 % | 27k / 117k / 119k |
| +12 st | 22k | 44k | 77k | 2.6 % | 33k / 115k / 116k |
| +24 st | 32k | 48k | 51k | 3.7 % | 35k / 109k / 110k |
| -12 st | 17k | 51k | 54k | 1.9 % | 27k / 94k / 95k |
| 0..+12 st, the pedal rocking | 29k | 56k | 89k | 3.3 % | 28k / 117k / 120k |
| 0..+24 st, the pedal rocking | 33k | 63k | 87k | 3.8 % | 29k / 116k / 120k |

- The first four rows are the pedal at rest at the interval. The last two are a build that rocks the pedal by
  itself, heel to toe and back every second with Rise and Fall at 400 ms: no block at one ratio, and a jump
  comes when the pitch moved since the block that looked ahead, so more of them search whole. The median is
  the same or a little higher than before there (the work a block ahead falls in blocks that had none).
- With the data cache emptied before every block (`--cold`, the worst case) +12 st at rest is 28k / 66k / 102k,
  where it was 38k / 139k / 141k.
- The 77k..89k blocks are the whole searches of jumps nothing announced.
