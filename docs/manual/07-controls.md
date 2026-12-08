# 7. Footswitches, pedals and MIDI

This chapter shows how to decide what the footswitches, the expression pedals and MIDI messages do.

The idea is simple. A **control** is something you step on, move or send: a footswitch, a pair of footswitches, the
toe switch, an expression pedal, a MIDI CC or a modulator. Each control has **links**, and each link goes to a
**target**: a block (on or off), a knob of a block, a scene, a function such as `TAP` or `TUNER`, or a MIDI message
sent out. One control can have many links, so one press can turn a drive on, a chorus off and raise the delay's
feedback at the same time.

Each preset has its own links, saved with the preset. There is also one global set of links that every preset
shares (see [Global controls](#global-controls)). Modulators have their own chapter: [Modulators](08-modulators.md).
For the technical details see [the controls reference](../controls.md).

## The CONTROLS screen

![The CONTROLS screen in STOMP mode](images/07_controls_cards.png)

Press **CTRL** on the `PRESET`, `STOMP` or `SCENES` screen, or tap `CONTROLS` on the MENU screen. The cards sit
where the controls are on the pedal: **A** to **D** along the bottom, **BANK −** and **BANK +** above **C** and
**D**, and the two expression pedals above **A** and **B**. Each card lists what its control does, one line per link,
and how many links it has. `HOLD` in front of a line means it acts on a long press. On the `EXP 1` card, `A` and `B`
are the pedal's two groups and `TOE` is its toe switch.

The title shows which footswitch mode you are looking at (for example `CONTROLS · STOMP MODE`). Grey lines come
from the global links. Below the cards, the `MIDI` bar lists the MIDI CCs that have links, and `KNOBS` shows what
the three quick knobs turn. A second page holds the modulators.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Highlight a card, then `MIDI`, `KNOBS` and the four modulators (the page follows). |
| **MENU knob**: push | Open the highlighted control's links. `MIDI` opens the first CC that has links (or CC 1). `KNOBS` opens the quick knobs. |
| Tap a card | Open its links. |
| **EFX** | Show the next footswitch mode: `PRESET MODE`, `STOMP MODE`, `SCENES MODE`. It only changes what you see. |
| **EXP** | Open the links of `EXP 1`. |
| The view button (top right), or hold **CTRL** | Switch to the list view. The pedal remembers your choice. |
| Swipe sideways, or tap a segment along the bottom | The other page (`CONTROLS · MODULATORS`). |
| **EXIT**, **‹** or **CTRL** | Back. |

## The list view

![The CONTROLS list view](images/07_controls_list.png)

The same information as a list: one row per control, in groups (`FOOTSWITCHES`, `PAIRS`, `EXPRESSION`,
`MODULATORS`, `MIDI`, and `KNOBS` at the end). Each row shows the first two links, and `+2` and so on for the others.
A grey row with a `G` tag plays links from the global set. `NO LINKS` means the control does nothing in this mode.
`NOTHING (NO GLOBALS)` means the preset blocks the global links on purpose.

The `PAIRS` group holds `A + B`, `B + C`, `C + D` and `BANK − & +` (two footswitches stepped on together). A pair's `PRESS` links run when you let go of it, however long you
held it; its `HOLD` links run once both have been held for a moment (then nothing more on letting go), its
`WHILE HELD` links while both are down. In
`PRESET MODE` it also holds `ACTIVE PRESET`: what happens when you step on the footswitch of the preset that is
already playing.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Move the cursor. |
| **MENU knob**: push | Open the row's links. |
| Tap a row | Open its links. |
| Drag up or down | Scroll. |
| **EFX** | Show the next footswitch mode. |
| **EXP** | Open the links of `EXP 1`. |
| The view button, or hold **CTRL** | Back to the cards. |
| **EXIT**, **‹** or **CTRL** | Back. |

## A control's links

![The links of footswitch A in STOMP mode](images/07_links.png)

This screen lists one control's links. Its title says what kind of control it is: `FOOTSWITCHES · STOMP MODE` for
a footswitch (its links are different in each footswitch mode), `PEDALS · ALL MODES` for the toe switch and the
expression pedals, `MIDI · ALL MODES` for a MIDI CC.

The rows:

- `KEY`: the control and how many links it has (`A · 1`).
- `CARD NAME`: the name on the footswitch's card on the `STOMP` screen, up to 8 characters. `(AUTOMATIC)` uses the
  first link's name.
- `COLOR`: the card's and the footswitch light's colour. `AUTOMATIC` takes the colour of the first block's
  category. `SCENES` mode has a colour of its own for each footswitch (set it with `SCENES` mode shown): the scene's
  light and its card on the `SCENES` tab take it while that scene plays; `AUTOMATIC` there is cyan. `PRESET` and
  `STOMP` mode share the other one.
- `MODE`: `FREE` or `ALTERNATE` (see [Footswitch modes](#footswitch-modes-free-and-alternate)). `GLOBAL · FREE`
  means the preset follows the global setting.
- One row per link. Its title says when it acts: `PRESS`, `HOLD` (a long press) or `WHILE HELD` for a footswitch,
  `PEDAL` for a pedal, `MIDI` for a CC. `GLOBAL · PRESS` rows are global links playing in this preset.
- `+ NEW LINK`: add a link.

`CARD NAME`, `COLOR` and `MODE` show `-` for anything that is not a single footswitch.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Select a row. |
| **MENU knob**: push | When you let go: on `KEY`, learn the control (next section). On `CARD NAME`: type a name. On `COLOR` or `MODE`: the next choice. On a link: open it (`WHERE TO`). On `+ NEW LINK`: add one. On a `GLOBAL ·` row: copy those links into the preset (`COPIED TO THE PRESET`) and open it. |
| **Knob 1** | Change the selected row: another control on `KEY`, the colour, the mode. |
| Hold **MENU knob** | Remove the selected link (`LINK REMOVED`). On a `GLOBAL ·` row: this preset stops playing those global links; the row reads `NOTHING (NO GLOBALS)` (`NO GLOBALS IN THIS PRESET`). |
| **EFX** | The same control in the next footswitch mode. |
| **EXIT** | Stop learning; otherwise back. |
| **CTRL** or **‹** | Back. |
| Tap a row | Select it. Tap it again: the same as pushing the **MENU knob**. |
| Drag a row sideways | The same as turning **Knob 1**. |
| Hold a link | Remove it. |
| Drag up or down | Scroll. |

### How to pick a control by using it

1. Select `KEY` and push the **MENU knob**. The row reads `PRESS, MOVE A PEDAL OR SEND A CC`.
2. Step on a footswitch, move a pedal, press the toe switch, or send a MIDI CC from your controller.
3. The screen now shows that control's links. Press **EXIT** to stop waiting.

With **Knob 1** on `KEY` you can also step through every control: `A` to `D`, `BANK −`, `BANK +`, the pairs,
`ACTIVE PRESET AGAIN`, `EXP 1 TOE`, `EXP 1A`, `EXP 1B`, `EXP 2`, `EXT. FS 1`, `EXT. FS 2` and `MIDI CC 1` to
`MIDI CC 127`.

## Where a link goes (WHERE TO)

![WHERE TO for footswitch A](images/07_where_to.png)

This screen opens when you open a link or add one. It has three columns, like the effect browser:

1. **Where**: the blocks of the chain, then `Scenes`, `Functions`, `Modulator` and `MIDI`. A pedal only offers blocks
   and `MIDI`.
2. **What**: for a block, `TURN BLOCK ON`, `TURN BLOCK OFF` and its knobs; for a pedal's block, `ON WHEN MOVED` and
   `WITH THE GROUP`; the four scenes, `NEXT SCENE` and `PREVIOUS SCENE`; the functions (below); `SEND CC` and
   `SEND PC`.
3. **When**: for a footswitch, `PRESS`, `HOLD` or `WHILE DOWN`. For a pedal or a MIDI CC, the curve: `LINEAR`,
   `SLOW` or `FAST`.

Choosing something changes the link at once, so you hear it straight away. The title names the control and the
mode (`A · STOMP » WHERE TO`).

How a footswitch link acts:

- `PRESS`: each press flips the link. With `TURN BLOCK ON` the block goes on, then off at the next press.
  `TURN BLOCK OFF` does the opposite, so one press can turn one block on and another off.
- `HOLD`: the same, on a long press.
- `WHILE DOWN`: on only while your foot holds the footswitch down; it goes back when you let go.

All the block and knob links of one footswitch share one on/off state, so they always switch together.

![A knob link: the values at the bottom](images/07_where_to_param.png)

When the link moves a knob, its two values appear at the bottom: `OFF` and `ON` for a footswitch (the value before
and after the press), `HEEL` and `TOE` for a pedal, `AT 0` and `AT 127` for a MIDI CC. The third value is `WHEN` or
`CURVE`.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Move the cursor through every choice, destination after destination. |
| **MENU knob**: push | Take the choice under the cursor (when you let go). |
| Hold **MENU knob** | Remove the link (`LINK REMOVED`) and go back. |
| **Knob 1** | A knob link: the `OFF` / `HEEL` / `AT 0` value. A MIDI link: the CC or PC number. Otherwise: the destination. |
| **Knob 2** | A knob link: the `ON` / `TOE` / `AT 127` value. A MIDI link: the channel. Otherwise: move the cursor. |
| **Knob 3** | `WHEN` or `CURVE`. |
| Tap a destination | Show its choices. |
| Tap a choice | Take it. |
| Tap a `WHEN` or curve | Choose it. |
| Drag a column up or down | Scroll it. |
| Drag a value sideways | Change it. |
| **EXIT** or **‹** | Back. A new link with nothing chosen is dropped. |

`NONE (REMOVE)`, the first of the functions, also removes the link. The toe switch and `ALTERNATE` footswitches have
no `WHEN` column: they act on a press only.

### The functions

| Function | What it does |
|---|---|
| `TAP` | Tap tempo. |
| `TUNER` | Opens the tuner. |
| `LOOPER` | Opens the looper. |
| `DRUMS` | Starts or stops the drum machine. |
| `RHYTHM -`, `RHYTHM +` | The previous or next drum pattern. |
| `EXP A/B` | Flips EXP 1 between its groups A and B. |
| `PRESET -`, `PRESET +` | The previous or next preset. Repeats while held. |
| `BANK -`, `BANK +` | The BANK screen on the previous or next bank, or that bank at once with `BANK SELECT` on `INSTANT` ([Playing live](02-playing-live.md)). Repeats while held. |
| `BANKS` | Opens the BANK screen on the bank that is playing. |
| `PRESET A` to `PRESET D` | Loads that preset of the current bank. |
| `MODE` | The next footswitch mode: `PRESET`, `STOMP`, `SCENES`. |

### MIDI out links

![A MIDI out link](images/07_midi_out.png)

Choose `MIDI`, then `SEND CC` or `SEND PC`, to send a message to other gear. The pedal sends it on both MIDI outputs
(the TRS jack and USB). The values at the bottom are the number, the `CHANNEL`, `WHEN` or `CURVE`, and for a CC
its two values (`OFF` and `ON`, or `HEEL` and `TOE`).

- From a footswitch, a CC flips between its two values like a block, and the footswitch's light shows it. A PC is
  sent on every press.
- From a pedal or a MIDI CC, a CC follows the position, from its first value to its second.

The two CC values change only by dragging them sideways.

## What controls this knob (FROM WHERE)

![FROM WHERE for the drive's GAIN, after footswitch B was linked](images/07_from_where.png)

The quickest way to link a knob. On the edit screen of a block, hold a knob's value, or press **EXP** to use the
last knob you turned. See [Editing blocks](05-editing-blocks.md).

The screen shows the footswitches and pedals like the CONTROLS screen. Cards that already move this knob are lit,
with their values (`20 » 100`). The others show `+` and how many links they have already (`IN USE: 1`). While the
screen is open, the pedal waits for you:

- Step on a footswitch (hold it for a `HOLD` link). The link starts at the knob's value now and goes to the other
  end of its range. Footswitch links made here work in `STOMP` mode.
- Move an expression pedal: it sweeps the whole range, heel to toe, in every mode.
- Send a MIDI CC: it sweeps the whole range, 0 to 127.

Then `WHERE TO` opens on the new link so you can set its values.

| Control | What it does |
|---|---|
| Step on a footswitch, move a pedal, send a CC | Link it to this knob. |
| **MENU knob**: turn | Highlight a card (`MIDI` last). |
| **MENU knob**: push | When you let go: open the card's link; a new one when it is not lit. On `MIDI`: a reminder to send a CC. |
| Tap a card | The same as pushing the **MENU knob**. |
| Hold **MENU knob** | Remove the highlighted card's link to this knob. |
| Hold a card | Remove all its links to this knob. |
| **Knob 1** | Another knob of the same block. |
| **EFX**, or tap `VALUE PER SCENE` | Give this knob its own value in each scene, or not (see [Scenes](06-scenes.md)). |
| **EXIT**, **‹** or **EXP** | Back. |

On the edit screen, a corner of each knob names what moves it: a footswitch, a pedal, a modulator or `SCENE`.

## Footswitch modes: FREE and ALTERNATE

![Footswitch A set to ALTERNATE](images/07_alternate.png)

Each footswitch has a `MODE` in each footswitch mode:

- `FREE` (the default): its links act as set: `PRESS`, `HOLD` and `WHILE HELD`.
- `ALTERNATE`: the footswitch has two functions, `FUNCTION 1` and `FUNCTION 2`, each with its own links. Hold it for
  two seconds to switch to the other function; the screen says `A: FUNCTION 2`. A shorter press is a normal press,
  however long you hold it. Only `PRESS` links act, so the screen marks the others `HOLD · OFF`. Changing the mode
  shows `ALTERNATE: ONLY PRESS LINKS ACT` when this matters. While the other function has no links, the footswitch
  does not switch to it: holding it is a normal press.

The function a footswitch is on stays when you change presets.

### How to make a footswitch with two functions

1. On the CONTROLS screen, press **EFX** until the title shows the mode you want, and open the footswitch.
2. Select `MODE` and turn **Knob 1** to `ALTERNATE`.
3. Add links under `+ NEW LINK · FUNCTION 1` and `+ NEW LINK · FUNCTION 2`.
4. Save the preset.

### When a footswitch acts

A footswitch acts the moment you step on it, unless it can still become something else: a long press (it has
`HOLD` links), a switch of function (`ALTERNATE`), or a pair. Then it acts when you let go, or a moment after you
step on it when only a pair is possible. With the factory global links, `A` to `D` in `PRESET` mode act when you let
go.

## The expression pedals

![The links of EXP 1A](images/07_exp_links.png)

The built-in pedal is **EXP 1**. It has two groups of links, `EXP 1A` and `EXP 1B`. The toe switch (press hard on the
toe) flips between them; that is the factory job of `EXP 1 TOE`. The EXP light shows the group: green for A, red
for B. A second pedal in the **EXP 2 jack** is `EXP 2`. Pedal links are the same in every footswitch mode.

Press **EXP** on almost any screen to open the links of EXP 1's current group.

![A pedal link in WHERE TO](images/07_where_to_pedal.png)

What a pedal link can do:

- Move a knob from its `HEEL` value to its `TOE` value. The `CURVE` decides how: `LINEAR`, `SLOW` (finer near the
  heel) or `FAST` (finer near the toe). One pedal can move any number of knobs.
- `ON WHEN MOVED`: the block turns on as soon as the pedal leaves the heel, and off after half a second back at the
  heel. This is the classic auto-engaging wah.
- `WITH THE GROUP` (EXP 1A and 1B only): the block is on while EXP 1 is in that group, off in the other.
- `SEND CC`: a MIDI CC that follows the pedal.

Moving a pedal is not an edit: the preset does not show unsaved changes, and the scenes keep their values.

### The EXP 2 jack

In GLOBAL › `EXP 2 / EXT. FS`, `EXP 2 JACK` sets what is plugged in: `PEDAL`, `1 FOOTSWITCH` or `2 FOOTSWITCHES`.
As footswitches, `EXT. FS 1` and `EXT. FS 2` are controls like **A** to **D**: give them links on the controls
screen (in the `FOOTSWITCHES` group, or learn them by stepping on one), with `PRESS`, `HOLD` and `WHILE HELD`.
Their links are the same in every footswitch mode. One without links runs the function GLOBAL gives it, for every
preset, when you let go. See [Global settings](12-global.md).

## Calibrating the expression pedals

![The EXP calibration](images/07_exp_cal.png)

If a pedal does not reach the full range, or the toe switch flips by itself, calibrate it. Open GLOBAL, select the
`EXP PEDALS` card and push the **MENU knob** (or tap the `EXP 1` or `EXP 2` setting there).

The drawing moves with the pedal. The bar at the bottom shows the pedal's whole travel, the calibrated range, where
the pedal is now (white) and where the toe switch starts (red). The pedals move nothing while this screen is open.

| Control | What it does |
|---|---|
| **MENU knob**: push, or tap the button | `CALIBRATE`, then `NEXT`, then `SAVE`. |
| **MENU knob**: turn, or tap `EXP 1` / `EXP 2` | Choose the pedal (not during the steps). |
| **Knobs 1, 2, 3** | Fine-tune the heel, the toe and the toe switch point, one step at a time. |
| **EXIT** or **GLOBAL** | During the steps: cancel, nothing changes. Otherwise: back. |

### How to calibrate a pedal

1. Push the **MENU knob** (`CALIBRATE`).
2. Rock the pedal all the way back to the heel and push the **MENU knob** (`NEXT`).
3. Push the pedal all the way to the toe without pressing the toe switch, and push the **MENU knob**. For EXP 2 this
   is `SAVE` and you are done.
4. EXP 1 only: press the toe hard, down through the switch, let go, and push the **MENU knob** (`SAVE`).

`Range too short: start again from the heel` means the pedal hardly moved. If you skip the toe switch in step 4, the
old switch point stays (`EXP 1 calibrated · switch not pressed`). The calibration is stored when you leave the
screen.

## The quick knobs and EXP 1

![QUICK KNOBS AND EXP 1](images/07_quick_knobs.png)

The three quick knobs are **Knobs 1, 2, 3** on the `PRESET` screen. Here you choose what each one turns, and which
group EXP 1 starts in when the preset loads. Open it with `KNOBS` on the CONTROLS screen, or hold your finger on a quick
knob on the `PRESET` screen. Changes are saved with the preset.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Select a row. |
| **Knob 1** | On `KNOB 1` to `KNOB 3`: what it turns: a block, `PRESET BPM`, `PRESET VOLUME`, or `-` for nothing. On `EXP 1 STARTS ON`: `A` or `B`. |
| **Knob 2** | The block's knob. |
| **MENU knob**: push | The next choice, like **Knob 1**. |
| Tap a row | Select it. Tap it again: the next choice. |
| Drag a row sideways | The same as turning **Knob 1**. |
| **EXIT**, **‹** or **CTRL** | Back. |

## MIDI

A MIDI CC is a control like a footswitch, the same in every footswitch mode. Give a CC links on the CONTROLS screen
(`MIDI`, then learn it on `KEY`), or send it while `FROM WHERE` is open. CC 0, 68 and 69 cannot have links.

What a CC's value does to its links:

- Knobs and MIDI out CCs follow the value: 0 is the `AT 0` value, 127 the `AT 127` value.
- Blocks turn on from 64 up and off below (`TURN BLOCK OFF`: the other way round).
- Functions, scenes and program changes run when the value is 64 or more.

A CC with links does what its links say instead of its fixed job, below.

### Fixed MIDI messages

The pedal listens on the channels set in GLOBAL › `MIDI` (see [Global settings](12-global.md)). A program change
0–119 loads presets `01A` to `30D`; after CC 0 = 1 it loads `31A` to `60D`.

| CC | What it does |
|---|---|
| 7 | Preset volume (0–100). |
| 11 | EXP 1 position (0–100). |
| 13 | EXP 1 group: A below 64, B from 64. |
| 16, 18, 20 | Quick knob 1, 2, 3 to a position (0–100 % of its range). |
| 17, 19, 21 | Quick knob 1, 2, 3 one step down (below 64) or up. |
| 22, 23 | Next / previous bank, at once (whatever `BANK SELECT` says). With the BANK screen open: the bank it shows. |
| 24, 25 | Next / previous preset. |
| 26, 27, 28 | The BANK screen: open (64 and up) or back home. With it open, 26 and 27 show the next and previous bank. |
| 29 | `PRESET` mode (below 64) or `STOMP` mode. |
| 30 | Scene 1–4 (values 0–3). |
| 31 | Footswitch mode: 0 `PRESET`, 1 `STOMP`, 2 `SCENES`, 3–127 the next one. |
| 43–54 | The block at chain position 1–12: off (below 64) or on. |
| 58, 59, 92 | Tuner, looper, drum machine: open (64 and up) or back home. |
| 60–67 | Looper: 60 record / overdub, 61 auto record, 62 stop (below 64) / play, 63 undo / redo, 64 erase, 65 / 66 record / playback level, 67 `POST` (below 64) / `PRE`. |
| 68, 69 | Tempo: CC 69 is the BPM. After CC 68 = 1, CC 69 adds 128 (until CC 68 = 0). |
| 70 | Tap tempo. |
| 71–74 | What footswitches A–D do in `STOMP` mode. |
| 75, 76, 77 | Looper reverse, half speed, sync: off (below 64) or on. |
| 93 | Drum machine: stop (below 64) or play. |
| 94 | Drum pattern (0–99; 100–119 for your own rhythms 1–20). |
| 95 | Drum volume. |

## Global controls

![GLOBAL CONTROLS](images/07_global_controls.png)

The global links belong to the pedal, not to a preset. They hold everything that has nothing to do with a preset's
blocks: functions, scenes and MIDI out. From the factory they do the usual jobs:

- `PRESET` mode: **A** to **D** load presets A to D of the bank; **BANK −** and **BANK +** change banks.
- `SCENES` mode: **A** to **D** call scenes 1 to 4; **BANK −** and **BANK +** change banks, as in the other modes.
- In every mode: `A + B` opens the tuner, `C + D` the looper, `BANK − & +` changes the footswitch mode.
- The toe switch flips EXP 1 between A and B.

A preset plays the global links for a control unless it has its own links there (for the same kind of press). So
a preset with its own `BANK +` link plays only that one; every other preset keeps the global `BANK +`.

Open them from GLOBAL › `CONTROLS` › `LINKS`. The screen is the CONTROLS screen titled `GLOBAL CONTROLS`, without
`KNOBS` and modulators; `WHERE TO` offers no blocks and no `Modulator`. Removing a global link removes it from
every footswitch mode it is in (`REMOVED IN EVERY MODE`). The global links are stored when you leave these screens.

### How to change a global link for one preset only

1. Open the control's links from the preset's CONTROLS screen. Its global links show as `GLOBAL · PRESS` (or
   `GLOBAL · HOLD`) rows.
2. Select the row and push the **MENU knob**. The links are copied into the preset (`COPIED TO THE PRESET`) and
   `WHERE TO` opens.
3. Choose the new target. Adding a link with `+ NEW LINK` copies the global `PRESS` links first too, so the new
   link joins them.
4. Save the preset. Other presets keep the global links. To bring them back to this preset, remove its own links on
   that control.

To turn a global link off for one preset, without a new target, select its `GLOBAL ·` row and hold the **MENU knob**
instead: the row reads `NOTHING (NO GLOBALS)`. Save the preset.
