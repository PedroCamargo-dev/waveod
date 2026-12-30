# Changelog

waveod's versions (semantic versioning, see [docs/releasing.md](docs/releasing.md)).

## v0.6.80

**The upstream work is in, on the fork's UI, with the device capture screen and the Android app brought up to
the firmware.** The Stomp screen stays the fork's cards; the device capture (Utilities) records a device in the
FX loop into a Clone slot. The Android app now has 33 clone slots, 32 knobs, the `boot_anim_off` and `stomp_view`
settings, and its own Levels and Device capture screens.

**The upstream work (origin/main 827c7b9b) is in**, on the fork's UI. Volumes for every jack and what the MASTER
knob turns (L = R, L + R, L, R, Send; the hold survives a power cycle); ten output EQ profiles and the outputs the
EQ is on; Pro EQ, the global EQ as a block; the tuner reads one note from 25 Hz in the fork's three views; the
ADSR's Pick mode; the original firmware's `.prst` import in waveod Studio; the PRESET meter (the preset's RMS) on
the top bar and in the Studio; a footswitch's second function has its own name and LED colour; the pedal starts on
the preset left playing; Only while held holds over a scene recall; a MIDI TRS loop no longer floods the pedal; the
settings protocol reply fix, the first pot reading at start-up, the jacks' setters in SDRAM; and the firmware update
the pedal writes itself (protocol 26: 19 s instead of 113 s, only the sectors that changed, the bootloader untouched
and still the way back). In `fw-lite` the update waits in the effects' buffer pool (10.9 MB) and the chain reloads
if a session ends before writing; the settings record keeps the fork's 18-byte layout and reads the shared/upstream
layouts by length. See [docs/update.md](docs/update.md), [docs/io_volume.md](docs/io_volume.md),
[docs/eq_profiles.md](docs/eq_profiles.md), [docs/pro_eq.md](docs/pro_eq.md), [docs/tuner_low.md](docs/tuner_low.md)
and [docs/native_presets.md](docs/native_presets.md). The Android controls codec keeps the second function's fields.

- An effect module can have up to 32 parameters (it was 15). waveod Studio shows, edits and measures them all, and they
  work with scenes, pedals, MIDI, modulators and favorites like the others. The presets you have open and sound as they
  did, and the modules you have run as they are.
  A module with more than 15 parameters needs this firmware and this waveod Studio: on an older firmware the Studio
  asks for the update instead of installing it, and a preset that uses it, opened and saved there, loses the values
  past the 15th. See [Effect blocks](docs/blocks.md#more-than-15-parameters).

- waveod Studio, Effects: a module on the pedal made for a newer version of the module format no longer hides the
  others. It is listed with the reason and can be removed, and stays as it is when other modules are installed or
  removed.

- Settings keep the fork's twelve groups as a scrollable list, five in view, each with its icon, its name and what
  it is set to. The **MENU knob** walks through the groups and, on a group's page, through its settings; the knobs
  change the selected setting. A row with **›** opens a screen of its own. See
  [Global settings](docs/manual/12-global.md).

- MIDI: an action of a MIDI CC can act `Only at one value`, such as CC 20 with value 5, instead of at every value. One
  CC number can so choose between many actions: blocks, knobs, scenes, functions, modulators and MIDI messages. The CC's
  own screen has it as `CC value`, `All` unless you choose one, on the pedal and in waveod Studio (it needs this
  firmware). The actions made before work as they did. Older firmware ignores the new ones, and a preset saved there
  loses them, as when waveod Studio 0.6.0 or earlier saves the controls.

- Fix: assigning a MIDI CC from a block with a button that sends 0 when you let go of it made the action and removed it
  again at once.

- Scenes home, `Chain + bank` view: a footswitch with a second function shows it (**F2**, its name and colour) while
  it plays it, and the card says what holding the footswitch does.

- Stomp home, `Chain` view: **BANK −**, **BANK +**, **C** and **D** now say what holding the footswitch does too, on a
  second line of the card (on **C** and **D** the name moves beside the letter, in smaller type when it needs to).

- The Stomp home screen can show the signal chain. Settings › `Display` › `Stomp screen` picks one of three views:
  `Cards` (as before, the factory setting), `Cards + badges` (the chain's blocks on one line under the top bar, as
  on the Presets home screen) or `Chain` (the chain drawn as on the chain screen, with each effect's name, what the
  pairs **A + B**, **B + C**, **C + D** do, then **A**, **B** and **C** / **D** cut in two under **BANK −** /
  **BANK +**). On `Chain` the chain only shows. Stored after the other settings (older records read as `Cards`);
  setting 51 for waveod Studio, which shows it in Global › Display. See
  [The Stomp screen's views](docs/manual/02-playing-live.md#the-stomp-screens-views).

- Scenes home, `Chain` and `Chain + bank` views: the chain map's **IN** end is as narrow as it should be (it came
  out as wide as **OUT L**, its width test reading past the end of the text). The map is now one piece shared with
  the Stomp home's `Chain` view.

- Footswitch second function: Auto off. An ALTERNATE footswitch switched to its second function goes back to the
  first by itself 5, 10, 15, 30 or 60 s after it was last used: stepped on, its card touched, or CTRL 1-4 from
  MIDI or an external footswitch (Off = stays until held). The line
  Auto off of the key's screen (and waveod Studio's controls editor) follows the second function's setting: the
  preset's own with On in this preset, every preset's with Same as every preset. Stored at the end of the control
  table (one byte per key), so earlier firmware reads the rest as before. See
  [The second function](docs/manual/07-controls.md#the-second-function).

- USB: the sound of a Samsung Galaxy Tab S9 FE no longer comes out distorted and out of tune, nor goes through the
  effects in 6-In 4-Out. Other devices that split audio frames between USB packets should gain from it too.

- The menu screen shows the firmware's version at the right end of its top bar (`Firmware: v0.6.0`).

- Settings: hold a setting's knob card for 2 seconds to put it back to its saved value, without stepping through
  every choice. See [the manual](docs/manual/12-global.md#going-back-to-the-saved-value).

- waveod Studio on Linux: an AppImage, a `.deb` and a `.rpm` (x86-64), with the pedal's MIDI on ALSA. See
  [Linux](studio/README.md#linux).

- waveod Studio: a firmware write started while the Studio was still looking for the pedal waits for that search to
  free the MIDI port, instead of failing because the port is in use.

- USB: the pedal connects to computers where it was not recognised (Linux: `Cannot enable. Maybe the USB cable is
  bad?`), although the original firmware and the update mode worked on the same port. The start-up now turns the USB
  charger detector off and calibrates the transmitter, as the original does.

- Fix: changing from a preset that was too much for the processor could turn off every block of the next one, however
  light, and show `Too much for the processor` for it.

- A footswitch's name (`Name and colour`) shows on its card in Scenes mode too, and in Stomp mode also where it plays
  the actions of every preset. The Scenes cards stayed at `Scene 1` after naming the footswitch, on the pedal or in
  waveod Studio. A scene's own name still comes first.

- USB: the computer's volume for the pedal works on Linux, where the computer's sound was all but silent below full
  volume. The pedal now gives its USB volumes in dB (-60 to 0), as the USB audio class asks, instead of the
  original's 1 to 100.
  **On Windows, restart the computer once after this update** (Restart, not Shut down): until then Windows keeps the
  old volume range, and moving its volume for the pedal can silence the computer's sound.

- waveod Studio on macOS: writing the firmware to the pedal works. Through the bootloader it stopped at the first part
  of the file, and the pedal was not found again after restarting into update mode. The fast update takes seconds.

Two paths is a branch between the two diamonds, with a `Position` on the knob cards.

- In `Two paths` the bottom row now has cells only between the split and the merge, right under path A: the branch
  opens at one ◆ and closes at the other, and the wire drops straight to row 2 and climbs straight back. The blocks
  before the split (`Pre`) still feed both paths, and the ones after the merge (`Post`) play the two mixed; that is
  the way to run a shared front end, two amps side by side and back onto the line.
- Path B slides with the diamonds: dragging the split packs row 2's blocks from it, so they travel with the
  diamond; a move that leaves them no room is refused (`Path B has more blocks than the branch`).
- Entering the mode opens the branch wide enough to keep row 2's blocks inside it, so no preset loses a block. A
  preset saved with the old layout has its bottom-row blocks packed into the branch when it loads, with the same
  order and the same sound. With the branch at its widest (the split at the start, the merge at the end) the grid
  holds all 12 blocks; the narrower the branch, the fewer the cells it leaves.
- With a ◆ selected, the second page of the knob cards shows where it stands (the split: before which slot; the
  merge: after which one). Turning the knob moves it, so the split point does not depend on finding and dragging
  the diamond; the drag still works.
- The grid grows with the chain: six columns (two rows of six) are where it starts; when a block does not fit
  (a tenth, an eleventh), the grid opens a column at a time (up to twelve) and the blocks keep their lanes and
  their order. It is stored in the routing's own bytes, so a preset saved with a wider grid opens the same way.
- The Studio's grid, the Android app and the manual follow the same layout.

Tone capture: the pedal measures a rig and keeps what it measured, in four modes and with 50 memories of its own.

- GLOBAL › LATENCY › `Tone Capture` is the wizard: four cards, one per mode — the instrument (guitar or violin), a
  real drive pedal, a real amp, a cabinet with a microphone in front of it. Each flow is its own pages (wiring,
  level, take, result and save, plus apply for the three correction modes); nothing needs a computer.
- `Stomp` and `Amp` put a SEND at the head of the preset while they measure, so the real pedal (or the amp's FX
  loop) hears exactly what the internal model hears, and keep the correction that turns the model's output into
  what came back on the RETURN (the SEND is temporary: applying takes it out). A monitor compares the two (A/B) and
  the source model is chosen from the `Drive` or `Amp` menu. The amp's wiring is spelled out and a speaker output
  never goes into the pedal.
- `Guitar / Acoustic` records two ten-second takes of the same mixed phrase, the target instrument and then yours.
  A take that clips, goes silent, loses half of itself or drifts more than 3 dB in a third of an octave between its
  halves is refused and the two repeat; the pedal never keeps a take it cannot trust.
- The result is a 512-tap correction run by a `Clone` item: the clone's five knobs (`Gain` the mix, `Volume` the
  level, `Bass`, `Middle`, `Treble`), with `Gain` at 100 and the measured level already on `Volume` when applied.
  `Apply to the current preset` puts it in the preset the wizard ran on; `Create preset` starts a preset with it.
- `Cabinet / IR` measures a 1024-tap IR into a User IR slot, or — with `Clone · 2048` — a 46 ms, 2048-tap IR2K into
  one of the 20 Clone slots, which loses its NAM or Clone capture (the pedal says so and asks twice) and runs on a
  new `IR 2k` block with `Volume`, `Low Cut` and `High Cut`. The stock firmware does not play the 46 ms IR. A
  SEND → RETURN loopback calibration takes the converters and the cable out of later captures.
- The 50 captures and the 0.92 MB effect library sit in the flash area the stock firmware's update overwrites
  (0x2A0000–0x3A3000): going back to it loses both, while the presets (from 0x3A3000) survive. A preset with a
  capture block carried to a firmware without the bank plays the first Clone capture instead; update the pedal
  first (the Studio refuses to import such a pack). On the current firmware a capture that is gone shows the block
  as `Missing` and passes the signal, never another capture's curve.
- A capture can be deleted, on the pedal and in the Studio: `Delete` on the Save page asks once (the slot becomes
  empty, and a preset whose Clone block used it keeps the block, which then passes the signal) and so does the
  `Captures` screen (export the `.tcap` first if it is a capture of yours).
- waveod Studio has a `Captures` screen for the 50 slots (read and write a `.tcap`, export the FIR as a `.wav`), and
  a preset pack carries the captures its presets use, saying in which slot each one goes (protocol 27).
- The manual's chapter 13 covers the modes, the wiring, the takes, the blocks and what survives the stock firmware;
  it now has an English version beside the Portuguese one (`docs/manual/13-tone-capture.md`), and the English and
  Portuguese manuals match again (the Volumes and Tone Capture rows, the tuner and EQ links).
- The Android app now has the upstream features on its own screens: the Volumes card (each jack and what MASTER
  turns, with an output at the knob's level read-only), the ten EQ profiles (play, rename, copy) and the outputs the
  EQ is on, the ADSR Pick mode with its pick level, the second function's name and LED colours in the key sheet, and
  the IN / PRESET / OUT meters and DSP load in the status bar. Preset packs carry the tone captures their blocks
  name (`tcap/NN.bin`) and refuse them on a firmware without the bank.
- The chain protocol's lanes now carry the wide grid: `cols` (6..12) and the 36 cells of three rows by twelve
  columns, so Studio and Android read the preset's BPM, scenes and lanes after it again; the stored preset view
  follows the wide grid (cols in the routing JSON).
- The German file filter lost its hyphen (`waveod Favoriten`), which pywebview refused; the fast update's progress
  shows the sending at once and keeps the completed send readable until the pedal reports writing.


## v0.6.7

The top bar's meters (IN, OUT L, OUT R and the DSP load on every screen) and the CHAIN's blocks, bigger, with the
space that was left empty above and below the grid.

- The top bar shows four ladders of segments at its ends: IN on the left; OUT L, OUT R and the DSP load on the
  right, the output's two channels apart. The DSP ladder is one colour for the whole of it (amber from 75 %, red
  from 90 %), so it reads as a load and not as a level.
- The MENU screen keeps the processor's load and the effects' memory as numbers at the bottom, with their names,
  and its cards take the room the old line of bars left (5 px taller each).
- The two bars' names (`In`, `Out`) left the catalog.
- The CHAIN screen fills the graph. With two rows the blocks are 59x50 (were 59x40) and the corridor between the
  rows 16 px (was 8), so the wire and the split and merge diamonds have room; with the third row on, the blocks are
  34 px (were 26) and each one keeps its short kind over its name instead of the tag alone.
- Inside a block the short kind and the effect's name are one pair, centred in the tile instead of nailed to its
  top, so the taller cells do not read as empty.
- A block carried by the finger floats above it at either row height, and a drop anywhere between two rows counts
  for the nearest one (the band was 4 px either side of a cell).
- The manual's and the site's screenshots were taken again.

## v0.6.6

The parameter pages: the knob dock pages with an arrow at each end, no page numbers, and the CHAIN bar no
longer repeats the block's place.

- CHAIN, MODELS and MODULATORS page their parameters with an arrow at each end of the dock: an arrow is lit only
  while there is a page before or after it, and the last page stops instead of wrapping. The numeric page pill
  (`1/5 ›`) is gone.
- The CHAIN bar no longer shows the block's place (`5 of 11`): the effect's name takes the room.
- A vertical swipe on a dock card and MENU press still page the parameters, clamped at the ends. On the modulators
  the ADSR's next-row preview cards are gone; the arrows page its rows.

## v0.6.5

The settings screens: the lists scroll with the finger, every screen comes back to the place it was entered
from, and the docs describe them as they are.

- The settings' lists scroll with the finger: the group list, a group's page and About this pedal stay where the
  drag left them, the cursor stops at the edge so MENU acts on a row that is shown, and a scroll that starts a
  little sideways still scrolls.
- Every settings screen comes back to the place it was entered from: the EQ, the tuner, the calibration, the
  controls and the latency test return to their group, the TURBO question returns to About, and changing the
  language or the theme no longer throws the page away.
- `docs/controls.md` describes the settings screen as it is now: a scrolled list of twelve groups, their pages and
  About this pedal.

## v0.6.0

The fork's first major release on top of Marcos' v0.5.0: the pedal's UI gets a full visual redesign
(cobalt accent, smaller dock, fullscreen cards, unified parameter widget), the Studio moves to Svelte 5
reactivity, and the Android app fixes Compose recomposition. All of Marcos' v0.5.0 features (Auto Swell,
TONE3000 browse, poly tuner, update checker) are included.

- The pedal's accent colour is cobalt (#0047AB) everywhere; "on" is one colour, no more per-screen variation.
- The dock (footer) is smaller on every screen; the chain's action bar sits over it and the rows centre in the graph.
- The global settings' cards fill the screen; the page buttons are gone.
- One parameter widget everywhere: the Presets tab's bar style, reused in every screen that shows parameters.
- The settings screen is back to the original layout, with the fork's visual language.
- Cards are windows in the face on every screen; their numbers are badges inside the corner.
- waveod Studio uses Svelte 5 reactivity (`$state`, `$derived`); `setParam` replaces the param object for correct updates.
- Android app: `ParamRow` uses `key()` and live state reads for correct Compose recomposition; mic params loop fixed.
- Ownership map (`docs/ownership-map.md`) documents which files belong to the fork, to Marcos, or to both — so merge conflicts are resolved without guessing.
- Manual updated with new screenshots matching the redesigned UI (pt-BR and en).

Captures made on the pedal itself, 33 Clone slots and Clone captures at a quarter of the processor time; `Levels`,
a screen that shows what every block does to the volume; firmware updates in seconds; a volume for every jack, ten
output EQ profiles and the Pro EQ block; the `Toggle` action, a name and a colour for a footswitch's second
function, the `PRESET` meter and a tuner that reads a bass; and fixes for the start-up pop, the power-up preset,
scenes, preset changes with trails and a MIDI cable loop.

- Captures on the pedal: connect an amp, a preamp or a drive pedal to the FX loop, and the pedal copies its sound into
  a Clone slot by itself, in about five minutes, with no PC. `Listen to` then switches between the device and its
  copy, with your guitar, to compare them. Menu › `Utilities` › `Capture`. See
  [Capture](docs/manual/13-capture.md).
- 33 Clone slots instead of 20, for NAM and Clone captures. The ones you have stay where they are. An older waveod or
  the original firmware does not show the new ones; they are still there when you come back.
- Clone captures (not NAM) take about a quarter of the processor time they took, on an engine of waveod's own: 5 %
  instead of 23 % for one of the original's captures, measured on the pedal. They are no longer the original's sound
  bit for bit; the difference is about 80 dB under the sound.
- The menu has two new cards: `Volumes`, the level of every jack, and `Utilities`, where the looper, the drum machine
  and the latency test now are, with the capture. The footswitches and buttons that open them are the same.

- `Levels`, a new screen that shows what every block does to the volume, all of them at once: one bar per block,
  up when it adds level and down when it takes level away, with the amount in dB. Play for a moment and the block
  that makes a preset too loud or too quiet stands out; knob 1 is then that block's level and knob 3 the preset's
  volume, without leaving the screen. Opened by the `Levels` pill of the chain screen. The looper is 0.19 s
  shorter to make room for it. waveod Studio shows the same bars under its chain, with the block's level knob and
  the preset's volume beside them: `Levels`, in the preset bar. See [Levels](docs/manual/04-chain.md#levels).

- `Toggle`, a new switch under a block's `Turn it on and off`. On a footswitch, a pair, a long press or an external
  footswitch, each press then flips that block, whatever the key's other actions do: two blocks on `Toggle`, one on
  and one off, swap at each press. On a MIDI control change, each value from 64 up flips the block and
  lower ones do nothing, so a controller that always sends 127 switches it at every press instead of every other one
  (#23). waveod Studio has it too, with a pedal on this waveod. Earlier versions play such an action as `Reversed`. See
  [Blocks](docs/manual/07-controls.md#blocks).

- No more pop from the pedal's own start-up as the screen lights. Switched on, the input converters take about a
  second and a half to settle, with jumps as large as full scale, and that went through the preset to the outputs
  (heard on the phones). Now inputs and outputs stay silent until the converters are at rest, 1.2 to 3 s
  after the sound starts (about 2 s on the pedal measured), and then fade in over 0.3 s. The pop at the very
  moment the pedal is switched on, with the screen still dark, is the pedal's analog section powering up: the
  original firmware has it too, and no firmware can remove it.

- waveod Studio's NAM screen also takes Clone capture files (`.tone`, `.clo`): the filter, saturation, filter model
  the Clone block plays. They are stored for a Clone that keeps the whole second filter, up to 1920 taps (43 ms),
  where the original Clone keeps 1024: a capture that includes a cabinet keeps its cabinet's tail. A capture that
  fits the original's room sounds the same on both. A capture made on another unit has its levels brought to the
  pedal's, so `Gain` 50 should drive it about as that unit did (an assumption about the two units' inputs, not
  measured yet). The slot reads "Clone capture, long IR"; on the original firmware it plays as an ordinary Clone
  capture. See [docs/clone_import.md](docs/clone_import.md).

- A `PRESET` meter shows how loud the preset is, apart from MASTER. The top bar's strip now has three level meters
  as wide as each other: `IN`, `PRESET` and `OUT`. `PRESET` is the preset's average level (RMS over 300 ms), with
  its volume and its delay and reverb tails, before the Output EQ and MASTER, so presets can be levelled against
  each other wherever MASTER stands; `OUT` stays what reaches the jacks. The menu screen's meters line names them
  `IN`, `PRESET`, `OUT`, `DSP` and `MEM` in every language, as waveod Studio's status bar does, which shows `PRESET`
  too (with a pedal on this waveod). See [The meters](docs/manual/01-getting-around.md#the-meters).

- Firmware updates take seconds instead of two minutes. A pedal that runs this waveod writes the update itself:
  waveod Studio sends only the parts of the file the pedal does not already have (the effects, cabinet IRs and
  factory presets rarely change), the pedal checks them and writes just what differs, then restarts.
  Measured on the pedal: a new version in 19 s instead of 113 s.
  The pedal shows `FIRMWARE UPDATE` with the progress meanwhile; the sound stops and a loop in the looper is lost,
  as with any update. The part of the pedal that installs updates (the bootloader) is never written, and the
  original way of updating still works and is used by itself whenever the new one cannot be (the first update to
  this version, a file of the original firmware, a failure): if the power goes while the pedal writes, it comes up
  waiting for an update, as before. See [docs/update.md](docs/update.md).

- A footswitch's second function has a name and a colour of its own. While `Second function` is on, the
  footswitch's screen has a `Second name and colour` line: the name its card shows and the colour of its light
  while the second function plays, so the light tells which function the footswitch is on. Without a colour
  (`Same as 1st`) it keeps the first function's, as before; Scenes mode has its own, as for the first function. Also
  in waveod Studio (a pedal on an older waveod does not keep them). A preset saved with them still loads on an
  older waveod, where the second function has the first one's colour and no name of its own.
- The colour you give a footswitch is also its light when it has a job (`Tap tempo`, the tuner, the looper, a
  bank step...) instead of a block; before, only its card took it and the light kept the job's colour. `Tap tempo`
  still blinks in time. The lights that say a state keep their colours: a preset's footswitch is white on the
  preset that plays, and `Pedal side A/B` is green or red.
- Fixed: the pedal powered up on the last preset saved instead of the one it was left on. The preset that plays
  is now remembered once it has played for 3 seconds, however it was chosen (on the pedal, over MIDI or from
  waveod Studio). Changing a global setting after a save could also send the next power-up back to the preset the
  pedal had started on.
- Fixed: in a preset with many scene knobs, a knob could change in all four scenes. A preset has room for 32, and a
  Cab block alone can take 12 of them, most with the same value in every scene. When they are full, a knob turned in a
  scene now takes the place of one that is the same in the four, without changing the sound. If there is none, waveod
  Studio also says that the knob changes in every scene; before, only the pedal's screen did.
- Fixed: in waveod Studio, the mouse wheel moved a reverb's `Time` a whole second per notch (#38). Knobs that go from
  very small to very large values (the times and filters of waveod's own effects) now move in proportion to where they
  are, with the wheel and dragged: about 0.1 s per notch at 3 s. Shift still moves one step at a time.
- Fixed: in waveod Studio, a scene knob's `=` and `C` buttons hid most of its name. The name now has its line to
  itself, and the scenes are easier to read: each tick around the dial carries its scene's name (`C1`, `C2`...; the
  scene that plays is where the pointer is), and pointing at `C`, now at the foot of the dial, shows the four values.
  In place of `=`, pointing at the knob's card offers `Same in every scene`.
- Fixed: a preset with the `Supero 2 OD` amp could go silent and leave the whole pedal silent, whatever preset came next,
  until it was switched off and on (#35). It happened when a preset was loaded with the amp's `Tone 1` at 46: the original's
  own arithmetic makes the amp unstable there, and its sound grew without end. At a few other Tones
  (`Supero 2 CL` too) the amp lost its sound after some time of playing. `Calif Bass` had the same fault at
  a few rare settings, after some seconds, and some Bog and Calif amps after half an hour. All now stay stable, and sound as before at every other setting. And should any
  effect ever run away like that, the pedal now silences it and starts the preset again by itself.
- Fixed: changing presets while a delay or reverb rang on (`Trails`) could show `Too much for the processor` and turn
  off every block of the new preset, even with both presets well within the processor (two at 60 % could do it).
  A tail that does not fit beside the new preset is now only cut, and the new preset plays on (issue #35).
- Changing between heavy presets no longer clicks because both play at once: the pedal measures the new preset before it
  plays and first fades out what does not fit beside it, the old amp or, if need be, its delay and reverb tail too.
- Fixed: the actions for every preset could fail to be stored when the table was full (48 MIDI actions and six
  card names of 8 characters).
- Fixed: an `Only while held` action on a scene footswitch did nothing in Scenes mode. Stepping on the footswitch
  recalls its scene, which put the block or parameter back as the scene had it; worse, the action's value was
  written into the scene that had been playing and the preset counted as modified. What an `Only while held` action
  holds now stays while the footswitch is down, whatever scene is recalled meanwhile (by that footswitch, another
  one or MIDI); lifting the foot puts the block, or a knob that changes with the scenes, back as the scene playing
  has it. It is never written into a scene or makes the preset modified.
- A cable from MIDI OUT back to MIDI IN no longer freezes the pedal. Every message received is passed on to the
  outputs (MIDI thru), so with such a cable a message went round for ever, acting again on each trip, and each
  MIDI out link it reached added one more. The pedal now notices the loop (it sends a short SysEx of its own on the
  TRS output when a message it just sent comes in, and sees it come back) and, while the cable is there, passes on
  nothing it receives on TRS: a message sent by a MIDI out link comes back and plays the pedal's own MIDI links
  once, which is what the cable is for. Links that answer each other round the cable end after 8 trips. Without
  such a cable the thru is as before. Also, a MIDI clock received is no longer passed on to an output the pedal
  sends its own clock on.
- The tuner reads a bass: one note from 25 Hz up, below a five-string's low B (it stopped at 52 Hz, so a bass's low E
  showed nothing). Only the notes under 52 Hz take a little longer to show, about 75 to 90 ms instead of 50; every other
  note reads as before, and the six-string view works as before (to tune a bass, turn it off: a bass string's
  harmonics can bring it up). See [docs/tuner_low.md](docs/tuner_low.md).
- Volumes for every jack: Settings › `Input and output` › `Volumes` (tap the group again) shows every jack's level
  in one place. `Input` and `Aux in` are the `Input level` and `Aux in level` settings themselves; the FX return,
  Out L, Out R and FX send get a volume of their own, 0 to 100 (100 is the jack as it comes, 50 is −12 dB). They
  work with the plain I/O, where the FX loop jacks are the FX Loop block's, and with the expanded I/O,
  where rows of the chain start or end at the FX return, the FX send or the aux in; the screen says which, and tags
  the jack a row uses. The bar at the top chooses what the **MASTER** knob turns: `L = R` (as the pedal comes, Out L
  and Out R both at the knob's level), `L + R` (each output also at its volume, the knob keeping the ratio between
  them), or `L`, `R` or `Send` alone, the other outputs then following only their volume on the screen. Changing it moves no output: an output leaving the knob keeps its level as its volume, and the knob waits
  (`MASTER held at 65`, `Turn MASTER to 65 to take over.`) until it is turned to the level of the output it takes, also after the pedal
  is switched off and on. Also in waveod Studio, Global › `Volumes`, where an output MASTER alone sets shows the
  knob's level, grey (`MASTER sets it`); a pedal on an older waveod has no such section. See [docs/io_volume.md](docs/io_volume.md).
- Ten output EQ profiles, and the outputs the EQ is on. Each profile is a whole EQ with a name (for the PA, the
  headphones, a room); the chip at the top left of the EQ screen, or **SAVE**, opens them: play one, `Rename` it
  or `Copy to...` another. The profiles are global, not per preset. The footswitch and MIDI functions
  `EQ profile 1` to `EQ profile 10`, `EQ profile +` and `EQ profile −` switch from the floor. `Outputs` puts the EQ
  on `L`, `R` and/or `Send` (`L + R` as before); EQ on the send is only recommended when it is used as an output,
  and the screen says so. Every change of the EQ now glides instead of jumping, so a profile can be switched while
  playing; held still on `L + R` the EQ is the original's, bit for bit. Also in waveod Studio, Global ›
  `Output EQ`; the Studio offers the EQ profile functions only to a pedal that has them. See
  [docs/eq_profiles.md](docs/eq_profiles.md).
- Pro EQ, a new effect in EQ: the global EQ as a block you can put anywhere in the chain. The same low cut, low
  shelf, four bands, high shelf, high cut and level, with the same filters. A block has 15 knobs, so the Q is fixed
  at 0.71 (the global EQ's default); the cuts read `Off` at their far end and a band at 0 dB is left out. It comes
  with the firmware.
- waveod Studio: a new version of the app could open with the previous one's page, kept in the window's cache,
  and miss its new screens. The cache is now emptied whenever the page changes.
- The **ADSR** has a new mode, **Pick**: like One shot, but every note you pick on the guitar over `Pick level`
  (-40 dB) plays its shape, whatever the note does after (an "auto whammy" that always lands in the same place);
  footswitch and MIDI triggers still play it too. In waveod Studio too. Older builds read an ADSR in Pick mode as
  While held, so the Studio does not offer Pick to them.
- waveod Studio: the pedal's presets as a list beside the chain, bank by bank, so another preset is one click away
  while you edit. The button at the left of the preset bar shows and hides it (hidden at first). A click loads the
  preset, asking first about unsaved edits, and the list follows the pedal when a footswitch changes the preset.
- waveod Studio: a knob's value can be typed. Double-click the value, type the number (`2.5k` for thousands, with a
  comma or a point) and press Enter; out of range, it goes to the nearest end, and Escape leaves it as it was.
  A double click on the dial itself still resets it.
- waveod Studio imports the original firmware's presets: **Import…** also takes the `.prst` files the original
  editor exports. Before anything is written it lists each block of the preset and what plays there on this pedal:
  the same effect, the menu's first effect with its default values when the pedal has no such effect, or nothing;
  the blocks that play a Clone capture or a user IR are marked, since they play what this pedal holds in that slot.
  Name, style, volume, BPM, the chain, every knob, the quick knobs, EXP, CTRL and the footswitch functions come
  across; the chain is in series, as on the original. A file that is not such a preset, or a damaged one, is
  refused with a message. See [docs/native_presets.md](docs/native_presets.md).
- Everything the new screens set can be reached without the touchscreen: hold the MENU knob on a settings group to
  open its screen (Tuner, and `Input and output` for the volumes; a push still shows its next settings); on
  `Volumes` the MENU knob also stops on what MASTER turns (push it, or turn knob 1, to change it); on the output EQ
  it stops on the profile chip after Level (push it for the profiles).
- The start-up animation can be turned off: `Settings` › `Display` › `Start-up animation` (the group's third page; in
  waveod Studio, `Settings` › `Display`). On `Off` the pedal starts on the home screen at once, with the
  footswitches and the other controls working from the first moment, about 3 seconds sooner. The sound was there
  from the start already and still is. It takes effect the next time the pedal is switched on.

## Unreleased

- A footswitch whose own action in a preset changes preset (a preset or bank function) could jump twice: the preset
  it landed on ran its own action for the same footswitch in the same press. It jumps once now, also when the
  function is set to `Right away` and when a MIDI control change does it. An action of every preset is as before:
  what comes after the preset function on the same footswitch (a scene, for example) still runs, on the preset just
  loaded.
- The tuner's view is one setting, `NEEDLE`, `STROBE` or `POLY` (Settings › Tuner › Display): `POLY` shows the
  six strings together, the other two read one note. Tapping the scale steps through the three, and the screen
  obeys; it no longer switches by itself. waveod Studio has it in Global › Tuner as Display.
- waveod Studio browses [TONE3000](https://www.tone3000.com): on the NAM and IRs screens, Browse TONE3000 opens
  its catalog in a window of the Studio, showing only what the slot takes (NAM A2 captures, which run on the
  pedal's NAM engine, or IRs). Sign in there once, pick a tone, and the Studio lists its models with the creator,
  gear and license; the one you click is downloaded and opens the usual sheet, which still asks before writing the
  slot. Only what you pick is downloaded. Powered by TONE3000; see docs/tone3000.md.
- Auto Swell (DYN › Swell), a new built-in effect: every note fades in from silence, like a volume pedal swept by
  itself. It listens to the clean guitar at the input, so it works after a distorted amp too. ATTACK sets the
  swell's length (or a division of the tempo with SYNC), CURVE its shape, DEPTH where it starts and SENSITIVITY
  what counts as a new note. With TRIGGER on Every Note, a new pick over a ringing note swells again; After Silence
  swells only a note that starts out of silence. Put it before the delays and reverbs. While it is on, the sound
  comes 6 ms later: that look-ahead lets it fade the ringing note out before the new pick arrives, so a new note
  never clicks. Bypassed, there is no delay.
- waveod Studio looks for new versions: when it opens, it asks GitHub for the latest release and, when the pedal's
  firmware or the Studio itself is older, shows what changed (in Portuguese too) with a button for each. Update the
  pedal downloads the firmware, checks it against the release's `SHA256SUMS.txt` and opens the usual firmware sheet,
  which still asks before writing; Download the Studio gets the new zip in your browser. A notice in the top bar
  stays while something is older; Skip this version stops the sheet from opening by itself for that version. The
  check is on by default and turns off in the Pedal tab, which also has Check now. Only GitHub's public release
  information is asked for: nothing about you or your pedal is sent. A firmware built between releases is not
  compared.
- In SCENES mode, BANK − and BANK + now change banks like in the other modes: with GLOBAL › PRESETS › BANK
  SELECT on WAIT (the factory setting) they open the BANK screen, on INSTANT they load the next bank at once. They
  used to step to the previous or next preset. The SCENES screen's two top cards show what the keys do. A global
  controls table saved earlier changes too, unless you had set those keys to something else.
- Overclock: GLOBAL › SYSTEM › CPU CLOCK runs the processor at 696 or 720 MHz, or at an experimental 792 or 816
  MHz, instead of the original 600 MHz (the factory setting). The effects get room in proportion: 20 % more at
  720 MHz, 36 % more at 816, so a preset that overloads at 600 MHz can play. The faster clocks need a higher core
  voltage, and the chip runs hotter and may not last as long, so turning it on from 600 MHz shows a warning and
  asks you to type TURBO; moving between the faster clocks, or back to 600 MHz, is immediate. The CPU/RAM/FLASH
  row below it shows the clocks the pedal measures. The pedal goes back to 600 MHz by itself after a crash with the
  overclock on, and when you hold EXIT at power-up.
- CPU temperature protection: when the processor stays at 85 °C or above for 3 seconds with the overclock on, the
  pedal goes back to 600 MHz and says so (CPU TOO HOT); turn the overclock on again once it has cooled down. At 95
  °C the chip's own protection restarts the pedal, whatever the clock; the next start-up tells you the CPU
  overheated and comes up at 600 MHz.
- Changing CPU CLOCK no longer risks a restart when the preset is near its limit: the overload guard follows the
  new clock at once.
- MIDI clock out (GLOBAL › MIDI › SEND CLOCK) works: its timer counted a clock input that does not run on this
  pedal, so no clock was sent. It now counts the same 24 MHz clock the rest of the firmware uses, which the
  overclock does not change. Checked over USB at 211 BPM with the CPU at 816 MHz (211.02 BPM measured on the
  computer); the TRS output uses the same timer but was not checked with MIDI gear.
- Fixed: after a DSP OVERLOAD, the footswitch of the scene that was playing (usually A, scene 1) recalled that
  scene with every block off, while the other scenes still brought the sound back. The overload now switches the
  blocks off without changing the scenes: any scene's footswitch, the active one's too, turns its blocks on again.
  The warning also lights a screen that SCREEN TIMEOUT had put out.
- Fixed: an ADSR trigger learned on a footswitch (MODULATORS › + TRIGGER) took the place of what the key did from
  the global controls: in SCENES mode, a key with a trigger stopped recalling its scene. The trigger now joins
  those links. In a preset saved with such a trigger, add the scene back on the key's CONTROLS screen.
- An ALTERNATE footswitch no longer switches to a function that has no links. It used to go to the empty function
  after two seconds and do nothing until held again; now holding it is a normal press.
- Fixed: a footswitch colour set for SCENES mode alone was not saved with the preset.
- The pedal and waveod Studio take upstream's redesign: the rounded style (cards, the dock along the bottom), the
  fonts named by their sizes, the colour themes and the PC simulator. The fork's work stays on top of it: INITIAL
  PAGE, the tuner's three views and the editor's settings messages.

## v0.5.29

- Android app: the level meter and the reamp now ask for the microphone permission, which Android 6.0 and later
  grant only at run time. The manifest did not declare `RECORD_AUDIO` at all, so the pedal's USB recording could
  never open on any Android version; lint caught it. The leveling screen now shows the app's language for the
  backend messages it knows.
- Android app: still `minSdk 23` and `arm64-v8a`.

## v0.5.28

The Android app installs on Android 6.0 (API 23), four platform versions older than the previous release.

- Android app: `minSdk` drops from 30 (Android 11) to 23 (Android 6.0), the floor of the USB MIDI API the app
  uses. The four places that needed a newer platform now have older-API equivalents: the system locales
  (`Configuration.locales`, API 24), the backup's timestamp (`java.time`, API 26), the demo recorder's
  `java.util.Base64` (API 26) and a `putIfAbsent` (API 24), plus the theme attributes that need API 27, which
  moved to `values-v27`. Tested installing and opening on Android 6.0 and on Android 11.
- Android app: still `arm64-v8a` only, so a phone that is 32-bit (a few 2015-2016 models) cannot install it.

## v0.5.27

The Android APK is half the size: the release carries the phone's ABI alone.

- Android app: the release APK carries `arm64-v8a` alone (86 MB instead of 159 MB). The `x86_64` copy of the
  embedded clang/LLVM only served the emulator and doubled both the download and the space an install needs, which
  is what an older phone with little free storage runs out of. The emulator's build is
  `./gradlew :app:assembleRelease -PwaveodAbis=x86_64`.

## v0.5.26

The Android app's APK is signed with one key from release to release, so the app updates itself again.

- Android app: every release used to be signed with a key of its own, so the installer answered "the package
  conflicts with an existing package by the same name" when the app tried to update itself. The release APK now
  carries the stable key kept in the repository's secrets (`ANDROID_KEYSTORE_*`), and the app compares the
  downloaded APK's certificate with its own before opening the installer, saying to uninstall once when the phone
  still has an older, differently signed build.
- Android app: the release APK is a `release` build (not debuggable) signed with that key.

## v0.5.25

The Android app's APK installs on Android 11, and its floor is documented as API 30.

- Android app: the APK installs on Android 11 (API 30), the floor was Android 13 (API 33) and the older phones
  answered "There was a problem parsing the package" (the same APK runs on Android 13 and newer).

## v0.5.24

- Android app: a phone stays in portrait; tablets still rotate.

## v0.5.23

- The pedal's `EXIT` (with nothing to go back to) and a held `EXIT` now return to the page chosen in
  GLOBAL › DISPLAY › INITIAL PAGE.
- Android app: on a narrow phone the routing bar gets a row of its own, with the fourth chip (`ROW 3`) visible; a
  phone in landscape uses the side-by-side layout and the chain grid shrinks to show both rows instead of clipping
  the second.

## v0.5.22

- GLOBAL › DISPLAY › INITIAL PAGE: sets the footswitch mode the pedal boots on (`LAST USED`, `PRESET`, `STOMP` or
  `SCENES`); `LAST USED`, the factory setting, keeps booting on the last mode used.
- Android app: the waveod logo is now the app icon (adaptive, with a monochrome layer for themed icons) and a
  splash screen shows the full logo on black before the interface.

## v0.5.21

- Android app: the chain grid draws the third row (`ROW 3`), 18 cells with the Studio's closer rows.
- Each row's ends can be tapped to choose where it starts (IN, RTN, AUX) and where it ends (OUT, SEND, merge): in
  Dual L/R two chains can take two different inputs, and the third row gives a third chain of its own.
- Dragging a block drops it into the gap under the finger (the pedal's `EDIT_INSERT`); the other blocks open the
  space and slide into place with a short animation, instead of swapping with the block in front.
- The app's Studio is the 0.5.20 one (the fork's top bar, tuner and smaller parameter cells) with its i18n tables
  and the `meters` / TONE3000 backend calls complete.

## v0.5.20

- The pedal's interface is back to the fork's design: the top bar with a vertical level meter at each end and the
  preset's tempo / volume / MASTER, the tuner's NEEDLE / STROBE / POLY view (the poly columns no longer blink on a
  quiet string) and the smaller parameter cells (the value over a pill bar, the block tag and the name under it).
- Auto Swell (DYN › Swell), a new built-in effect: every note fades in from silence, like a volume pedal swept by
  itself. It listens to the clean guitar at the input, so it works after a distorted amp too. ATTACK sets the
  swell's length (or a division of the tempo with SYNC), CURVE its shape, DEPTH where it starts and SENSITIVITY
  what counts as a new note. With TRIGGER on Every Note, a new pick over a ringing note swells again; After Silence
  swells only a note that starts out of silence. Put it before the delays and reverbs. While it is on, the sound
  comes 6 ms later: that look-ahead lets it fade the ringing note out before the new pick arrives, so a new note
  never clicks. Bypassed, there is no delay.
- waveod Studio looks for new versions: when it opens, it asks GitHub for the latest release and, when the pedal's
  firmware or the Studio itself is older, shows what changed (in Portuguese too) with a button for each. Update the
  pedal downloads the firmware, checks it against the release's `SHA256SUMS.txt` and opens the usual firmware sheet,
  which still asks before writing; Download the Studio gets the new zip in your browser. A notice in the top bar
  stays while something is older; Skip this version stops the sheet from opening by itself for that version. The
  check is on by default and turns off in the Pedal tab, which also has Check now. Only GitHub's public release
  information is asked for: nothing about you or your pedal is sent. A firmware built between releases is not
  compared.
- In SCENES mode, BANK − and BANK + now change banks like in the other modes: with GLOBAL › PRESETS › BANK
  SELECT on WAIT (the factory setting) they open the BANK screen, on INSTANT they load the next bank at once. They
  used to step to the previous or next preset. The SCENES screen's two top cards show what the keys do. A global
  controls table saved earlier changes too, unless you had set those keys to something else.
- Overclock: GLOBAL › SYSTEM › CPU CLOCK runs the processor at 696 or 720 MHz, or at an experimental 792 or 816
  MHz, instead of the original 600 MHz (the factory setting). The effects get room in proportion: 20 % more at
  720 MHz, 36 % more at 816, so a preset that overloads at 600 MHz can play. The faster clocks need a higher core
  voltage, and the chip runs hotter and may not last as long, so turning it on from 600 MHz shows a warning and
  asks you to type TURBO; moving between the faster clocks, or back to 600 MHz, is immediate. The CPU/RAM/FLASH
  row below it shows the clocks the pedal measures. The pedal goes back to 600 MHz by itself after a crash with the
  overclock on, and when you hold EXIT at power-up.
- CPU temperature protection: when the processor stays at 85 °C or above for 3 seconds with the overclock on, the
  pedal goes back to 600 MHz and says so (CPU TOO HOT); turn the overclock on again once it has cooled down. At 95
  °C the chip's own protection restarts the pedal, whatever the clock; the next start-up tells you the CPU
  overheated and comes up at 600 MHz.
- Changing CPU CLOCK no longer risks a restart when the preset is near its limit: the overload guard follows the
  new clock at once.
- MIDI clock out (GLOBAL › MIDI › SEND CLOCK) works: its timer counted a clock input that does not run on this
  pedal, so no clock was sent. It now counts the same 24 MHz clock the rest of the firmware uses, which the
  overclock does not change. Checked over USB at 211 BPM with the CPU at 816 MHz (211.02 BPM measured on the
  computer); the TRS output uses the same timer but was not checked with MIDI gear.

## v0.5.9

- **Android app**: the chain grid is responsive: 4 columns of ~64-69 dp on the tablet (6 at 47 dp before),
  wrapping in rows, with the preset's name, the block names and the wires in their own side gutters (rounded
  corners, never over a name). Série is one flow; Paralelo/Dual show the top lane and the second lane with the
  split/merge diamonds and the OUT. The size follows the available height too, so the last row no longer hides
  under the preset panel. Grid geometry lives in a tested `ChainFlow`.

## v0.5.8

- **Android app**: CONTROLES left the tab bar and now opens from the preset (the grid's ⋮, each preset's ⋮)
  and the global table from Presets/Global, as in the Studio. The preset bar uses up to three rows on narrow
  screens, so the preset name is readable again; every screen header stacks its actions when they do not fit.
  The empty grid now holds a preset panel with volume, tempo/tap and the controls entry. The modulators sheet
  opens expanded, keeps "Aplicar ao preset" reachable and cancels on dismiss; "Nova ligação" became a proper
  form with pickers.

## v0.5.7

- **Android app**: the CONTROLES screen also edits the **global table**, the **modulators** of a preset (LFO,
  envelope, sequence, ADSR) and a grouped **mic A/B** editor. The firmware v0.5.6 was written to the pedal from the
  PC (26,136 packets, 99 s), the 204 presets restored, and the pedal reports **v0.5.6, protocol 19**.

## v0.5.6

- **Android app, the last Studio details in the chain**: CAMINHO A/B labels over the split rows; the preset list with
  search in the bar; dragging a block onto a gap inserts it there; and GLOBAL shows the CPU temperature (now,
  highest and lowest). The app's own language is still Portuguese only (the pedal's language is in GLOBAL).

## v0.5.5

- **Android app: the missing Studio pieces**: the CONTROLES screen (links per mode, read the block/parameter/scene
  links, edit the functions, add and remove links, write the table to the pedal); a global **EQ graph**; the IR
  **frequency response**; the drum pattern **roll**; the performance **history**; preset **search** and
  **duplicate**; **named options** and switches for effect parameters; the **split/merge diamonds** with the
  inline ROUTING panel; the **save sheet** with name and destination.

## v0.5.4

- **The chain drawn as waveod Studio**: the blocks are square, coloured tiles with the pedal's own line icons and
  names under them; the empty cells are a dashed "+"; IN and OUT close the wire, and the signal flow is the real
  one — series runs row 1, U-turns under it, comes back on the left and runs row 2, out at its end; parallel
  splits and merges on the wire; dual L/R has the two outputs. The menu colours now match `src/ui/theme.c` (EQ
  green, reverb teal, volume olive), which were off by one.

## v0.5.3

- **Android interface reorganized**: the nine screens are always visible as tabs (as in waveod Studio) instead of
  hidden in a drawer; every screen opens with the same header (title, subtitle, actions on the right), section
  titles separate the groups, and the status bar carries only the connection — Reamp and Level live in the Pedal
  screen. One chip, one card, one button style.

## v0.5.2

- **wvlib in the Android app**: the Effects tab now has the same two sources as waveod Studio — the pedal's own
  library and the community's (`wvlib`): search, menu filters, the module's descriptor before installing, and
  **Install** / **Install and try** (the second puts the block in the edited chain).

## v0.5.1

- **Android app: the 0.5.0 settings and chain controls that were missing**: GLOBAL now shows BANK SELECT
  (WAIT / INSTANT) and SCREEN TIMEOUT; the chain bar has the volume and the preset's tempo with TAP TEMPO;
  the scenes have rename, copy one over another and "back to what was saved".

## v0.5.0

- **Native Android app (this fork)**: the nine screens (chain, presets, effects, NAM/Clone, IRs, drums,
  global, performance, pedal) and the Studio's tools (favorites, packs, backups, re-amp, levelling, bench,
  firmware update and the app updater) in Jetpack Compose, over USB MIDI, with no WebView; the release
  attaches `waveod-studio-android-<version>.apk`.
- **wvlib in waveod Studio**: the community effect library in the Effects tab, with install, test and the
  offline catalogue.
- **MOD tooling (this fork)**: `tools/elfgen` (the C and FAUST/Guitarix effect sources), `tools/fwemu` and
  `tools/run_linux.py` for building and running on Linux.

## v0.4.1

Three fixes: noise on heavy presets, the screen going off while an expression pedal moves, and waveod Studio not
opening on Windows from a downloaded zip.

- A loud noise on heavy presets: from about 74 % on the DSP meter, the output read each block while it was still
  being written, so it mixed each new block with the one before it. The output now reads each block 1.29 ms after
  the input's, room for the 1.25 ms the overload guard allows, and the noise is gone. The latency goes from
  3.36 ms to 3.47 ms (OUT L into INPUT, measured on the pedal); GLOBAL › LATENCY and the docs give the new
  numbers.
- Screen timeout: with SCREEN TIMEOUT on, moving an expression pedal (or MASTER) turned the screen off and on
  again with every move. A move now keeps the screen on, as it should.
- waveod Studio on Windows: extracted from the downloaded zip with Windows' own extractor, it did not open (every
  file carries the download's mark, and Windows then refuses to load the DLLs the window needs). The Studio now
  clears that mark from its own DLLs before it starts; if Windows still refuses them, a message explains how to
  unblock the zip (Properties › Unblock) instead of an error report.

## v0.4.0

A BANK screen like the original firmware's, lanes (experimental), the screen timeout back, external footswitches as
controls, copy and paste of blocks and the preset's BPM and volume in waveod Studio, and a lighter Pitch Pedal.

- waveod Studio edits the preset's BPM and volume: the `BPM` and `VOL` fields in the preset bar take a drag, the
  mouse wheel, the arrow keys or a typed value, and show at every window width (before, they were read only and
  hidden in narrower windows). While the global tempo is on, `BPM` is marked GLOBAL and edits the preset's own
  tempo, as the pedal's BPM knob does; the pedal now reports that tempo and the global one to the Studio.
- Screen timeout is back: GLOBAL › DISPLAY › SCREEN TIMEOUT turns the screen off after 1, 5, 10, 30 or 60 minutes
  without a control touched (NEVER, the factory setting, keeps it on), to spare the display. The next control
  lights it again; a footswitch also does its job, while the knob turn, button or touch that wakes the screen
  changes nothing. MASTER and the expression pedals wake it too. The setting is the original firmware's own
  (Display Time, in seconds), so both firmwares agree. Also in waveod Studio's Global tab.
- GLOBAL › DISPLAY › BRIGHTNESS was upside down: 100 % was the dimmest and 10 % the brightest. The backlight now
  follows the setting the right way round.
- Footswitch colours in scene mode: COLOR on the controls screen (and in waveod Studio) set with SCENES mode shown
  is now a colour of its own for that mode. The active scene's footswitch light and its card on the SCENES tab take
  it (AUTOMATIC is cyan, as before); before, the setting was taken but did nothing there, and it changed the stomp
  mode colour instead. Older presets keep cyan.
- External footswitches as controls: EXT. FS 1 and EXT. FS 2 (the EXP 2 jack set to 1 or 2 FOOTSWITCHES) are keys
  of the control table now, like A-D: links to blocks, parameters, scenes, functions or MIDI, with PRESS, HOLD and
  WHILE HELD, the same in every footswitch mode, learned by stepping on them. They are in the FOOTSWITCHES group on
  the pedal and in waveod Studio. One without links still runs the function GLOBAL gives it.
- Footswitch pairs held down: a pair (A + B, B + C, C + D, BANK - + BANK +) held longer than a long press did
  nothing; now its press runs when it is let go, however long it was held, and its HOLD links (they could be set
  but never ran) run once it is held. Its WHILE HELD links work too.
- BANK screen (bank select WAIT, like the original firmware's): BANK - / + no longer load a preset at once; they
  open a screen with the next (or previous) bank, laid out like the footswitches, while the preset playing goes on.
  BANK - / + step through the banks (held: they keep stepping), A-D load that preset and close it, EXIT leaves
  everything as it was. All six footswitch lights blink cyan while it is open. GLOBAL › PRESETS › BANK SELECT
  chooses WAIT (the factory setting) or INSTANT (the old behaviour); the setting is the original firmware's own
  (Bank Sel Mode), so pedals that never changed it start on WAIT. The BANKS footswitch function and MIDI CC 26-28
  open the same screen; CC 22 / 23 still change bank at once. Also in waveod Studio's Global tab. See
  docs/manual/02-playing-live.md.
- Lanes (experimental): each row of the chain can have a source and a destination of its own, and there is a
  third row. A row starts at the guitar input, the FX return or the AUX IN and ends in the L / R outputs
  (level, pan) or the FX send (level); the third row is taken from row 1 or 2 at a split and mixed back in at a
  merge, or has jacks of its own. So a chain can go around an amp (four cables), give the AUX IN effects of
  its own, or feed the send apart from the outputs. On the pedal: marks at the rows' ends and a ROW 3 chip on
  the CHAIN screen; in waveod Studio the same on the Grid (editor protocol 18). The plain modes and every
  stored preset are unchanged. See docs/manual/04-chain.md and docs/architecture.md.
- Latency test: a fifth route, `OUTPUT L » AUX IN`, measures the pedal with a cable from output L to the AUX IN
  jack (either side of the jack, whatever the AUX IN level). Also in waveod Studio's Latency card and as
  `latency AUX` on the command line (editor protocol 18). See docs/latency.md.
- User manual in Brazilian Portuguese ([docs/manual/pt-br](docs/manual/pt-br/README.md)); the website's
  Portuguese pages link to it.
- Pitch Pedal and Scale Harmony: lighter and cleaner going up. The search for where to jump works on integer
  windows, stops at the first clear period and runs part of itself a block ahead, so the largest blocks on the
  pedal at +12 st went from 116k to 77k cycles (99 % of them under 44k, where it was 115k) and the median from
  33k to 22k (with the pedal moving, from 120k to 89k); Scale Harmony with two voices from 262k to 156k at most.
  A jump now lands on a fraction of a sample, which takes the noise between a note's partials about 20 dB
  further down on test tones. See docs/pitch_pedal.md.
- waveod Studio copies and pastes blocks: Ctrl+C / Ctrl+V on the Grid, or a right click on a block or an empty
  place (the menu also turns the block on or off, saves it as a favorite or removes it). The paste goes over the
  selected block, into the selected empty place or into the first empty one, with the model and every setting of
  the copied block; the copy stays while you change presets, so a block goes from one preset to another (copy,
  load the other preset, paste, save). The pedal applies it the way it applies a favorite, without storing one:
  the settings are the preset's even while scenes are in play (editor protocol 19).
- waveod Studio duplicates a preset: Duplicate in the preset's details copies it into the next empty place. For
  the active preset with unsaved edits it asks whether to save them first or duplicate the stored version.
- waveod Studio tells when the pedal is in update mode (the bootloader, after a failed update or the footswitch
  combination at power-on) instead of "the pedal did not answer", and offers to write the firmware there. A
  packet the bootloader refuses while writing is sent again on the next tick instead of at once.
- waveod Studio in German: exporting or importing favorites opens the file dialog again (its filter was refused).
- Watchdog: the hardware timeout is planned from the clock the pedal measures, and is left off when that clock
  could not give a safe one; GLOBAL › SYSTEM › DIAGNOSTICS then shows the clock it measured.
- Tuner: the green in-tune light no longer blinks while the reading jitters around 3 cents. It turns green under
  3 cents and stays green until 6 cents off, in the one-note and the strummed views.
- Tuner: the six-string view no longer flips back to the one-note view while a strum rings out. It now trusts the
  four lower strings; a single string's harmonics on the B and the high E no longer pass for a strum.

## v0.3.0

An ADSR modulator played by footswitches and MIDI, preset volume levelling in waveod Studio, fwports as an app of its
own, a user manual and a website.

- ADSR modulator: a fourth modulator type (MOD 1-4) that rests at 0 until a key triggers it, then rises (attack),
  falls to the sustain (decay), stays there while the key is held and goes back to 0 (release). Times 0 to 10 s, a
  curve per stage, sustain 0-100 %, retrigger from 0 or from where it is. Modes: HOLD (a footswitch held down or a
  MIDI CC from 64 up opens the gate), LATCH (one press opens it, the next closes it) and ONE SHOT (a press plays
  it through, with a hold time at the sustain). A footswitch that triggers an ADSR has no long press, so the
  gate opens the moment it is stepped on. See docs/modulators.md.
- MODULATORS on the pedal: the ADSR's settings, a TRIGGER row for each key that plays it, and + TRIGGER, which
  learns the next footswitch, toe switch or MIDI CC; tap the drawing to play the ADSR. WHERE TO has a Modulator
  destination (MOD 1-4) for any footswitch, toe switch or MIDI CC.
- waveod Studio: the ADSR drawn as the pedal plays it (drag its points and curve handles), its knobs, a
  "Triggered by" list on the modulator, and the Modulator destination in the controls editor.
- waveod Studio: **Level volumes** (Presets). The presets picked play the Reamp loop one at a time while the
  Studio measures their loudness at the pedal's output (ITU-R BS.1770, LUFS, after the preset volume and before
  the global EQ and MASTER). It then proposes the VOLUME that brings each one to a common target: by default the
  median, lowered so the quietest preset can reach it, or a LUFS value or a reference preset of your own. Presets
  that would need more than 100, and silent ones, are flagged rather than forced. Only the ticked rows are written,
  and Undo the last levelling puts the old volumes back. See docs/preset_level.md.
- The Reamp panel shows the preset's loudness (short-term LUFS) and peak while it plays.
- fwports (experimental) as an app of its own, no Python needed, in each release
  (`fwports-vX.Y.Z-windows.zip`, `fwports-vX.Y.Z-macos.zip`): it turns the effects of your own GP-200 (V1.8.2) or
  Matribox II / QME-100 (V1.3.0) update file into modules for the pedal, each checked bit for bit against its
  original, to install from waveod Studio's Effects tab. See docs/fwports.md.
- The docs name every screen, button and message by its English label.
- A user manual (docs/manual): how to play and edit on the pedal, screen by screen, in plain English, with a
  picture of each screen and a table of what every control does there.
- A website in English and Portuguese (`site/`, built by `tools/site.py`, published on GitHub Pages by
  `.github/workflows/pages.yml`): what waveod does, the latest version's files, how to install it and go back, and
  every version's changes. The changelog has a Portuguese translation (`CHANGELOG.pt-BR.md`), and each version
  opens with a one-line summary.
- A release carries the update file, waveod Studio and fwports for Windows and macOS and the checksums: no more
  `waveod-vX.Y.Z-stock.bin` (the application over the stock effect library) or `waveod-vX.Y.Z.elf`.
- Fixed: a preset with a block whose effect module was uninstalled (shown as MISSING) refused every edit with
  "Not enough memory for this effect", removing blocks included, and told "Not enough memory for the whole chain"
  each time it loaded. A missing block now just passes the signal, and only a block that an edit itself fails
  to load rolls that edit back; a block that failed before (a module that does not load) no longer blocks the
  rest of the preset.
- Fixed: holding MENU did not do its job where pressing it opens another screen. On CHAIN it opened the block
  instead of removing it; on a `GLOBAL ·` row of a key's links it copied the global links into the preset instead
  of blocking them. On those screens (CHAIN, a key's links, MODULATORS, a parameter's FROM WHERE, WHERE TO) MENU
  now acts when let go, and a hold does the hold's job.
- Fixed: a vertical swipe on the preset name of the home screen (bank up / down) did nothing.
- Fixed: the footswitch that closes the tuner also did its own job when let go (in PRESET mode it loaded its
  preset). A footswitch pressed on a screen that uses the footswitches itself (tuner, looper, save, presets
  list) no longer acts when it is let go or held on the screen below.
- Fixed: on the looper, C + D with C a moment first also undid the last overdub. C now undoes when let go.
- Fixed: GLOBAL on the latency test opened a second GLOBAL screen instead of going back.
- Fixed: a hairline across the MIDI and KNOBS bars of CONTROLS, the third line of the EXP 1 card cut off,
  HEEL / TOE cut off on the pedal calibration, and the erased loop's waveform staying on the looper.

## v0.2.2

Preset packs, a looper with tempo sync, half speed and reverse, favorite blocks, drag to insert on the chain, a
new polyphonic pitch engine with five blocks, a tuner that reads all six strings, and a second virtual mic.

- waveod Studio: **preset packs** (`.wvpack`). Export saves a preset together with the NAM / Clone captures,
  user IRs (MIC B's included) and effect modules it uses; Import shows where each one goes on this pedal (where
  the same capture or IR already is, else a free slot, else the slot you pick) and changes the preset to match.
  Nothing is replaced unless you pick its slot, and a module is installed only when you tick it. Also on the
  command line (`pack-export`, `pack-import`). See docs/preset_pack.md.
- Looper: tempo sync, half speed and reverse. With SYNC (hold D) a loop closes on the nearest whole number of beats,
  to the sample, and stays with the drum machine for good; with the drums playing, recording and playing start on
  their beat, and a press a little late still counts from it. BANK - plays the loop backwards, BANK + at half speed
  (an octave down), overdubs included; on a synced loop they switch on its next beat. Touch chips and MIDI CC 75-77
  too.
- CHAIN: a block dragged into the gap between two slots is inserted there, the blocks after it moving one slot on
  in its lane (series, parallel and dual L/R alike; the grid shows the result before you let go). Dropping on a
  block still swaps the two. waveod Studio's grid does the same.
- Favorites: save a block by name (★ on EDIT) and put it into any preset from ★ FAVORITES, the first category of
  the models screen; rename, update, delete, and mark one as its model's default, so that choosing that model
  starts from your values. Up to 128, ready for blocks of up to 32 knobs. waveod Studio lists them in its browser
  (★), saves a block with its star, drops a favorite onto the grid, and exports / imports them as .wvfav files to
  share.
- Pitch Pedal (FX): a pitch shifter for an expression pedal, from Heel to Toe anywhere between two octaves down and
  two up, with Rise / Fall, Mix and Level. It follows single notes and power chords with one clean voice.
- Poly Shift (FX): the same pedal for chords, on a new engine (short FFT frames at five resolutions, each partial
  moved as a whole), with a Response for the low notes' delay against how well close low notes are told apart.
- Poly Octave (FX): two octaves down and two up, each with its own level, chords included.
- Poly Harmony (FX): two voices at fixed intervals (up to two octaves either way, fine, level, pan) that follow
  chords, in stereo, with an optional formant correction.
- Scale Harmony (FX): two voices in a key and scale (nine scales, up to an octave either way in scale steps) for
  single-note lines.
- Poly Organ (FX): a nine-drawbar organ played by the guitar, chords included, with Tone, Attack, Release and a
  Sustain that holds the notes up. Drawbars pushed in cost no CPU.
- Poly Synth (FX): a polyphonic synth played by the guitar. It finds the notes played and gives each its own
  voice, up to six: four waves (Saw, Square, Pulse, Soft), a detuned second oscillator, a sub, and a resonant
  filter with its own envelope struck by each pick. A Gate keeps fingers sliding and the pick touching the strings
  from starting notes.
- Tuner: strum the open strings and it shows all six at once, each with its cents; pluck one and the note comes back
  with its needle or strobe.
- fwports (experimental, `fwports/`, docs/fwports.md): a separate tool that reads your own copy of a GP-200
  (V1.8.2) or Matribox II / QME-100 (V1.3.0) update file and converts the 48 effects the QME-200 lacks into waveod
  blocks, each checked bit for bit against its original, to install from the Studio's Effects tab. Nothing of those
  firmwares is in the repository.
- The virtual mic's moves sound as large as on real captures: the curves are finer (1/6 octave, the break at 1.1 kHz
  towards the cone's edge and the dip of a far mic where they are) and taken from the mics on axis, and part of the
  IR's own fine detail goes as the mic leaves the place it was captured at. Moving the mic changes the response two
  to four times more than before, closer to every real capture than before. The MIC screen and the Studio draw the
  curves at the new resolution.
- waveod Studio: **Reamp**, a sound file (WAV, MP3, FLAC, OGG, M4A) looped into the pedal's chain over USB, to try
  tones without playing: the status bar's button opens it on any screen; drag over the wave to loop a part, set its
  level, watch what reaches the chain. The last file stays loaded. Windows and macOS (no driver).
- USB playback 3 (re-amping) runs at unity: the computer's volume and mute for the pedal now apply to playbacks 1 / 2
  only, so a pedal turned down in the computer still re-amps at the sender's level.
- Two mics on a Cab / User IR: MIC B on the same cab or on another one (any factory cab or user IR), with its own
  position, distance, angle and type, the A/B mix, B's delay (0 to 1 ms: the comb of two mics at different
  distances) and phase. The two are mixed into one IR, so the block costs the same CPU as with one mic (4.8 %).
  MIC B is off in older presets, which sound as before.
- Mic types: the 421 Dynamic, 121 Ribbon, 160 Ribbon and 414 Cond besides the 57.
- The MIC screen sets either mic (the A / B buttons on its left, or MENU press), the other one drawn beside it; the
  Studio's Mic sheet the same, with MIC B's cab, the mix, the delay and the phase.
- On the MIC screen a mic moves only when it is touched, so a tap that misses a button no longer moves it; it
  follows the finger round the cone, carries on past the axis in the side view instead of turning back, and the
  back of its body sets the angle. The Studio's Mic sheet fits shorter screens.

## v0.2.1

Expression pedals that answer within 20 ms, and footswitches with two functions.

- Expression pedals answer at once: a parameter on a pedal follows it within about 20 ms (it was 100 to 170 ms,
  and up to half a second to settle), and a pedal at rest no longer makes it tremble. A calibrated pedal reaches
  both ends of its links exactly (the first and last 2 % of its travel are the heel and the toe).
- The Wahs (Voks, Cry, Bass, Rack) and the Volume follow their knobs over their whole range in 20 ms: the
  original's glide took 227 ms (the Wahs) and 113 ms (the Volume), which a rocked pedal outruns. The rest of these
  blocks is still the original's bit for bit.
- Protocol 15: the controls' answer carries the pots as the pedal reads them (MASTER, EXP 1, EXP 2).
- Footswitch modes: each footswitch is FREE (its links as before) or ALTERNATE (two functions: hold it 2 s to
  switch, TAP on D's second function, say), per footswitch mode, in the global table or a preset. An ALTERNATE key
  has press links only (its long press and momentary links are kept for FREE), and the function it plays stays
  across presets. The MODE row on the key's links screen, the Mode field in the Studio.
- A footswitch acts as it is stepped on when nothing can come of holding it (FREE, no long press, in no pair with
  links), 180 ms after when it is in a pair; before, every press waited for the footswitch to be let go.

## v0.2.0

A guitar synth, 20 NAM / Clone slots instead of 10, and every control on one screen.

- Synth (FX › Synth): the guitar as a monophonic synthesizer, from its pitch and envelope: twelve waveforms, a
  second oscillator, a resonant filter with its envelope, glide, and the notes followed or held.
- 20 NAM / Clone capture slots instead of 10. The original's ten are untouched; the new ones live in the same
  Clone area, where the original firmware does not look. The Studio's NAM screen shows all twenty.
- CONTROLS has a list view: every key (footswitches, pairs, the active preset's key, pedals, modulators, the MIDI
  CCs with links, the quick knobs) on one screen with its first links; the button at the top right, or CTRL held,
  switches between the cards and the list, and the pedal remembers which.
- A global link can be removed: NONE (REMOVE) at the top of WHERE TO, or MENU held on the links screen. On the
  global table it goes from every mode it was in.
- waveod Studio: a status bar with the pedal, its firmware and the protocol; the language as a short code at the
  top right; power and remove buttons on a grid block under the pointer; the browser's IR and capture names follow
  a write or a rename at once.
- USB audio refuses a sample rate the pedal does not run instead of streaming at the wrong one.
- Editor protocol 15: the pedal's controls driven over USB (buttons, encoders, touch, pedals) and its display read
  back. The simulator loads a pedal's flash, plays a WAV into the input and records its screen and outputs.

## v0.1.2

The pedal and waveod Studio in five languages.

- The pedal and waveod Studio in five languages: English (the default), Portuguese, Spanish, German and Italian.
  The pedal's language is in GLOBAL › DISPLAY › LANGUAGE (and in the Studio's Global tab); the Studio follows the
  computer's language, or the one chosen in its top bar. Effect, parameter and option names stay as they are.
- The translations live in plain JSON files (`i18n/<language>/`); adding a language is adding its files
  (docs/i18n.md).
- The controls screen's knobs and MIDI bars keep to one line, ending in "…" when the text is longer.

## v0.1.1

waveod's own effects in every update, the modulators on the pedal's screen, and waveod Studio for macOS.

- The update file brings waveod's own effects: the circuit drives (Dark Muff, Dark Muff Lite, Green Drive, Rodent
  Dist, Round Fuzz, Treble Boost), the modulations (Chorus, Flanger, Phaser, Rotary, Vibe, Tremolo), the Delay and
  the Reverb, Plate and Spring are in the effect library after an update, with no need to install them from the
  Effects tab. A copy installed there before is not listed twice.
- Modulators on the pedal: a second page of CONTROLS with a card per modulator (MOD 1-4) and a small live
  drawing of each, opening the new MODULATORS screen: the modulator's drawing as it plays (the LFO's shape, the
  sequence's steps, the envelope), its settings and the parameters it moves. They were only reachable from the
  links screen's KEY before.
- waveod Studio: the modulators drawn as the pedal plays them (the LFO shapes, the random ones with the values the
  pedal takes; the envelope on two plucked notes; the sequence's steps dragged on their bars), their settings on
  knobs.
- waveod Studio for macOS (Apple silicon), the pedal's MIDI on CoreMIDI.

## v0.1.0

The first public version.

- A firmware of its own for the Sonicake Matribox II Pro (QME-200): interface, effect host, audio, USB audio and
  MIDI, the editor protocol, the stock flash formats (presets, global settings, IRs, Clone captures).
- Every stock effect ported to readable C, bit for bit, and optimised (about 30% fewer CPU cycles).
- waveod's own blocks: NAM engine for the Clone slots (44.1 and 48 kHz), Cab / IR engine with a virtual mic,
  circuit-level drives, light modulation, delay and reverb engines, FX loop, sidechain gate and compressor,
  stereo utility.
- Series, parallel and dual L/R routing on a 2 x 6 grid; four scenes and four modulators per preset; a control
  table for footswitches, expression pedals and MIDI.
- Tuner, looper, drum machine with user rhythms from MIDI files, global EQ, spectrum analyser, spillover,
  latency meter, CPU temperature.
- Crash protection; the bootloader write-protected in the flash chip at every start-up.
- waveod Studio: grid editor, presets and backups, effect library, NAM conversion and capture slots, IRs,
  rhythms, global settings, CPU profile and block bench, firmware updates.
- An SDK for effect blocks (`src/sdk/wvfx.h`) installed without a firmware update.
- Releases built by GitHub Actions from their tag: the update files and waveod Studio for Windows (no Python
  needed) attached to the release.
