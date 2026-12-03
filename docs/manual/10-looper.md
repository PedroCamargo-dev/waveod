# 10. Looper

The looper records what you play and plays it back while you play over it. You can add layers (overdubs), take
the last one back, play the loop at half speed or backwards, and make it close on the beat.

## The looper

![The looper, empty](images/10_looper.png)

Open it with **C** and **D** together (on the factory presets), or with `LOOPER` on the MENU screen. While it is
open, the footswitches work the looper. Leaving the screen does not stop the loop: it keeps playing.

The screen shows, from the top:

- **The state**: `EMPTY`, `RECORDING` (red), `PLAYING` (green), `OVERDUBBING` (red), `STOPPED`,
  `WAITING FOR SIGNAL` or `WAITING FOR THE BEAT` (amber). On the right, the time: how long a loop can be while it is
  empty (`up to 90.0 s`), then where the loop is and how long it is (`1.1 s / 2.6 s`).
- **The waveform** of the loop. The part already played in this pass is brighter, and a white line shows where you
  are. The frame turns red while you record. The `SYNC`, `1/2` and `REV` buttons sit on its top right; they light up
  when they are on.
- **Three settings**: `RECORD` (the recording level), `POSITION` (`PRE` or `POST`, below) and `PLAYBACK` (the loop's
  level). At 100 / 100 the loop plays back as loud as you played it.
- **A card per footswitch**, with what it does now. The **A** card is lit while you record or overdub.

![The looper, playing a loop with an overdub](images/10_looper_playing.png)

| Control | What it does |
|---|---|
| **A** | `RECORD` when empty, `PLAY` while recording (the loop closes and plays), `OVERDUB` while playing, `PLAY` while overdubbing or stopped. |
| **B** | `STOP`. |
| Hold **B** | Erase the loop. |
| **C** | `UNDO` the last overdub; press again to `REDO` it. Not while overdubbing. |
| **D** | Turn auto record on or off (`AUTO REC ON` / `AUTO REC OFF`), when you let it go. |
| Hold **D** | Turn `SYNC` on or off. |
| **C** and **D** together | Leave the looper; the loop keeps playing. Step on both at the same moment: if **C** goes down first, it also undoes (or redoes) the last overdub. |
| **BANK −** | Reverse on or off. |
| **BANK +** | Half speed on or off. |
| **Knob 1** | `RECORD` level, 0 to 100. |
| **Knob 2** | `POSITION`: `PRE` or `POST`. Only while the looper is empty. |
| **Knob 3** | `PLAYBACK` level, 0 to 100. |
| **MENU knob**: push | Erase the loop, when it is stopped. |
| **EXIT** or **‹** | Leave the looper; the loop keeps playing. |
| Tap a footswitch card | The same as pressing that footswitch. |
| Hold the **B** card | Erase the loop. |
| Tap `SYNC`, `1/2` or `REV` | Turn sync, half speed or reverse on or off. |
| Tap `POSITION` | Switch between `PRE` and `POST` (only while empty). |
| Drag `RECORD` or `PLAYBACK` sideways | Change the level. |
| **MENU knob**: turn, **EFX**, **CTRL**, **SAVE**, **DRUM**, **GLOBAL**, **EXP** | Nothing while the looper is open. |

The footswitch lights show the looper too: **A** and **B** are red while recording, green while playing (blinking
when stopped), blue while overdubbing, and blink red while an empty looper waits to start recording. **D** is cyan while auto record
is on, **BANK −** magenta while the loop plays backwards and **BANK +** yellow at half speed.

### PRE or POST

- `PRE` records your guitar before the effects, and plays it back into the start of the chain. The loop goes through
  the effects, so changing the preset or a block changes how the loop sounds.
- `POST` records the pedal's output, with all its effects, in stereo. Its loops can be half as long as `PRE` ones.

The screen's title says which one is in use (`LOOPER · PRE`). You can only change it while the looper is empty;
otherwise you get `PRE / POST: erase the loop first`.

### Auto record

With auto record on (**D**), pressing **A** does not start recording at once: the looper shows
`WAITING FOR SIGNAL` and starts when you begin to play. It works for overdubs too. Auto record is off every time the
pedal starts.

### Half speed and reverse

- **Half speed** (`1/2`, **BANK +**) plays the loop an octave lower and twice as long.
- **Reverse** (`REV`, **BANK −**) plays the loop backwards from where it is.

Both work while you overdub, and both turn off when you erase the loop.

### Sync

With `SYNC` on, a loop always lasts a whole number of beats: close it a little early and the recording goes on up to
the beat; close it a little late and the extra bit is cut. The time line then also shows the length in beats
(`2.0 s / 2.0 s · 4 beats`).

The beat comes from the drum machine while it plays (see [Drum machine](11-drums.md)), otherwise from the effects'
tempo (the preset's `BPM`, the global tempo, tap tempo or MIDI clock). While the drums play, recording an empty
loop and playing a stopped one start on the drums' next beat (the screen shows `WAITING FOR THE BEAT`). If you press
a little after a beat (up to a quarter of a beat), the loop starts from that beat and keeps what you played since.

On a loop closed with `SYNC`, half speed and reverse switch on the loop's next beat, so it stays in time.

`SYNC` stays on or off after the pedal restarts.

### How to record a loop

1. Press **C** and **D** together to open the looper.
2. Press **A** and play.
3. Press **A** at the end of the phrase: the loop closes and starts playing.
4. Press **A** to add an overdub, and **A** again when you are done.
5. Didn't like it? Press **C** to take the last overdub back (and **C** again to bring it back).
6. Press **B** to stop. Hold **B** to erase the loop.

### How to loop in time with the drums

1. Press **DRUM**, choose a rhythm and push the **MENU knob** to start it. (The **DRUM** button does nothing while the
   looper is open, so start the drums first.)
2. Open the looper and turn `SYNC` on (tap it, or hold **D**).
3. Press **A**. The looper waits for the next beat and starts recording.
4. Press **A** near the end of the last bar. The loop closes on the nearest beat and plays in time with the drums.
