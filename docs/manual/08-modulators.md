# 8. Modulators

A modulator turns knobs for you. Each preset has four, `MOD 1` to `MOD 4`, and each one can move any number of
knobs of the preset's blocks: a slow sweep on a filter, a tremolo on a volume block, a stepped pattern, or a swell
when you step on a footswitch. For the technical details see [the modulators reference](../modulators.md).

There are four types:

| Type | What it does |
|---|---|
| `LFO` | A wave that repeats on its own: sine, triangle, square, saw or random. |
| `ENVELOPE` | Follows how hard you play: up when you dig in, down as the note dies. |
| `SEQUENCE` | Up to 16 steps, one after the other, like a step sequencer. |
| `ADSR` | A shape that plays when you step on a footswitch or send a MIDI CC: it rises, falls to a level, stays there while you hold, then fades. |

Modulators are part of the preset and are saved with it. They start again from the beginning each time the preset
loads. A knob that a modulator moves keeps its own stored value, so saving never stores "wherever the modulator
happened to be". On the edit screen the knob shows the moving value, and its corner names the modulator
(`MOD 1`).

## The modulator cards

![The CONTROLS · MODULATORS page](images/08_controls_mods.png)

The second page of the CONTROLS screen (see [Footswitches, pedals and MIDI](07-controls.md)) has a card for each
modulator: its type and speed, a small live drawing, and the first knob it moves (`NO LINKS` when none, `+1` and so
on for more). A modulator that is `OFF` is grey.

| Control | What it does |
|---|---|
| Swipe sideways, or tap a segment along the bottom | Switch between the two pages. |
| **MENU knob**: turn | Highlight a card. Turning past `KNOBS` on the first page brings you here. |
| **MENU knob**: push | Open the MODULATORS screen on that modulator. |
| Tap a card | Open the MODULATORS screen on it. |
| The view button (top right), or hold **CTRL** | The list view, where the modulators are the `MODULATORS` rows. |
| **EXIT**, **‹** or **CTRL** | Back. |

## The MODULATORS screen

![The MODULATORS screen with MOD 1 as an LFO](images/08_lfo.png)

One modulator at a time. On top, a tab per modulator with its type (`MOD 1 LFO`) and a bar showing its value now.
Below, a drawing of what it is doing, with a line of text: the type and speed on the left, the value now in % on the
right. Then the rows: `TYPE`, the settings of that type, and the knobs it moves (`TO` rows). A new modulator is
`OFF`: turn **Knob 1** on `TYPE` to start.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Select a row. |
| **Knob 1** | Change the selected row's value. |
| **MENU knob**: push | When you let go: step the value up. On a `TO` or `TRIGGER` row: open it in `WHERE TO`. On `+ NEW LINK`: link a knob. On `+ TRIGGER`: wait for a trigger (ADSR). |
| Hold **MENU knob** | Remove the selected link or trigger (`LINK REMOVED`). |
| **Knob 2** | The previous or next modulator. |
| **EFX** | The next modulator. |
| Tap a tab | That modulator. |
| Tap the drawing | `LFO`: the next shape. `SEQUENCE`: set the step under your finger (drag to draw several). `ADSR`: play it once. |
| Tap a row | Select it. Tap it again: the same as pushing the **MENU knob**. |
| Drag a row sideways | The same as turning **Knob 1**. |
| Hold a `TO` or `TRIGGER` row | Remove it. |
| Drag the rows up or down | Scroll. |
| **EXIT**, **‹** or **CTRL** | Back. |

Changes play at once and are saved with the preset.

### LFO

The LFO is shown above. The drawing shows two cycles of the wave, with a dot running along it.

| Setting | What it does |
|---|---|
| `SHAPE` | `SINE`, `TRIANGLE`, `SQUARE`, `SAW UP`, `SAW DOWN`, `RANDOM` (a new value each cycle), `SMOOTH RANDOM`. |
| `SYNC` | `FREE`, or a note value of the tempo: `1/1` to `1/16` (`D` = dotted, `T` = triplet). |
| `RATE` | The speed when `SYNC` is `FREE`: `0.05 Hz` to `20.00 Hz`. |
| `START PHASE` | Where the wave starts when the preset loads, `0%` to `95%`. |

### ENVELOPE

![MOD 1 as an ENVELOPE](images/08_env.png)

The envelope follows your guitar's level at the start of the chain. The drawing shows its last few seconds. With
no guitar playing it rests at `0%`.

| Setting | What it does |
|---|---|
| `SENSITIVITY` | More makes it reach the top with softer playing: `-20 dB` to `+40 dB`. |
| `ATTACK` | How fast it rises: `1 ms` to `2000 ms`. |
| `RELEASE` | How fast it falls back: `10 ms` to `5000 ms`. |

### SEQUENCE

![MOD 1 as a SEQUENCE](images/08_seq.png)

The sequence plays its steps one after the other and starts again. The drawing shows a bar per step; the step
playing is lit, and the step of the selected row is outlined. Tap or drag on the drawing to set the steps by hand.

| Setting | What it does |
|---|---|
| `SYNC` | `FREE`, or one step per note value of the tempo. |
| `RATE` | Steps per second when `SYNC` is `FREE`. |
| `STEPS` | How many steps: 1 to 16. |
| `GLIDE` | `0%` jumps from step to step; more slides into the next step. |
| `STEP 1`, `STEP 2`... | Each step's value, `0%` to `100%`. |

### ADSR

![An ADSR playing, triggered by footswitch A](../images/pedal_adsr.png)

The ADSR rests at 0 until something triggers it. Then it rises to the top (`ATTACK`), falls to the `SUSTAIN`
level (`DECAY`), stays there, and falls back to 0 (`RELEASE`). The drawing shows the shape and a dot where it is now.
Tap the drawing to hear it once without a footswitch.

| Setting | What it does |
|---|---|
| `MODE` | `HOLD`: it stays at the sustain while you hold the footswitch down, and fades when you let go. `LATCH`: one press starts it, the next press lets it fade. `ONE SHOT`: each press plays the whole shape, however long you hold. |
| `ATTACK`, `DECAY`, `RELEASE` | The times of the three slopes: `0 ms` to `10.00 s`. |
| `ATTACK CURVE`, `DECAY CURVE`, `RELEASE CURVE` | `STRAIGHT`, or `-100` (starts slow) to `+100` (starts fast). |
| `SUSTAIN` | The level it holds: `0%` to `100%`. |
| `HOLD TIME` | `ONE SHOT` only: how long it stays at the sustain. |
| `RETRIGGER` | When triggered again while it plays: `FROM WHERE IT IS` (no jump) or `FROM 0`. |

The `TRIGGER` rows below the settings list what starts it, for example `A · WHILE HELD`. The text over the drawing
reads `ADSR · NO TRIGGER: + TRIGGER BELOW` until it has one.

### How to trigger an ADSR from a footswitch

1. Select `+ TRIGGER` and push the **MENU knob**. The screen says `STEP ON A FOOTSWITCH OR SEND A MIDI CC`.
2. Step on a footswitch, press the toe switch, or send a MIDI CC. A new `TRIGGER` row appears.
3. A footswitch trigger works in the footswitch mode the pedal is in now (`TRIGGER · PRESET`), and acts
   `WHILE HELD`. Turn **Knob 1** on the row for `PRESS` or `HOLD` instead.

An expression pedal cannot trigger an ADSR (`A PEDAL CAN'T TRIGGER AN ADSR`). A MIDI CC holds it from value 64 up.
You can also make a trigger from any footswitch or MIDI CC link: in `WHERE TO`, choose `Modulator`, then the
modulator. If that modulator is `OFF` it becomes an ADSR (`MOD 1 IS NOW AN ADSR`). If it is another type, the
pedal warns you (`MOD 1 IS NOT AN ADSR: IT WON'T TRIGGER`): change its `TYPE` to `ADSR`.

A trigger takes the footswitch's place in that mode for this preset. For example, a trigger on **A** made in
`PRESET` mode means **A** no longer loads preset A while this preset plays. A footswitch held for an ADSR also has
no long press.

## Linking a modulator to a knob

![WHERE TO for MOD 1](images/08_where_to.png)

Select `+ NEW LINK` on the MODULATORS screen and push the **MENU knob**. `WHERE TO` opens with only the blocks of the
chain and their knobs. Choose a block, then a knob. At the bottom, `MOD 0%` and `MOD 100%` set the knob's value when
the modulator is at the bottom and at the top, and `CURVE` sets how it moves between them (`LINEAR`, `SLOW`,
`FAST`). For example, `MOD 0%` = 0 and `MOD 100%` = 100 on a volume block make a full tremolo; 60 and 100 make a
gentle one.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Move the cursor through the blocks and their knobs. |
| **MENU knob**: push | Take the knob under the cursor (when you let go). |
| Hold **MENU knob** | Remove the link. |
| **Knob 1** | Before a knob is chosen: the block. Then: the `MOD 0%` value. |
| **Knob 2** | Before a knob is chosen: move the cursor. Then: the `MOD 100%` value. |
| **Knob 3** | `CURVE`. |
| Tap a block, then a knob | Choose it. |
| Tap a curve | Choose it. |
| Drag a column up or down | Scroll it. |
| Drag a value sideways | Change it. |
| **EXIT** or **‹** | Back. A new link with no knob chosen is dropped. |

The link shows on the MODULATORS screen as a `TO` row, such as `VOL VOLUME 0 » 100`. One modulator can have many
`TO` rows, and several modulators can move different knobs of the same preset.
