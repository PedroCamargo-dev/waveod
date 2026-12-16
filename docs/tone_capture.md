# Tone Capture

The pedal measures a rig and plays it back. Four modes, of which one is implemented:

| Mode | What it captures | How | Status |
| --- | --- | --- | --- |
| Guitar / Acoustic | the instrument plugged into the input | takes of the instrument, a correction curve for it | planned (F3) |
| Stomp | a real drive / distortion pedal | an internal drive is the source; the correction between it and the pedal's return | planned (F2) |
| Amp | a real amp through the FX loop | an internal amp is the source; the correction between it and the return | planned (F2) |
| Cabinet / IR | a speaker and the microphone in front of it | a log sweep through a power amp, the mic through its preamp into RETURN | **implemented (F1)** |

The wizard is the second setting of the GLOBAL screen's LATENCY card, under the latency test (its value reads
`Cabinet / IR`); it opens `ui/screens/scr_capture.c`. The other three modes have cards of their own on its first
page, greyed with "Coming soon" and not tappable: their engines and their block arrive with F2 (Stomp, Amp) and F3
(Guitar), and the 50 stored captures fill then, so nothing on the pedal pretends otherwise. What F1 has is the
measurement, the stored IR and the loopback calibration.

## The cabinet / IR chain

```
   SEND ──────► power amp ──► speaker ──► cabinet
                                             │
                                         microphone
                                             │
                                         mic preamp
                                             │
   RETURN ◄──────────────────────────────────┘
```

The pedal is not in the guitar's path: it plays a measurement and listens to the result. The guitar is unplugged
for the take; it is the pedal's own send that feeds the power amp.

- **Wiring.** `SEND` → the power amp's input; the speaker output → the cabinet **only**; the microphone → its
  preamp → `RETURN`. A speaker output carries the power amp's full voltage and is never connected to the pedal's
  jacks: the wizard shows that line on the wiring page.
- **The send.** A 0.5 s logarithmic sine sweep from 20 Hz to 20 kHz at the pedal's 44.1 kHz rate, written to the
  FX send after the chain and before the send's fixed filter (so the calibration sees that path too). The sweep's
  22050 samples are computed in the main loop (the double phase and `sinf` stay out of the interrupt); the
  interrupt only plays them. A take owns the send for the sweep and its 0.6 s post-roll; the chain keeps running,
  but the main outputs are muted from the start of the take through the analysis, so nothing reaches the PA.
- **The return.** The FX return's two channels are averaged (0.5 × (L + R)) into a 16384-sample ring (371 ms) in
  SDRAM. The main loop deconvolves the ring as its blocks fill, so a long capture is never held whole. A return
  that reaches full scale ends the take as failed and marked clipped (the screen says to lower the power amp or
  the mic preamp); a ring the main loop cannot keep up with ends it as failed too, rather than dropping samples.
- **Alignment.** The converters read the return at the start of an audio block and write the send at the end of
  the same block, so the first return block of a take answers the send before the sweep and is dropped. From then
  on every return block answers a sweep block, and the measured impulse response carries the round trip's delay
  as its direct sound's lag. The take is the sweep plus 0.6 s of the response (1.1 s; the progress bar covers
  both), after which the analysis runs in the main loop.
- **Deconvolution** (`dsp/sweep.c`, `dsp/deconv.c`). The return is correlated with the sweep's analytic inverse
  (the sweep with a +6 dB/octave pre-emphasis, time-reversed), in blocks of 4096 samples: each block is
  transformed, multiplied by the inverse's conjugate spectrum and added to the correlation's spectrum, so no
  sample of the return is kept whatever the take's length. The correlation is then divided by the kernel — the
  sweep correlated with the same inverse — which removes exactly the sidelobes the inverse sweep's approximation
  leaves behind (about -20 dB without the division). The quotient is the impulse response on the block's grid,
  inverted back to 4096 samples (92.9 ms). A response longer than that window wraps onto its start, before the
  direct sound; the saved IR keeps only the window's beginning (below).
- **Result.** The largest |tap| is the direct sound: its lag is the round trip's delay and its level the peak in
  dBFS. The result page draws |IR| over the 1024 taps in 113 columns, with the peak, the lag in samples and its
  time.
- **The saved IR** (`capture_ir_to_slot`). The 1024 taps starting 8 samples before the direct sound (at 0 when the
  peak is closer than 8), zero-padded past the deconvolution's window, normalised to a 0.95 peak and quantised to
  24 bits (scale 2<sup>-23</sup>) exactly as every User IR is: 1024 int32 in a slot's 4096 bytes. The transport
  lag is therefore not in the slot (the direct sound sits at tap 8), and a silent result writes nothing. The
  write goes through `engine_flash_begin` / `engine_flash_end` and the catalog is rebuilt afterwards, so the new
  IR is in the IR menu at once; a Cab / User IR block plays it like any other User IR.

## The loopback calibration

The pedal's converters, its send and return path and the cable are part of every capture. The calibration measures
them once and divides them out:

1. A cable straight from `SEND` to `RETURN`, with no amp, cabinet or microphone (the page's hint says so), and
   **Measure loopback**.
2. The take is the same CAB take (sweep and post-roll), analysed the same way: its impulse response is the chain
   SEND → cable → RETURN. A calibration take is never itself corrected.
3. **Save calibration** stores it in the tone capture bank (type 1, key 0): a 20-byte `TCAL` header (version, 1024
   taps, the sample rate, the direct sound's lag, the normalising gain) and 1024 taps of 3 bytes, big enough to
   keep the absolute gain, 3092 bytes in all.

With a calibration stored, every later capture has its magnitude divided by the calibration's on the
deconvolution's own grid, keeping the phase it measured; where the calibration has a null the division stops at
-60 dB below its peak, so nothing is boosted out of nothing. A loopback measured with the calibration in place is
therefore a unit impulse (a flat response, peak near 0 dBFS); the uncorrected capture of the same cable is the
calibration's own curve.

The wizard enables a stored calibration when it opens and after saving one. Without a calibration the captures go
uncorrected; the bank keeps at most one (there is no on/off row yet). The calibration survives a reboot because
the bank is opened at start-up (`tcap_open`, from `catalog_open`).

## The tone capture bank

The last 96 KB of the effect-library area, `FLASH_TCAP` 0x38B000 to the preset store at 0x3A3000 (24 sectors), is
one WVS log of its own (`fw/tcap_store.c`, `fw/wv_store.c`): type 0 is a capture keyed by slot (0..49), type 1 the
calibration at key 0. A capture's record is 1184 bytes (`fw/tcap_format.h`: a 160-byte `TCAP` header with the
mode, the source's id, name and knobs, the level, and 512 int16 taps), so the 50 slots fit with room to spare. A
record cut by a power failure or damaged in the flash reads as absent: the log's CRC and the header's own magic,
version and CRC are checked before a curve can play.

F1 writes only the calibration there. The 50 capture slots and the `TCAP` format are in the tree for F2, which
fills them from the Stomp and Amp modes; the wizard does not list them yet. waveod Studio lists, reads and writes
the 50 slots through the editor protocol (protocol 25, the message shapes in [architecture.md](architecture.md)),
the list being one 950-byte message (`{u8 used, u8 mode, char name[17]}` per slot): a read answers the 1184-byte
record, and a write checks the header and its CRC before it suspends the flash, then rebuilds the chain so the
preset in play picks the capture up.

The bank is waveod's: the stock firmware has no idea what 0x38B000-0x3A3000 holds, and its image reaches over the
area, so going back to it loses the calibration and the captures, exactly as it loses waveod's effect library.
Take a flash dump (waveod Studio) before a downgrade if they matter.

## The analysis memory (the looper's scratch)

The whole analysis — the Welch PSD and its FFT tables, the minimum-phase working memory, the precomputed sweep and
the deconvolver with its FFT and slabs — is 280 912 B (about 274 KB), which the OCRAM does not have (the bank's
18 KB in `.bss` leave about 2.7 KB of it free). It lives in the looper's 15.8 MB SDRAM sample buffer while that
buffer is idle (`looper_scratch`); a build without the looper (no `WAVEOD_ENABLE_LOOPER_DRUM`) gets an SDRAM area of
its own, and the 16384-sample return ring (64 KB) is a static in both. It is never in the OCRAM.

The lease is why a recorded loop blocks a capture: the buffer holds the loop's samples, and the wizard will not
erase them. `looper_scratch` hands the buffer over only when the looper is empty, not armed or waiting, with no
command pending and no overdub to undo; from then until the capture cancels or releases it, the looper cannot start
or touch the buffer (a footswitch or a command during a take does nothing). The level page then shows **"The looper
has a recorded loop or is active. Stop it and erase the loop in the looper screen first."** in red instead of
starting. Erase the loop in the looper screen (or stop and erase it from its footswitches) and measure again. The
scratch stays leased while a finished result is shown, because the IR on the result page is that memory; the next
take cancels the previous one first.

## The screen

| Page | What it shows | Buttons |
|---|---|---|
| Mode | four cards: Guitar / Acoustic, Stomp, Amp, Cabinet / IR. Only Cabinet / IR responds; the others are greyed with "Coming soon" | Continue · Calibrate |
| Wiring | SEND → power amp input · speaker out → cabinet only · microphone → mic preamp → RETURN, and the amber line "Never connect a speaker output directly to the pedal." | Next: level · Calibrate |
| Level | the RETURN meter (linear peak, dBFS, the bar turning red at full scale), the clipping warning and the instruction to start low | Measure |
| Capture | the sweep's progress ("% captured", then "Analyzing the response...") and the live RETURN level; the main outputs are muted | Cancel (Try again after a failure) |
| Result | the IR's 1024 taps as a curve, "1024 taps · 23.2 ms", the peak, the direct sound's sample and time | Save IR · New capture |
| Save | User IR slot 1..20, the IR that occupies it, a 16-character name, and a second press to confirm replacing it | Save IR / Replace / Confirm replace |
| Calibrate | the SEND → RETURN cable instruction, the meter and the progress of the calibration take | Measure loopback · Save calibration · Back |
| IR name | the same on-screen keyboard and encoder controls as the preset's name screen | Done (opened with A on the save page) |

Controls: MENU press = the amber button; MENU turns (or knob 1) = the User IR slot on the save page; SAVE = save
there; A = the name page; EXIT or GLOBAL = one page back, cancelling a running take first (and leaving the screen
cancels the session and releases the scratch). Touch: the Cabinet / IR card, the buttons, the slot and the name do
the same. A take ignores the footswitches, preset saves, the drum machine and the controls' links while it owns the
audio.

The level is set by the take itself: **Measure** sends the sweep and the meter shows what came back. A take that
clipped fails with the clipping warning; **Cancel** returns to the level page, which keeps the peak it measured, so
the next attempt starts from that number. Starting the calibration from the Mode or Wiring page drops a finished
cabinet result first (a cabinet's IR is not a calibration).

## Limits

- **1024 taps**, 23.2 ms at 44.1 kHz: what a User IR slot holds and what the Cab / IR blocks play. The
  deconvolution's window is 4096 samples (92.9 ms); the saved IR keeps its first 1024 samples from just before the
  direct sound. **2048 taps (46.4 ms)** is F3's IR 2K (a longer slot in the Clone area and its own block).
- The 0.5 s sweep covers 20 Hz-20 kHz. A rig whose response has a long tail beyond 0.6 s (a big room, a long
  spring) has its end cut by the take, and a response that reaches the beginning of the 4096-sample window wraps
  before the direct sound; neither is corrected.
- The calibration is one per pedal, not per mode or per slot, and there is no page to remove it yet.
- The Stomp / Amp / Guitar modes have no engine, no block and no stored format in use: their cards say "Coming
  soon" and do nothing. The capture bank's 50 slots are waiting for them.
- No ARM build was made in this environment (no toolchain here): the host build, the unit tests and the simulator
  are what F1 was verified with, and the CI's release workflow builds the ARM firmware (`cmake --preset fw`). No
  real cabinet has been captured yet (the route is in [verification.md](verification.md)).

## Verification

- `tests/test_capture_math.c` (host): the Welch PSD against `numpy.fft.rfft` (1e-3 per bin, 1e-6 of the peak at
  the noise floor), the minimum-phase FIR against `scipy.signal.minimum_phase` (1e-3 in time, 0.1 dB across the
  bins, 1 degree of phase, and its own Hilbert relation), and the sweep and deconvolution against a synthetic
  system (`tools/check_tonecap.py --psd --minphase --ir`, which prints the numbers).
- `tests/test_capture_flow.c`: a synthetic loopback (0.5 at 12 samples) is recovered with its direct sound at 12
  samples and its gain; a clipped return fails the take and is marked clipped; a take shorter than the sweep is
  refused; cancel returns to idle with no result; the ready IR lands in a User IR slot within one LSB of the
  windowed, normalised result (peak 0.95, direct sound at tap 8) under its name; a silent result writes no slot;
  the calibration is saved in the bank, read back, decoded, and makes a corrected loopback flat within 0.5 dB in
  third octaves and a unit impulse, while the uncorrected take is the calibration's own curve; a recorded loop
  (even stopped) refuses the capture and a take keeps the looper from starting.
- `tests/test_tcap_store.c`: the bank's slots and names, a deleted slot, a tap/version/magic damaged record read as
  absent, and the calibration record.
- The screens in the simulator (`waveod-sim`): mode, wiring, level, capture, result, save and the calibration page,
  including the overwrite confirmation and the looper refusal.
- On the pedal: the route in [verification.md](verification.md) — a SEND → RETURN loopback measured with the
  calibration in place comes out flat; a real cabinet when there is one; cancel restores the sound and writes
  nothing.
