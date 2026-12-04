# 4. The chain

The chain is the line of effects your guitar goes through in a preset. This chapter shows how to read it, how to
add, move and remove blocks, how to choose the effect in a block, and how to split the signal into two paths.

## The CHAIN screen

![The CHAIN screen of preset 01A](images/04_chain.png)

Open it with the `CHAIN` card on the MENU screen, or with a push of the **MENU knob** on the home screen.

The chain has 12 places in two rows. The signal enters at `IN`, runs along the top row from left to right, goes
on in the bottom row and leaves at `OUT`. Each block shows the icon and short name of its kind of effect (`DRV`
for a drive, `AMP` for an amp, and so on): in colour when it is on, grey when it is off. An empty place shows `+`.

The selected block is filled in. The bar under the chain belongs to it:

- `ON` / `OFF` turns it on or off.
- Its kind and its effect (for example `DYN Gate 1 ›`): tap it to choose another effect.
- Its position in the chain, for example `SERIES · 1`.
- `EDIT` opens all its settings (see [Editing a block](05-editing-blocks.md)).

The bottom row shows three of the block's settings, which follow **Knobs 1, 2, 3**. When a block has more, ‹ and ›
show the other ones, and a page number such as `1/2` appears under ›.

While you edit a scene, the `ON` / `OFF` button also shows that scene (for example `C2`): turning the block on or
off changes it in that scene only. A setting marked `SCENE` in its corner has its own value in each scene. See
[Scenes](06-scenes.md).

| Control | What it does |
|---|---|
| Tap a block | Select it. Tap it again to edit it. |
| Tap an empty place (`+`) | Choose an effect for it (SELECT EFFECT, below). |
| Hold a block, or drag it | Pick it up and move it (see [How to move a block](#how-to-move-a-block)). |
| Tap `ON` / `OFF` | Turn the selected block on or off. |
| Tap the effect name | Choose another effect for the selected block. |
| Tap `EDIT` | Edit the selected block. |
| Tap `IN`, `OUT` or a ◆ | Show the routing (see [Two paths](#two-paths-parallel-and-dual-lr)). |
| Tap `BPM` `VOL` in the top bar | Show the preset's tempo and volume (see [Tempo and volume](#tempo-and-volume)). Tap again to go back to the block. |
| Drag a value | Change it: up or right raises it. |
| Tap ‹ or › | The previous or next three settings. |
| **MENU knob**: turn | Move the selection along the signal: `IN`, then every place in turn, with the split and merge ◆ where they are. |
| **MENU knob**: push | On a block: edit it (when you let go). On an empty place: choose its effect. On `IN` or a ◆: the next routing mode. On tempo and volume: tap the tempo. |
| Hold the **MENU knob** on a block | Remove the block (`Block removed`). |
| **Knobs 1, 2, 3** | Change the three values in the bottom row. |
| **EFX** | Turn the selected block on or off. |
| **CTRL** | Choose the effect for the selected place: replace the block's effect, or fill an empty place. |
| **EXIT** | Back. |

When an empty place is selected, the bar reads, for example, `EMPTY SLOT · SERIES · 12 · MENU = CHOOSE THE EFFECT`.

### How to add a block

1. Tap an empty place (`+`) where you want the block. Or turn the **MENU knob** to it and push.
2. SELECT EFFECT opens. Tap a category, then an effect. You hear it at once.
3. Press **EXIT** to go back to the chain. The new block stays.

### How to move a block

![Dragging the drive between the two dynamics blocks](images/04_insert.png)

Hold a block for a moment, or just start dragging it. It lifts above your finger, and the bar under the chain tells
you what will happen when you let go:

| Where you let go | What happens | The bar says |
|---|---|---|
| On an empty place | The block moves there. | `DROP AT SERIES · 12` |
| On another block | The two swap places. | `SWAP PLACES WITH AC-BOOST` |
| In the gap between two places | The block goes in between; the blocks after it move along by one. The chain shows the result while your finger is there. | `SERIES · 2: BETWEEN GATE 1 AND AC-BOOST` |
| On the bar under the chain | The block is deleted. | `DROP TO DELETE BLUES OD` |
| Anywhere else | Nothing changes. | `DRAG HERE TO DELETE · OUTSIDE CANCELS` |

With two paths (see below), a block dropped into a gap joins the path of that gap; the blocks that move along to
make room stay on their own path. If that path has no empty place left, a red line shows in the gap and the bar
says `NO EMPTY SLOT IN THIS LANE · DROP ON A BLOCK TO SWAP`.

### How to remove a block

1. Hold the block and drag it down onto the bar under the chain. The bar turns red: `DROP TO DELETE` and the
   effect's name.
2. Let go. `Block removed` appears and the place is empty again.

Or select the block with the **MENU knob** and hold the knob down until `Block removed` appears.

## Two paths: parallel and dual L/R

![A parallel chain with the split selected](images/04_parallel.png)

Tap `IN`, `OUT` or a ◆ to see the routing. The bar shows three modes:

- `SERIES`: one line, as above.
- `PARALLEL`: the signal splits in two at the first ◆ (the split) and comes back together at the second ◆ (the
  merge). Path A is the top row between the two ◆. Path B is the whole bottom row. The blocks before the split
  (`PRE`) and after the merge (`POST`) are heard on both.
- `DUAL L/R`: the signal splits at the ◆ and never comes back together. Path A (the rest of the top row) goes to the
  left output, the bottom row to the right one.

![Dual L/R](images/04_dual.png)

A block's position then names its part of the chain: `PRE · 1`, `PATH A · 2`, `PATH B · 6`, `POST · 1`, or in
`DUAL L/R` `OUT L · 1` and `OUT R · 3`. To move a block to the other path, drag it into a gap of that path or onto
an empty place there.

| Control | What it does |
|---|---|
| Tap `SERIES`, `PARALLEL` or `DUAL L/R` | Choose the mode. |
| **MENU knob**: push (on `IN` or a ◆) | The next mode. |
| Tap a ◆ | Select the split or the merge: its three values show in the bottom row. |
| Drag a ◆ sideways | Move the split or the merge to another gap. The bar says, for example, `SPLIT BEFORE SLOT 3`. |
| Drag the merge ◆ onto `OUT` | Switch to `DUAL L/R` (the bar says `DROP TO SPLIT THE L / R OUTPUTS`). |
| **Knobs 1, 2, 3** | Split selected: `BALANCE A/B`, `LEVEL A`, `LEVEL B`. Merge selected: `MIX A/B`, `PAN A`, `PAN B`. |

What the values do:

- `BALANCE A/B`: how much of the guitar goes into each path. At 50 both get all of it; at 0 only path A, at 100
  only path B.
- `LEVEL A`, `LEVEL B`: the level sent into each path.
- `MIX A/B`: at 0 you hear only path A, at 100 only path B, at 50 both.
- `PAN A`, `PAN B`: where each path sits between left and right. 50 is the centre.

## Tempo and volume

![Tempo and volume](images/04_tempo.png)

Tap `BPM` `VOL` in the top bar (from any of the main screens) to set the preset's tempo and volume. The button
lights up while they show. Tap it again to go back to the selected block.

| Control | What it does |
|---|---|
| **Knob 1** | `BPM`: the preset's tempo. |
| **Knob 2** | `VOLUME`: the preset's volume. |
| Tap `TAP TEMPO`, or push the **MENU knob** | Tap the tempo: tap in time, at least twice. |
| Drag a value | Change it. |
| Tap `BPM` `VOL` in the top bar | Back to the selected block. |

## SELECT EFFECT

![SELECT EFFECT, opened on an empty place](images/04_select_effect.png)

This screen chooses the effect of a block, or of an empty place. The title says which place, for example
`SELECT EFFECT · SERIES · 12`. It has three columns: the categories (`Dynamics`, `Drive`, `Amp`...), the types of
the chosen category, and their effects.

Tapping an effect loads it straight into the chain, so you hear it at once and can try one after another. The
three values at the bottom then belong to it. Before anything is loaded, the bottom says, for example,
`TAP A MODEL TO ADD IT TO SERIES · 12`. Choosing another effect replaces the block's effect and its settings.
**EXIT** keeps the last one you loaded.

A ★ at the end of an effect's row means it has a default favorite: choosing it starts from that favorite's
settings (see below). In the `Clone` category, NAM captures show their rate (`44.1k` or `48k`) at the end of the row
(see [NAM](../nam.md)).

| Control | What it does |
|---|---|
| Tap a category | Show its types and effects. |
| Tap a type | Jump to that type's effects. |
| Tap an effect | Load it into the block. |
| Drag a column up or down | Scroll it. |
| Drag a value (bottom) | Change it. |
| Tap ‹ or › (bottom) | The previous or next three settings. |
| **MENU knob**: turn | Move through the effects of the category, without loading them. |
| **MENU knob**: push | Load the effect under the cursor. |
| **Knobs 1, 2, 3** | With an effect loaded: its three values. On an empty place: **Knob 1** = category, **Knob 2** = type, **Knob 3** = effect (push the **MENU knob** to load it). |
| **EXIT** or **‹** | Back. The effect you loaded stays. |

## FAVORITES

![FAVORITES, with a favorite's actions](images/04_favorites.png)

A favorite is a block saved with all its settings under a name of your own, ready to use in any preset. The pedal
keeps up to 128.

★ `FAVORITES` is the first entry of the category column on SELECT EFFECT (scroll the column up if you don't see it).
The list starts with the favorites of the block's own kind. Each row shows the favorite's name and, on the right,
its effect, or `MISSING` if that effect is not on the pedal. You can also save a block as a favorite from its EDIT
screen with ★ (see [Editing a block](05-editing-blocks.md)).

| Control | What it does |
|---|---|
| Tap ★ `FAVORITES` | Show the favorites. |
| Tap `+ SAVE THIS BLOCK` | Save the block as a new favorite: type a name, then press **SAVE** or tap `OK`. Shown only when the block already has an effect. |
| Tap a favorite | Load it into the block, settings and all. |
| Hold a favorite | Show its actions at the bottom: `RENAME`, `UPDATE`, `DEFAULT`, `DELETE`. |
| Tap `RENAME` | Give it another name. |
| Tap `UPDATE` | Store the block as it is now in this favorite. |
| Tap `DEFAULT` | Make it its effect's default: choosing that effect anywhere starts from this favorite. Tap again to undo. Each effect has one default at most. |
| Tap `DELETE` | It turns into `DELETE?`. Tap again to delete the favorite. |
| **MENU knob**: turn | Move through the list. With the actions shown: choose an action. |
| **MENU knob**: push | Load the favorite, or run the chosen action. |
| Hold the **MENU knob** | Show the actions of the favorite under the cursor. |
| **EXIT** | Close the actions. Without actions: back. |
| **Knobs 1, 2, 3** | With an effect loaded: its three values. On an empty place: **Knob 1** = category, **Knob 2** = the next or previous kind of effect in the list, **Knob 3** = the list. |

## Missing effects

An effect you add to the pedal from your computer can be removed again later. A preset that used it keeps the
block, but its name shows `MISSING`. The block lets the sound through unchanged, so the rest of the preset works as
before.

You can leave it, remove it (drag it onto the bar under the chain), or give it another effect: tap its name, or
press **CTRL**, and choose one. If the effect is put back on the pedal, the block works again.
