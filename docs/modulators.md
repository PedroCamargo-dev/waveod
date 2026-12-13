# Modulators

Four modulators per preset (MOD 1-4) move any parameter of its blocks on their own: an LFO, an envelope that
follows the guitar, a step sequencer, an ADSR, or how hard the last pick was. They are keys of the control table like the pedals: a modulator's
parameter links go from their `off` value (the modulator at 0) to their `on` value (at 1) along a curve, and one
modulator may move any number of parameters.

| Type | Value 0..1 | Settings |
|---|---|---|
| LFO | a shape repeating: sine (from its bottom), triangle, square, saw up / down, random (a new value each cycle), smooth random | rate 0.05-20 Hz or synced to a note division of the tempo (1/1 .. 1/16, dotted, triplets); start phase |
| ENVELOPE | the guitar's level at the chain's input, -60 dB .. 0 dB (plus the sensitivity) | sensitivity -20..+40 dB, attack, release |
| SEQUENCE | 1-16 steps of 0..100 % one after the other | rate (a step per 1 / rate s) or synced (a step per division); glide (% of a step) |
| ADSR | 0 at rest; when a key triggers it: up to 1 (attack), down to the sustain (decay), there while the gate is open, back to 0 (release) | attack, decay, release, hold 0-10 s; sustain 0-100 %; a curve per stage (-100 slow start .. 0 straight .. +100 fast start); trigger mode (HOLD, LATCH, ONE SHOT, PICK); retrigger from 0 or from where it is; PICK's level -60..0 dB |
| PICK | how hard the last pick was: its peak from `soft` dB (0) to `hard` dB (1), held until the next pick | softest, hardest -60..0 dB (picks 12 dB under softest change nothing); slide 0-2000 ms |

They restart when the preset loads, so an LFO or a sequence starts from the same place every time; an ADSR goes back
to rest and lets go of the keys that held it.

## The ADSR and its trigger

An ADSR moves nothing until a key triggers it: a link of the control table with the action `CA_MOD` (arg = the
modulator, slot -1), on any key of the preset's table. What the key sends:

| Link / key | The ADSR gets |
|---|---|
| momentary (`CW_MOMENT`) on a footswitch A-D, BANK -/+ (FREE mode) | the gate: open when stepped on, closed when let go |
| a MIDI CC | the gate: open from 64 up, closed below |
| a press or long press (`CW_PRESS` / `CW_HOLD`), the toe switch, a pair, an ALTERNATE key | a tap |

Then the trigger mode decides:

- **HOLD**: attack and decay while the gate is open, the sustain until it closes, then the release. A tap plays it as
  a ONE SHOT.
- **LATCH**: a press opens it, the next one closes it.
- **ONE SHOT**: a press plays attack, decay, `hold` ms at the sustain, then the release, however long the key is held.
- **PICK**: a ONE SHOT that each pick on the guitar plays (see below); a key plays it too.

Each stage starts from the value where it is, so triggering it again in the release (or letting go in the attack)
does not jump; an attack from part way up takes the part of its time left to go (the same slope). With *retrigger
from 0* a new attack starts at the bottom. Stages shorter than a block (1.45 ms) are passed in the same block.

- **Main loop -> interrupt** (`engine/modulators.c`): `mods_key(mod, key, down)` keeps the keys holding each gate
  and counts the gate's edges (odd = open); `mods_tap` counts taps. The interrupt plays the edges it has not seen
  yet in order, so a press and a release inside one block are both played. A key let go closes what it held even
  when the link is gone (another preset or footswitch mode): `control_moment` calls `mods_key_up` on every release.
- **A footswitch holding a gate has no long press** (`control_gates`, `ui/footswitch.c`): while a momentary trigger
  link is in its group, holding it only holds the gate. Its other links still act at once, and its long-press links
  (its own or the global table's, such as HOLD = preset A/B) do nothing; the links screen marks them OFF and the
  CONTROLS cards leave them out (`control_acts`).
- **A trigger on a footswitch is in one footswitch mode** (the one it was made in). Like any link of the preset's
  table it takes the key's place in that mode: a trigger on A made in PRESET mode means A no longer selects preset
  A while this preset is loaded.
- **The key's LED** (no block or parameter link on it) is lit, in its colour or magenta, while the ADSR plays.
- **Older firmware** skips the ADSR (type 4 >= its `MOD_TYPES`) and its trigger links (action 7 >= its `CA_COUNT`); the
  modulator entry keeps its 32 bytes (the ADSR's fields are where a sequence keeps its steps).
- **Where to set it up on the pedal:** the MODULATORS screen (below), or WHERE TO of any footswitch, toe switch
  or MIDI CC link: the destination Modulator lists MOD 1-4 with their type. Taking one on a footswitch makes the
  link momentary (the gate); an OFF modulator becomes an ADSR with its defaults, another type is only told (the
  trigger does nothing until it is an ADSR).
- **In waveod Studio:** the same, with the shape drawn and dragged (below). Scripts use `wvpreset` / `controls`
  (`Preset.set_mods`, `Link(..., MOD_TRIG, -1, mod)`).

## Picks: the PICK modulator and the ADSR's PICK mode

Both listen to the guitar at the chain's input (the block the envelope reads) with the same detector
(`pick_detect`, `engine/modulators.c`):

- **A pick** is a block whose peak reaches a level (in dB) and is at least 6 dB over the level followed so far (a
  peak follower, 5 ms up, 80 ms down). So a note picked from silence counts, and so does a pick on a note still
  ringing once it has come down 6 dB from its attack; a steady or slowly dying note does not. At most one pick per
  30 ms, so the attack's own first blocks are not picks again.
- **PICK** takes the loudest block of the pick's first 8 ms (the value rises with it as it comes, so it is heard at
  once), maps its level from `soft` dB = 0 to `hard` dB = 1 (clamped; `hard` at least 1 dB over `soft`) and slides
  there in `slide` ms. The value then stays until the next pick, also through silence. Its level is `soft` - 12 dB
  (`PICK_FLOOR_DB`): a pick a little under Softest still reads 0, and the noise and the strings' buzz between notes
  are not picks. There is no level of its own to set.
- **An ADSR in PICK mode** (`trig` 3, `thresh` dB) plays as a ONE SHOT on each pick at or over `thresh`: attack,
  decay, `hold` ms at the sustain, release, however long the note rings. A pick in the middle attacks again (from
  where it is, or from 0 with retrigger from 0). A key that triggers it plays it too. The other modes ignore picks.
- **The format:** PICK is type 5 (older builds skip it). It stores `soft`, `hard` (i8 dB) and `slide` (u16 ms) where
  a sequence keeps its steps. An ADSR's PICK level takes byte 27 of its entry, which was 0 (a 0 there reads as the
  default -40 dB); mode 3 reads as HOLD in older builds.
- **On the pedal:** the type Pick has one row, Softest, Hardest, Slide. Its drawing is the range from -60 dB (bottom)
  to 0 dB (top): the band from Softest to Hardest with their lines and names, the input's level now as a bar at the
  right and the last pick as an amber line with its point on the bar. A tap or drag on the drawing moves the line
  nearest the finger, so the lines can be set by playing and dragging them to where the picks land. The caption
  shows the last pick's level in dB. An ADSR's mode Pick adds Pick level to the row of Hold time. The overview's
  card says "Starts with picks" for an ADSR in PICK mode.
- **In waveod Studio:** the type Pick with its three knobs and a drawing of four notes picked harder and softer (the
  guitar grey under it with dashed lines at Softest and Hardest, `lib/modwave.ts` `pickLevel` follows the engine);
  the ADSR's mode knob has Pick, which shows the Pick level knob.
- **Cost:** a peak over the block and a few compares per pick modulator; a log only during a pick's 8 ms.

## How it works

- **Data:** the preset's `struct preset_mods` (`fw/preset_format.h`), chunk 12 of waveod's format. The links are
  in its control table with the keys `CK_MOD1`..`CK_MOD1 + 3` (after the pedals). Only the preset's own table: a
  global link has no modulator to follow.
- **Routes** (`model/modulation.c`): the main loop turns the parameter links of modulators that are on into
  routes: slot, knob, the two values, the curve, the parameter's range, and its step when it has fewer than 20
  (switches and types then jump from step to step). They are handed to the engine:
  - when the chain is built (before it runs);
  - when the rig tells a change;
  - at every edit of the links or the modulators.
- **The audio interrupt** (`engine/modulators.c`):
  - Once per block (1.45 ms), before the chain, it works out each modulator's value and writes the knob words.
  - So the movement is exact to the block whatever the main loop does, and the effects read it like any knob.
  - It writes nothing while the chain is not playing (while it is being built, or after a suspend).
  - The new set of routes takes the place of the old one at a block boundary (two copies, a flip).
- **The preset itself is not changed:** a modulated knob keeps its stored value, so saving does not store where
  the modulator happened to be. The edit screen shows the moving value, and its corner names MOD n.
- **Cost:** one route and one modulator add about 0.1 k instructions per block to the engine. The Stereo Util it moved
  in the check below costs the rest (+1.1 k in all).

## On the pedal

CONTROLS (CTRL on PRESET / STOMP / SCENES) has a second page, MODULATORS (swipe sideways, or turn MENU past
KNOBS): a card per modulator with its type and rate, a small drawing of it playing and its first link. A card opens
the modulators screen (`ui/screens/scr_mods.c`) on it; an ADSR's card names its times. Both draw with
`ui/widgets/mod_graph.c`. A modulator's link opened from anywhere else
(`ui_controls` with a MOD key) lands there too; the links screen's KEY no longer offers MOD 1-4.
- **Tabs** MOD 1-4: the type and a bar of the value now. Knob 2 or EFX changes the modulator, or tap a tab.
- **The drawing**, 25 times a second:
  - LFO (sine, triangle, square, saws): two cycles of the shape, the start phase marked, the point where it is now
    running along them. Tap = the next shape.
  - LFO random / smooth random and ENVELOPE: what it did over the last 6 s, the newest on the right.
  - SEQUENCE: a bar per step, the one playing lit, the glides drawn as ramps, the step of the selected row
    outlined. Tap or drag on it sets the step under the finger (5 % steps).
  - ADSR: its shape, each stage as wide as its time (at least 6 %; the sustain a fixed width, or its time in
    ONE SHOT) with its curve, and the point where it is now (at the left at rest). Tap = play it (as a tap of a
    trigger), to hear it without a footswitch.
  - The caption: the shape or type, the rate (Hz or the division) and the value now in %; an ADSR's mode and
    times, or "NO TRIGGER" while no key triggers it.
- **The rows below:** TYPE, then by type SHAPE, SYNC (FREE or a division), RATE (Hz, when free),
  START PHASE / SENSITIVITY, ATTACK, RELEASE / SYNC, RATE, STEPS, GLIDE and one row per step /
  MODE (HOLD, LATCH, ONE SHOT, PICK), ATTACK, ATTACK CURVE, DECAY, DECAY CURVE, SUSTAIN, HOLD TIME
  (ONE SHOT and PICK), RELEASE, RELEASE CURVE, RETRIGGER (FROM WHERE IT IS / FROM 0), PICK LEVEL (PICK only) /
  SOFTEST, HARDEST, SLIDE. Times 0-10 s, finer when
  short; curves in steps of 5 (STRAIGHT = 0). Knob 1 turns a value, MENU press steps it up.
- **An ADSR's triggers:** a TRIGGER row per key that triggers it (TRIGGER · PRESET / STOMP / SCENES for a
  footswitch's, in that mode): the key and when; knob 1 turns a footswitch's when (WHILE HELD, PRESS,
  HOLD), MENU opens WHERE TO on it, MENU hold removes it. + TRIGGER learns one: the next footswitch, toe switch
  or MIDI CC used (an expression pedal is refused). A footswitch is momentary (a press on an ALTERNATE key), in the
  footswitch mode now; the toe switch and MIDI CCs in every mode.
- **Then the links:** a TO row per parameter it moves (MENU = its destination, MENU hold = remove), and
  + NEW LINK, which opens WHERE TO with the chain's blocks and only their parameters; then the values at
  MOD 0% and MOD 100% and the curve.

## In waveod Studio

Presets › Controls… (or Controls in the chain's bar), then **Modulators** at the top (beside Footswitches).
- Modulator 1-4 are listed on the left, each with its type, its settings in a line (Follows your playing, 8 steps ·
  1/8, Starts with A), what it moves and a small drawing of it playing.
- The picked one: its type, the LFO's shape, the drawing (a sequence's steps dragged on it), its knobs (Follows
  the tempo, Rate, Starts at; Sensitivity; Steps, Glide), and the row Moves: its actions as chips, Add an action,
  each opened on the chain's blocks with Knob and the values at MOD 0 % and MOD 100 %.
- On the preset that plays (protocol 23) the editor is live: each change goes to the pedal at once
  (0x1F00002A, `rig_set_controls`), so a modulator, an action or a footswitch is heard while it is edited. The preset
  counts as modified and nothing is stored: "Save preset" stores it with the preset's other edits (the pedal's
  SAVE). Closing with changes asks: save, keep them unsaved (like the chain's edits), or undo them (the preset is
  loaded again if it had no other edits, else the table it had is sent back). If another preset starts playing
  meanwhile the header shows "Not playing" and the editor goes back to writing the stored preset.
- On another preset (or an older firmware) "Write to the pedal" stores the actions and the modulators together.
- On the GRID, a parameter a modulator moves (protocol 24) has a thin arc outside its knob over the range the
  modulator sweeps (its actions' MOD 0 % to MOD 100 %), and the knob's pointer follows the value the pedal plays now
  (the parameter's own value is not what plays while a modulator moves it). The status bar's meters read it ten
  times a second, so a fast LFO shows as a sampled movement, eased between readings. Hovering the arc names the modulator and the range.
- `wvpreset.Preset.mods()` / `set_mods()` read and write the chunk.
- **ADSR** (`ui/src/lib/adsr.ts`, the engine's per-block math in TypeScript; `modwave.ts` draws it):
  - The drawing plays the envelope as the pedal would: a key held about a quarter of the whole shape (at least
    250 ms; the hold time in ONE SHOT), the gate drawn as a bar under it, then the release.
  - Four points to drag: the attack's peak (its time), the decay's end (its time and the sustain level), the
    sustain's end (the level; in ONE SHOT also the hold time) and the release's end (its time). A small circle in
    the middle of each sloping stage drags its curve up or down (steps of 5).
  - Knobs: Mode (While held, Latch, One shot), Attack, Attack curve, Decay, Decay curve, Sustain, Hold time (one
    shot), Release, Release curve, Pressed again. Times on a log scale over 0-10 s.
  - "Starts with": the keys that start it, each a button to that key (in its footswitch mode).
- **A trigger:** on a footswitch, toe switch or MIDI CC, Add an action › **Modulators** › MOD n. A footswitch's
  becomes Only while held unless the key has a second function; an OFF modulator becomes an ADSR ("Modulator 1 is
  now an ADSR"), another type is told it won't trigger. The key's Hold actions are shown struck out and the hint
  says "Hold is off while Press holds a modulator open."

## Verification

- `tests/test_mods.c` (host):
  - every shape at its time;
  - synced to 1/4 at 120 BPM;
  - the start phase;
  - random in range, a value per cycle;
  - the sequencer's steps and glide;
  - the envelope at -20 dB and back to 0 in silence;
  - PICK: the value per pick level, held through the note and the silence, a softer pick, the floor 12 dB under
    Softest (under it ignored, a little over it 0, following Softest), a pick on a note still ringing, a steady tone
    being one pick, slide 0; the ADSR in PICK mode: under its level nothing, a pick starts the attack and plays it
    through as a ONE SHOT, a new pick attacks again, a key plays it, the other modes ignore picks; both through
    waveod's format (type 5, mode 3, byte 27);
  - the ADSR: held / let go at their times, the curves, triggered again in the release (no jump) and from 0, a tap,
    SHOT, LATCH, a press and release in one block, stages shorter than a block, triggers from before a reset;
  - the chunk through waveod's format (an ADSR and its trigger link too; what older builds skip; a block removed
    keeps the trigger);
  - the key path: footswitch A momentary, B press, MIDI CC 20 into a knob; let go in another footswitch mode;
    a trigger on a modulator that is not an ADSR does nothing;
  - routes from 01A's table (none for an off modulator, the whole range by default, stepped values on their grid);
  - nothing written while the chain does not play.
- `tools/check_mods.py FW.bin` (the whole firmware in the emulator, presets over USB): Stereo Util's Gain on
  MOD 1 from -24 to 0 dB, the output level per block against the modulator off:

  | modulator | result |
  |---|---|
  | LFO square 5 Hz | 582 blocks away from a change, all at the expected level (0 or -24 dB) |
  | LFO square 1/4 at 120 BPM | 594 blocks, all right (250 ms each) |
  | ENV, sens 0, a tone at -14 dBFS | -5.60 dB (computed -5.59) |
  | SEQ 4 steps at 10 Hz | 582 blocks, all right (-24, -18, -12, 0 dB) |
  | ADSR on footswitch A, held 900 blocks | every block on the computed curve, sustain at -12.00 dB |
  | A held past the long press | the preset stays |
  | get | the modulators come back as stored |

- `tools/check_adsr_ts.py`: the Studio's `adsr.ts` against the engine's C (`tests/adsr_ref.c` built with the host
  compiler, `tests/adsr_ts.mjs` in Node) over nine cases (held, curves, one shot, triggered again from where it
  is and from 0, latch, a tap in hold mode, zero times, a press and release in one block): worst 1.0e-4 (the
  engine's exp2 is an approximation).

- The screens in the simulator (MOD 1 as LFO and as SEQUENCE, WHERE TO with parameters only) and the Studio's
  dialog against the emulated pedal. The ADSR: its rows, + TRIGGER learning footswitch A, the drawing's point in
  the decay after a tap and in the release after A held 600 ms, WHERE TO's Modulator on A's trigger, CONTROLS'
  card A without the global long press and the links screen marking it OFF. The Studio's ADSR editor in a
  browser (demo backend): dragging the points and a curve, MOD 1 as A's trigger, "Triggered by" going to A, a
  HOLD link on A struck out.
- Not on the pedal yet: docs/verification.md, "Modulators on the pedal".
