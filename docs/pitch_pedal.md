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
  - It runs once per block, before the per-sample loop.

**The search**, at each jump:
1. 1/8 rate (5512 Hz, 64 samples): every lag from 32 to 1100 samples; the pick by the rules above, on peaks
   interpolated between lags.
2. 1/4 rate (11025 Hz, 128 samples) within ±8 samples of the pick.
3. Full rate (512 samples) within ±4.

The lines at 1/4 and 1/8 come from two 4th-order Butterworth low passes (3.5 kHz at 44.1 kHz, 2 kHz at 11025 Hz),
updated with every sample.

Going down, the period check (whether to wait for a chord's longer period) runs at the start of the block before
the jump's. So no block runs two searches: the worst block at -12 st went from 137k to 86k instructions.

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
| Pedal | 0..100 % | 0 | Heel to Toe; link it to the EXP pedal or a footswitch (CONTROLES) |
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
- Memory: 10.7 KB state (OCRAM: the decimated lines, the search's scratch), 16 KB buffer (SDRAM: the line).

## Measured

On the pitchlab bench (synthetic tones and chords with known partials; outside this repository):

- **Single notes**, E2 to E5, -24..+24 st: the energy off the expected partials is -30..-55 dB. The stock
  heads give -2..-23 dB.
- **Power chords:** -32..-37 dB, the measurement's floor.
- **Major triads:** -11 dB (-12 st) to -23 dB (going up).
- **Chords with less simple ratios** (an Am7): about -2 dB. No single common period fits them.
- **Latency:** 3.5..13 ms, by the note and the interval.
- **Tracking** (a pitch tracker judging the output against the input on guitar DIs): 95..99.8 % of frames
  within 25 cents.

`tools/check_pitch_pedal.py` checks the module against its PC build bit for bit (intervals ±5..±24, sweeps,
Rise / Fall, Mix / Level, bypass). It also checks the pitch of a tone at every interval (within 3 cents) and
the cost in Unicorn.

**Cost** (guitar DI, ~M7 cycles from the instruction mix):

| Interval | Average | Worst block (a search) |
|---|---|---|
| +12 st | 4.1 % | 110 k instructions |
| +24 st | 7.1 % | 100 k instructions |
| -12 st | 3.3 % | 86 k instructions |

These are emulator estimates, not measurements on the pedal.
