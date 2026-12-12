# Global EQ profiles and outputs

The output EQ (`src/dsp/global_eq.c`, screen `src/ui/screens/scr_eq.c`) has ten profiles, each a whole EQ with a
name, and a choice of the outputs it is on. The profiles are `src/model/eq_profile.c`; the outputs are a setting
(`struct settings`, `eq_outs`) applied by the audio engine.

## The outputs

A mask of `GEQ_OUT_L`, `GEQ_OUT_R` and `GEQ_OUT_SEND`; `L + R` as the pedal comes, and at least one is always on.
The send is mono: the EQ runs on the left channel of the FX send, the only channel the converter sends. EQ on the
send is meant for a send used as a third output; as an FX loop's send it colours what goes into the loop, and both
the pedal and the Studio say so when SEND is on.

The setting is stored in waveod's settings record as `outs ^ 3`, so a record written before it reads `L + R`.

## How the EQ runs

`global_eq_process` is still the original's, bit for bit (`tools/check_dsp.py`). The engine now calls
`global_eq_run`, which adds what the outputs and the profiles need, without clicks:

- A change of frequency, width or gain glides over 16 blocks (23 ms): the frequency on a log scale, the width and
  the gain linearly, the coefficients designed again each block. The original jumps.
- A stage switched off glides to neutral (0 dB; the low cut to 19 Hz, the high cut to 20001 Hz) and then stops; a
  stage switched on starts from empty state. With the EQ off every stage goes neutral and the level to 50; then the
  EQ rests and the signal is not touched.
- An output entering or leaving the mask cross-fades over 8 blocks between the EQ'd and the dry signal.
- Held still on `L + R`, the result is bit-identical to `global_eq_process` (`tests/test_eq_profile.c`).

## The profiles

Ten profiles in waveod's record store (`WVS_MAP`, keys `WVS_EQ_PROFILES` + 0..9), 140 bytes each: version (1), on,
name length, name (12 bytes), padding, then the 31 EQ values (`f32`, the original's layout). A profile never stored
is the factory EQ, on, named `EQ n`.

The EQ the original keeps in record 0 (globals `eq` / `eq_on`) is the working copy of the active profile, so the
stock firmware and older waveod versions still find the EQ that was playing. `globals_save` also writes the active
profile (`eq_profile_sync`) when it changed. Switching profile writes the current one first if it is dirty, loads
the new one into the globals and applies it; the glide makes the switch smooth. The active profile is the
settings' `eq_profile`.

A preset may pick a profile: chunk 13 of waveod's preset format (`T_EQ`), one byte, profile + 1 (0 or no chunk: the
preset leaves the EQ alone). Loading such a preset switches to its profile (`eq_profile_follow`).

## Switching

- The EQ screen: the chip at the top left of the graph (`1 · EQ 1`, plus the outputs when they are not `L + R`)
  or **SAVE** opens a sheet with the ten profiles, the outputs (`L`, `R`, `SEND`), `Rename`, `Copy to...` (the EQ
  playing into another profile) and `In this preset`.
- Footswitch and MIDI functions (waveod only, codes 40..51): `EQ profile −`, `EQ profile +`, `EQ profile 1` to
  `EQ profile 10`. A message shows `EQ n · name`; the LED of a profile's footswitch is lit while it plays.
- waveod Studio, Global › `Output EQ`: the profiles, rename, copy, `In this preset` and the outputs.

## Protocol (25)

| What | |
|---|---|
| Settings `WS_EQ_PROFILE` (45), `WS_EQ_OUTS` (46) | the active profile (0..9); the outputs mask (1..7) |
| `CMD_WV_EQ_PROFILES` (`0x1F00002B`) | request `{u32 op, u32 profile, u8 n, name}`: 0 list, 1 rename, 2 copy the EQ playing into the profile; reply `{i32 err, u8 playing, u8 count, count × {u8 on, u8 len, name}}` |
| Rig reply tag 4 | `{u8 eq_profile + 1}` |
| Edit op `EDIT_EQ_PROFILE` (24) | the edited preset's profile (−1 none) |
