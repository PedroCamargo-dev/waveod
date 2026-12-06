# 9. Tuner

The tuner shows the note you play and how far it is from being in tune. It reads one string at a time, or all six
open strings at once when you strum them. While it is open, the pedal's output is muted (you can change that).

## The tuner

![The tuner, playing an A a little sharp](images/09_tuner.png)

Play one string. The screen shows the note in large letters with its octave beside it (here `A` `2`), a scale from
−50 to +50 cents (a cent is a hundredth of a semitone) with a bar where the note is, the frequency on the left
(`112.0 Hz`) and how far off it is on the right (`+31 ¢`; `+` is sharp, `−` is flat). The note and the bar turn
green when you are within 3 cents, and stay green until you are 6 cents off (so the light does not flicker at the
threshold); they are amber otherwise. With no clear note the screen shows a dash.

The line at the bottom is a button: it shows the reference pitch (`A4 = 440 Hz`) and the audio state, `MUTE` in
amber while the output is silenced or `BYPASS` while it passes. Tap it to switch for this visit; the `TUNER AUDIO`
setting itself does not change. The footswitch lights go dark while the tuner is open.

| Control | What it does |
|---|---|
| Tap the scale | Switch between the bar and the strobe (below). |
| Tap the reference button | Silence the output (`MUTE`) or let it pass (`BYPASS`), for this visit. |
| **A**, **B**, **C**, **D** | Leave the tuner. The footswitch does nothing else: the preset stays. |
| **EXIT**, **MENU knob**: push, **GLOBAL** | Leave the tuner. |
| The top bar | Works as on the home screen (see [Getting around](01-getting-around.md)). |
| **Knobs 1, 2, 3**, **MENU knob**: turn, **BANK −**, **BANK +**, **EFX**, **CTRL**, **SAVE**, **DRUM**, **EXP** | Nothing while the tuner is open. |

Leaving takes you back to where you opened the tuner from. If you opened it from the MENU screen, it takes you home.

### The strobe

![The strobe, playing an A a little sharp](images/09_tuner_strobe.png)

The strobe shows the same reading as two bands of moving stripes, in place of the scale. The stripes run to the
right when the note is sharp and to the left when it is flat, faster the further off you are. The lower band moves
at half the speed, to help with the last few cents. When the note is in tune, the stripes stand still.

Tap the scale to switch between the bar and the strobe, or set `DISPLAY` in GLOBAL › `TUNER`. The pedal remembers
your choice.

### Strummed: all six strings

![The strummed view](../images/pedal_tuner_poly.png)

Strum all six open strings and the tuner shows them all at once: six columns, `E` `A` `D` `G` `B` `E`, each with a
mark on a scale from −50 (bottom) to +50 cents (top) and the cents under it. A string turns green within 3 cents and
stays green until 6 cents off (no flicker), amber otherwise; a string that is not sounding stays dim. This view is
for standard tuning, against the reference pitch.

There is nothing to switch: pluck one string on its own and the tuner goes back to the one-note view. While at least
two of the four lower strings still sound, the six columns stay, so a strum that decays unevenly does not flip back
to the single note and forth.

### How to open the tuner

- Press **A** and **B** together (on the factory presets; see [Controls](07-controls.md) to change it).
- On the MENU screen, tap `TUNER`.
- In GLOBAL, choose the `TUNER` card and push the **MENU knob** (or tap `OPEN »`).
- Any footswitch, external footswitch or MIDI message you link to the `TUNER` function (see
  [Controls](07-controls.md)).

### How to tune a string

1. Open the tuner.
2. Play one open string and let it ring.
3. Turn the tuning peg until the bar sits on the tall centre line and the note turns green (on the strobe: until
   the stripes stop).
4. Do the other strings, then press **EXIT**.

### Reference pitch and muting

Both are in GLOBAL › `TUNER` (see [Global settings](12-global.md)):

- `A4 REFERENCE`: the pitch of A4, from 430 to 450 Hz (440 Hz from the factory).
- `TUNER AUDIO`: `MUTE` silences the output while the tuner is open (the factory setting); `ON` lets you hear
  yourself while you tune.
