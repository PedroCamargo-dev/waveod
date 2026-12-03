# 11. Drum machine

The drum machine plays a drum rhythm to practise or jam with: 100 built-in rhythms in eight styles, and up to 20
of your own. It can keep its own tempo or follow the tempo of your effects.

## The drum machine

![The drum machine, playing](images/11_drums.png)

Press **DRUM** to open it (or tap `DRUMS` on the MENU screen). On the left, two lists: the `STYLE` (`Rock`,
`Blues`, `Funk`, `Jazz`, `Pop`, `Electronic`, `World`, `Metronome` and `MY RHYTHMS`) and the `RHYTHM`s of that style.
The chosen one has a mark on its left, green while it plays. On the right, the start / stop button with `PLAYING` or
`STOPPED` under it, and four dots that light up with the beats of the bar.

At the bottom: `RHYTHM` (the rhythm's number, 1 to 100), `TEMPO` and `VOLUME`. `TEMPO` reads `TEMPO · SYNC` while
the drums follow the effects' tempo.

The drums keep playing when you leave the screen, and they come out of both outputs. The pedal remembers the rhythm,
tempo, volume and sync when you leave the screen.

| Control | What it does |
|---|---|
| **MENU knob**: turn | The next or previous rhythm (it moves on to the next style at the end of one). |
| **MENU knob**: push, **DRUM**, **EFX** | Start or stop the drums. |
| **Knob 1** | The style. |
| **Knob 2** | The tempo, 40 to 300 BPM. With `TEMPO · SYNC`, it changes the effects' tempo instead (below). |
| **Knob 3** | The volume, 0 to 100. |
| **CTRL** | Follow the effects' tempo on or off (`TEMPO · SYNC`). |
| **EXIT** or **‹** | Back. The drums keep playing. |
| Tap a style or a rhythm | Choose it. |
| Drag a list up or down | Scroll it. |
| Tap the round button | Start or stop the drums. |
| Tap `TEMPO` | Follow the effects' tempo on or off. |
| Drag `RHYTHM`, `TEMPO` or `VOLUME` sideways | Change it. |
| Other buttons, footswitches | As on every screen (see [Getting around](01-getting-around.md)). |

### Following the effects' tempo

With `TEMPO · SYNC` on, the drums play at the same tempo as your delays and other tempo effects: the preset's
`BPM`, or the global tempo when it is on (see [Global settings](12-global.md)), and any tap tempo or MIDI clock. Change
presets and the drums follow the new tempo. **Knob 2** then changes the preset's tempo (or the global tempo, when it
is on), so everything stays together.

With `TEMPO · SYNC` off, the drums keep their own tempo, set with **Knob 2**.

The looper can close its loops on the drums' beat: see [Looper](10-looper.md).

### My rhythms

![MY RHYTHMS, with nothing imported yet](images/11_drums_my_rhythms.png)

`MY RHYTHMS`, the last style, holds 20 places for your own rhythms. You make them from MIDI drum files with the
waveod Studio app on your computer, which loads them into the pedal. Each place shows its number and the rhythm's
name, or `empty`.

- Choose one of your rhythms and it plays instead of the built-in one. The `RHYTHM` box then reads `MY RHYTHM` with
  its place (`M3`).
- If the MIDI file had a tempo, the drums take it (unless they follow the effects' tempo).
- A rhythm marked `ONCE` plays one time and stops, instead of repeating.
- Turning the **MENU knob** skips the empty places. Tapping an empty one shows
  `Empty slot · import a MIDI file with waveod Studio`.
- With no rhythm imported yet, choosing the style shows `No rhythms imported · use waveod Studio`, and the built-in
  rhythm keeps playing.

### Drums from the footswitches

Three footswitch functions work on any screen (see [Controls](07-controls.md) to link them to a footswitch):

- `DRUMS`: start or stop the drums (`DRUMS ON` / `DRUMS STOPPED`).
- `RHYTHM +` and `RHYTHM -`: the next or previous rhythm; its name shows at the bottom of the screen. In
  `MY RHYTHMS` they step through your own rhythms.

### How to play along with the drums

1. Press **DRUM**.
2. Turn **Knob 1** to pick a style, and the **MENU knob** to pick a rhythm.
3. Push the **MENU knob** to start.
4. Set the tempo with **Knob 2** (or press **CTRL** to follow your preset's tempo) and the volume with **Knob 3**.
5. Press **EXIT** and play. To stop, press **DRUM** twice (the first press opens the drum machine).
