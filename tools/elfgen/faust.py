"""FAUST (.dsp) -> WaveOD ARM Cortex-M7 .elf automatic converter.

Supports Guitarix .dsp pedals, Faust Standard Libraries (reverbs.lib, delays.lib, vaeffects.lib, etc.),
and any community .dsp file. Automatically extracts knobs/ranges/units/options, eliminates heap/libc
dependencies, moves static wavetables (ftbl*) and large delay buffers into WaveOD's SDRAM pool,
and compiles straight to a relocated ARM Cortex-M7 WaveOD .elf module.
"""
from __future__ import annotations

import os
import re
import shutil
import tempfile

from .common import ROOT, clean_stem, compile_and_link, guess_menu, run_cmd, stable_id

DEFAULT_GUITARIX_FAUST = os.path.join(ROOT, 'work', 'sources', 'guitarix', 'trunk', 'src', 'faust')

# Internal Guitarix sub-modules that are NOT standalone audio effects (0-input LFOs/drum synths,
# 4-channel internal mixers, or files depending on Guitarix desktop C++ runtime headers/ffunctions).
GUITARIX_INTERNAL_SKIP = frozenset({
    'Exp.dsp', 'amp2.dsp', 'champ.dsp', 'clipper.dsp', 'digital_delay.dsp',
    'digital_delay_st.dsp', 'distortion.dsp', 'distortion1.dsp', 'epiphone.dsp',
    'feed.dsp', 'gx_ampmodul.dsp', 'gxamp.dsp', 'gxamp2.dsp', 'gxamp3.dsp',
    'gxamp4.dsp', 'gxamp5.dsp', 'gxamp6.dsp', 'gxamp7.dsp', 'gxamp8.dsp',
    'gxamp9.dsp', 'gxamp10.dsp', 'gxamp11.dsp', 'gxamp12.dsp', 'gxamp13.dsp',
    'gxamp14.dsp', 'gxamp15.dsp', 'gxamp16.dsp', 'gxamp17.dsp', 'gxamp18.dsp',
    'hat_closed.dsp', 'jconv_post.dsp', 'kick.dsp', 'multifilter.dsp', 'noisegate.dsp',
    'orangedarkterror.dsp', 'osc_tube.dsp', 'plexiel34.dsp', 'preampmono.dsp',
    'preampstereo.dsp', 'princeton.dsp', 'sloop.dsp', 'snare.dsp', 'stage3.dsp',
    'supersonic.dsp', 'tom.dsp', 'tranyclipper.dsp', 'tranyclipper3.dsp',
    'valve.dsp', 'valve_rect.dsp', 'vibe_lfo_sine.dsp', 'vibe_lfo_triangle.dsp',
    'vibe_mono_lfo_sine.dsp', 'vibe_mono_lfo_triangle.dsp',
})


def find_faust() -> str:
    """Locate the `faust` compiler binary."""
    for cand in (os.environ.get('FAUST_BIN'), shutil.which('faust'), '/opt/homebrew/bin/faust', '/usr/local/bin/faust'):
        if cand and os.path.isfile(cand):
            return cand
    raise RuntimeError('FAUST compiler not found. Install via `brew install faust` or set FAUST_BIN.')


def _strip_c_func(src: str, sig_regex: str) -> str:
    """Remove all C function definitions matching `sig_regex` up to their matching closing brace."""
    while True:
        m = re.search(sig_regex, src)
        if not m:
            return src
        start = m.start()
        brace = src.find('{', m.end() - 1)
        if brace < 0:
            return src
        depth = 0
        i = brace
        while i < len(src):
            if src[i] == '{':
                depth += 1
            elif src[i] == '}':
                depth -= 1
                if depth == 0:
                    src = src[:start] + '\n' + src[i + 1:]
                    break
            i += 1
        else:
            return src


def _clean_param_label(raw: str, declared_name: str | None) -> str:
    """Turn Guitarix/Faust parameter labels like '.crybaby.wet_dry' into crisp pedal knob names."""
    label = (declared_name or raw).strip()
    if label.startswith('.'):
        label = label.rsplit('.', 1)[-1]
    label = label.replace('_', ' ').strip()
    if not label:
        label = 'Param'
    # Clean common abbreviations / title-case only when all-lowercase
    if label == label.lower():
        label = ' '.join(w.capitalize() for w in label.split())
    return label[:15]


def _c_float(v: float) -> str:
    """Format a float as a valid C float literal (always contains '.' or 'e', never '0f')."""
    s = f'{float(v):.6g}'
    if '.' not in s and 'e' not in s and 'E' not in s:
        s += '.0'
    return s + 'f'


def _unit_format(unit: str | None, step: float) -> str | None:
    """Convert Faust metadata unit string ('dB', 'Hz', 'ms', '%', 's') into WaveOD printf format."""
    if not unit:
        return None
    u = unit.strip()
    if not u:
        return None
    dec = 0 if step >= 1.0 else (1 if step >= 0.1 else 2)
    if u == '%':
        return f'%.{dec}f%%'
    escaped = u.replace('%', '%%').replace('"', '\\"')
    return f'%.{dec}f {escaped}'


def parse_faust_ui(c_src: str) -> tuple[list[dict], int, int, str | None]:
    """Parse buildUserInterfacemydsp, getNumInputs, getNumOutputs, and effect name from Faust C output."""
    m_in = re.search(r'int\s+getNumInputsmydsp\s*\([^)]*\)\s*\{\s*return\s+(\d+)\s*;', c_src)
    m_out = re.search(r'int\s+getNumOutputsmydsp\s*\([^)]*\)\s*\{\s*return\s+(\d+)\s*;', c_src)
    n_in = int(m_in.group(1)) if m_in else 1
    n_out = int(m_out.group(1)) if m_out else 1

    m_name = re.search(r'm->declare\s*\([^,]+,\s*"name"\s*,\s*"([^"]+)"\)', c_src)
    dsp_name = m_name.group(1).strip() if m_name else None

    m_ui = re.search(r'void\s+buildUserInterfacemydsp\s*\([^)]*\)\s*\{(.*?)\n\}', c_src, re.S)
    params: list[dict] = []
    if not m_ui:
        return params, n_in, n_out, dsp_name

    body = m_ui.group(1)
    # Track per-field metadata declarations that precede each add* widget call
    meta: dict[str, dict[str, str]] = {}
    for line in body.splitlines():
        line = line.strip()
        md = re.search(r'ui_interface->declare\s*\([^,]+,\s*&dsp->(\w+)\s*,\s*"([^"]+)"\s*,\s*"([^"]*)"\)', line)
        if md:
            meta.setdefault(md.group(1), {})[md.group(2)] = md.group(3)
            continue

        # Sliders & NumEntry: (uiInterface, "label", &dsp->field, init, min, max, step)
        ms = re.search(
            r'ui_interface->add(?:HorizontalSlider|VerticalSlider|NumEntry)\s*\(\s*[^,]+,\s*"([^"]*)"\s*,\s*&dsp->(\w+)\s*,\s*'
            r'\(FAUSTFLOAT\)([^,]+),\s*\(FAUSTFLOAT\)([^,]+),\s*\(FAUSTFLOAT\)([^,]+),\s*\(FAUSTFLOAT\)([^)]+)\)',
            line,
        )
        if ms:
            raw_lbl, field = ms.group(1), ms.group(2)
            p_def = float(ms.group(3).rstrip('fF '))
            p_min = float(ms.group(4).rstrip('fF '))
            p_max = float(ms.group(5).rstrip('fF '))
            p_step = abs(float(ms.group(6).rstrip('fF '))) or 0.01
            fmeta = meta.get(field, {})
            lbl = _clean_param_label(raw_lbl, fmeta.get('name'))
            unit = _unit_format(fmeta.get('unit'), p_step)
            # Parse Faust menu/radio style metadata: style="menu{'A':0;'B':1}"
            options = None
            style = fmeta.get('style', '')
            m_menu = re.search(r"(?:menu|radio)\s*\{([^}]+)\}", style)
            if m_menu:
                pairs = re.findall(r"'([^']+)'\s*:\s*([-+]?\d+)", m_menu.group(1))
                if pairs:
                    pairs.sort(key=lambda x: int(x[1]))
                    options = [p[0] for p in pairs]
            params.append({
                'field': field,
                'name': lbl,
                'min': p_min,
                'max': p_max,
                'step': p_step,
                'default': max(p_min, min(p_max, p_def)),
                'unit': unit,
                'options': options,
            })
            continue

        # CheckButton / Button: (uiInterface, "label", &dsp->field)
        mb = re.search(r'ui_interface->add(?:CheckButton|Button)\s*\(\s*[^,]+,\s*"([^"]*)"\s*,\s*&dsp->(\w+)\s*\)', line)
        if mb:
            raw_lbl, field = mb.group(1), mb.group(2)
            fmeta = meta.get(field, {})
            lbl = _clean_param_label(raw_lbl, fmeta.get('name'))
            params.append({
                'field': field,
                'name': lbl,
                'min': 0.0,
                'max': 1.0,
                'step': 1.0,
                'default': 0.0,
                'unit': None,
                'options': ['Off', 'On'],
            })

    return params[:15], n_in, n_out, dsp_name


def sanitize_faust_c(c_src: str) -> str:
    """Make Faust `-lang c -single` output 100% freestanding, zero-heap, zero-mutable-statics."""
    s = c_src
    # Remove libc headers (we inject wvfx.h + wvfx_math.h + string helpers)
    s = re.sub(r'^\s*#include\s*<(?:math|stdlib|stdio|string|float|limits)\.h>\s*$', '', s, flags=re.M)
    # Remove Apple-specific exp10f redefine
    s = re.sub(r'#ifdef\s+__APPLE__.*?#endif', '', s, flags=re.S)

    # Mark read-only initialized waveform/prime tables (e.g. `static int imydspSIG0Wave0[2048] = {...};`) as `const`
    # so they go into ER_SROM (read-only) instead of writable ER_IRAM!
    s = re.sub(r'^static\s+(float|double|int|int32_t|uint32_t)\s+(\w+)\s*(\[[^\]]+\])\s*=',
               r'static const \1 \2\3 =', s, flags=re.M)

    # Collect any mutable file-scope static tables (e.g. `static float ftbl0mydspSIG0[65536];`, `static int itbl0...;`)
    # and move them inside `struct mydsp` so there are ZERO writable global sections (ER_IRAM/ER_SRAM)!
    ftbls: list[tuple[str, str, str]] = []
    def _capture_ftbl(m: re.Match) -> str:
        ftbls.append((m.group(1), m.group(2), m.group(3)))
        return f'/* moved into mydsp struct: {m.group(1)} {m.group(2)}[{m.group(3)}] */'
    s = re.sub(r'^static\s+(float|double|int|int32_t)\s+((?:f|i|d)tbl\w+)\s*\[([^\]]+)\]\s*;\s*$',
               _capture_ftbl, s, flags=re.M)

    if ftbls:
        # Rewrite references to ftbl* -> dsp->ftbl* BEFORE inserting the field declaration into mydsp!
        for _, nm, _ in ftbls:
            s = re.sub(rf'(?<!->)(?<!\.)\b{re.escape(nm)}\b', f'dsp->{nm}', s)
        fields_decl = '\n'.join(f'\t{t} {nm}[{sz}];' for t, nm, sz in ftbls)
        # Insert fields into `typedef struct { ... } mydsp;`
        s = re.sub(r'(typedef\s+struct\s*\{)(.*?)(\}\s*mydsp\s*;)',
                   lambda m: m.group(1) + m.group(2) + '\n' + fields_decl + '\n' + m.group(3),
                   s, count=1, flags=re.S)

    # Convert `classInitmydsp(int sample_rate)` -> `classInitmydsp(mydsp* dsp, int sample_rate)`
    # and stack-allocate any `mydspSIG*` helper objects instead of calloc/free!
    s = re.sub(r'void\s+classInitmydsp\s*\(\s*int\s+sample_rate\s*\)', 'void classInitmydsp(mydsp* dsp, int sample_rate)', s)
    s = re.sub(r'classInitmydsp\s*\(\s*sample_rate\s*\)', 'classInitmydsp(dsp, sample_rate)', s)
    s = re.sub(
        r'(\w+)\s*\*\s*(\w+)\s*=\s*new(\w+)\s*\(\s*\)\s*;',
        r'\1 \2_stack; memset(&\2_stack, 0, sizeof(\2_stack)); \1* \2 = &\2_stack;',
        s,
    )
    s = re.sub(r'delete\w+\s*\([^)]*\)\s*;', '', s)

    # Strip unused heap / metadata / UI glue functions (avoid MetaGlue / UIGlue undefined types & calloc/free)
    for fn_pat in (
        r'(?:static\s+)?\w+\s*\*\s*new\w+\s*\([^)]*\)\s*\{',
        r'(?:static\s+)?void\s+delete\w+\s*\([^)]*\)\s*\{',
        r'(?:static\s+)?void\s+metadatamydsp\s*\([^)]*\)\s*\{',
        r'(?:static\s+)?void\s+buildUserInterfacemydsp\s*\([^)]*\)\s*\{',
    ):
        s = _strip_c_func(s, fn_pat)

    # Strip any remaining unused `static int getNumInputs...` / `MetaGlue` references
    s = re.sub(r'\bMetaGlue\b', 'void', s)
    s = re.sub(r'\bUIGlue\b', 'void', s)
    return s


def build_faust_elf(
    dsp_path: str,
    *,
    out_elf: str | None = None,
    menu: str | None = None,
    name: str | None = None,
    category: str | None = None,
    mod_id: int | None = None,
    include_dirs: list[str] | None = None,
) -> dict:
    """Compile a FAUST .dsp file into a WaveOD ARM Cortex-M7 .elf module."""
    if not os.path.isfile(dsp_path):
        # Allow short name lookup inside Guitarix faust folder
        cand = os.path.join(DEFAULT_GUITARIX_FAUST, dsp_path if dsp_path.endswith('.dsp') else dsp_path + '.dsp')
        if os.path.isfile(cand):
            dsp_path = cand
        else:
            raise FileNotFoundError(f'FAUST .dsp file not found: {dsp_path}')
    dsp_path = os.path.abspath(dsp_path)
    base_name = os.path.splitext(os.path.basename(dsp_path))[0]

    faust_bin = find_faust()
    cmd = [faust_bin, '-lang', 'c', '-single', '-I', os.path.dirname(dsp_path)]
    if os.path.isdir(DEFAULT_GUITARIX_FAUST):
        cmd += ['-I', DEFAULT_GUITARIX_FAUST]
    for d in (include_dirs or []):
        cmd += ['-I', d]
    cmd.append(dsp_path)
    raw_c = run_cmd(cmd)

    params, n_in, n_out, dsp_meta_name = parse_faust_ui(raw_c)
    if n_in < 1 or n_in > 2 or n_out < 1 or n_out > 2:
        raise RuntimeError(f'Unsupported FAUST channel layout {n_in}->{n_out} (WaveOD expects mono/stereo 1..2)')

    pretty_base = ' '.join(w.capitalize() for w in re.split(r'[_\-\s]+', base_name) if w)
    # Ignore generic Guitarix metadata names like "manual" or "default"
    if dsp_meta_name and dsp_meta_name.lower() not in ('manual', 'default', 'unnamed', 'mydsp'):
        default_disp = dsp_meta_name
    else:
        default_disp = pretty_base
    disp = (name or default_disp)[:23]
    stem = clean_stem('f_' + base_name)
    menu_tag, default_cat = guess_menu(f'{base_name} {disp}', menu)
    cat = (category or default_cat)[:15]
    uid = mod_id if mod_id is not None else stable_id(f'faust:{base_name}:{disp}')

    if not out_elf:
        out_elf = os.path.join(ROOT, 'out', 'elfgen', f'{stem}.elf')

    clean_c = sanitize_faust_c(raw_c)

    param_rows = []
    apply_lines = []
    for idx, p in enumerate(params):
        nm = p['name'].replace('"', '\\"')
        opts = '0'
        if p['options']:
            joined = '\\0'.join(o.replace('"', '\\"') for o in p['options']) + '\\0'
            opts = f'"{joined}"'
        unit = f'"{p["unit"]}"' if p['unit'] else '0'
        param_rows.append(
            f'    {{ "{nm}", {_c_float(p["min"])}, {_c_float(p["max"])}, {_c_float(p["step"])}, {_c_float(p["default"])}, '
            f'{idx}, 0, 0, 0, {opts}, {unit} }},'
        )
        apply_lines.append(
            f'    dsp->{p["field"]} = wvfx_clamp(knobs[{idx}], {_c_float(p["min"])}, {_c_float(p["max"])});'
        )
    if not param_rows:
        param_rows.append('    { "Level", 0.0f, 100.0f, 1.0f, 100.0f, 0, 0, 0, 0, 0, "%.0f%%" },')

    # Channel routing glue (1->1, 1->2, 2->1, 2->2)
    if n_in == 1:
        deinterleave = '''    for (int f = 0; f < frames; f++) {
        in0[f] = 0.5f * (x[2 * f] + x[2 * f + 1]);
    }
    FAUSTFLOAT *ins[1] = { in0 };'''
    else:
        deinterleave = '''    for (int f = 0; f < frames; f++) {
        in0[f] = x[2 * f];
        in1[f] = x[2 * f + 1];
    }
    FAUSTFLOAT *ins[2] = { in0, in1 };'''

    if n_out == 1:
        outs_decl = '    FAUSTFLOAT *outs[1] = { out0 };'
        wet_lr = 'float wl = out0[f], wr = out0[f];'
    else:
        outs_decl = '    FAUSTFLOAT *outs[2] = { out0, out1 };'
        wet_lr = 'float wl = out0[f], wr = out1[f];'

    wrapper_c = f'''/* Auto-generated WaveOD .elf wrapper for FAUST "{disp}" ({base_name}.dsp) */
#include <stddef.h>
#include <stdint.h>
#include "sdk/wvfx.h"
#include "sdk/wvfx_math.h"

void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);

{clean_c}

#define FAUST_OBJ_SIZE ((uint32_t)((sizeof(mydsp) + 7u) & ~7u))
#define FAUST_IN_SDRAM (FAUST_OBJ_SIZE > 4096u)

struct faust_state {{
    mydsp *dsp;
    float bypass_mix;
    uint8_t inline_storage[FAUST_IN_SDRAM ? 8u : FAUST_OBJ_SIZE];
}};

static const struct wvfx_param faust_params[] = {{
{chr(10).join(param_rows)}
}};

static inline void faust_apply_knobs(mydsp *dsp, const float *knobs)
{{
    (void)dsp; (void)knobs;
{chr(10).join(apply_lines)}
}}

static int faust_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{{
    struct faust_state *st = (struct faust_state *)state;
    void *mem = FAUST_IN_SDRAM ? buffer : (void *)st->inline_storage;
    if (!mem)
        return WVFX_ERR_NO_MEMORY;
    memset(mem, 0, sizeof(mydsp));
    mydsp *dsp = (mydsp *)mem;
    int sr = env->rate > 0.0f ? (int)(env->rate + 0.5f) : 44100;
    initmydsp(dsp, sr);
    faust_apply_knobs(dsp, knobs);
    st->dsp = dsp;
    st->bypass_mix = 1.0f;
    return 0;
}}

static void faust_process(void *state, const struct wvfx_io *io)
{{
    struct faust_state *st = (struct faust_state *)state;
    mydsp *dsp = st->dsp;
    if (!dsp)
        return;
    int frames = io->frames;
    if (frames <= 0)
        return;
    if (frames > WVFX_MAX_FRAMES)
        frames = WVFX_MAX_FRAMES;

    float target = io->enabled ? 1.0f : 0.0f;
    if (target == 0.0f && st->bypass_mix == 0.0f)
        return;

    faust_apply_knobs(dsp, io->knobs);

    FAUSTFLOAT in0[WVFX_MAX_FRAMES], in1[WVFX_MAX_FRAMES];
    FAUSTFLOAT out0[WVFX_MAX_FRAMES], out1[WVFX_MAX_FRAMES];
    float *x = io->io;
    (void)in1; (void)out1;
{deinterleave}
{outs_decl}
    computemydsp(dsp, frames, ins, outs);

    float m = st->bypass_mix;
    float dm = wvfx_ramp_step(m, target, frames);
    for (int f = 0; f < frames; f++) {{
        m += dm;
        {wet_lr}
        if (!wvm_isfinitef(wl)) wl = 0.0f;
        if (!wvm_isfinitef(wr)) wr = 0.0f;
        if (wl > 8.0f) wl = 8.0f; else if (wl < -8.0f) wl = -8.0f;
        if (wr > 8.0f) wr = 8.0f; else if (wr < -8.0f) wr = -8.0f;
        float dl = x[2 * f], dr = x[2 * f + 1];
        x[2 * f] = dl * (1.0f - m) + wl * m;
        x[2 * f + 1] = dr * (1.0f - m) + wr * m;
    }}
    st->bypass_mix = target;
}}

const struct wvfx_desc {stem}_block = {{
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_{menu_tag}, 0x{uid:04X}),
    .menu = WVFX_{menu_tag},
    .nparams = (uint8_t)(sizeof(faust_params) / sizeof(faust_params[0])),
    .flags = 0,
    .pad = 0,
    .name = "{disp}",
    .category = "{cat}",
    .params = faust_params,
    .state_size = (uint32_t)sizeof(struct faust_state),
    .buffer_size = FAUST_IN_SDRAM ? FAUST_OBJ_SIZE : 0u,
    .init = faust_init,
    .process = faust_process,
    .poll = 0,
}};
'''

    with tempfile.TemporaryDirectory(prefix='faust_gen_') as tmp:
        c_path = os.path.join(tmp, f'{stem}.c')
        open(c_path, 'w').write(wrapper_c)
        return compile_and_link(c_path, f'{stem}_block', out_elf, is_cpp=False)
