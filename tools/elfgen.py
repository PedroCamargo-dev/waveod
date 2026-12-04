#!/usr/bin/env python3
"""WaveOD .elf Generator — convert FAUST (.dsp / Guitarix / Faust libs) and Airwindows (MIT)
effects directly into ARM Cortex-M7 WaveOD .elf modules, verified in the Unicorn ARM emulator.

Examples:
    python3 tools/elfgen.py list airwindows verb
    python3 tools/elfgen.py list guitarix wah
    python3 tools/elfgen.py faust crybaby --menu WAH --name "GX CryBaby" --verify
    python3 tools/elfgen.py faust tools/elfgen/presets_dsp/jpverb.dsp --menu RVB --verify
    python3 tools/elfgen.py airwindows Galactic --menu RVB --verify
    python3 tools/elfgen.py batch --airwindows Galactic TapeDelay2 ChorusEnsemble PurestDrive --faust crybaby phaser --verify
    python3 tools/elfgen.py verify out/elfgen/aw_galactic.elf
"""
from __future__ import annotations

import argparse
import os
import sys

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(SCRIPT_DIR)
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)
if ROOT not in sys.path:
    sys.path.insert(0, ROOT)

from elfgen.airwindows import DEFAULT_AW_SRC, build_airwindows_elf  # noqa: E402
from elfgen.common import MENUS, verify_elf  # noqa: E402
from elfgen.faust import DEFAULT_GUITARIX_FAUST, GUITARIX_INTERNAL_SKIP, build_faust_elf  # noqa: E402

PRESETS_DSP = os.path.join(SCRIPT_DIR, 'elfgen', 'presets_dsp')


def _print_result(info: dict, v: dict | None) -> None:
    menu_tag = MENUS[info['menu']] if info['menu'] < len(MENUS) else str(info['menu'])
    pnames = ', '.join(p['name'] for p in info['params'])
    print(f"OK: {info['path']}")
    print(f"    Nome: {info['name']} | Menu: {menu_tag} | ID: {info['id']:#010x} | ELF: {info['elf_bytes']} bytes")
    print(f"    Memória: state (OCRAM)={info['state']} B, buffer (SDRAM)={info['buffer']} B | Knobs ({len(info['params'])}): {pnames}")
    if v is not None:
        lvl = v.get('cpu_level', 'low')
        status = 'FAIL' if not v['ok'] else ('RISCO OVERLOAD' if lvl == 'high' else ('CPU MODERADA' if lvl == 'medium' else 'PASS'))
        print(f"    ARM M7 [{status}]: CPU ~{v['cpu_pct_est']:.2f}% ({v['inst_median']} inst/blk) | "
              f"peak={v['max_peak']} | diff={v['diff_rms']} | NaNs={v['nan_count']} | bypass_err={v['bypass_err']:.1e}")
        if v.get('cpu_note'):
            print(f"    Status CPU: {v['cpu_note']}")


def cmd_list(a: argparse.Namespace) -> None:
    q = (a.query or '').lower()
    src = a.source
    if src in ('all', 'airwindows'):
        if os.path.isdir(DEFAULT_AW_SRC):
            items = sorted(d for d in os.listdir(DEFAULT_AW_SRC)
                           if os.path.isdir(os.path.join(DEFAULT_AW_SRC, d)) and (not q or q in d.lower()))
            print(f'=== Airwindows ({len(items)} plugins) ===')
            for i in range(0, len(items), 5):
                print('  ' + '  '.join(f'{x:20s}' for x in items[i:i + 5]))
        else:
            print('(Airwindows sources not cloned in work/sources/airwindows)')
    if src in ('all', 'guitarix', 'faust'):
        if os.path.isdir(DEFAULT_GUITARIX_FAUST):
            items = sorted(f[:-4] for f in os.listdir(DEFAULT_GUITARIX_FAUST)
                           if f.endswith('.dsp') and f not in GUITARIX_INTERNAL_SKIP and (not q or q in f.lower()))
            print(f'\n=== Guitarix FAUST ({len(items)} .dsp files) ===')
            for i in range(0, len(items), 4):
                print('  ' + '  '.join(f'{x:24s}' for x in items[i:i + 4]))
        if os.path.isdir(PRESETS_DSP):
            items = sorted(f[:-4] for f in os.listdir(PRESETS_DSP)
                           if f.endswith('.dsp') and (not q or q in f.lower()))
            if items:
                print(f'\n=== WaveOD FAUST Presets ({len(items)} .dsp files in tools/elfgen/presets_dsp/) ===')
                print('  ' + '  '.join(items))


def cmd_faust(a: argparse.Namespace) -> None:
    target = a.dsp
    if not os.path.isfile(target):
        preset_cand = os.path.join(PRESETS_DSP, target if target.endswith('.dsp') else target + '.dsp')
        if os.path.isfile(preset_cand):
            target = preset_cand
    uid = int(a.id, 0) if a.id else None
    info = build_faust_elf(
        target,
        out_elf=a.o,
        menu=a.menu,
        name=a.name,
        category=a.category,
        mod_id=uid,
        include_dirs=a.include,
    )
    v = verify_elf(info['path']) if a.verify else None
    _print_result(info, v)
    if v and not v['ok']:
        sys.exit(2)


def cmd_airwindows(a: argparse.Namespace) -> None:
    uid = int(a.id, 0) if a.id else None
    info = build_airwindows_elf(
        a.plugin,
        out_elf=a.o,
        menu=a.menu,
        name=a.name,
        category=a.category,
        mod_id=uid,
        shrink_arrays=not a.full_double,
    )
    v = verify_elf(info['path']) if a.verify else None
    _print_result(info, v)
    if v and not v['ok']:
        sys.exit(2)


def cmd_batch(a: argparse.Namespace) -> None:
    out_dir = os.path.abspath(a.out_dir)
    os.makedirs(out_dir, exist_ok=True)
    built = []
    failed = []

    for item in (a.airwindows or []):
        try:
            stem = f'aw_{item.lower()}.elf'
            info = build_airwindows_elf(item, out_elf=os.path.join(out_dir, stem))
            v = verify_elf(info['path']) if a.verify else None
            _print_result(info, v)
            built.append(info['path'])
        except Exception as e:
            print(f'FAIL [airwindows:{item}]: {e}')
            failed.append(item)

    for item in (a.faust or []):
        try:
            target = item
            if not os.path.isfile(target):
                preset_cand = os.path.join(PRESETS_DSP, target if target.endswith('.dsp') else target + '.dsp')
                if os.path.isfile(preset_cand):
                    target = preset_cand
            base = os.path.splitext(os.path.basename(target))[0].lower()
            info = build_faust_elf(target, out_elf=os.path.join(out_dir, f'f_{base}.elf'))
            v = verify_elf(info['path']) if a.verify else None
            _print_result(info, v)
            built.append(info['path'])
        except Exception as e:
            print(f'FAIL [faust:{item}]: {e}')
            failed.append(item)

    print(f'\nBatch concluído: {len(built)} OK, {len(failed)} falhas -> {out_dir}')
    if a.pack and built:
        import subprocess
        cmd = [sys.executable, os.path.join(SCRIPT_DIR, 'wvfx.py'), 'lib', a.pack] + built
        subprocess.check_call(cmd)
        print(f'Biblioteca WaveOD gerada: {a.pack}')
    if failed:
        sys.exit(1)


def cmd_verify(a: argparse.Namespace) -> None:
    import wvfx
    data = open(a.elf, 'rb').read()
    info = wvfx.describe(data)
    info['elf_bytes'] = len(data)
    info['path'] = a.elf
    v = verify_elf(a.elf, blocks=a.blocks)
    _print_result(info, v)
    if not v['ok']:
        sys.exit(2)


def main() -> None:
    ap = argparse.ArgumentParser(description='WaveOD .elf Generator (FAUST + Airwindows -> ARM Cortex-M7)')
    sub = ap.add_subparsers(dest='cmd', required=True)

    p_ls = sub.add_parser('list', help='List available Airwindows / Guitarix / FAUST effects')
    p_ls.add_argument('source', nargs='?', default='all', choices=['all', 'airwindows', 'guitarix', 'faust'])
    p_ls.add_argument('query', nargs='?', default='')
    p_ls.set_defaults(fn=cmd_list)

    p_fa = sub.add_parser('faust', help='Convert a FAUST .dsp file (or Guitarix/preset name) to WaveOD .elf')
    p_fa.add_argument('dsp', help='Path to .dsp file, Guitarix effect name, or preset name (jpverb, greyhole, zita_rev)')
    p_fa.add_argument('--menu', choices=MENUS, help='Target WaveOD menu (auto-detected if omitted)')
    p_fa.add_argument('--name', help='Display name on pedal (max 23 chars)')
    p_fa.add_argument('--category', help='Sub-category tab name')
    p_fa.add_argument('--id', help='Custom 16-bit ID (e.g. 0x8100)')
    p_fa.add_argument('-I', '--include', action='append', default=[], help='Extra FAUST include directory')
    p_fa.add_argument('-o', help='Output .elf path')
    p_fa.add_argument('--verify', action='store_true', help='Verify in Unicorn ARM Cortex-M7 emulator')
    p_fa.set_defaults(fn=cmd_faust)

    p_aw = sub.add_parser('airwindows', help='Convert an Airwindows MIT plugin to WaveOD .elf')
    p_aw.add_argument('plugin', help='Plugin name (e.g. Galactic, TapeDelay2) or path to plugin folder')
    p_aw.add_argument('--menu', choices=MENUS, help='Target WaveOD menu (auto-detected if omitted)')
    p_aw.add_argument('--name', help='Display name on pedal (max 23 chars)')
    p_aw.add_argument('--category', help='Sub-category tab name')
    p_aw.add_argument('--id', help='Custom 16-bit ID (e.g. 0x8200)')
    p_aw.add_argument('--full-double', action='store_true', help='Keep large delay arrays in double (2x SDRAM)')
    p_aw.add_argument('-o', help='Output .elf path')
    p_aw.add_argument('--verify', action='store_true', help='Verify in Unicorn ARM Cortex-M7 emulator')
    p_aw.set_defaults(fn=cmd_airwindows)

    p_bt = sub.add_parser('batch', help='Convert multiple Airwindows and/or FAUST effects at once')
    p_bt.add_argument('--airwindows', nargs='*', default=[], help='Airwindows plugin names')
    p_bt.add_argument('--faust', nargs='*', default=[], help='FAUST .dsp paths or Guitarix/preset names')
    p_bt.add_argument('-o', '--out-dir', default=os.path.join(ROOT, 'out', 'elfgen'), help='Output directory')
    p_bt.add_argument('--pack', help='Optionally pack all built .elf files into a WaveOD .bin library')
    p_bt.add_argument('--verify', action='store_true', help='Verify each .elf in ARM Cortex-M7 emulator')
    p_bt.set_defaults(fn=cmd_batch)

    p_vf = sub.add_parser('verify', help='Validate any WaveOD .elf in the ARM Cortex-M7 emulator')
    p_vf.add_argument('elf', help='Path to .elf file')
    p_vf.add_argument('--blocks', type=int, default=20, help='Number of 64-frame blocks to emulate')
    p_vf.set_defaults(fn=cmd_verify)

    a = ap.parse_args()
    a.fn(a)


if __name__ == '__main__':
    main()
