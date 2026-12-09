# 5. Editing a block

Every block of the chain has a screen of its own with all its knobs. This chapter covers that screen, the spectrum
analyser you can open on it, and the microphone screen of cabinet and IR blocks. What each effect's knobs do is not
covered here.

## A block's screen

![The screen of the amp of preset 01A](images/05_edit.png)

To open it:

- on the chain, tap the selected block again, tap `Edit`, or push the **MENU knob**
  ([The chain screen](04-chain.md#the-chain-screen));
- on the Presets or Scenes home screen, tap a block in the row of blocks
  ([The Presets home screen](02-playing-live.md#the-presets-home-screen),
  [The Scenes home screen](02-playing-live.md#the-scenes-home-screen));
- on the Stomp home screen, hold the card of a footswitch that switches a block
  ([The Stomp home screen](02-playing-live.md#the-stomp-home-screen)).

The top bar shows **‹**, the effect's name and, under it, its kind and its place in the chain
(`Amp · place 5 of 11`). At the right end is the scene button, as on the chain
([The top bar](01-getting-around.md#the-top-bar)).

From the top down:

- **The blocks**: every block of the chain as a small tile, by kind, in the order of the chain. The one you are
  editing has a ring in its colour; a block that is off is grey.
- **A line of pills**:
  - `On` / `Off`: in the block's colour while it is on. While you edit a scene it also shows that scene (for example
    `C2`): turning the block on or off then changes it in that scene only
    ([Where scenes are edited](06-scenes.md#where-scenes-are-edited)).
  - The effect's name with **›**: tap it to replace the effect.
  - The row button, for example `1/3 ›`: which row of knobs the knob cards show, and how many there are. It is not
    there when the block has three knobs or fewer.
  - ★: save the block as a favorite ([below](#how-to-save-a-block-as-a-favorite)).
  - `Mic`: cabinet and IR blocks only, the microphone screen ([below](#the-microphone-screen)).
  - `Spectrum`: the spectrum analyser ([below](#the-spectrum-analyser)).
- **The next row**: the knobs that come after the active row, in small cards. The line over them says what pushing
  the **MENU knob** does: `Next row · push MENU`, or `Microphone · push MENU` on the microphone rows of a cabinet or
  IR block. It is not there when the block has a single row.
- **The knob cards**: the active row, three knobs. **Knobs 1, 2, 3** turn them
  ([The knob cards](01-getting-around.md#the-knob-cards)). Turn a knob quickly to take bigger steps.

A footswitch or MIDI message that loads another preset closes the block's screen (and the screens opened from it):
you are back on the screen you opened it from.

### What moves a knob

![The wah's position knob, moved by side B of expression pedal 1](images/05_edit_source.png)

A word in amber at the top right of a card says what else moves that knob:

- the footswitch, pedal or MIDI control change that moves it: `A`, `EXP 1A` (expression pedal 1, side A), `EXP 1B`,
  `EXP 2`, `MIDI CC 80`...;
- a modulator: `MOD 1` to `MOD 4` ([Making a modulator move a knob](08-modulators.md#making-a-modulator-move-a-knob));
- `Scene`: the knob has its own value in each scene ([Knobs in scenes](06-scenes.md#knobs-in-scenes)).

A `+` after the name means there is more than one.

To choose what moves a knob, hold its card, or press **EXP** after turning the knob. The screen
`Move a pedal or step on a switch` opens for that knob: step on a footswitch, move a pedal or send a MIDI control
change to give it the knob, or turn on `Different in each scene`.
[Assigning a footswitch to a knob](07-controls.md#assigning-a-footswitch-to-a-knob) explains that screen.

### Controls

| Control | What it does |
|---|---|
| **MENU knob**: turn | Choose the active row. After the last row comes the first again. |
| **MENU knob**: push | The next row (after the last, the first). On the microphone rows of a cabinet or IR block: the microphone screen. |
| **Knobs 1, 2, 3** | Change the three knobs of the active row. |
| **EFX** | Turn the block on or off. |
| **CTRL** | Replace the effect: the model list (`Replace the effect`, see [The model list](04-chain.md#the-model-list)). |
| **EXP** | What moves a knob of the active row: the one in the same place (1, 2 or 3) as the knob you last turned, dragged or held; knob 1 if you have not touched one yet. |
| **EXIT** or **‹** | Back to the screen you came from. |
| Tap a block | Edit that block instead. |
| Hold a block | Turn it on or off: a bar grows along its bottom, and the block switches when it is full (half a second). |
| Tap `On` / `Off` | Turn the block on or off. |
| Tap the effect's name | Replace the effect (as **CTRL**). |
| Tap the row button | The next row (after the last, the first). |
| Tap ★ | Save the block as a favorite. |
| Tap `Mic` | The microphone screen. |
| Tap `Spectrum` | Show or hide the spectrum analyser. |
| Tap a card of the next row | Make that row the active row. |
| Drag a card sideways | Change its knob: to the right raises it. A card of the next row makes its row the active row. |
| Swipe the cards up or down | Up: the next row. Down: the previous one. It stops at the first and the last. |
| Hold a card | What moves that knob ([above](#what-moves-a-knob)). |
| Other buttons, footswitches | As on every screen ([What the buttons do on each screen](01-getting-around.md#what-the-buttons-do-on-each-screen)). |

### How to save a block as a favorite

A favorite keeps the effect with all its knobs, to use again in any preset.

1. Set the block up the way you like it.
2. Tap ★. The name keyboard opens, titled `New favorite`, with the effect's name in it (16 letters at most; the
   keyboard is explained in [The name keyboard](03-saving.md#the-name-keyboard)).
3. Type a name and tap `Done`, or press **SAVE**. The message `Favorite saved: Brit 50JP` (with your name) says it
   is done, and the block's screen comes back. **EXIT** goes back without saving.

If another favorite already has that name, the keyboard says `Name taken · Done replaces it`: tap `Done` again to
replace it, or change the name. The pedal keeps 128 favorites; past that it says
`128 favorites already: delete one first`.

Your favorites are the first category of the model list, `Favorites`, where you can also rename, update and delete
them ([Favorites](04-chain.md#favorites)).

## The spectrum analyser

![The spectrum analyser on a cabinet with its low and high cuts turned in](images/05_spectrum.png)

Tap `Spectrum` to see what the block does to your sound while you play and turn its knobs. The pill turns amber, the
pills move up, and the analyser takes the place of the blocks and of the next row; the knob cards stay.

The picture goes from low notes on the left to high ones on the right (`100 Hz`, `1 kHz`, `10 kHz` under it), and
from quiet at the bottom to loud at the top (lines at `-20`, `-40` and `-60` dB). It shows two curves:

- `Before`, a grey line: the sound going into the block;
- `After`, filled in the block's colour: the sound coming out of it.

The curves rise at once and fall slowly; with no sound they sink to the bottom. On a block that is off the two are
the same, as the sound goes through untouched.

![The whole preset, with the cursor](images/05_spectrum_preset.png)

The analyser stays open for every block you edit, until you tap `Spectrum` again. While it is open the blocks are not
shown: to edit another block, go back to the chain.

| Control | What it does |
|---|---|
| Tap `Spectrum` | Hide the analyser. |
| Tap `Before` `After` | Show the whole preset instead: `Input` (your guitar, before the first block) and `Output` (the end of the chain). Tap `Input` `Output` to go back. |
| Tap the picture | A cursor, a dotted line, with its frequency and the two curves' levels at the top right (436 Hz, -41 / -57 dB in the picture). Tap near it to remove it, elsewhere to move it. |
| Hold the picture | Freeze it (`Paused`). Hold it again to let it run. Another block, or the other view, also lets it run. |
| Other controls | As on the block's screen. |

The output EQ can show the same analysis behind its curve: **CTRL** there turns it on
([The output EQ](12-global.md#the-output-eq)). How the analyser works: [Spectrum analyser](../spectrum.md).

## The microphone screen

![A cabinet on its first microphone row](images/05_edit_cab.png)

Cabinet and IR blocks place a virtual microphone in front of the speaker. They have `Mic` among the pills, and rows of
microphone knobs after `Volume`, `Low Cut` and `High Cut`:

- `Mic Position`, `Mic Distance`, `Mic Angle` and `Mic Type`: microphone A;
- `Mic B`: a second microphone, B: `Off`, `Same Cab` (on the same cabinet), or on another cabinet or IR;
- `A/B Mix`: the balance of the two microphones;
- `Mic B Position`, `Mic B Distance`, `Mic B Angle`, `Mic B Type`, and `Mic B Delay` and `Mic B Phase`, which set
  how B's sound lines up with A's.

The microphone screen places a microphone by hand. Open it with `Mic`, or push the **MENU knob** on one of the
microphone rows (the line over the next row says `Microphone · push MENU`). It opens on microphone B when the active
row holds B's position, type, delay or phase, on microphone A otherwise.

![The microphone screen](images/05_mic.png)

The top bar names the microphone, `Microphone A` or `Microphone B`, with the cabinet under it, and the scene button.
Under it:

- `Front`: the speaker seen from the front, the microphones on it as lettered discs. The one you are placing is
  amber, the other grey. Only the distance from the centre changes the sound, not where round the cone it sits.
- `Side`: the speaker and its grille from the side, the microphone drawn as its type: its distance from the grille,
  its height (the position) and its tilt (the angle).
- `A` | `B`: the microphone you are placing. While microphone B is off the button reads `B · off`.
- `Microphone`: its type, `Original` (the microphone the cabinet was captured with) or one of five others, and a
  curve of how the sound changes from the cabinet as captured (flat: no change). It has the white ring: the
  **MENU knob** turns it.
- `Put it back`.
- The knob cards: `Position` (`Center`, `Cap`, `Cone`, `Edge`, and a number from -100 to +100), `Distance`
  (`Touching`, `Close`, `Mid`, `Far`, and a number), `Angle` (0° to 45°).

At `Cap 0`, `Close 0` and `0°` with the type `Original`, you hear the cabinet as it was captured.

| Control | What it does |
|---|---|
| **Knobs 1, 2, 3** | `Position`, `Distance` and `Angle` of the microphone you are placing. |
| **MENU knob**: turn | The microphone type. It stops at the first and the last. |
| **MENU knob**: push | The other microphone. |
| **EFX** | Put the microphone back where the cabinet was captured; the type stays. |
| **EXIT** or **‹** | Back to the block's screen. |
| Tap `A` or `B` | Place that microphone. |
| Drag the microphone on `Front` | `Position`: from the centre of the speaker to its edge. It follows your finger round the cone. |
| Drag the microphone on `Side` | Sideways: `Distance`. Up or down, its height from the speaker's centre line: `Position`. |
| Drag the back end of the microphone on `Side` | `Angle`. |
| Tap the grey microphone | Place that one instead. |
| Tap the type | The next type (after the last, `Original` again). |
| Hold the microphone, or tap `Put it back` | As **EFX**. |
| **CTRL**, dragging a knob card | Nothing. |
| Other buttons, footswitches | As on every screen ([What the buttons do on each screen](01-getting-around.md#what-the-buttons-do-on-each-screen)). |

A microphone moves only when your finger lands on it: a tap that misses a button moves nothing.

### How to add a second microphone

1. On the cabinet's screen, turn the **MENU knob** to the row with `Mic B`, and turn the knob under it to `Same Cab`
   (or to another cabinet or IR).
2. Tap `Mic`, then `B` on the microphone screen: it shows `Microphone B`. Place it.
3. Back on the block's screen, set `A/B Mix`.

Set microphone B while it is on: with `Mic B` on `Off`, its knobs go back to their start when the preset is loaded
again.

With Settings › `Presets` › `Cab / IR engine` set to `Original`, cabinet and IR blocks have no microphones: no `Mic`
and no microphone rows ([`Presets`](12-global.md#presets)). How the microphones work:
[Cab / IR engine and the virtual mic](../cab.md).
