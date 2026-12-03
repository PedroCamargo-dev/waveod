# 3. Saving and naming presets

Every change you make to a preset (a block switched, a knob turned, a new effect) plays at once, but it is kept only
until you load another preset. This chapter shows how to save it, where, and under which name.

## Unsaved changes

![A preset with unsaved changes](images/03_edited.png)

As soon as you change something, the pedal marks the preset as changed:

- `EDITED` appears next to the bank marks on the PRESET screen.
- The save icon at the right of the top bar lights up in amber.
- A `*` follows the preset's name in the PRESETS list, and its number in the titles of other screens
  (`SAVE · 01A* ...`).

Loading another preset throws the changes away, without asking. Save first if you want to keep them. Calling a scene
is not a change: it does not need saving.

## The SAVE screen

![The SAVE screen](images/03_save.png)

Press **SAVE**, or tap the save icon in the top bar (on the tuner, which uses **SAVE** itself, tap the icon). The SAVE screen opens on the place the preset
came from. The big number is where it will be saved; next to it are the name of the preset there now, what saving
will do to it, and the name the preset will be saved with (`Save as: ...`). What saving does is one of:

- `Same preset: saves the changes`: the preset is saved over itself.
- `User preset: will be replaced` or `Factory preset: will be replaced`: the preset there is lost.
- `Free slot`: nothing is there yet.

While this screen is open, the buttons and footswitches work for it only.

| Control | What it does |
|---|---|
| **MENU knob** or **Knob 1**: turn | Choose the place: one preset forward or back. |
| **Knob 2** | Choose the place one bank forward or back. |
| **A**–**D** | Choose that letter in the same bank. |
| **BANK −**, **BANK +** | Choose the place one bank back or forward. |
| Tap `<` or `>` | Choose the place: one preset back or forward. |
| Swipe left or right | The next or previous place. |
| Swipe up or down | The next or previous bank. |
| **MENU knob**: push, **SAVE** or `SAVE` | Save. |
| **CTRL** or `NAME` | Name the preset (the naming keyboard, below). |
| **EFX** or `SWAP` | Swap the two presets (see below). |
| **EXIT**, **‹** or `CANCEL` | Leave without saving. |

When the preset is saved, the button shows `SAVING...`, a message such as `Preset saved to 01A` appears, and you go
back to the screen you came from. The changed marks go away. Next time you turn the pedal on, it starts on the preset
you saved last.

### How to save your changes

1. Press **SAVE**.
2. Press **SAVE** again (or push the **MENU knob**).

### How to save to another place

![Saving to another place](images/03_save_other.png)

1. Press **SAVE**.
2. Turn the **MENU knob** (or step on **BANK −**/**BANK +** and **A**–**D**) until the big number shows the place you
   want. A free place shows `(empty)` and `Free slot`.
3. Press **SAVE**.

The pedal now plays the preset from its new place. The place it came from keeps the version you saved there before,
so this is also the way to make a copy of a preset and change the copy.

### How to swap two presets

Swapping moves a preset without losing the one at the new place.

1. Load the first preset and press **SAVE**.
2. Choose the place of the second preset.
3. Press **EFX** (or tap `SWAP`). Your preset, with its changes, goes to the new place, and the preset that was there
   moves to the place yours came from. A message such as `Swapped: 01A · 60D` confirms it.

If the place shown is the preset's own place, the pedal says `Pick another slot to swap` and nothing changes.

## The naming keyboard

![The naming keyboard](images/03_name.png)

The naming keyboard opens from `NAME` on the SAVE screen. The name is shown large at the top, with how many letters
it has and how many fit (`15 / 17`). The title says what you are naming.

| Control | What it does |
|---|---|
| Tap a key | Type it. |
| `abc` / `ABC` | Switch between small and capital letters. |
| `SPACE` | Type a space (not as the first letter). |
| `DELETE` | Erase the last letter. |
| Hold `DELETE` | Erase the whole name. |
| `OK` or **SAVE** | Keep the name and go back. |
| **EXIT** or **‹** | Go back without changing the name. |
| **MENU knob**: turn | Move the white frame from key to key. |
| **Knob 1** | Move the frame one row up or down. |
| **MENU knob**: push | Type the framed key. |

The footswitches do nothing while you type.

The same keyboard names other things too. It always works the same way; only the title and the length change:

| Title | Opened from | Letters |
|---|---|---|
| `NAME · 01A* ...` | `NAME` on the SAVE screen: the preset's name | 17 |
| `SCENE 2 NAME · 01A* ...` | `RENAME` in the scene menu ([Scenes](06-scenes.md)) | 10 |
| `FOOTSWITCH NAME · 01A* ...` | `CARD NAME` on a footswitch's screen in CONTROLS: the name its card shows ([Controls](07-controls.md)) | 8 |
| `NEW FAVORITE`, `RENAME FAVORITE` | Saving a block as a favorite (the star on the edit screen, or the favorites in the list of effects), or renaming a favorite ([Editing blocks](05-editing-blocks.md)) | 16 |

When you name a favorite with a name another favorite already has, the counter turns into `EXISTS · OK REPLACES`:
tap `OK` again to replace that favorite, or change the name.

### How to name a preset

1. Press **SAVE**, then tap `NAME` (or press **CTRL**).
2. Hold `DELETE` to clear the old name, then type the new one.
3. Tap `OK`. You are back on the SAVE screen, and `Save as:` shows the new name.
4. Press **SAVE**. The name is kept only when the preset is saved.
