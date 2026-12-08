# 12. Global settings

Global settings are the same for every preset: the input and outputs, USB audio, MIDI, the tuner, the display and
so on. This chapter also covers the GLOBAL EQ on the pedal's output and the latency test.

## GLOBAL

![GLOBAL, first page](images/12_global.png)

Press **GLOBAL** (or tap `GLOBAL` on the MENU screen). The settings are grouped in twelve cards, six per page; the bar
under the cards shows which page you are on. Each card shows its name and what it is set to. The selected card's
settings are in the three boxes at the bottom, on **Knobs 1, 2, 3**; when a card has more than three, **‹** and **›**
beside the boxes show the others.

Changes are heard at once. The pedal stores them when you leave the screen.

![GLOBAL, second page, with PRESETS selected](images/12_global_page2.png)

| Control | What it does |
|---|---|
| **MENU knob**: turn | Select a card (the page follows). |
| **MENU knob**: push | Open what the card opens (the tuner, the pedal calibration, the GLOBAL EQ, the global links, the latency test), or show the card's next settings. |
| **Knobs 1, 2, 3** | Change the setting above them. |
| **EXIT**, **GLOBAL**, or **‹** in the top bar | Back. If the diagnostics panel is shown, **EXIT** and **GLOBAL** hide it first. |
| Tap a card | Select it. Tap it again: the same as pushing the **MENU knob**. |
| Swipe the cards sideways | The other page. |
| Tap a setting | Open it (`OPEN »`, `EDIT »`), or step it to its next value. |
| Drag a setting sideways | Change it. |
| Tap **‹** or **›** beside the boxes | The card's other settings. |
| Other buttons, footswitches | As on every screen (see [Getting around](01-getting-around.md)). |

### `IN / OUT`

| Setting | What it does |
|---|---|
| `INPUT` | `ACOUSTIC`, `GUITAR` or `LINE`: sets the input for what you plug into it (an acoustic guitar, an electric guitar, or a line-level source). |
| `IN LEVEL` | The input level, −20 to +20 dB, before the effects. |
| `CAB ON OUTPUTS` | `L AND R`, `L ONLY`, `R ONLY` or `NONE`: which outputs get the Cab and IR blocks. The other output gets the same sound without them, for example to feed a real guitar amp. See [the Cab block](../cab.md). |
| `AUX IN LEVEL` | The volume of the AUX IN jack, 0 to 100. |

### `TUNER`

| Setting | What it does |
|---|---|
| `TUNER` | `OPEN »` opens the tuner (see [Tuner](09-tuner.md)). |
| `A4 REFERENCE` | The tuner's reference pitch, 430 to 450 Hz. |
| `TUNER AUDIO` | `MUTE` silences the output while the tuner is open; `ON` lets the sound through. |
| `DISPLAY` | `NEEDLE`, `STROBE` or `POLY`: how the tuner shows the note, or the six strings together. |

On this card, pushing the **MENU knob** opens the tuner; to reach `DISPLAY`, tap **›**.

### `USB AUDIO`

| Setting | What it does |
|---|---|
| `CHANNELS` | `6 IN / 4 OUT` (the factory setting) or `2 IN / 2 OUT`: how many audio channels the computer sees. After a change the computer finds the pedal again. `2 IN / 2 OUT` is audio only: there is no USB MIDI, so waveod Studio cannot connect. |
| `REC LEVEL` | The level of recording channels 1 and 2 on the computer, −20 to +20 dB. |
| `PC RETURN` | The level of the computer's sound in the pedal's outputs, −20 to +20 dB. |
| `RECORDING 1 / 2` | `DRY / DRY`, `WET / DRY`, `DRY / WET` or `WET / WET`: whether recording channels 1 and 2 get your dry guitar or the sound with effects. |
| `AUX IN REC` | `ON` mixes the AUX IN jack into the recording too. |

### `EXP PEDALS`

| Setting | What it does |
|---|---|
| `EXP 1`, `EXP 2` | Each pedal's calibrated range (`0 – 200`), and a bar that follows the pedal as you move it. Tap to calibrate that pedal. |
| `CALIBRATE` | `OPEN »` opens the calibration (also with the **MENU knob**). See [Controls](07-controls.md). |

### `GLOBAL EQ`

| Setting | What it does |
|---|---|
| `GLOBAL EQ` | `ON` or `OFF`: the whole EQ on the pedal's output. |
| `BANDS` | `EDIT »` opens the GLOBAL EQ screen (below; also with the **MENU knob**). |

### `EXP 2 / EXT. FS`

| Setting | What it does |
|---|---|
| `EXP 2 JACK` | What is plugged into the **EXP 2 jack**: `PEDAL` (an expression pedal), `1 FOOTSWITCH` or `2 FOOTSWITCHES`. Set as a footswitch input, the jack no longer moves the EXP 2 links. |
| `EXT. FS 1` | What the first external footswitch does when it has no links on the controls screen ([Controls](07-controls.md)), when you let it go: `-` (nothing), `CTRL 1` to `CTRL 4` (what **A** to **D** do in `STOMP` mode), `TAP`, `LOOPER`, `DRUMS`, `RHYTHM -`, `RHYTHM +`, `TUNER`, `EXP A/B`, `PRESET -`, `PRESET +`, `BANK -`, `BANK +`, `PRESET A` to `PRESET D`, `MODE` (the next footswitch mode). |
| `EXT. FS 2` | The same for the second footswitch (only with `2 FOOTSWITCHES`). |

### `MIDI`

| Setting | What it does |
|---|---|
| `INPUT` | `TRS ONLY`, `USB ONLY` or `TRS AND USB`: where the pedal takes MIDI program and control changes from. |
| `TRS CHANNEL`, `USB CHANNEL` | The MIDI channel each port listens on: `OMNI` (all) or 1 to 16. |
| `TEMPO SOURCE` | Who sets the tempo. `INTERNAL`: tap tempo, not the MIDI clock. `TRS CLOCK` or `USB CLOCK`: only the MIDI clock from that port. `EXTERNAL CLOCK`: only the MIDI clock, from either port. `INTERNAL + CLOCK`: both. When tap tempo is not allowed, a tap shows `TEMPO: EXTERNAL MIDI CLOCK`. |
| `SEND CLOCK` | `OFF`, `TRS`, `USB` or `TRS AND USB`: sends MIDI clock at the current tempo. |

### `PRESETS`

| Setting | What it does |
|---|---|
| `GLOBAL TEMPO` | `OFF`, or 40 to 300 BPM. While it is on, every preset uses this tempo instead of its own. |
| `SPILLOVER` | `OFF`, `UP TO 2 s`, `UP TO 5 s`, `UP TO 10 s` (the factory setting) or `UP TO 20 s`: when you change presets, the delays and reverbs of the preset you left keep ringing for at most that long. It takes effect from the next preset change. See [Spillover](../spillover.md). |
| `KNOBS IN SCENE` | `AUTO` (the factory setting): a parameter you turn while the scenes are in use gets its own value in each scene. `MANUAL`: only the parameters set to `VALUE PER SCENE: YES` do. See [Scenes](06-scenes.md). |
| `CAB / IR ENGINE` | `WAVEOD` (the factory setting) or `ORIGINAL`: the sound engine of the Cab and IR blocks. The preset reloads when you change it. See [the Cab block](../cab.md). |
| `BANK SELECT` | `WAIT` (the factory setting): **BANK −** and **BANK +** open the BANK screen, and the preset playing goes on until you choose one with **A**–**D** ([Playing live](02-playing-live.md)). `INSTANT`: they load the preset with the same letter in the next bank at once. The original firmware keeps the same setting. |

### `CONTROLS`

| Setting | What it does |
|---|---|
| `LINKS` | The number of global links (`24 »`); opens them. Global links work in every preset, wherever the preset has no link of its own. See [Controls](07-controls.md). |

### `DISPLAY`

![DISPLAY, its second settings: LANGUAGE and SCENE SCREEN on CHAIN + BANK](images/12_global_display.png)

| Setting | What it does |
|---|---|
| `BRIGHTNESS` | The screen's brightness, 10 to 100 % (60 % from the factory). |
| `SCREEN TIMEOUT` | `NEVER` (the factory setting), or 1, 5, 10, 30 or 60 minutes: when no control is touched for that long, the screen goes dark to spare the display. The next control lights it again. A footswitch also does its job, so the song goes on; a knob, button or touch only wakes the screen. Moving the MASTER knob or an expression pedal wakes it too. The original firmware keeps the same setting (its Display Time). |
| `TOUCH MARK` | `ON` shows a mark and its position under your finger, to check the touch screen. |
| `LANGUAGE` | `ENGLISH`, `PORTUGUÊS`, `ESPAÑOL`, `DEUTSCH` or `ITALIANO`: the language of the screens. They change at once. |
| `INITIAL PAGE` | `LAST USED` (the factory setting): the pedal starts in the footswitch mode it was left in. `PRESET`, `STOMP` or `SCENES`: it always starts in that mode, whichever one was in use when it was turned off, and `EXIT` (with nothing to go back to) and a held `EXIT` go there too. Read at start-up. |
| `SCENE SCREEN` | `CARDS` (the factory setting), `CHAIN` or `CHAIN + BANK`: how the SCENES screen looks. `CHAIN` shows a small map of the chain above the four scenes, each block lit while it is on; `CHAIN + BANK` also puts BANK − and BANK + over C and D ([Playing live](02-playing-live.md#the-scenes-screen)). |

### `LATENCY`

| Setting | What it does |
|---|---|
| `TEST` | The last result (`3.47 ms »`), or `MEASURE »` before the first test. Opens the latency test (below). |

### `SYSTEM`

| Setting | What it does |
|---|---|
| `CPU TEMP.` | The processor's temperature, with the highest since the pedal started (`MAX 57°`). It turns red from 85 °C. |
| `CPU CLOCK` | `600 MHz` (the factory setting, the original firmware's clock), `696 MHz`, `720 MHz`, or the experimental `792 MHz` and `816 MHz`: a faster processor gives the effects more room (see [Overclock](#overclock) below). |
| `CPU/RAM/FLASH` | The clocks of the processor, the memory and the flash, in MHz, as the pedal measures them. Shown only. |
| `BOOTLOADER` | Whether the part of the pedal that installs firmware updates is protected from being overwritten: `PROTECTED`, `UNPROTECTED`, `FAILED` or `UNSUPPORTED`. Shown only. |
| `DIAGNOSTICS` | `SHOWN` puts a panel of technical details over the screen, for troubleshooting. **EXIT** hides it. |
| `PROTECTION` | Tests the pedal's crash protection. Choose `FAULT`, `HANG` or `HANG, NO IRQ` with the knob, then tap it: the pedal crashes on purpose, restarts and tells you what happened. Your settings are stored first, but unsaved changes to the preset are lost. |
| `VERSION` | The firmware version. |

### Pedal calibration

`EXP PEDALS` › `CALIBRATE` sets the range of the expression pedals. [Controls](07-controls.md) explains it.

### Overclock

`SYSTEM` › `CPU CLOCK` sets the processor's speed. The original firmware runs it at 600 MHz; a faster clock gives
every effect more room in the same proportion: about 20 % more at 720 MHz, 36 % more at 816 MHz. A preset that
overloads at 600 MHz (the pedal switches its blocks off) can play at a faster clock. The clock changes at once,
without a restart, and the pedal keeps it when you turn it off.

Every clock above 600 MHz is past what the chip's maker rates it for, and needs a higher core voltage: the chip runs
hotter and may not last as long. 792 and 816 MHz are experimental. So the first step up from 600 MHz shows a
warning, then opens the [naming keyboard](03-saving.md#the-naming-keyboard) titled `TYPE TURBO · 696 MHz` (the
clock you chose): type `TURBO` and tap `OK`. Another word turns the counter into a red `TYPE TURBO`; **EXIT** leaves
the clock at 600 MHz. Moving between the faster clocks, or back to 600 MHz, needs no confirmation.

The pedal goes back to 600 MHz by itself, and tells you why at start-up or at once:

- **Too hot.** When `CPU TEMP.` stays at 85 °C or above for 3 seconds with the overclock on, the pedal drops to 600
  MHz and shows `CPU TOO HOT`. Turn the overclock on again once it has cooled down.
- **Very hot.** At 95 °C the chip's own protection restarts the pedal, whatever the clock. It comes back at 600 MHz
  and says the CPU overheated. This protection comes on once the chip has been below 80 °C.
- **After a crash.** A crash with the overclock on, or a restart by the chip's watchdog, brings the pedal back at
  600 MHz.
- **On request.** Hold **EXIT** while you power the pedal on: it starts at 600 MHz (and in safe mode, without the
  power-up preset).

## GLOBAL EQ

![The GLOBAL EQ, band 2 raised](images/12_eq.png)

An EQ on the pedal's output, after the effects, for every preset: use it to suit the pedal to a room, a PA or
headphones without touching your presets. Open it with `GLOBAL EQ` on the MENU screen, or GLOBAL › `GLOBAL EQ` ›
`BANDS`.

It has nine stages, in the strip under the top line: `L.CUT` (low cut), `L.SHF` (low shelf), `B1` to `B4` (bands 1 to
4), `H.SHF` (high shelf), `H.CUT` (high cut) and `LEVEL`. A stage's bar is lit while it is on. The graph shows the EQ's
curve from 20 Hz to 20 kHz, with a round handle per stage at its frequency and gain; `LEVEL 50` is on its top right.
The boxes at the bottom are the selected stage's `FREQUENCY`, `Q` (how wide the band is) and `GAIN`. `L.CUT` and
`H.CUT` read `OFF` at the end of their range.

The top line shows the selected stage's name and four buttons: `FLAT`, `FFT`, `EQ ON` / `EQ OFF` (the whole EQ) and
`ON` / `OFF` (the selected stage).

- `FFT`: behind the curve, a picture of what you are playing: the line is the sound going into the EQ, the filled
  area the sound coming out. It is on when the pedal starts.
- `FLAT`: hold it to flatten the EQ: every gain to 0 dB, both cuts off and the level to 50 (the frequencies, the Q
  and which stages are on stay). The button then reads `UNDO`: tap it to get your EQ back. Any other change makes the
  flat EQ final.

| Control | What it does |
|---|---|
| **MENU knob**: turn | Select a stage. |
| **MENU knob**: push | Turn the stage on or off. |
| **Knob 1** | `FREQUENCY` (on the `LEVEL` stage: the level). |
| **Knob 2** | `Q`. |
| **Knob 3** | `GAIN`. |
| **EFX** | The whole EQ on or off (`EQ ON` / `EQ OFF`). |
| **CTRL** | `FFT` on or off. |
| **EXIT**, **GLOBAL** or **‹** | Back. |
| Tap a stage, or its handle on the graph | Select it. |
| Hold a stage | Turn it on or off (when the bar under it fills). |
| Drag a handle | Sideways: the frequency; up or down: the gain. A stage that is off turns on. Drag the low or high cut to the edge of the graph to turn it off. |
| Tap `FFT`, `EQ ON` / `EQ OFF`, `ON` / `OFF` | The same as **CTRL**, **EFX** and pushing the **MENU knob**. |
| Hold `FLAT` | Flatten the EQ. Tapping it only shows `Hold FLAT to flatten the EQ`. |
| Tap `UNDO` | Put the EQ back as it was before `FLAT`. |
| Drag a box sideways | Change it. |
| Other buttons, footswitches | As on every screen (see [Getting around](01-getting-around.md)). |

## LATENCY

![The latency test, after a test with a cable](images/12_latency.png)

Latency is the short time the sound takes to go through the pedal, from the input to the output. This screen
measures it. Open it with GLOBAL › `LATENCY`.

Choose a test on the top row:

- `OUTPUT L` or `OUTPUT R` (`» INPUT`): with a cable from that output to the INPUT jack, it measures the whole pedal,
  without the effects.
- `FX SEND` (`» FX RETURN`): the same through the FX loop jacks.
- `OUTPUT L` (`» AUX IN`): the same from output L to the AUX IN jack. The AUX IN level in GLOBAL does not change
  the result.
- `PRESET` (`NO CABLE`): what the active preset adds on top. The test signal goes through the preset instead of a
  cable, and the outputs are muted. With delays or reverbs in the preset, the first strong sound counts.

The line under the cards says what to plug in. The cable tests play a short sweep out of the output (you hear it as a
click) and look for it at the input. It starts quiet and gets louder if nothing comes back. Eight runs are made; the
dashes under the button fill as they are done.

The result shows in large figures (`3.47 ms`) with the same in samples under it (`153.0 SAMPLES AT 44.1 kHz`). With a
cable, the bar shows the two parts: the pedal's audio buffers (`BUFFERS 124 · 2.81 ms`) and the converters
(`CONVERTERS 29.0 · 0.66 ms`); with `PRESET`, `THE PRESET ADDS` how much. The last line shows the runs' range, the
test level and how well the runs matched (`8 RUNS FROM 153.0 TO 153.0 · -30 dBFS · MATCH 100%`).

Other results:

- `· UNSTABLE` after the samples: the runs did not agree. Try again.
- `NO SIGNAL`: with a cable, `NOTHING CAME BACK, NOT EVEN AT -10 dBFS: CHECK THE CABLE`; with `PRESET`,
  `THE PRESET LET NOTHING THROUGH (GATE? VOLUME?)`.
- `CLIPPED`: the input was overloaded even at the lowest level: `USE THE LINE INPUT (GLOBAL » IN / OUT)` (not shown
  for AUX IN, which has no input type).
- `CANCELED`: you stopped the test.

| Control | What it does |
|---|---|
| **MENU knob**: turn, **Knobs 1, 2, 3** | Choose the test (not while one runs). |
| **MENU knob**: push | `MEASURE`; `CANCEL` while a test runs. |
| Tap a test | Choose it. |
| Tap `MEASURE` / `CANCEL` | Start or stop the test. |
| **EXIT**, **GLOBAL** or **‹** | Back to GLOBAL. A test that is running stops. |
| Other buttons, footswitches | As on every screen (see [Getting around](01-getting-around.md)). |

A test started from waveod Studio on the computer shows here too.

### How to measure the pedal's latency

1. Turn off your amp and take off your headphones: the test makes a click.
2. Connect a cable from output L to the INPUT jack.
3. Press **GLOBAL**, select `LATENCY` and push the **MENU knob**.
4. Choose `OUTPUT L` and push the **MENU knob** to start.
5. Wait for the eight runs, then read the result.

If it says `CLIPPED`, set GLOBAL › `IN / OUT` › `INPUT` to `LINE` and try again (set it back afterwards).

While the cable is plugged, the pedal's output goes back into its own input. The test mutes the preset while it
runs, but before and after it the preset can feed back and howl: keep **MASTER** down. With the cable in AUX IN this
happens when `AUX IN LEVEL` is up or when a row of the preset starts at `AUX`.

### How to measure what a preset adds

1. Load the preset.
2. Open the latency test, choose `PRESET` and push the **MENU knob**. No cable is needed.
3. The result is the time the preset adds to the pedal's own latency.
