# fwports (experimental)

`fwports/` converts the effects of a sibling pedal's firmware into blocks of waveod's (docs/blocks.md). It reads
the effects the QME-200 lacks from the update file of a GP-200 or a Matribox II (QME-100) and turns each into a
module `.elf`. Install the `.elf` files from waveod Studio's Effects tab.

Nothing of those firmwares is in this repository. The blocks are made on the user's computer from the user's own
copy of the update file; fwports holds only the recipe to read it.

**Its own download.** Each release carries fwports as an app that needs no Python, apart from waveod Studio:
`fwports-vX.Y.Z-windows.zip` (`fwports\fwports.exe`) and `fwports-vX.Y.Z-macos.zip` (`fwports.app`), built by
`tools/package_fwports.py` from `fwports/packaging/launcher.py`. With arguments it is the command line below
(`fwports.exe list FIRMWARE.bin`), but as a window app it prints nothing: judge it by its exit code and its files.

```
python -m fwports                                   the window
python -m fwports list FIRMWARE.bin                 the firmware's effects: which are new to the QME-200
python -m fwports convert FIRMWARE.bin -o DIR [--only NAME ...] [--no-check]
python -m fwports ids FIRMWARE.bin ...              maintainers: number the new effects in data/ids.json
python -m fwports selftest                          Capstone and Unicorn work (the release's check of the packaged app)
```

**The window** opens on a card per firmware it knows: the unit and its maker, the version, the SHA-256 (with a
copy button), the file's name and how many effects it brings. The file a card was last read from is remembered
(`%APPDATA%\fwports\prefs.json`), so **Open** reads it again at once. **Choose file…** asks for it.

On Windows, `fwports\fwports.bat` does it all: it finds Python, builds the page the first time and opens the
window. With arguments it runs the command line: `fwports.bat list FIRMWARE.bin`. It looks for Python in this
order: `FWPORTS_PYTHON`, the `py` launcher, `python` on the PATH, then the newest `X:\Python\Python3NN`.
Otherwise run it from `fwports/` (or with `fwports/` on `PYTHONPATH`). It needs `capstone` and `unicorn`, and `pywebview`
for the window. The window's page is built like the Studio's: `cd fwports/ui && npm install && npm run build`. It
borrows the Studio's tokens and fonts from `studio/ui/src/app.css`. It has no lock file of its own: it is built with
the Studio's packages (`tools/package_fwports.py` links `fwports/ui/node_modules` to `studio/ui/node_modules`).

On Windows the packaged fwports.exe has Control Flow Guard cleared, as `python.exe` has it. With it on, Windows
ends the process at Unicorn's first instruction: Unicorn leaves its generated code by `longjmp`, a target CFG
refuses (`tools/package_fwports.py`, `no_cfg`).

## What it reads

| File | Effects | New to the QME-200 |
|---|---|---|
| GP-200 V1.8.2 (`FRMW`) | 204 | 39 |
| Matribox II QME-100 V1.3.0 (`HTFW`) | 170 | 9 (7 of them also in the GP-200) |

- Their libraries hold **pre-linked** modules: each one is linked to fixed addresses of its menu in that version's
  app (`firmware.py`, the recipe's `mem`).
  - A recipe therefore holds only for the exact file. fwports checks its SHA-256 and refuses any other version.
- An effect whose id the QME-200's own firmware has is already on the pedal: the same algorithm, in another build
  (`data/qme200_ids.json`, numbers only).
- Some menus have no equivalent here: the Cab/IR engine, the FX loop, the volume.
- Pre-FX, NR and wah entries go to the waveod menu of their category (`firmware.BY_CATEGORY`).

## How a block is made

1. **Delink** (`delink.py`, from matribox-studio's `gp2qme.py`): find every absolute reference of the pre-linked
   code: literal-pool words, MOVW/MOVT pairs, words in the const data, the header's SROM / Init / Process.
   - The result is a relocatable module ELF in the QME-200's form, which waveod's loader (`engine/module_loader.c`)
     already runs.
   - The RAM sizes are not recorded in the firmware. `measure()` runs the module in the emulator over memory filled
     with a sentinel, and keeps what it wrote.
2. **Wrap** (`convert.wrap`): the module becomes a block. Its code, constants and statics stay as they were.
   - **The header** becomes waveod's module header (`struct wvfx_module_header`): "WVFX", the ABI, the descriptor.
     Init / Process are 0, so the original's app never calls it.
   - **The adapter** is appended to the code (`adapter/adapter.c`, 112 bytes). Its `init` / `process` are the
     block's, and they call the module's Init / Process through a two-word table.
     - The adapter keeps in the block's state (20 bytes) what the original's app keeps for each slot: the
       `enabled` byte, the tempo word, the FX send / return pointers, and Init's `ctx`.
     - Init's `ctx` is a tempo of 120 BPM: a block's init has no tempo, and Process gets the real one every block.
     - It is the same code for every effect. `adapter/gen.py` builds it once with the Arm Toolchain for
       Embedded into `adapter_blob.py`, so fwports needs no compiler.
   - **The descriptor** (`struct wvfx_desc`) and its parameters come from the entry's records: name, range, step,
     default, knob word, the original's display format (`f3`) and tempo-sync flag (`f2`).
     - Every pointer is an `R_ARM_ABS32` against the code region with its offset in place, as `wvlib.describe`
       and the loader expect.
   - Each slot gets its own copy of the module's regions from the loader, so the statics work for any number of
     instances and in the spillover's tail.
3. **Check** (`convert.check`, on unless `--no-check`): the original module (its Init / Process ABI) and the block
   (its descriptor's init / process) run in the emulator (`emu.py`). The input is noise and the knobs are at their
   defaults, maxima and minima. The outputs must be the same, bit for bit.

**The id** is `WVFX_ID(menu, n)`, with `n` from `data/ids.json`, keyed by the original's id. Everyone who converts
the same effect gets the same id, so a preset finds its block again.
- The table only grows.
- An effect it lacks gets an `n` derived from its original id (0x6000..0x7FFF).
- The GP-200 and the QME-100 share ids for the same algorithms (the QME-100's Present OD is the GP-200's Precise
  OD), so converting both gives one block each.

## Measured (2026-11-30)

- **All 48:** converted, and each block's output identical to its original module's in the emulator.
  - Bass Hammer gives non-finite values at an extreme of its knobs, the original as much as the block.
- **On the pedal** (tools/bench.py, the module sent to RAM):

  | Block | CPU |
  |---|---|
  | Leslee | 9.5 % |
  | Digi Octa | 3.6 % |
  | Black Bass | 11.2 % |
  | Bog RedV | 7.1 % |
  | Ambience 1 | 4.7 % |
  | Arena | 6.9 % |
  | Hyper EQ | 4.2 % |
  | Harmony 1 | 4.5 % |
  | Tape Delay S | 8.9 % |

- **Studio:** `wvlib.describe` reads the blocks, and the Studio installs them like any other.
- **Memory:** the delays and reverbs ask for 0.5 .. 4.2 MB of SDRAM (the buffer pool has 6.8 MB; the fork's lite
  firmware grows it to 10.9 MiB, `engine/pools.c`). Loading one
  clears it: about 35 ms for the Tape Delay S.
- **Code:** the amps are 15..20 KB each, against the 128 KB code pool of a preset and the next.

## Not done

- Other versions of the two firmwares. Their modules are linked elsewhere, so each needs its own memory table.
- The original's tempo at Init (a block's init has none).
- A list parameter's value names. The original's app draws them from its own tables, so waveod shows them through
  the original's display formats (`f3`), as it does for the factory effects.
