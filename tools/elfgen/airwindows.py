"""Airwindows MIT C++ -> WaveOD ARM Cortex-M7 .elf automatic converter."""
from __future__ import annotations

import os
import re
import tempfile

from .common import ROOT, clean_stem, compile_and_link, guess_menu, stable_id

SHIM_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'aw_shim')
DEFAULT_AW_SRC = os.path.join(ROOT, 'work', 'sources', 'airwindows', 'plugins', 'LinuxVST', 'src')

PARAM_LETTERS = 'ABCDEFGHIJ'


def resolve_plugin_dir(plugin_ref: str) -> tuple[str, str]:
    """Resolve a plugin name or directory path into (plugin_dir, plugin_name)."""
    if os.path.isdir(plugin_ref):
        d = os.path.abspath(plugin_ref)
        name = os.path.basename(d)
        return d, name
    cand = os.path.join(DEFAULT_AW_SRC, plugin_ref)
    if os.path.isdir(cand):
        return cand, plugin_ref
    # Case-insensitive lookup in Airwindows LinuxVST/src
    if os.path.isdir(DEFAULT_AW_SRC):
        low = plugin_ref.lower()
        for entry in os.listdir(DEFAULT_AW_SRC):
            if entry.lower() == low and os.path.isdir(os.path.join(DEFAULT_AW_SRC, entry)):
                return os.path.join(DEFAULT_AW_SRC, entry), entry
    raise FileNotFoundError(f'Airwindows plugin not found: {plugin_ref}')


def parse_airwindows(plugin_dir: str, plugin_name: str) -> dict:
    """Parse Airwindows .h, .cpp and Proc.cpp to extract class name, params, defaults and source."""
    h_path = os.path.join(plugin_dir, f'{plugin_name}.h')
    cpp_path = os.path.join(plugin_dir, f'{plugin_name}.cpp')
    proc_path = os.path.join(plugin_dir, f'{plugin_name}Proc.cpp')
    if not (os.path.isfile(h_path) and os.path.isfile(cpp_path) and os.path.isfile(proc_path)):
        raise FileNotFoundError(f'Expected {plugin_name}.h/.cpp/Proc.cpp in {plugin_dir}')

    h_src = open(h_path, 'r', encoding='utf-8', errors='replace').read()
    cpp_src = open(cpp_path, 'r', encoding='utf-8', errors='replace').read()
    proc_src = open(proc_path, 'r', encoding='utf-8', errors='replace').read()

    m_cls = re.search(r'\bclass\s+(\w+)\s*:\s*public\s+AudioEffectX', h_src)
    cls_name = m_cls.group(1) if m_cls else plugin_name

    # Parameter count
    m_num = re.search(r'\bkNumParameters\s*=\s*(\d+)', h_src)
    nparams = int(m_num.group(1)) if m_num else 0
    if nparams > 10:
        nparams = 10

    # Extract parameter names from getParameterName()
    param_names: dict[int, str] = {}
    m_gpn = re.search(r'getParameterName\s*\([^)]*\)\s*\{(.*?)\n\}', cpp_src, re.S)
    if m_gpn:
        body = m_gpn.group(1)
        for m in re.finditer(r'case\s+kParam([A-J])\s*:\s*vst_strncpy\s*\(\s*\w+\s*,\s*"([^"]*)"', body):
            idx = PARAM_LETTERS.index(m.group(1))
            param_names[idx] = m.group(2).strip() or f'Param {m.group(1)}'

    # Extract defaults from constructor (A = 0.5; B = ...)
    defaults: dict[int, float] = {}
    m_ctor = re.search(rf'\b{re.escape(cls_name)}::{re.escape(cls_name)}\s*\([^)]*\)[^{{]*\{{(.*?)\n\}}', cpp_src, re.S)
    if m_ctor:
        cbody = m_ctor.group(1)
        for i, letter in enumerate(PARAM_LETTERS[:nparams]):
            m_d = re.search(rf'(?<![A-Za-z0-9_]){letter}\s*=\s*([-+]?[0-9]*\.?[0-9]+)[fF]?\s*;', cbody)
            if m_d:
                defaults[i] = max(0.0, min(1.0, float(m_d.group(1))))

    # Extract effect display name
    m_efn = re.search(r'getEffectName\s*\([^)]*\)\s*\{[^}]*vst_strncpy\s*\([^,]+,\s*"([^"]+)"', cpp_src, re.S)
    display_name = (m_efn.group(1).strip() if m_efn else plugin_name)[:23]

    params = []
    for i in range(nparams):
        letter = PARAM_LETTERS[i]
        pname = param_names.get(i, f'Param {letter}')[:15]
        pdef = round(defaults.get(i, 0.5) * 100.0, 1)
        params.append({'index': i, 'letter': letter, 'name': pname, 'default': pdef})

    return {
        'cls': cls_name,
        'display_name': display_name,
        'params': params,
        'h_src': h_src,
        'cpp_src': cpp_src,
        'proc_src': proc_src,
    }


def _strip_method(src: str, pattern: str) -> str:
    """Remove a C++ method definition matching `pattern` up to its matching closing brace."""
    m = re.search(pattern, src)
    if not m:
        return src
    start = m.start()
    brace = src.find('{', m.end() - 1)
    if brace < 0:
        return src
    depth = 0
    i = brace
    while i < len(src):
        ch = src[i]
        if ch == '{':
            depth += 1
        elif ch == '}':
            depth -= 1
            if depth == 0:
                return src[:start] + '\n' + src[i + 1:]
        i += 1
    return src


_CPP_TOKEN_RE = re.compile(
    r'(?P<comment>//[^\n]*|/\*.*?\*/)'
    r'|(?P<str>"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\')'
    r'|(?P<pp>^[ \t]*#[^\n]*)'
    r'|(?P<hex>0[xX][0-9a-fA-F]+)'
    r'|(?P<dbl>\blong\s+double\b|\bdouble\b)'
    r'|(?P<flt>(?<![A-Za-z0-9_.])(?:\d+\.\d*(?:[eE][-+]?\d+)?|\.\d+(?:[eE][-+]?\d+)?|\d+[eE][-+]?\d+)(?![A-Za-z0-9_]))',
    re.S | re.M,
)


def _to_float32(src: str) -> str:
    """Convert Airwindows C++ double types and floating-point literals to single-precision float32."""
    def _repl(m: re.Match) -> str:
        if m.group('comment') or m.group('str') or m.group('pp') or m.group('hex'):
            return m.group(0)
        if m.group('dbl'):
            return 'float'
        tok = m.group('flt')
        if tok:
            try:
                val = float(tok)
                if val != 0.0 and abs(val) < 1e-35:
                    return '1.0e-35f' if val > 0 else '-1.0e-35f'
                if abs(val) > 3.0e38:
                    return '3.0e38f' if val > 0 else '-3.0e38f'
            except ValueError:
                pass
            return tok + 'f'
        return m.group(0)
    return _CPP_TOKEN_RE.sub(_repl, src)


def sanitize_header(h_src: str, shrink_arrays: bool = True, fast_float: bool = True) -> str:
    """Prepare Airwindows header for bare-metal Cortex-M7 (no virtuals, no vtables, float32 state/arrays)."""
    s = h_src
    s = re.sub(r'\bvirtual\s+', '', s)
    # Remove unused desktop VST2 members that waste RAM or drag std::set
    s = re.sub(r'^\s*char\s+_programName\s*\[[^\]]+\]\s*;\s*$', '', s, flags=re.M)
    s = re.sub(r'^\s*std::set\s*<[^>]+>\s*_canDo\s*;\s*$', '', s, flags=re.M)
    # Make private members accessible to wrapper if needed, and ensure public params
    s = re.sub(r'\bprivate\s*:', 'public:', s)
    # Strip processDoubleReplacing declaration (we only run processReplacing in float32)
    s = re.sub(r'^\s*void\s+processDoubleReplacing\s*\([^)]*\)\s*;\s*$', '', s, flags=re.M)
    if fast_float:
        s = _to_float32(s)
    elif shrink_arrays:
        # Convert large double delay/reverb arrays (>= 64 elements) to float to halve SDRAM footprint
        def _arr_repl(m: re.Match) -> str:
            decl_name = m.group(1)
            size_expr = m.group(2)
            try:
                sz = int(size_expr.strip())
                if sz < 64:
                    return m.group(0)
            except ValueError:
                pass
            return f'float {decl_name}[{size_expr}]'
        s = re.sub(r'\bdouble\s+(\w+)\s*\[([^\]]+)\]', _arr_repl, s)
        s = re.sub(r'\blong\s+double\b', 'double', s)
    return s


def sanitize_cpp(cpp_src: str, cls: str, fast_float: bool = True) -> str:
    """Keep constructor + setParameter/getParameter, strip desktop VST2 boilerplate and exceptions."""
    s = cpp_src
    s = re.sub(r'AudioEffect\s*\*\s*createEffectInstance\s*\([^)]*\)\s*\{[^}]*\}', '', s)
    s = re.sub(r'\bthrow\s*;', 'break;', s)
    # Strip desktop-only VST2 methods that call calloc/vst_strncpy/_canDo/_programName
    for meth in ('getChunk', 'setChunk', 'canDo', 'setProgramName', 'getProgramName',
                 'getEffectName', 'getProductString', 'getVendorString', 'getVendorVersion',
                 'getPlugCategory', 'getParameterName', 'getParameterDisplay', 'getParameterLabel'):
        s = _strip_method(s, rf'[^\n;]*\b{re.escape(cls)}::{meth}\s*\([^)]*\)\s*\{{')
    # Strip _canDo.insert(...) and vst_strncpy(_programName...) inside constructor
    s = re.sub(r'[^\n]*_canDo\.[^\n]*\n', '', s)
    s = re.sub(r'[^\n]*_programName[^\n]*\n', '', s)
    if fast_float:
        s = _to_float32(s)
    return s


def sanitize_proc(proc_src: str, cls: str, fast_float: bool = True) -> str:
    """Keep processReplacing(), strip unused processDoubleReplacing() to halve ITCM code size."""
    s = _strip_method(proc_src, rf'void\s+{re.escape(cls)}::processDoubleReplacing\s*\([^)]*\)\s*\{{')
    # Move older Airwindows function-local static noisesourceL/R into per-instance AudioEffect members
    s = re.sub(r'\bstatic\s+int\s+noisesourceL\s*=\s*[^;]+;', 'int &noisesourceL = _aw_noiseL;', s)
    s = re.sub(r'\bstatic\s+int\s+noisesourceR\s*=\s*[^;]+;', 'int &noisesourceR = _aw_noiseR;', s)
    s = re.sub(r'\bstatic\s+int\s+noisesource\s*=\s*[^;]+;', 'int &noisesource = _aw_noiseL;', s)
    # Strip `l`/`L` long-double suffix on numeric literals (never touch variable names like s3L!)
    s = re.sub(r'(?<![A-Za-z0-9_])(\d+(?:\.\d+)?(?:[eE][-+]?\d+)?)[lL]\b', r'\1', s)
    if fast_float:
        s = _to_float32(s)
    else:
        s = re.sub(r'\blong\s+double\b', 'double', s)
    return s


def build_airwindows_elf(
    plugin_ref: str,
    *,
    out_elf: str | None = None,
    menu: str | None = None,
    name: str | None = None,
    category: str | None = None,
    mod_id: int | None = None,
    shrink_arrays: bool = True,
    fast_float: bool = True,
) -> dict:
    """Convert an Airwindows MIT plugin into a WaveOD ARM Cortex-M7 .elf module."""
    plugin_dir, plugin_name = resolve_plugin_dir(plugin_ref)
    parsed = parse_airwindows(plugin_dir, plugin_name)
    cls = parsed['cls']
    disp = (name or parsed['display_name'])[:23]
    stem = clean_stem('aw_' + plugin_name)
    menu_tag, default_cat = guess_menu(plugin_name, menu)
    cat = (category or default_cat)[:15]
    uid = mod_id if mod_id is not None else stable_id(f'airwindows:{plugin_name}')

    if not out_elf:
        out_elf = os.path.join(ROOT, 'out', 'elfgen', f'{stem}.elf')

    params = parsed['params']
    param_rows = []
    for p in params:
        escaped = p['name'].replace('"', '\\"')
        param_rows.append(
            f'    {{ "{escaped}", 0.0f, 100.0f, 1.0f, {p["default"]:.1f}f, {p["index"]}, 0, 0, 0, 0, "%.0f%%" }},'
        )
    if not param_rows:
        param_rows.append('    { "Level", 0.0f, 100.0f, 1.0f, 100.0f, 0, 0, 0, 0, "%.0f%%" },')
        set_knobs_code = ''
    else:
        set_knobs_code = '\n'.join(
            f'    p->setParameter({p["index"]}, wvfx_clamp(knobs[{p["index"]}], 0.0f, 100.0f) * 0.01f);'
            for p in params
        )

    wrapper_cpp = f'''/* Auto-generated WaveOD .elf wrapper for Airwindows "{disp}" (MIT License) */
extern "C" {{
#include "sdk/wvfx.h"
}}
#include "audioeffectx.h"
#include "sanitized_plugin.h"
#include "sanitized_plugin.cpp"
#include "sanitized_proc.cpp"

/* Place instances up to 16 KB in fast internal OCRAM (state_size); huge delay/reverb buffers in SDRAM. */
static constexpr uint32_t AW_OBJ_SIZE = (uint32_t)((sizeof({cls}) + 7u) & ~7u);
static constexpr bool AW_IN_SDRAM = AW_OBJ_SIZE > 16384u;

struct aw_state {{
    {cls} *inst;
    float bypass_mix; /* 1.0 = active, 0.0 = bypassed (smooth clickless crossfade) */
    uint8_t inline_storage[AW_IN_SDRAM ? 8u : AW_OBJ_SIZE];
}};

static const struct wvfx_param aw_params[] = {{
{chr(10).join(param_rows)}
}};

static inline void aw_apply_knobs({cls} *p, const float *knobs)
{{
    (void)p; (void)knobs;
{set_knobs_code}
}}

static int aw_init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{{
    struct aw_state *st = (struct aw_state *)state;
    void *mem = AW_IN_SDRAM ? buffer : (void *)st->inline_storage;
    if (!mem)
        return WVFX_ERR_NO_MEMORY;
    memset(mem, 0, sizeof({cls}));
    {cls} *p = new (mem) {cls}(nullptr);
    p->setSampleRate(env->rate > 0.0f ? env->rate : 44100.0f);
    p->_aw_rng = 0x9e3779b9u ^ ((uint32_t)env->slot * 2654435761u);
    aw_apply_knobs(p, knobs);
    st->inst = p;
    st->bypass_mix = 1.0f;
    return 0;
}}

static void aw_process(void *state, const struct wvfx_io *io)
{{
    struct aw_state *st = (struct aw_state *)state;
    {cls} *p = st->inst;
    if (!p)
        return;
    int frames = io->frames;
    if (frames <= 0)
        return;
    if (frames > WVFX_MAX_FRAMES)
        frames = WVFX_MAX_FRAMES;

    float target = io->enabled ? 1.0f : 0.0f;
    if (target == 0.0f && st->bypass_mix == 0.0f)
        return; /* full bypass: dry signal passes untouched */

    aw_apply_knobs(p, io->knobs);

    float inL[WVFX_MAX_FRAMES], inR[WVFX_MAX_FRAMES];
    float outL[WVFX_MAX_FRAMES], outR[WVFX_MAX_FRAMES];
    float *x = io->io;
    for (int f = 0; f < frames; f++) {{
        inL[f] = x[2 * f];
        inR[f] = x[2 * f + 1];
    }}
    float *ins[2] = {{ inL, inR }};
    float *outs[2] = {{ outL, outR }};
    p->processReplacing(ins, outs, frames);

    float m = st->bypass_mix;
    float dm = wvfx_ramp_step(m, target, frames);
    for (int f = 0; f < frames; f++) {{
        m += dm;
        float wl = outL[f], wr = outR[f];
        if (!wvm_isfinitef(wl)) wl = 0.0f;
        if (!wvm_isfinitef(wr)) wr = 0.0f;
        if (wl > 8.0f) wl = 8.0f; else if (wl < -8.0f) wl = -8.0f;
        if (wr > 8.0f) wr = 8.0f; else if (wr < -8.0f) wr = -8.0f;
        x[2 * f] = inL[f] * (1.0f - m) + wl * m;
        x[2 * f + 1] = inR[f] * (1.0f - m) + wr * m;
    }}
    st->bypass_mix = target;
}}

extern "C" const struct wvfx_desc {stem}_block = {{
    WVFX_MAGIC,
    WVFX_ABI,
    WVFX_ID(WVFX_{menu_tag}, 0x{uid:04X}),
    WVFX_{menu_tag},
    (uint8_t)(sizeof(aw_params) / sizeof(aw_params[0])),
    0,
    0,
    "{disp}",
    "{cat}",
    aw_params,
    (uint32_t)sizeof(struct aw_state),
    AW_IN_SDRAM ? AW_OBJ_SIZE : 0u,
    aw_init,
    aw_process,
    nullptr,
}};
'''

    with tempfile.TemporaryDirectory(prefix='aw_gen_') as tmp:
        open(os.path.join(tmp, 'sanitized_plugin.h'), 'w').write(
            sanitize_header(parsed['h_src'], shrink_arrays, fast_float=fast_float)
        )
        # Replace #include "<Name>.h" in cpp & proc so they pick up sanitized_plugin.h
        cpp_clean = re.sub(
            rf'#include\s+"{re.escape(plugin_name)}\.h"',
            '#include "sanitized_plugin.h"',
            sanitize_cpp(parsed['cpp_src'], cls, fast_float=fast_float),
        )
        proc_clean = re.sub(
            rf'#include\s+"{re.escape(plugin_name)}\.h"',
            '#include "sanitized_plugin.h"',
            sanitize_proc(parsed['proc_src'], cls, fast_float=fast_float),
        )
        open(os.path.join(tmp, 'sanitized_plugin.cpp'), 'w').write(cpp_clean)
        open(os.path.join(tmp, 'sanitized_proc.cpp'), 'w').write(proc_clean)
        wrap_path = os.path.join(tmp, f'{stem}.cpp')
        open(wrap_path, 'w').write(wrapper_cpp)

        return compile_and_link(
            wrap_path,
            f'{stem}_block',
            out_elf,
            is_cpp=True,
            extra_includes=[SHIM_DIR, tmp],
        )
