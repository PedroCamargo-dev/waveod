# 3. Saving and naming presets

Every change you make to a preset (a block switched, a knob turned, a new effect) plays at once, but it is kept only
until you load another preset. This chapter shows how to save it, where, and under which name.

## Unsaved changes

![A preset with unsaved changes: the save button in amber, with a dot](images/03_edited.png)

As soon as you change something, the pedal marks the preset as changed:

- The save button at the right end of the top bar turns amber, with a dot
  ([The top bar](01-getting-around.md#the-top-bar)).
- In the preset list and the bank selection, a `*` follows the name of the preset playing
  ([The preset list](02-playing-live.md#the-preset-list),
  [The bank selection](02-playing-live.md#the-bank-selection)).
- On the save screen, the line under the title says the preset `has changes`.

A block switched on or off counts, also with a footswitch in Stomp mode; so does a knob turned, a block added, moved
or removed, the tempo or volume, a scene edited, an action of this preset, the name. Calling a scene, or moving an
expression pedal, does not.

Loading another preset throws the changes away, without asking. Save first if you want to keep them.

## The save screen

![The save screen, on the preset's own place](images/03_save.png)

Press **SAVE**, or tap the save button in the top bar (on the home screens, the chain and the tuner). On the tuner
**SAVE** does nothing: tap the button there. On the looper neither works: leave it first. The save screen opens on the
place the preset came from. From the top:

- The title, `Save`, and under it the preset being saved: its number and name, `has changes` when it has, and
  `A to D pick the letter`.
- The place card, with the white ring: the place where the preset will be saved (its number in amber), the name of the
  preset there now, and what saving does to it. The arrows at its right step from place to place.
  - `Same preset: keeps your changes`: the preset's own place. It is saved over itself.
  - `Saving here replaces Love of God` (in amber): a preset you saved there before is lost.
  - `Saving here replaces a factory preset` (in amber): the factory preset there is lost.
  - `(empty)` and `Free place: nothing is replaced`: nothing is there yet.
- `Name`: the name the preset is saved under. Tap it to change it ([below](#the-name-keyboard)).
- `Bank`: the bank of the place; `Knob 2` says which knob changes it.
- Three buttons: `Cancel`; `Swap`, which reads `Swap the two` when a preset is at the place, and is dim on the
  preset's own place; `Save`, which reads `Replace` when saving replaces a preset.

Saving over another preset asks no question: the amber line and `Replace` are the only warning.

While this screen is open, the buttons and footswitches work for it only.

| Control | What it does |
|---|---|
| **MENU knob** or **Knob 1**: turn | The place: one preset forward or back. |
| **Knob 2** | The place: one bank forward or back. |
| **A**–**D** | That letter in the place's bank. |
| **BANK −**, **BANK +** | The place: one bank back or forward. |
| Tap an arrow on the place card | One place back or forward (holding it also moves one place). |
| Swipe the place card to the left or right | The next or previous place. |
| Swipe the place card up or down | The next or previous bank. |
| **MENU knob**: push, **SAVE**, or tap `Save` (`Replace`) | Save. |
| **CTRL**, or tap `Name` | The name keyboard ([below](#the-name-keyboard)). |
| **EFX**, or tap `Swap` (`Swap the two`) | Swap the two presets ([below](#how-to-swap-two-presets)). |
| **EXIT**, **‹**, or tap `Cancel` | Leave without saving. |
| Hold **EXIT** | The home screen, without saving. |
| Expression pedals | Work as usual. |
| **DRUM**, **GLOBAL**, **EXP**, **Knob 3**, the external footswitches | Nothing. |

When the preset is saved, the button shows `Saving...` for a moment, a message such as `Preset saved to 01A` appears,
and you go back to the screen you came from. The save button's dot goes away.

The next time you turn the pedal on, it starts on the preset that was playing when you turned it off, saved or not:
the pedal remembers a preset once it has played for 3 seconds, however you chose it. Unsaved changes are not kept;
the preset starts as it was last saved.

If the pedal cannot write the preset, a message says so and the save screen stays open. The message points to
`About` for the details (Settings › `About` › `Diagnostics`, see [`About`](12-global.md#about)): leave the save screen
first, since **GLOBAL** does nothing there.

### How to save your changes

1. Press **SAVE**.
2. Press **SAVE** again (or push the **MENU knob**, or tap `Save`).

### How to save to another place

![Saving to another place: here 01B, a factory preset that saving replaces](images/03_save_other.png)

1. Press **SAVE**.
2. Turn the **MENU knob** (or **Knob 2** for the bank, or step on **BANK −** / **BANK +** and then **A**–**D**) until
   the place card shows the place you want. A free place shows `(empty)` and `Free place: nothing is replaced`.
3. Press **SAVE** (or tap `Save` or `Replace`).

The pedal now plays the preset from its new place. The place it came from keeps the version you saved there before,
so this is also the way to make a copy of a preset and change the copy.

### How to swap two presets

Swapping moves a preset without losing the one at the new place.

1. Load the first preset and press **SAVE**.
2. Choose the place of the second preset.
3. Press **EFX** (or tap `Swap the two`). Your preset, with its changes, goes to the new place, and the preset that
   was there moves to the place yours came from. A message such as `Swapped: 01A · 01B` confirms it, and the pedal
   plays your preset from its new place.

If the place shown is the preset's own place, `Swap` is dim: the pedal says `Pick another place to swap` and nothing
changes. Swapping with a free place moves your preset there and leaves its old place free, shown as `(empty)`.

## Deleting a preset

![Deleting a preset: the question over the preset list](images/03_delete.png)

Deleting a preset leaves its place free, shown as `(empty)`. The other presets stay where they are. You delete from
the preset list ([The preset list](02-playing-live.md#the-preset-list)).

### How to delete a preset

1. Open the preset list (tap the preset in the top bar).
2. Hold the preset until the bar along its bottom fills, or move the white ring onto it and press **CTRL**.
3. The question covers the list: the preset's number (in red), its name, and what goes with it. That is
   `Its place becomes empty`, or `Its unsaved changes go too` (in amber) for the preset playing when it has unsaved
   changes.
4. Push the **MENU knob**, or tap `Delete`. The button shows `Deleting...` for a moment, and a message such as
   `01B deleted` confirms it. **EXIT**, **CTRL** or `Cancel` keep the preset.

While the question is open, the footswitches load nothing and the line under the title leaves out
`A to D load from the selected bank`. On a free place nothing is asked: the pedal says `01B is empty already`.

Deleting the preset that is playing leaves the pedal playing an empty preset at that place (`(empty)` in the top bar)
until you load another one. The pedal has no undo. waveod Studio deletes too (`Delete`, in its preset list): it asks
the same question and offers `Undo` right after. `Undo` puts the preset back as it was stored, without the unsaved
changes, and if it was the preset playing, the pedal plays it again.

A preset that came with the pedal (a factory preset, or one saved with the original firmware) is deleted from waveod
only. The original firmware keeps its own copy and finds it again if you go back to it.

If the pedal cannot write the change, a message says so, pointing to `About` for the details, as when saving.

## The name keyboard

![The name keyboard: a new name typed](images/03_name.png)

The name keyboard opens when you tap `Name` on the save screen (or press **CTRL** there). The title says what you are
naming (`Name`: the preset), and the line under it the preset's number. The name is shown in a field at the top, with
how many letters it has and how many fit (`6 of 17`); the amber line at its end turns grey when the name is full. The
white ring starts on `Done`, and moves to each key you tap.

| Control | What it does |
|---|---|
| Tap a key | Type it. |
| Tap `abc` (`ABC`) | Type small letters (capitals) from now on. |
| Tap `Space` | Type a space (not as the first letter). |
| Tap `Delete` | Erase the last letter. |
| Hold `Delete` | Erase the whole name. |
| Tap `Done`, or **SAVE** | Keep the name and go back. |
| **EXIT** or **‹** | Go back without changing the name. |
| Hold **EXIT** | Back without changing the name: to the save screen for a preset's name, to the home screen for the others. |
| **MENU knob**: turn | Move the white ring from key to key. |
| **Knob 1** | Move the white ring one row up or down. |
| **MENU knob**: push | Type the key the ring is on (on `Done`: keep the name). |
| **EFX**, **CTRL**, **DRUM**, **GLOBAL**, **EXP**, **Knobs 2, 3**, footswitches | Nothing. |

Spaces at the end of a name are dropped.

`Done` does not save the preset. The new name plays at once, like any other change: it shows in the top bar and on the
footswitches, and the preset is marked as changed. It is kept only when you save the preset; `Cancel` on the save
screen leaves it as an unsaved change, and loading another preset loses it.

### Other names

The same keyboard names other things too. It works the same way; the title, the line under it and the length change:

| Title | What it names | Letters | See |
|---|---|---|---|
| `Name` | The preset, from the save screen | 17 | This chapter |
| `Scene 2 name` | A scene (`Rename` in the scene menu) | 10 | [How to name a scene](06-scenes.md#how-to-name-a-scene) |
| `Footswitch name` | The name a footswitch's card shows (`Name on the card`) | 8 | [Name and colour](07-controls.md#name-and-colour) |
| `New favorite`, `Rename favorite` | A favorite: a block kept with its settings (the star on a block's screen, or `Favorites` in the model list) | 16 | [Favorites](04-chain.md#favorites), [How to save a block as a favorite](05-editing-blocks.md#how-to-save-a-block-as-a-favorite) |
| `Type TURBO` | Not a name: it confirms a faster processor clock | 5 | [The faster processor](12-global.md#the-faster-processor) |

A scene's name, and a footswitch's name in this preset, are kept with the preset when you save it. A footswitch's name
for every preset (the line under the title says `Every preset`) and a favorite's name do not need the save screen. A
favorite is stored as soon as you tap `Done` (`Favorite saved: Lead`); a name another favorite already has turns the
counter into `Name taken · Done replaces it`: tap `Done` again to replace that favorite, or change the name.

### How to name a preset

1. Press **SAVE**, then tap `Name` (or press **CTRL**).
2. Hold `Delete` to clear the old name, then type the new one.
3. Tap `Done`. You are back on the save screen, and `Name` shows the new name.
4. Press **SAVE**. The name is kept only when the preset is saved.
