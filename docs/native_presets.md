# The original firmware's preset files (.prst)

The original editor exports a preset as a `.prst` file, and that is how presets of the original firmware are
shared. waveod Studio reads them: **Presets › Import…** takes a `.prst` as well as waveod's `.wvp` and `.wvpack`,
lists what each block of the preset becomes on the pedal it is connected to, and stores the preset at the chosen
place only when asked. The code is `studio/waveod_studio/native.py`; `studio/tests/test_native.py` checks it.

```sh
python tests/test_native.py                              # a preset written and read back
python tests/test_native.py --files "PRESETS FOLDER"     # also every .prst there
python tests/test_native.py --emu build/fw/waveod.bin    # also against the firmware's own import
```

## The file

Three layers, from the outside:

1. Text: base64 of a JSON array of byte values (`[3,2,0,0,16,11,...]`).
2. Those bytes are an LZO1X stream, the compression of the editor protocol's payloads (`src/editor/lzo.c`,
   `studio/waveod_studio/usb/htmidi.py`).
3. What it holds is the payload of the editor protocol's preset message, cmd `0x10000002`, without its first word
   (the preset's place): the nine blocks the pedal sends for an export and reads for an import
   (`src/editor/preset_msgs.c`, the original's FUN_0002E110). Each block is `{u32 0x10000002, u32 length,
   u32 sub-address, ...}`, the length counting from the sub-address on:

| Sub-address | Contents |
|---|---|
| `0x0100` | the sizes: 4, 3, 12, 1, 5, 1, 15 |
| `0x0101` | 4 bytes of version, the name (17 bytes and the 3 after it), author and info (67 bytes), the style (10) |
| `0x0102` | quick knobs: target[3], parameter[3] |
| `0x0103` | footswitch functions: press of A-D, hold of A-D, 3 more |
| `0x0104` | the chain: order[12] (slot of each position, -1 = end), menu[12], effect id[12] |
| `0x0105` | knobs[12][15] (f32), on[12], u16 volume, u16 BPM, pan, FX loop |
| `0x0107` | EXP: the EXP 1 group, then slot[9], parameter[9], min[9], max[9] of EXP 1A, 1B and 2 |
| `0x0108` | CTRL: 5 bytes, then member[12] of CTRL 1-4 and the preset CTRL |
| `0x0109` | two version words |

The stored record (`src/fw/preset_format.h`) is 0x48C bytes; the file is 1207 bytes decompressed. Writing the
blocks of the record read from a file gives the file's bytes back, except the ones the original leaves unset on its
stack (the version, author and info of `0x0101`, the first 5 bytes of `0x0108`): checked on 14 presets exported by
the original editor of firmware 1.2.2.

A file that is not one is refused with a message (`NativeError`, its text from the catalogs), never another error:
not base64 of a list of byte values, an LZO stream that is damaged (a match from before the start of the data, more
than 64 KB out), blocks shorter than their header, no chain. A file over 256 KB is refused before it is read whole
(`native.load`). `studio/tests/test_native.py` checks such files and 3000 copies of a valid one damaged at random.

## What the import does

`native.read_record` puts the blocks in the original's record the way the pedal's own import does (from the
original's template, so the footswitch functions the file does not carry are the factory ones).
`native.to_preset` makes waveod's preset (`.wvp`, `src/fw/wv_preset.h`) of it with the chunks waveod writes for a
preset read from such a record: name, style, the main chunk, one per used slot, quick knobs, EXP, CTRL members and
footswitch functions, and a routing chunk that is the plain series of the chain in its order, each block in the
cell of its position (what the pedal lays out for such a record, `preset_route_default`), as the original plays it.
The control table comes from the footswitch functions and CTRL groups the way the pedal converts them.

The effects are the original's (waveod runs the original modules and bit-exact ports of them), so a block keeps its
menu, effect id and knob values. Before writing, `native.survey` looks each block up in the catalogs of the
connected pedal the way the pedal does when it loads the preset (`fw/catalog.c catalog_resolve`):

| Status | What plays |
|---|---|
| `exact` | the same effect (in its menu or the next one, as the pedal looks) |
| `replaced` | the pedal has no such effect: the first effect of the menu, with its default values |
| `missing` | a waveod effect the pedal has not installed: kept, silent until it is |
| `routing` | the original's Split / Path B / Merge modules (EQ menu): waveod's own routing replaced them, they pass the signal |
| `dropped` | the pedal has nothing in that menu: the block is left out |

A Clone block names a capture slot and a User IR block a user IR; they play what the receiving pedal holds there,
which the dialog marks. A `.prst` carries no captures or IRs.

Not carried over: the author and info texts, which the original's export leaves unset.
