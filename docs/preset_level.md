# Preset volume levelling

waveod Studio gives presets the same perceived volume. It plays the Reamp sound through each preset, measures what
comes back, and moves each preset volume to a common target. Nothing changes on the pedal side: the firmware already
sends the chain's output over USB and applies the preset volume as a plain gain.

## Where it is

Presets › **Nivelar volume** opens the dialog.

1. **Pick the presets.** The bank of the selected preset is picked by default, or pick all, or tick banks and
   presets one by one. The dialog shows the time the run takes: each preset plays the loop once (at least 3 s),
   plus about 3 s to settle.
2. **Measure.** The progress box names the preset being measured and can be cancelled. Before starting:
   - The active preset's unsaved edits are asked about first, because measuring loads other presets.
   - The Reamp panel closes.
   - The preset that was active is loaded again at the end.
3. **Check the table.** Each preset shows its loudness, its volume now, the proposed volume and the change.
   - **The target:** by default the median loudness, lowered so the quietest preset can reach it. The user can type
     a target in LUFS or pick a preset as the reference.
   - **Presets that need more than volume 100** stay at 100, and the table says how loud they get there.
   - **Silent presets** are left as they are, as are presets at volume 0. For example 55C ADSR SWELL, whose Volume
     sits at 0 until a footswitch is held.
4. **Write the volumes.** **Gravar N volumes** writes the ticked rows into the stored presets. If the active preset
   is among them, the pedal reloads it, and its unsaved edits are asked about first. The old volumes go to
   `level_undo.json` beside `prefs.json`. **Desfazer o último nivelamento** puts them back, except where a preset's
   volume was changed since.
   - Unsaved edits of another preset are not in the way: writing a stored preset does not touch the active one.
   - A stock preset (original format) is stored again in waveod's own format when its volume is written, like any
     other edit saved from the pedal or Studio. Only the volume changes, but the preset then counts as a waveod
     preset, and undo restores the old volume without moving it back. The stock copy stays in flash.

The Reamp panel also shows the output while the loop plays: **Saída do preset** gives the short-term loudness (3 s)
in LUFS and the highest peak.

## How it measures

- **Where it measures:** USB recording 3 / 4 (`post_chain` in `src/engine/audio_engine.c`). That point is after the
  preset volume and pan, and before:
  - the global EQ;
  - the drums;
  - the USB monitor;
  - AUX IN, unless the global setting adds it to the recording;
  - MASTER.

  So the global EQ and the room level do not change the result. The capture opens the pedal's own recording port
  past the system mixer (WDM-KS / Core Audio, like the Reamp loop) with all 6 channels, and keeps 3 / 4.
- **Loudness:** ITU-R BS.1770 (`level.py`).
  - Weighting: the K-weighting high shelf and high-pass. The coefficients are derived for 44.1 kHz from the analog
    prototype, which gives the standard's tables exactly at 48 kHz.
  - Blocks: the two channels' powers summed, then 400 ms blocks every 100 ms.
  - Gating: an absolute gate at −70 LUFS and a relative gate 10 LU under the ungated mean.
- **The same sound for every preset:**
  1. The loop stops, and the momentary loudness (the last 400 ms) falls under −55 LUFS before the next preset is
     loaded (8 s at most). A delay or reverb tail therefore does not spill into the next measurement. Only 100 ms
     steps that arrived after the loop stopped count.
  2. After the load, the loop starts again from its beginning.
  3. The first 1.5 s are left out, while delays and reverbs fill.
  4. Then whole loops are measured.
- **The volume:** the engine plays `volume × 0.02` after the chain, so 50 is unity and 100 is +6.02 dB. One
  measurement gives the volume for a target: `volume × 10^((target − measured) / 20)`, rounded to a whole step. A
  step is about 0.2 dB near 50. The volume is written into the stored preset's MAIN chunk (`wvpreset.Preset.volume`).
- **What it cannot see:**
  - It measures the saved scene with the footswitches at rest.
  - It reads the expression pedal where it is, and most presets end in a Volume block on EXP. So keep the pedal at
    the toe.
  - The guitar input is live, so do not play while it measures.

## Verification

- `studio/tests/test_level.py` (no pedal):
  - **K-weighting at 48 kHz:** matches the BS.1770 tables to 1e-8.
  - **A 997 Hz tone at −20 dBFS:** −23.0 LUFS on one channel, −20.0 on both.
  - **Gating:**
    - silence after the tone is gated out (only the edge blocks count);
    - a part 30 dB under is under the relative gate;
    - a part 4 dB under counts.
  - **The capture window and the live meter**, and the wait for quiet right after a 26 s window (it sees the
    silence at once instead of running into its timeout).
  - **A run against a pretend pedal / loop / capture:**
    - the load order, with the active preset reloaded last;
    - the loop restarted for each preset and stopped before each load;
    - a 2 s loop measured twice;
    - unsaved edits refused before anything loads;
    - a cancelled run.
  - **Apply and undo:**
    - clamped to 100, the undo file, and a volume changed since being left alone;
    - writing the active preset with unsaved edits refused unless the user let them go;
    - unsaved edits of another preset not in the way.
- **In the emulator:** apply and undo on two stock presets change only the volume byte. Each entry moves to waveod's
  store, and stays there after undo.
- **On the pedal (2026-12-03):** the run covered waveod's own demo presets 55A–55C, with the Reamp loop a 26 s DI
  guitar file.
  - 55A and 55B (the same chain at rest) both measured −17.64 LUFS.
  - 55C read silent.
  - 55A at volume 100 measured −11.62 LUFS, +6.02 dB over volume 50, which is the expected 20·log10(2).
  - Undo put 50 back, and the preset that was active came back unmodified.
  - The same run through Studio's own calls (`webapp.Api`):
    - the Reamp panel's meter read −19.0 LUFS short-term while the loop played;
    - measuring 55A took 30.2 s against the 28.7 s planned, and read −17.64 LUFS;
    - volume 60 read −16.06, +1.58 dB, which is 20·log10(60/50);
    - undo put 50 back (−17.64 again) and removed the undo file;
    - the active preset stayed unmodified.
