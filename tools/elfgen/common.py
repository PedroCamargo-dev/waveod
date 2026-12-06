"""Shared build, menu classification, and ARM Cortex-M7 emulator verification for WaveOD .elf modules."""
from __future__ import annotations

import hashlib
import math
import os
import re
import subprocess
import sys
import tempfile

TOOLS_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT = os.path.dirname(TOOLS_DIR)
SDK = os.path.join(ROOT, 'src', 'sdk')

if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)
if os.path.join(ROOT, 'studio') not in sys.path:
    sys.path.insert(0, os.path.join(ROOT, 'studio'))

# Ensure ATFE_ROOT defaults to the workspace copy if not already set in environment
if not os.environ.get('ATFE_ROOT'):
    _local_atfe = os.path.join(ROOT, 'work', 'atfe')
    if os.path.isdir(_local_atfe):
        os.environ['ATFE_ROOT'] = _local_atfe

import wvbuild  # noqa: E402
import wvfx     # noqa: E402

MENUS = ['DYN', 'FX', 'WAH', 'DRV', 'AMP', 'CAB', 'IR', 'EQ', 'MOD', 'DLY', 'RVB', 'CLONE', 'LOOP', 'SND', 'RTN', 'VOL']

COMMON_FLAGS = [
    '--target=armv7em-none-eabihf',
    '-mcpu=cortex-m7',
    '-mfpu=fpv5-d16',
    '-mfloat-abi=hard',
    '-mthumb',
    '-mno-movt',
    '-O2',
    '-ffp-contract=fast',
    '-ffreestanding',
    '-nostdlibinc',
    '-fno-pic',
    '-ffunction-sections',
    '-fdata-sections',
    '-fno-unwind-tables',
    '-fno-asynchronous-unwind-tables',
    '-fno-exceptions',
    '-fno-stack-protector',
    '-fno-sanitize=all',
    '-fno-math-errno',
    '-Wno-unused-variable',
    '-Wno-unused-function',
    '-Wno-unused-parameter',
    '-Wno-unused-but-set-variable',
    '-I', os.path.join(ROOT, 'src'),
]

CXX_EXTRA = [
    '-std=c++17',
    '-fno-rtti',
    '-fno-threadsafe-statics',
    '-Wno-deprecated-declarations',
    '-Wno-unused-value',
]


def stable_id(seed: str) -> int:
    """Deterministic 16-bit ID in WaveOD's user module range 0x8000..0xFFFF."""
    h = hashlib.sha256(seed.encode('utf-8')).digest()
    return 0x8000 | (int.from_bytes(h[:2], 'little') & 0x7FFF)


def clean_stem(name: str) -> str:
    s = re.sub(r'[^a-zA-Z0-9]+', '_', name).strip('_').lower()
    if not s or s[0].isdigit():
        s = 'fx_' + s
    return s


def guess_menu(name: str, explicit: str | None = None) -> tuple[str, str]:
    """Guess (MENU_TAG, category_label) from an effect name."""
    if explicit:
        tag = explicit.strip().upper()
        if tag not in MENUS:
            raise ValueError(f'Unknown menu {explicit!r}. Valid: {", ".join(MENUS)}')
        cat_map = {
            'RVB': 'Reverb', 'DLY': 'Delay', 'MOD': 'Mod', 'DRV': 'Drive',
            'AMP': 'Amp', 'EQ': 'EQ', 'DYN': 'Dynamics', 'WAH': 'Wah',
            'FX': 'FX', 'VOL': 'Utility',
        }
        return tag, cat_map.get(tag, tag)

    low = name.lower()
    if any(k in low for k in ('verb', 'galactic', 'clearcoat', 'crunchcoat', 'matrixverb', 'star', 'chamber', 'hall', 'plate', 'spring', 'room', 'dattorro', 'zita', 'freeverb', 'greyhole', 'jpverb', 'cloud')):
        return 'RVB', 'Reverb'
    if any(k in low for k in ('delay', 'echo', 'slap', 'tape', 'space', 'bbd', 'duck')):
        return 'DLY', 'Delay'
    if any(k in low for k in ('chorus', 'flang', 'phas', 'trem', 'vibr', 'vibe', 'rotary', 'leslie', 'detune', 'ensemble', 'swell')):
        return 'MOD', 'Mod'
    if any(k in low for k in ('wah', 'crybaby', 'autowah', 'envelope')):
        return 'WAH', 'Wah'
    if any(k in low for k in ('amp', 'preamp', 'champ', 'plexi', 'marshall', 'fender', 'vox', 'mesa', 'jcm', 'bassman', 'tube', 'tonestack')):
        return 'AMP', 'Amp'
    if any(k in low for k in ('drive', 'overdrive', 'dist', 'fuzz', 'muff', 'rat', 'scream', 'crunch', 'clip', 'sat', 'mackity', 'grit', 'boost', 'bitcrush', 'bitdown', 'fold')):
        return 'DRV', 'Drive'
    if any(k in low for k in ('eq', 'baxandall', 'shelf', 'filter', 'tilt', 'tone', 'bassenh', 'biquad')):
        return 'EQ', 'EQ'
    if any(k in low for k in ('comp', 'limit', 'gate', 'noise', 'expand', 'level', 'maxim', 'press')):
        return 'DYN', 'Dynamics'
    return 'FX', 'Custom'


def run_cmd(cmd: list[str], cwd: str | None = None) -> str:
    r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError(f'Command failed ({r.returncode}): {" ".join(cmd)}\n{r.stdout}\n{r.stderr}')
    return r.stdout


def compile_and_link(
    source_path: str,
    desc_sym: str,
    out_elf: str,
    *,
    is_cpp: bool = False,
    extra_includes: list[str] | None = None,
    defines: list[str] | None = None,
) -> dict:
    """Compile a generated C or C++ WaveOD block and produce the relocated WaveOD .elf."""
    os.makedirs(os.path.dirname(os.path.abspath(out_elf)), exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='wvelf_') as tmp:
        objs = []
        compiler = wvbuild.atfe('clang++' if is_cpp else 'clang')
        src_obj = os.path.join(tmp, 'effect.o')
        cmd = [compiler, '-c', source_path, '-o', src_obj] + COMMON_FLAGS
        if is_cpp:
            cmd += CXX_EXTRA
        for inc in (extra_includes or []):
            cmd += ['-I', inc]
        for d in (defines or []):
            cmd += ['-D' + d]
        run_cmd(cmd)
        objs.append(src_obj)

        mod_obj = os.path.join(tmp, 'wvfx_module.o')
        run_cmd([wvbuild.atfe('clang'), '-c', os.path.join(SDK, 'wvfx_module.c'), '-o', mod_obj]
                + COMMON_FLAGS + [f'-DWVFX_DESC={desc_sym}'])
        objs.append(mod_obj)

        rt_obj = os.path.join(tmp, 'wvfx_rt.o')
        run_cmd([wvbuild.atfe('clang'), '-c', os.path.join(SDK, 'wvfx_rt.c'), '-o', rt_obj]
                + COMMON_FLAGS + ['-fno-builtin'])
        objs.append(rt_obj)

        linked = os.path.join(tmp, 'linked.elf')
        run_cmd([wvbuild.atfe('ld.lld'), '-T', os.path.join(SDK, 'wvfx.ld'),
                 '--emit-relocs', '--gc-sections', '-static', '-o', linked] + objs)

        raw = open(linked, 'rb').read()
        data, sizes, nrel = wvfx.convert(raw)
        open(out_elf, 'wb').write(data)
        info = wvfx.describe(data)
        info['elf_bytes'] = len(data)
        info['regions'] = sizes
        info['relocs'] = nrel
        info['path'] = out_elf
        return info


def verify_elf(elf_path: str, blocks: int = 20, count_blocks: int = 4) -> dict:
    """Run the compiled .elf inside Unicorn ARM Cortex-M7 emulator and validate audio + CPU."""
    import wvfx_emu

    runner = wvfx_emu.Runner(elf_path)
    knobs = [0.0] * wvfx_emu.KNOBS
    for idx, v in runner.defaults:
        if 0 <= idx < wvfx_emu.KNOBS:
            knobs[idx] = v
    rc = runner.start(knobs)
    if rc != 0:
        raise RuntimeError(f'init() returned non-zero status {rc}')

    # Build realistic guitar-chord test signal (440 + 554 + 659 Hz with soft attack)
    sr = 44100.0
    frames = wvfx_emu.FRAMES
    nan_count = 0
    max_peak = 0.0
    wet_rms_acc = 0.0
    diff_acc = 0.0
    inst_counts = []

    for b in range(blocks):
        dry = []
        for f in range(frames):
            t = (b * frames + f) / sr
            env = min(1.0, t * 25.0) * math.exp(-t * 1.2)
            s = env * 0.25 * (math.sin(2 * math.pi * 440.0 * t)
                              + 0.7 * math.sin(2 * math.pi * 554.37 * t)
                              + 0.5 * math.sin(2 * math.pi * 659.25 * t))
            dry.extend([s, s * 0.92])
        do_count = (b < count_blocks)
        out, n_inst, _ = runner.block(dry, knobs, enabled=True, count=do_count)
        if do_count:
            inst_counts.append(n_inst)
        for d_s, o_s in zip(dry, out):
            if not math.isfinite(o_s):
                nan_count += 1
                continue
            a = abs(o_s)
            if a > max_peak:
                max_peak = a
            wet_rms_acc += o_s * o_s
            diff_acc += (o_s - d_s) ** 2

    # Verify bypass passthrough (run 3 blocks so crossfade settles, check last block)
    bypass_err = 0.0
    for b in range(3):
        dry = [0.2 * math.sin(0.1 * i) for i in range(frames * 2)]
        out, _, _ = runner.block(dry, knobs, enabled=False, count=False)
        if b == 2:
            bypass_err = max(abs(a - c) for a, c in zip(dry, out))

    n_samples = blocks * frames * 2
    wet_rms = math.sqrt(wet_rms_acc / max(1, n_samples))
    diff_rms = math.sqrt(diff_acc / max(1, n_samples))
    inst_med = sorted(inst_counts)[len(inst_counts) // 2] if inst_counts else 0
    # Cortex-M7 @ 600 MHz, 64 frames @ 44.1 kHz => 870,748 cycles budget (~1.05 IPC rough estimate)
    cpu_pct = (inst_med / 870748.0) * 100.0
    if cpu_pct >= 45.0:
        cpu_level = 'high'
        cpu_note = 'Alto risco de CPU Overload — pode desligar sozinho na pedaleira'
    elif cpu_pct >= 25.0:
        cpu_level = 'medium'
        cpu_note = 'CPU moderada — use em cadeias mais enxutas'
    else:
        cpu_level = 'low'
        cpu_note = 'Leve — seguro em qualquer cadeia'

    ok = (nan_count == 0 and max_peak < 20.0 and bypass_err < 1e-3)
    return {
        'ok': ok,
        'nan_count': nan_count,
        'max_peak': round(max_peak, 4),
        'wet_rms': round(wet_rms, 4),
        'diff_rms': round(diff_rms, 4),
        'bypass_err': round(bypass_err, 6),
        'inst_median': inst_med,
        'cpu_pct_est': round(cpu_pct, 2),
        'cpu_level': cpu_level,
        'cpu_note': cpu_note,
        'state_bytes': runner.state_size,
        'buffer_bytes': runner.buffer_size,
    }
