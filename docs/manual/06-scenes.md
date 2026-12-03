# 6. Scenes

A scene is a version of the same preset: the same effects in the same chain, with different blocks on and some
knobs at different values. Each preset has four scenes. Calling one changes the sound at once, with no gap, so you
can go from a clean rhythm sound to a lead with delay in the middle of a song.

## What a scene remembers

- **Which blocks are on.** Each scene has its own on/off for every block.
- **The values of its scene knobs.** A knob you make a scene knob can have a different value in each scene. A preset
  can have up to 32 of them.

Everything else is shared by the four scenes: which effects are in the chain and where, every other knob, the tempo
and the preset volume. A block you add to the chain starts on in every scene. If you change a block to another
effect, its knobs stop being scene knobs.

Until you change them, the four scenes are the same as the preset. Calling a scene is not a change: the preset does
not need saving for it. When you do save, the pedal also remembers which scene was playing, and the preset starts in
that scene next time you load it.

## Playing scenes

The easiest way is `SCENES` mode: **A** to **D** call scenes 1 to 4, and the SCENES screen shows them. See
[Playing live](02-playing-live.md#the-scenes-screen). In the other modes you can still link a footswitch to a scene,
or to the next or previous scene ([Controls](07-controls.md)).

When you call a scene from any screen but the SCENES screen, its name shows for a moment at the bottom.

## Where scenes are edited

You make scenes where you hear them: on the CHAIN screen and on the edit screen of a block. The **scene button** in
the top bar (`C1` to `C4`) shows which scene is playing. It is always on the CHAIN and edit screens, and on the PRESET
and STOMP screens while you are working on scenes.

The scene button is the key to how your changes are kept:

- **Grey:** you are not working on scenes. Turning a block on or off changes it in all four scenes, and knobs are
  just knobs.
- **Amber:** you are working on scenes. Turning a block on or off changes it in the scene that is playing only, and (as
  the pedal comes) knobs you turn become scene knobs (see [Scene knobs](#scene-knobs-auto-and-manual)). The block's `ON` / `OFF`
  button on the CHAIN screen also shows the scene (`ON C2`).

The button turns amber when you are in `SCENES` mode, when the preset already has scenes of its own (they differ,
or have names or scene knobs), or when you choose a
scene in the scene menu (below). Choosing one in the menu lasts until you load another preset.

## The scene menu

![The scene menu](images/06_scene_menu.png)

Tap the scene button to open the scene menu. It shows the four scenes, each with its number, its name and a mark for
each block of the chain (in the block's colour when it is on in that scene). Under them are three actions, and at the
bottom a line that tells you what will happen to your changes.

Before you choose a scene, the title is `SCENES` and the line says
`CHOOSE A SCENE TO EDIT: BLOCKS AND KNOBS STAY IN IT`.

![The scene menu while editing scene 2](images/06_scene_menu_editing.png)

After you choose one, the title says which scene you are editing (`SCENES · EDITING SCENE 2`) and that scene is framed
in amber.

| Control | What it does |
|---|---|
| Tap a scene | Play it and close the menu. From now on, your changes go to it. |
| `COPY TO...` | Copy the scene that is playing onto another one (see below). |
| `RENAME` | Name the scene that is playing (the naming keyboard, see [Saving and naming presets](03-saving.md#the-naming-keyboard)). Up to 10 letters; an empty name goes back to `SCENE 2`. |
| `REVERT` | Put the scene that is playing back as it is in the saved preset. |
| **MENU knob**: turn | Move the white frame. |
| **MENU knob**: push | Choose the framed scene or action. |
| **EXIT**, or tap outside | Close the menu. |
| Swipe the scene button left or right (menu closed) | Play the next or previous scene, and edit it. |
| Footswitches | Keep working as usual (in `SCENES` mode they call scenes). |

`COPY TO...`, `RENAME` and `REVERT` always act on the scene that is playing, not on the one with the white frame.

### How to set up scenes for a preset

1. In `PRESET` mode, open the CHAIN screen (push the **MENU knob**). Set up the sound all scenes share while the
   scene button is grey: what you change now goes into all four scenes.
2. Tap the scene button and tap scene `2`. Change only what is different in this scene: for example turn the delay
   on and turn its mix up.
3. Do the same for the other scenes you need. Scene 1 keeps the shared sound unless you change it too.
4. To give a scene a name, play it, tap the scene button, tap `RENAME`, type the name and tap `OK`.
5. Press **SAVE** twice to save the preset with its scenes ([Saving and naming presets](03-saving.md)).

In `SCENES` mode you can also hold a scene on the SCENES screen: that scene plays and the CHAIN screen opens on it.

### How to copy a scene

![Choosing where to copy scene 2](images/06_copy.png)

Copying is a quick start for a scene that is almost like another one.

1. Play the scene you want to copy (tap it in the scene menu).
2. Tap the scene button, then `COPY TO...`. The title becomes `COPY SCENE 2 TO...`.
3. Tap the scene to copy it onto. Its blocks and scene knobs become the same as the scene you copied, and a message
   says `SCENE 2 COPIED TO SCENE 3`. Its name stays.

To stop without copying, tap `CANCEL`, tap the scene you are copying, or press **EXIT**.

### How to undo your changes to a scene

1. Play the scene.
2. Tap the scene button, then `REVERT`. The scene goes back to how it is in the saved preset, name included, and a
   message says `SCENE 2 AS SAVED`. The other scenes keep your changes.

Blocks you added since the last save keep what they have. A preset that was never saved shows `PRESET NOT SAVED`.

## Scene knobs: AUTO and MANUAL

![Scene 2 on the CHAIN screen, with a scene knob](images/06_chain.png)

A scene knob has its own value in each scene. The CHAIN and edit screens mark it with `SCENE` in the corner of its
value.

How knobs become scene knobs depends on `KNOBS IN SCENE`, in the `PRESETS` card of the global settings
([Global settings](12-global.md)):

- `AUTO` (as the pedal comes): while the scene button is amber, any knob you turn becomes a scene knob. The scene
  that is playing gets the new value, and the other scenes keep the value the knob had before. The line in the scene
  menu says `BLOCKS AND KNOBS YOU MOVE STAY IN THE ACTIVE SCENE`.
- `MANUAL`: only the blocks follow the scenes by themselves. A knob is a scene knob only when you make it one (below).
  The line in the scene menu says `BLOCKS STAY IN THE ACTIVE SCENE · KNOBS IN SCENE: MANUAL`.

To turn a scene knob back into a normal knob, or (in `MANUAL`) to make a knob a scene knob:

1. On the edit screen of the block, hold the knob's value. The `FROM WHERE` screen opens for it
   ([Controls](07-controls.md)).
2. Tap `VALUE PER SCENE: NO` to make it a scene knob, or `VALUE PER SCENE: YES` to make it a normal knob again (or
   press **EFX**). A knob that stops being a scene knob keeps the value it has now, in every scene.
3. Press **EXIT**.

Careful: while the `FROM WHERE` screen is open, the next footswitch you step on, or pedal you move, gets linked to that
knob.

A knob moved by the expression pedal, a footswitch, a modulator or MIDI never becomes a scene knob, and neither do
the knobs set by choosing a favorite. When a preset already has 32 scene knobs, the message `Limit of 32 scene parameters` appears and new knobs stay
normal knobs.
