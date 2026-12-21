# 9. Tuner

The tuner shows the note you play and how far it is from being in tune. It reads one string at a time, or all six
open strings at once when you strum them. While it is open the pedal's output is muted (you can change that).

## The tuner

![The tuner, playing an A a little sharp](images/09_tuner.png)

Play one string. The screen shows the note in large letters with its octave beside it (here `A` `2`), and under it a
scale from −50 to +50 cents (a cent is a hundredth of a semitone) with a bar, the needle, where the note is: the tall
white line in the middle is in tune. Under the scale, one line: the frequency on the left (`112.0 Hz`), a word in the
middle (`Too low`, `In tune` or `Too high`) and how far off the note is on the right (`+31 cents`; + is sharp, − is
flat).

The note, the needle, the word and the cents turn green within 3 cents, and stay green until the note is 6 cents off
(so the colour does not flicker at the edge); they are amber otherwise. With no clear note the screen shows a grey
dash and the scale alone.

The line at the bottom gives the reference pitch (`A = 440 Hz`), then `the output is muted` while it is, what a tap
on the scale does, and `A to D leave`. The footswitch lights go dark while the tuner is open.

The top bar is the one of the home screens ([The top bar](01-getting-around.md#the-top-bar)), so you can tap **≡**,
the mode button, the preset, tempo and volume, or the save button from here.

| Control | What it does |
|---|---|
| Tap the scale | Switch between the needle and the strobe ([below](#the-strobe)). |
| **A**, **B**, **C**, **D** | Leave the tuner. The footswitch does nothing else: the preset stays. |
| **EXIT**, **MENU knob**: push, **GLOBAL** | Leave the tuner. |
| **EFX** | The chain ([The chain](04-chain.md#the-chain-screen)). **EXIT** from there goes to the home screen. |
| The top bar | As on the home screens ([The top bar](01-getting-around.md#the-top-bar)). |
| **BANK −**, **BANK +** | Nothing, alone or together. |
| **Knobs 1, 2, 3**, **MENU knob**: turn, **CTRL**, **SAVE**, **DRUM**, **EXP**, external footswitches | Nothing while the tuner is open. |

Leaving takes you back to the screen you opened the tuner from (the home screen, the settings...). If you opened it
from the menu screen, it takes you to the home screen.

### The strobe

![The strobe, playing an A a little sharp](images/09_tuner_strobe.png)

The strobe shows the same reading as two bands of moving stripes, in place of the scale. The stripes run to the
right when the note is sharp and to the left when it is flat, faster the further off you are. The lower, dimmer band
moves at half the speed, to help with the last few cents. When the note is in tune, the stripes stand still.

Tap the scale to step through the three views (`Poly` comes after `Strobe`), or set Settings › `Tuner` › `Tuner view`
(`Needle`, `Strobe` or `Poly`). The pedal remembers your choice; nothing switches by itself.

### The six strings together

![The six strings strummed: four green, the A string flat and the G string sharp in amber](images/09_tuner_strings.png)

Set Settings › `Tuner` › `Tuner view` to `Poly` (or tap the scale until it reads `Poly`) and strum all six open
strings: six columns, `E` `A` `D` `G` `B` `E`, each with a mark on a scale from −50 cents (bottom) to +50 cents (top),
a white line at 0, and the cents under it. A string turns green within 3 cents and stays green until it is 6 cents off,
as the single note does; it is amber otherwise. A string that is not sounding stays dim. This view is for standard
tuning, against the reference pitch, and the scale is not there to tap: a tap steps to the next view.

`Poly` is also the one to leave for a strum: pluck one string and the column shows it, with its cents. For an
instrument the six columns are not made for, such as a seven-string guitar, choose `Needle` or `Strobe` and the tuner
only ever reads one note.

### Tuning a bass

The tuner reads one note from 25 Hz up, enough for a bass's low E (41 Hz), a five-string's low B (31 Hz) and a
four-string tuned down to A. Set Settings › `Tuner` › `Tuner view` to `Needle` or `Strobe` first: the six columns of
`Poly` are made for a guitar's open strings, and a bass string's harmonics can bring them up now and then. The notes
under 52 Hz take a little longer to show, about 75 to 90 ms instead of 50, because a note that low needs more time to
be measured ([the technical note](../tuner_low.md)).

### How to open the tuner

- Step on **A** and **B** together (as the pedal comes: an action of every preset, in every mode; see
  [Pairs and the preset key](07-controls.md#pairs-and-the-preset-key) to change it).
- On the menu screen, tap `Tuner` ([The menu screen](01-getting-around.md#the-menu-screen)).
- In the settings, tap the `Tuner` group again (its line reads `440 Hz · muted`) and tap `Open the tuner`.
- A footswitch, an external footswitch or a MIDI message set to `Tuner` (see [Functions](07-controls.md#functions)),
  or MIDI control change 58 ([Fixed MIDI messages](07-controls.md#fixed-midi-messages)).

### How to tune a string

1. Open the tuner.
2. Play one open string and let it ring.
3. Turn the tuning peg until the needle sits on the tall centre line and the note turns green (on the strobe: until
   the stripes stop).
4. Do the other strings, then press **EXIT** or step on any of **A** to **D**.

To check all six at once, strum the open strings and tune each amber column until it turns green.

### Reference pitch and muting

They are in Settings › `Tuner` ([`Tuner`](12-global.md#tuner)), on the knob cards under the groups:

- `A4 reference`: the pitch of A4, from 430 to 450 Hz (440 Hz as the pedal comes). The tuner's bottom line and the
  menu screen's `Tuner` card show it.
- `Sound while tuning`: `Muted` (as the pedal comes) silences the outputs while the tuner is open, the drums and a
  playing loop too; `On` lets you hear yourself while you tune.
- `Tuner view`: `Needle` (as the pedal comes), `Strobe` (see [The strobe](#the-strobe)) or `Poly` (see
  [The six strings together](#the-six-strings-together)).
