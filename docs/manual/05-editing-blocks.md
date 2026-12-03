# 5. Editing a block

The EDIT screen shows every setting of one block. This chapter covers that screen, the spectrum analyser you can
open on it, and the MIC screen of cabinet and IR blocks. What each effect's settings do is not covered here.

## The EDIT screen

![The EDIT screen of an amp](images/05_edit.png)

Open it from the CHAIN screen: tap the selected block again, tap `EDIT`, or push the **MENU knob** (see
[The chain](04-chain.md)). The title shows the block's position and, when there is more than one page, the page:
`EDIT · SERIES · 5 · PAGE 1/2`.

From the top down:

- **The strip**: every block of the chain, by kind (`DYN`, `DRV`, `AMP`...). The bar under each one is in colour
  when the block is on, grey when it is off. The block you are editing has a white outline.
- **The head**: the block's kind, its effect (`Brit 50JP ▾`), then ★, `FFT`, `MIC` (cabinet and IR blocks only)
  and `ON` / `OFF`.
- **The settings**, in rows of three, two rows per page. The active row has a coloured bar on its left;
  **Knobs 1, 2, 3** change its three values.

A word in a setting's top right corner tells you what else moves it: `SCENE` when it has its own value in each scene
([Scenes](06-scenes.md)), or the name of a footswitch or pedal linked to it, for example `EXP 1A`. A `+` after the
name means more than one.

| Control | What it does |
|---|---|
| Tap a block in the strip | Edit that block instead. |
| Hold a block in the strip | Turn it on or off: a bar fills along it, and the block switches when it is full. |
| Tap the effect name | Choose another effect (SELECT EFFECT, see [The chain](04-chain.md#select-effect)). |
| Tap ★ | Save the block as a favorite: type a name, then press **SAVE** or tap `OK`. |
| Tap `FFT` | Show or hide the spectrum analyser (below). |
| Tap `MIC` | Open the MIC screen (cabinet and IR blocks, below). |
| Tap `ON` / `OFF` | Turn the block on or off. |
| Tap a row | Make it the active row. |
| Drag a value left or right | Change it: right raises it. |
| Swipe the settings up or down | The next or previous page. |
| Hold a value | Choose what controls it: a footswitch, a pedal, a MIDI message or scenes. See [Controls](07-controls.md). |
| **MENU knob**: turn | Choose the active row. After the last row it starts again at the first. |
| **MENU knob**: push | The next row. On the mic rows of a cabinet or IR block: open the MIC screen. |
| **Knobs 1, 2, 3** | Change the three values of the active row. |
| **EFX** | Turn the block on or off. |
| **CTRL** | Choose another effect (SELECT EFFECT). |
| **EXP** | Choose what controls the value you turned last (the same as holding it). |
| **EXIT** or **‹** | Back. |

### How to save a block as a favorite

1. Set the block up the way you like it.
2. Tap ★ in the head. The `NEW FAVORITE` screen opens with the effect's name.
3. Type a name (see [Saving](03-saving.md) for the keyboard) and press **SAVE** or tap `OK`. `Favorite saved:` and
   the name appear.

You will find it under ★ `FAVORITES` on SELECT EFFECT ([The chain](04-chain.md#favorites)).

## The spectrum analyser

![The spectrum analyser on the EDIT screen](../images/pedal_spectrum.png)

Tap `FFT` to see what the block does to your sound while you play and turn its knobs. The top half of the screen
shows the sound going into the block (`BEFORE`, a grey line) and coming out of it (`AFTER`, filled in the block's
colour), from low notes on the left to high ones on the right. The strip goes away, and the active row stays below
on the three knobs; the title shows the row, for example `EDIT · SERIES · 5 · ROW 1/3`.

The analyser stays on for every block you edit until you tap `FFT` again. More detail: [Spectrum analyser](../spectrum.md).

| Control | What it does |
|---|---|
| Tap `FFT` | Hide the analyser. |
| Tap `BEFORE` `AFTER` | Show the whole preset instead: `INPUT` (your guitar) and `OUTPUT` (the end of the chain). Tap again to go back. |
| Tap the picture | Show a cursor with the frequency and both levels. Tap it again to hide it. |
| Hold the picture | Freeze it (`PAUSED`). Hold again to let it run. |
| Swipe the settings up or down | The next or previous row. |
| **MENU knob**: turn | Choose the row. |
| **Knobs 1, 2, 3** | Change the row's three values. |

## The MIC screen

![The MIC screen](../images/pedal_mic.png)

![The EDIT screen of a cabinet, with MIC](images/05_edit_cab.png)

Cabinet and IR blocks have a `MIC` button in the head, and rows of mic settings (`MIC POSITION`, `MIC DISTANCE`,
`MIC ANGLE` and more). The MIC screen lets you place the microphone in front of the speaker by hand. Open it with
`MIC`, or push the **MENU knob** on one of the mic rows.

The title names the mic and the cabinet, for example `MIC A · Brit MD 4x12`. The left view shows the speaker from the
front, the right one from the side, with the mic type in its corner (`Original` is the mic the cabinet was recorded
with). Below are `POSITION`, `DISTANCE` and `ANGLE`, and a line showing how the sound changes compared with the
cabinet as it was recorded.

There are two mics, `A` and `B`. Mic B is `OFF` until you turn it on in its rows on the EDIT screen. More detail:
[Cab / IR engine and the virtual mic](../cab.md).

| Control | What it does |
|---|---|
| Tap `A` or `B` | Choose which mic you are placing. |
| Drag the mic on the front view | `POSITION`: from the centre of the speaker to its edge. |
| Drag the mic on the side view | Sideways: `DISTANCE` from the speaker. Up or down: `POSITION`. |
| Drag the back of the mic on the side view | `ANGLE`. |
| Tap the mic type | The next mic type. |
| Tap the dimmed mic | Switch to that mic. |
| Hold the mic | Put it back where it started (the type stays). |
| **Knobs 1, 2, 3** | `POSITION`, `DISTANCE`, `ANGLE`. |
| **MENU knob**: turn | The mic type. |
| **MENU knob**: push | The other mic. |
| **EFX** | Put the mic back where it started (the type stays). |
| **EXIT** or **‹** | Back to the EDIT screen. |
