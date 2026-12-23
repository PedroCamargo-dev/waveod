# 13. Tone Capture

Tone Capture measures a piece of real gear and keeps what it measured on the pedal. There are four modes: your
instrument (guitar or acoustic), a distortion pedal, an amplifier and a cabinet with a microphone in front of it. The
result has two uses: a **cabinet clone** (an impulse response, the same kind the pedal already plays in the `Cab`
and `IR` blocks) or a tone **correction**, which is a block of the `Clone` menu. Everything is done on the pedal,
with no computer; waveod Studio is there to keep and swap the files afterwards ([The Studio and the
packs](#the-studio-and-the-packs)).

The pedal keeps **50 correction captures** (called TCAP here), besides the 20 user IRs. The 20 `Clone` places of the
menu are the 10 clones of the original firmware plus 10 that waveod adds in the same area; your NAM and IR2K files
can use any of them.

## How to open it

**GLOBAL** › the `Latency` group › `Tone Capture`. The group opens its own page with two rows: `Last test` (the
latency test) and `Tone Capture`, whose value shows the mode it was last used in (`Guitar / Acoustic`, `Stomp`, `Amp`
or `Cabinet / IR`). Push the **MENU knob** on the row.

![The first page of Tone Capture: the four modes](images/13_tone_capture.png)

## The four cards

The first page shows the four modes, one card each, and the chosen card gets the blue background. Push the **MENU
knob** (or tap the button at the right, `Continue`) to start the chosen mode; `Calibrate` opens the cable calibration
([The calibration](#the-calibration)). To change mode, come back to this page and tap another card.

| Card | What it copies | What must be connected |
|---|---|---|
| `Guitar / Acoustic` | your instrument: two takes, the reference instrument's and yours | the instrument on the `INPUT` jack |
| `Stomp` | a real distortion pedal, compared with an internal model | `SEND` → the real pedal's input; its output → `RETURN` |
| `Amp` | a real amplifier, compared with an internal model | `SEND` → the amplifier's input; back to `RETURN`: its effects send, a loadbox/DI on the speaker output or a microphone with its preamp |
| `Cabinet / IR` | a cabinet with a microphone in front of it | `SEND` → the power amp input; speaker output → the cabinet only; microphone → preamp → `RETURN` |

> ⚠️ **Never connect a speaker output directly to the pedal.** An amplifier's speaker output carries the full
> power amp voltage and burns the input. In `Amp` mode, what reaches `RETURN` is the effects send, a loadbox/DI or
> the microphone, never the speaker output. The `Amp` mode's wiring screen says so on the warning line:
> `Never connect a speaker output directly to the pedal.`

The `Stomp` and `Amp` modes build, while you measure, a temporary chain at the start of the preset: `SEND` first and
the internal model right after it, so the real pedal (or amplifier) hears exactly what the model hears. If the
preset does not have two free places for those two blocks, the pedal refuses and does not touch the preset
(`No room: the chain needs two free blocks (SEND and the source).`). Building and returning the chain reloads the preset:
if it has unsaved changes, the pedal warns first (`Unsaved changes` and `This preset has edits that were not saved…`) and you choose `Continue anyway` (the changes are lost) or `Cancel` and save first with **SAVE**. The
`Guitar / Acoustic` mode builds no chain at all: it measures the input. When you apply it, it puts the capture at the
**start of the chain**, and it needs a free place.

## Levels and takes

![The first take of guitar mode, with the input meter](images/13_tone_capture_takes.png)

Each mode has its level page before the take:

- **`Guitar / Acoustic`** (`Level`, `Set the instrument level`): play the instrument at the volume you will capture
  it at. The meter shows the input (`INPUT -29.3 dBFS`) and the line says `Keep the input peak below 0 dBFS.`
  Keep the peak below that; if it crosses it, the take is refused and you lower the instrument's volume.
- **`Stomp` and `Amp`** (`Level`, `Set the levels`): two meters, `RETURN` and `SOURCE` (the internal model's
  output). Start with the pedal or the power amp and preamp low, play and raise them slowly; both must stay below
  0 dBFS.
- **`Cabinet / IR`** (`Level`, `Set the RETURN level`): one meter only, `RETURN`. `Measure` sends a 0.5 s sweep
  through `SEND`; start with the power amp and preamp low and raise them until the peak comes near 0 dBFS without
  crossing it.

Push the **MENU knob** (`Measure`) to start the take. During it the main outputs are muted (you do not hear yourself
through the pedal), and the progress appears on the `Capture` page.

- **`Cabinet / IR`**: the sweep takes 0.5 s and the response another 0.6 s; the take ends by itself.
- **`Stomp` and `Amp`**: you play for about ten seconds, the same phrases and the same chords, and press `Stop`
  when you are done.
- **`Guitar / Acoustic`**: two ten-second takes, each ends by itself. In the first one (`Take 1: the target`) you
  play the **reference instrument**; then the pedal stops and shows `Target measured`, with `Start take 2` on the
  button. Swap the instrument, play the **same mixed phrase** (open chords and single notes along the neck, mixed
  evenly) and press `Start take 2`; the second take (`Take 2: your instrument`) is yours. The two takes must sound
  alike: if one half of the take is more than **3 dB** off the other, in a 1/3-octave band, the pedal refuses
  (`The take was not steady (…)`) and both are repeated.
- **On the firmware with the looper, the looper must be empty.** The analysis uses the looper's memory; if there is
  a recorded loop or the looper is playing, the take is refused (`The looper has a recorded loop or is active…`) and
  you erase the loop on the looper screen first. On the firmware without the looper, the analysis uses a memory
  area of its own and this condition does not exist.

## The monitor (Stomp and Amp)

`Compare` shows the internal model and the real one side by side: `Target: the FX return` (what the real pedal
sends back) against `Source: the internal model` (the model, heard through the outputs). Press `A/B` (the **MENU
knob** with the page open taps `Next: level`; the left button switches) to go from one to the other while playing,
and choose the model on the `Source` page (`Choose the source`, with the models of the `Drive` menu for `Stomp` mode
and of the `Amp` menu for `Amp` mode; turn the **MENU knob** to walk through them) — in `Amp` mode it sits two pages
before the monitor, after the wiring. A/B is also on the `Result` page.

## The result

![The result of a 2048-tap IR: the curve and the measurements](images/13_tone_capture_result.png)

The `Result` page shows the curve of what was measured and, below it, the measurements:

- **`Cabinet / IR`**: `Impulse response · 1024 taps · 23.2 ms` (or `2048 taps · 46.4 ms`, if you choose the 2048
  IR on the save page), the peak (`Peak -8.2 dBFS`), the sample and the time where the direct sound is.
- **`Stomp`, `Amp` and `Guitar / Acoustic`**: `Correction · 512 taps · 11.6 ms`, the level trim, the largest boost
  and the largest cut of the curve and, in the modes with a model, the similarity between the take and the model
  (`match 100%`); in guitar mode, the difference between the two halves (`steady 0.0 dB`).

The curve is the correction in dB, from 30 Hz to 18 kHz. In `Guitar / Acoustic` mode the left button is
`New capture`, which starts the take again without saving; in `Stomp` and `Amp` modes it is `A/B`, which switches the
model and the real pedal.

## Saving

![The save page: 1024 in a User IR place or 2048 in a Clone place](images/13_tone_capture_save.png)

`Save capture` (or `Save IR`) leads to the `Save` page:

- **`Guitar / Acoustic`, `Stomp` and `Amp`** go to one of the **50 capture places** (`Capture slot 1 of 50`). The
  **MENU knob** turns through the places; occupied ones show the name of what is there (`Replaces: PLEXI CLEAN`). The
  name uses the same keyboard as always (**A** opens it; up to 17 letters). Saving in an occupied place asks for a
  second confirmation: the line says `This slot is occupied. Save once more to confirm that its capture will be replaced.`, the button says
  `Replace` and the first press only swaps it for `Confirm replace`, which writes.
- **`Cabinet / IR`** offers the two formats, on the two cards at the top: `User IR · 1024` writes a 1024-tap IR
  (23 ms) into one of the pedal's 20 User IR places; `Clone · 2048` writes a 2048-tap IR (46 ms, twice as long) into
  one of the 20 `Clone` places. The chosen format stays in blue; the place's line changes with it (`User IR slot 1 of 20` or
  `Clone slot 1 of 20`). The name is up to 16 letters.

> ⚠️ **`Clone · 2048` takes a place that is not only for IRs.** A `Clone` place can hold a NAM clone or an original
> firmware capture; writing a 2048 IR there **replaces** whatever is there (the page warns,
> `The slot loses its NAM / Clone capture`, and asks for a second confirmation). Besides that, the **original firmware does not
> play** that 2048 IR: only waveod plays it, through the `IR 2k` block ([The IR 2k block](#the-ir-2k-block)). If the place
> is occupied, use another one or export what is there through Studio first.

**Deleting a capture.** In `Guitar / Acoustic`, `Stomp` and `Amp` modes, if the chosen place holds a capture, the
left button is `Delete`. The first press deletes nothing: the line warns what is lost (`Delete this capture? The slot becomes empty. A preset that has a block of it keeps the block, which then passes the signal.`) and the button
changes to `Confirm delete`; the second press deletes the record, the place becomes empty and the page stays on it,
ready to save the take you have in hand. Leaving the page (**EXIT** or **GLOBAL**) leaves the capture as it was;
`Save` writes the take into the place and the old capture is replaced. `Cabinet / IR` has no delete: an IR is
replaced by putting another one in the place.

## Applying

After saving, the `Apply` page (`Capture saved`) offers the two outputs in `Guitar / Acoustic`, `Stomp` and `Amp`
modes. `Cabinet / IR` ends at saving, with no apply page: the IR is used in a `Cab`/`IR` block (or in a `Clone` with
`IR 2k`).

- **`Apply to the current preset`** applies the capture to the preset you were on. In `Stomp`/`Amp` mode, the `SEND`
  block leaves, the internal model stays where it was — with the 15 knobs it had in the take, kept in the capture —
  and the capture goes right after it, in the real pedal's place. In `Guitar / Acoustic` mode, the capture goes at
  the **start of the chain**, at the input ([The TCAP block](#the-tcap-block)).
  The new block enters with `Gain` = 100 (100 % capture, no dry signal) and `Volume` already at the level trim the
  take measured; the three tone knobs start in the middle (50 = no correction, which the capture already brings). The
  preset keeps the changes for you to save with **SAVE** as always (`Applied to the preset: save it to keep`).
- **`Create preset`** does the same in a new preset, in the first empty place, with the capture's name; the message
  says which one (`New preset 31A with the capture`).

Both use the capture from the bank: applying does not erase anything in it.

## The TCAP block

A correction capture is a block of the `Clone` menu, listed after its 20 places (Studio calls it
`Tone capture`). It plays the capture's 512-tap curve and has five knobs, the same as the original firmware's
clone:

| Knob | What it does | Range |
|---|---|---|
| `Gain` | the mix: 0 is the dry signal, 100 is the capture alone (the clone's default is 50: on a capture, set 100) | 0 to 100 |
| `Volume` | the level: −24 dB at 0, 0 dB at 50, +12 dB at 100. `Apply` puts the measured level here | 0 to 100 |
| `Bass` | low shelf at 100 Hz, ±12 dB | 0 to 100 |
| `Middle` | bell at 800 Hz, ±12 dB | 0 to 100 |
| `Treble` | high shelf at 4 kHz, ±12 dB | 0 to 100 |

The block's name in the chain is the name you gave the capture.

## The IR 2k block

A 2048-tap IR in a `Clone` place runs through the **`IR 2k`** block. In `Models`, the `Clone` category shows in the
middle column the groups of the 20 places — `Captures` (the original firmware's captures), `NAM` and `IR 2k` (the
2048 IRs) — and, after them, `Tone Cap`, the pedal's 50 captures. The block has the clone's `Volume` plus two
knobs of its own:

| Knob | What it does | Range |
|---|---|---|
| `Volume` | the level, as in the original firmware's clone | 0 to 100 |
| `Low Cut` | low cut (high-pass) | 19 to 2000 Hz |
| `High Cut` | high cut (low-pass) | 2000 to 20001 Hz |

The sound is the same as the same IR in a User IR place, because the filter is the pedal's `Cab`/`IR` engine. A
damaged IR (wrong header or CRC) does not play: the place lets the signal pass, never a wrong cabinet.

## The calibration

`Calibrate` is the left button on the modes page and in the `Cabinet / IR` wiring (in `Amp` wiring the left button is
`Back`). It measures the cable and the pedal's own converters, to discount them from the following captures: connect
`SEND` straight to `RETURN`, with no amplifier, cabinet or microphone, and press `Measure loopback`; then
`Save calibration`. The calibration is kept in the bank and applies to the captures that go through `RETURN` — the
cabinet, `Stomp` and `Amp`; not the guitar, because both takes go through the same input and there is no `RETURN`
to discount. In `Stomp` and `Amp` modes, the correction still comes from the comparison between the two takes.

## What survives the original firmware

> ⚠️ **The captures and waveod's effect library do not survive going back to the original firmware.** The bank of
> 50 captures and the calibration sit at `0x38B000`–`0x3A3000`, and waveod's effect library (0.92 MB for the
> installed effects) at `0x2A0000`–`0x38B000`. The original firmware update writes up to `0x3A0004`, that is, it
> overwrites all of it. The **presets** start at `0x3A3000` and survive. Before going back to the original firmware,
> take a flash copy through Studio (`Pedal` › `Flash copy`, the whole 8 MB copy) if the captures matter to you.

A preset that has a capture block and is played on an **older** firmware, without the bank (protocol 26 or older),
does not play that capture: the old pedal does not know its number and falls back to the **first `Clone` capture**
of the menu, which may be something else — the sound comes out wrong. Update the pedal before using such a preset;
Studio refuses to import a pack that brings a capture to such a pedal (`This pedal's firmware has no tone capture bank: update the pedal's firmware before importing (the block would play the first Clone capture)`). In current waveod, if the block's capture
is no longer in the bank (the place was erased), the block appears as **`Missing`** in the chain and **lets the
signal pass** — never another capture. (A damaged IR2K, with a wrong header or CRC, also lets the signal pass; an
empty `Clone` place plays as the original firmware's clone, dry.) The preset keeps the capture's number and the knobs;
when the capture comes back, the block plays again.

## The Studio and the packs

**waveod Studio** has the **`Captures`** tab (`Tone Capture`), with the same 50 places as the pedal: the list of
who is there (mode, name, occupied or empty), the curve and measurements of the chosen one, and three buttons:

- `Import a .tcap…` writes a capture file (`.tcap`) into one of the pedal's 50 places, saying beforehand what the
  place loses;
- `Export .tcap…` saves what is in the place into a file for your computer;
- `Export the FIR .wav…` exports the 512-tap curve as a mono `.wav`, 44.1 kHz, 16 bits, to use in an audio
  program.

A place that holds a capture can be deleted there too: `Delete` asks for a confirmation (`Delete the capture in slot 1?`) and warns that the record cannot be recovered — export the `.tcap` first if it is one of yours — and that a preset whose `Clone` block
uses that place keeps the block, which then passes the signal. On a pedal whose firmware does not have the bank (protocol 26 or older)
the pack that brings captures is refused before any write.

The tab needs **protocol 27** firmware on the pedal (waveod with the bank); an older firmware shows
`The pedal's waveod (protocol …) does not keep tone captures…`. Studio's **preset packs** bring along the captures
that the presets depend on: when importing a pack, it says in which place each capture goes, whether it is already
in the bank and what it replaces.

## A test script with gear

1. **The cable.** `Calibrate`: `SEND` straight into `RETURN`, `Measure loopback`, `Save calibration`. The meter must
   stay below 0 dBFS.
2. **The cabinet.** `SEND` → the power amp input, speaker output → the cabinet only, microphone → the preamp →
   `RETURN`. `Cabinet / IR` › `Continue` › `Next: level` › `Measure`; start low and raise the power amp and preamp.
   Save in a `User IR · 1024` and compare a `Cab`/`IR` block with that IR and the real microphone, with headphones on
   the pedal.
3. **The instrument.** `Guitar / Acoustic` › `Continue` › the input level › `Measure`: the reference, the pause,
   your instrument, the same phrase. If the pedal refuses for instability, play more evenly (the same mix of chords
   and notes in both halves).
4. **The distortion pedal.** `Stomp` › `Continue` › the model (`Choose the source`) › the monitor (play and switch
   `A/B`) › `Next: level` › `Measure`, play for ten seconds and `Stop`. In the result, see the similarity (`match`):
   if it is low, the real pedal and the model are not the same. Save, `Apply to the current preset` and compare.
5. **The amplifier.** `Amp` › `Continue` › the model › `Next: monitor` (the amplifier's wiring has already appeared) ›
   A/B › `Next: level` › `Measure` › `Stop` › save and apply.

## If something goes wrong

| What you see | What to do |
|---|---|
| `No sound at the input: check the cable and the instrument's volume.` | The cable or the instrument's volume. |
| `The input clipped: lower the instrument's volume and try again.` | Lower the instrument's volume (the take is refused). |
| `The take was not steady (… dB in 1/3 octave): play it evenly again.` | Play the phrase more evenly in both halves; both takes are repeated. |
| `One half of the take had no sound: play the whole ten seconds and try again.` | Keep sound through the whole ten seconds. |
| `Clipping: lower the power amp or mic preamp.` / `Clipping: lower the pedal or the model.` | Lower what is high (the power amp, the preamp, the pedal or the model) and repeat. |
| `No usable response came back. Check the wiring and levels, then try again.` | Check the wiring (`SEND`/`RETURN`) and the levels. |
| `The take did not match: play the same thing through the model and the pedal…` | Play the same thing on both; check that the real pedal is on. |
| `No room: the chain needs two free blocks (SEND and the source).` | Remove two blocks from the preset (`Stomp` and `Amp` modes); guitar mode needs one. |
| `The looper has a recorded loop or is active…` | Erase the loop on the looper screen. |
| `No free preset place: erase one in the presets screen first.` | `Create preset` needs an empty place in the preset list. |
| `The effect library has no model for this mode.` | The pedal's library has no models from the `Drive`/`Amp` menu; install the library through Studio. |
| The block appears as `Missing` in the chain | The capture is not in this firmware or was deleted; the signal passes. Reinstall the capture through Studio. |
