# Jack volumes and the MASTER knob's output

Settings › `Input and output` › `Volumes` (`src/ui/screens/scr_volumes.c`) gives each of the pedal's six jacks a volume
of its own and chooses what the **MASTER** knob turns. The model is `src/model/io_volume.c`; the gains are applied in
`src/engine/audio_engine.c`.

## The volumes

| Jack | Where it is scaled |
|---|---|
| `Input` | the guitar where the converter's words are read, with the input level (so the tuner, the dry USB recording and the chain all see it) |
| `FX return` | the return where it is read: an FX Loop block's return, or a row that starts from it |
| `Aux in` | both ways the AUX IN goes: straight to the outputs (after `Aux in level`) and into a row that starts from it |
| `Out L`, `Out R` | after MASTER, with the output fade, on the way to the converters |
| `FX send` | the same for the send (an FX Loop block's, or rows that end in it) |

A volume v (0..100) is a gain of (v / 100)², the curve the original gives MASTER: 100 is unity, 50 is −12 dB, 0 is
silence. Every change ramps over one audio block (64 frames). At 100, the default, the gain is exactly 1.0 and the
words on the converters are the original's: the products are written so that multiplying by 1 leaves them as they
were (`gin * 1`, `IN_SCALE * 1`, `m² · fade · K · 1`).

The volumes are global (`struct settings`): stored in waveod's settings record as 100 − v, so an older record (zeros
there) reads as 100.

## Normal and expanded I/O

The volumes act whatever the routing. With the plain modes the FX loop jacks belong to an FX Loop block. With rows
of their own ([lanes](manual/04-chain.md#rows-with-their-own-input-and-output)) a row may start at the FX return or
the aux in, or end in the FX send: the pedal's expanded I/O. The screen says which (`Normal I/O` / `Expanded I/O`) and
tags the jack a row uses (`Row 2`).

## What MASTER turns

`settings.master_out`:

| Value | MASTER scales | The others |
|---|---|---|
| `MASTER_LR_SAME` (4, `L = R`, as the pedal comes) | Out L and Out R, both at the knob's level only (their volumes are kept for `L + R`) | FX send at its volume |
| `MASTER_LR` (0, `L + R`) | Out L and Out R, each also at its volume | FX send at its volume |
| `MASTER_L` / `MASTER_R` / `MASTER_SEND` | that output alone (its volume is the knob's) | at their volume only |

The settings record stores `MASTER_LR` and `MASTER_LR_SAME` swapped, so a record from before `L = R` existed (0) reads
as `L = R`, the pedal's own MASTER, and the other values keep their meaning.

The audio engine takes the knob as before (`engine_set_master`) and a mask of the outputs it scales
(`engine_set_jacks`).

### No jumps

`io_volume_target` changes it so that no output's level moves. With m the knob's level and v an output's volume
(0..1), an output's level is m·v (L + R), m (alone) or v (not on the knob). Then:

- an output leaving the knob gets its level as its volume;
- for the outputs coming under it, h = the louder of their levels; with L + R each gets level / h as its volume. The
  knob is held at h: the engine keeps getting h, whatever the knob says, until the knob is within 2 % of h or is turned
  past it (soft takeover). Meanwhile the screen says `Turn MASTER to 65 to take over`, in amber.
- `L = R` gives L and R one level, so they cannot both keep theirs: h is the quieter of the two (the louder comes down
  to it, nothing gets louder). Their volumes stay as they were. Back from `L = R` to `L + R`, those volumes come back:
  the louder at the knob's level, the other at its ratio to it.

Volumes are whole percents, so a level may move by up to half a percent of full scale (ramped). `tests/test_io_volume.c`
goes through the changes and checks the levels.

## Editor protocol

Protocol 9 (`src/editor/wv_settings_msgs.c`): setting 44 is `master_out` (0..4, a change goes through
`io_volume_target`), settings 96..101 the six volumes (0..100). An output at the knob's level only (alone, or L and R with
`L = R`) reads as the knob's level and refuses a change (-11). waveod Studio shows them in Global › `Volumes` when the pedal reports them.
