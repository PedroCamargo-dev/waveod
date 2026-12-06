#!/usr/bin/env python3
"""Standalone desktop app & local API server for WaveOD ELF Generator (FAUST + Airwindows -> ARM M7 .elf)."""
from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
import threading
import traceback
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse

SELF_DIR = os.path.dirname(os.path.abspath(__file__))
TOOLS_DIR = os.path.dirname(SELF_DIR)
ROOT = os.path.dirname(TOOLS_DIR)
WORKSPACE_DIR = os.path.dirname(ROOT)

if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)
if os.path.join(ROOT, 'studio') not in sys.path:
    sys.path.insert(0, os.path.join(ROOT, 'studio'))

# Ensure Homebrew & local ATfE paths work even when launched from macOS Finder (.app bundle)
for p in ('/opt/homebrew/bin', '/usr/local/bin'):
    if os.path.isdir(p) and p not in os.environ.get('PATH', ''):
        os.environ['PATH'] = p + ':' + os.environ.get('PATH', '')
if not os.environ.get('ATFE_ROOT') and os.path.isdir(os.path.join(ROOT, 'work', 'atfe')):
    os.environ['ATFE_ROOT'] = os.path.join(ROOT, 'work', 'atfe')

import wvfx  # noqa: E402
from elfgen.airwindows import DEFAULT_AW_SRC, build_airwindows_elf  # noqa: E402
from elfgen.common import MENUS, clean_stem, compile_and_link, guess_menu, verify_elf  # noqa: E402
from elfgen.faust import DEFAULT_GUITARIX_FAUST, GUITARIX_INTERNAL_SKIP, build_faust_elf, find_faust  # noqa: E402

UI_DIR = os.path.join(SELF_DIR, 'ui')
PRESETS_DSP = os.path.join(SELF_DIR, 'presets_dsp')
PRESETS_C = os.path.join(SELF_DIR, 'presets_c')
DEFAULT_OUT_DIR = os.path.join(WORKSPACE_DIR, 'ELF Gerador Pack')
os.makedirs(DEFAULT_OUT_DIR, exist_ok=True)

# Exact menu & short description overrides for handcrafted Boutique Pro / Custom Pro presets
BOUTIQUE_META: dict[str, tuple[str, str]] = {
    'bp_cloud_shimmer': ('RVB', 'Shimmer / Cloud tipo BigSky'),
    'bp_blackhole':     ('RVB', 'Cósmico dual-polarity tipo Blackhole'),
    'bp_spring_tank':   ('RVB', 'Tanque 3 molas surf tipo 6G15'),
    'bp_micro_clouds':  ('FX',  'Granular Cloud + Freeze tipo Clouds'),
    'bp_space_echo':    ('DLY', 'Tape 3 cabeçotes + spring tipo RE-201'),
    'bp_memory_bbd':    ('DLY', 'BBD analógico modulado tipo DMM'),
    'bp_dual_delay':    ('DLY', 'Dual Ping-Pong + Dotted 8th'),
    'bp_crystal_dly':   ('DLY', 'Pitch Shimmer Delay tipo MicroPitch'),
    'bp_king_of_tone':  ('DRV', 'Dual-stage transparente tipo KOT'),
    'bp_morning_glory': ('DRV', 'Bluesbreaker dinâmico tipo Morning Glory'),
    'bp_friedman_beod': ('DRV', 'British High-Gain tipo BE-OD'),
    'bp_vintage_rat':   ('DRV', 'LM308 + Filter reverso tipo RAT'),
    'bp_timmy_od':      ('DRV', 'OD transparente Bass/Treble cut'),
    'bp_opamp_muff':    ('DRV', 'Big Muff Op-Amp parede de fuzz'),
    'bp_dimension_d':   ('MOD', 'Chorus estéreo 4 modos tipo SDD-320'),
    'bp_ce1_chorus':    ('MOD', 'Chorus/Vibrato analógico tipo CE-1'),
    'bp_univibe':       ('MOD', '4 estágios ópticos tipo Shin-Ei'),
    'bp_harmonic_trem': ('MOD', 'Tremolo Harmônico / Opto / Bias'),
    'bp_phase90':       ('MOD', 'Phaser 4 estágios Script logo'),
    'bp_cali76_comp':   ('DYN', 'FET 1176 + Dry Blend tipo Cali76'),
    'bp_la2a_opto':     ('DYN', 'Compressor Óptico T4B tipo LA-2A'),
    # Boutique Pro Vol. 2 (19 efeitos)
    'bp2_emt140_plate':      ('RVB', 'Reverb de placa de aço tipo EMT 140'),
    'bp2_bloom_verb':        ('RVB', 'Auto-Swell Bloom cinematográfico tipo NightSky'),
    'bp2_reverse_glitch':    ('DLY', 'Delay Reverso + Stutter Glitch + Rev+Oct'),
    'bp2_ep3_tape':          ('DLY', 'Tape 1 cabeçote + Pré-amp JFET tipo EP-3'),
    'bp2_oil_can_dly':       ('DLY', 'Delay tambor de óleo hipnótico tipo Adineko'),
    'bp2_h3000_micropitch':  ('MOD', 'Detune estéreo 80s/90s tipo Eventide H3000'),
    'bp2_electric_mistress': ('MOD', 'Flanger BBD + Filter Matrix tipo Mistress'),
    'bp2_vb2_vibrato':       ('MOD', 'Vibrato puro de pitch + Rise tipo VB-2W'),
    'bp2_mutron_env':        ('WAH', 'Envelope Filter funky LP/BP/HP tipo Mu-Tron'),
    'bp2_zendrive':          ('DRV', 'Overdrive Dumble ODS + Voice tipo Zendrive'),
    'bp2_blues_driver':      ('DRV', 'FET discreto dinâmico + Phat Mod tipo BD-2'),
    'bp2_ocd_mosfet':        ('DRV', 'MOSFET assimétrico HP/LP tipo Fulltone OCD'),
    'bp2_fuzz_face':         ('DRV', 'Fuzz Face Ge/Si + Voltage Sag (4.5V–9V)'),
    'bp2_velcro_fuzz':       ('DRV', 'Fuzz rasgado Gate/Comp/Stab tipo Fuzz Factory'),
    'bp2_ep_booster':        ('DRV', 'Pré-amp JFET Always-On Bright/Vintage tipo EP'),
    'bp2_oc2_octaver':       ('FX',  'Sub-Oitavador analógico -1/-2 Oct tipo OC-2'),
    'bp2_acoustic_sim':      ('FX',  'Simulador de violão 4 modos tipo Boss AC-3'),
    'bp2_sonic_exciter':     ('EQ',  'Lo Contour + Exciter harmônico tipo BBE'),
    'bp2_tight_gate':        ('DYN', 'Noise Gate ultrarrápido Smooth/Chug tipo Zuul'),
    'bp2_vocal_autotune':    ('FX',  'Auto-Tune vocal em tempo real (YIN + Escalas)'),
    'grid_slammer':     ('DRV', 'Mid-hump overdrive tipo Grid Slammer'),
    'sweet_honey':      ('DRV', 'Touch-sensitive overdrive tipo Sweet Honey'),
    'gold_centaur':     ('DRV', 'Clean-blend germanium tipo Centaur'),
    'metal_world':      ('DRV', 'High-gain scoop paramétrico'),
    'nobels_odr1x':     ('DRV', 'Spectrum + Bass Cut tipo ODR-1X'),
    'hd_hall':          ('RVB', 'Studio HD Hall reverberation'),
    'rev_gate_verb':    ('RVB', 'Reverse & Gated 80s Reverb'),
    'zita_rev':         ('RVB', 'FDN Hall estéreo de estúdio'),
    'jpverb':           ('RVB', 'Ambient Hall modulado'),
    'greyhole':         ('RVB', 'Cosmic diffused delay-verb'),
    'leslie_rotary':    ('MOD', 'Rotary Speaker Horn + Drum'),
    'vent_rotary':      ('MOD', 'Dual-rotor Boutique Rotary'),
    'lofi_vinyl':       ('MOD', 'Vinyl warble + dust tipo Warped Vinyl'),
    'mimiq_doubler':    ('MOD', 'Stereo Guitar Doubler tipo Mimiq'),
    'chrome_wah':       ('WAH', 'Inductor Wah + Auto-Wah'),
    'graphic_eq10':     ('EQ',  'Equalizador Gráfico 10 Bandas'),
    'slow_gear':        ('DYN', 'Auto-Swell violino tipo SG-1'),
    'drop_tune':        ('FX',  'Polyphonic Drop Tune tipo DigiTech Drop'),
    'freeze_pad':       ('FX',  'Sustain / Freeze infinito tipo EHX Freeze'),
    'sl2_slicer':       ('FX',  'Slicer rítmico estéreo tipo SL-2'),
    'freqout':          ('FX',  'Feedback harmônico tipo FreqOut'),
    'smart_hps':        ('FX',  'Intelligent Harmonizer diatônico'),
    'pdl_pitch':        ('FX',  'Expressive Pitch / Whammy'),
    'poly_synth':       ('FX',  'Guitar Synth polifônico tipo SY-1'),
}
MENU_ORDER = {'RVB': 0, 'DLY': 1, 'DRV': 2, 'MOD': 3, 'DYN': 4, 'WAH': 5, 'EQ': 6, 'FX': 7, 'AMP': 8, 'VOL': 9}


class AppState:
    def __init__(self) -> None:
        self.out_dir = DEFAULT_OUT_DIR
        self.window = None  # pywebview window when running as native app
        self._lock = threading.Lock()

    def env_status(self) -> dict:
        try:
            faust_bin = find_faust()
            faust_ok = True
        except Exception:
            faust_bin = None
            faust_ok = False
        atfe_ok = os.path.isfile(os.path.join(os.environ.get('ATFE_ROOT', ''), 'bin', 'clang'))
        try:
            import unicorn  # noqa: F401
            emu_ok = True
        except Exception:
            emu_ok = False
        return {
            'faust': faust_ok,
            'faust_bin': faust_bin,
            'atfe': atfe_ok,
            'emulator': emu_ok,
            'out_dir': self.out_dir,
            'menus': MENUS,
        }

    def list_boutique(self) -> list[dict]:
        """Curated WaveOD Boutique Pro & Custom Pro handcrafted C + FAUST guitar effects."""
        out: list[dict] = []
        if os.path.isdir(PRESETS_C):
            for fn in sorted(os.listdir(PRESETS_C)):
                if not fn.endswith('.c'):
                    continue
                fp = os.path.join(PRESETS_C, fn)
                stem = fn[:-2]
                src = open(fp, 'r', encoding='utf-8', errors='replace').read()
                m_sym = re.search(r'const\s+struct\s+wvfx_desc\s+(\w+)\s*=', src)
                if not m_sym:
                    continue
                sym = m_sym.group(1)
                m_name = re.search(r'\.name\s*=\s*"([^"]+)"', src)
                m_menu = re.search(r'\.menu\s*=\s*WVFX_(\w+)', src)
                m_cat = re.search(r'\.category\s*=\s*"([^"]+)"', src)
                disp_name = m_name.group(1) if m_name else ' '.join(w.capitalize() for w in stem.replace('_', ' ').split())
                menu_tag = m_menu.group(1) if (m_menu and m_menu.group(1) in MENUS) else guess_menu(disp_name)[0]
                if stem in BOUTIQUE_META:
                    menu_tag, desc = BOUTIQUE_META[stem]
                else:
                    desc = m_cat.group(1) if m_cat else 'Boutique C DSP'
                out.append({
                    'id': stem,
                    'name': disp_name,
                    'menu': menu_tag,
                    'category': m_cat.group(1) if m_cat else 'Boutique',
                    'desc': desc,
                    'path': fp,
                    'symbol': sym,
                    'kind': 'c',
                    'engine': 'C-M7',
                    'tier': 'pro2' if stem.startswith('bp2_') else ('pro' if stem.startswith('bp_') else 'custom'),
                })
        if os.path.isdir(PRESETS_DSP):
            for fn in sorted(os.listdir(PRESETS_DSP)):
                if not fn.endswith('.dsp'):
                    continue
                fp = os.path.join(PRESETS_DSP, fn)
                stem = fn[:-4]
                src = open(fp, 'r', encoding='utf-8', errors='replace').read()
                m_name = re.search(r'declare\s+name\s+"([^"]+)"', src)
                disp_name = m_name.group(1) if m_name else ' '.join(w.capitalize() for w in stem.replace('_', ' ').split())
                menu_tag, cat = guess_menu(disp_name)
                if stem in BOUTIQUE_META:
                    menu_tag, desc = BOUTIQUE_META[stem]
                else:
                    desc = f'FAUST Studio {cat}'
                out.append({
                    'id': stem,
                    'name': disp_name,
                    'menu': menu_tag,
                    'category': 'Boutique II' if stem.startswith('bp2_') else ('Boutique' if stem.startswith('bp_') else cat),
                    'desc': desc,
                    'path': fp,
                    'kind': 'faust',
                    'engine': 'FAUST',
                    'tier': 'pro2' if stem.startswith('bp2_') else ('pro' if stem.startswith('bp_') else 'custom'),
                })
        tier_ord = {'pro2': 0, 'pro': 1, 'custom': 2}
        out.sort(key=lambda it: (tier_ord.get(it['tier'], 9), MENU_ORDER.get(it['menu'], 99), it['name'].lower()))
        return out

    def list_airwindows(self) -> list[dict]:
        out = []
        if not os.path.isdir(DEFAULT_AW_SRC):
            return out
        for name in sorted(os.listdir(DEFAULT_AW_SRC), key=str.lower):
            pdir = os.path.join(DEFAULT_AW_SRC, name)
            if not os.path.isdir(pdir):
                continue
            if not os.path.isfile(os.path.join(pdir, f'{name}.h')):
                continue
            menu_tag, cat = guess_menu(name)
            out.append({'id': name, 'name': name, 'menu': menu_tag, 'category': cat, 'source': 'airwindows'})
        return out

    def list_faust(self) -> list[dict]:
        out = []
        if os.path.isdir(PRESETS_DSP):
            for fn in sorted(os.listdir(PRESETS_DSP)):
                if not fn.endswith('.dsp'):
                    continue
                stem = fn[:-4]
                menu_tag, cat = guess_menu(stem)
                pretty = ' '.join(w.capitalize() for w in stem.replace('_', ' ').split())
                out.append({
                    'id': stem,
                    'name': pretty,
                    'path': os.path.join(PRESETS_DSP, fn),
                    'menu': menu_tag,
                    'category': cat,
                    'source': 'preset',
                })
        if os.path.isdir(DEFAULT_GUITARIX_FAUST):
            for fn in sorted(os.listdir(DEFAULT_GUITARIX_FAUST), key=str.lower):
                if not fn.endswith('.dsp') or fn in GUITARIX_INTERNAL_SKIP:
                    continue
                stem = fn[:-4]
                menu_tag, cat = guess_menu(stem)
                pretty = ' '.join(w.capitalize() for w in stem.replace('_', ' ').split())
                out.append({
                    'id': stem,
                    'name': pretty,
                    'path': os.path.join(DEFAULT_GUITARIX_FAUST, fn),
                    'menu': menu_tag,
                    'category': cat,
                    'source': 'guitarix',
                })
        return out

    def list_generated(self) -> list[dict]:
        out = []
        if not os.path.isdir(self.out_dir):
            return out
        for fn in sorted(os.listdir(self.out_dir), key=str.lower):
            if not fn.endswith('.elf'):
                continue
            full = os.path.join(self.out_dir, fn)
            try:
                data = open(full, 'rb').read()
                d = wvfx.describe(data)
                menu_tag = MENUS[d['menu']] if d['menu'] < len(MENUS) else str(d['menu'])
                out.append({
                    'file': fn,
                    'path': full,
                    'name': d['name'],
                    'menu': menu_tag,
                    'id': f"{d['id']:#010x}",
                    'elf_bytes': len(data),
                    'state': d['state'],
                    'buffer': d['buffer'],
                    'params': d['params'],
                })
            except Exception as e:
                out.append({'file': fn, 'path': full, 'name': fn, 'menu': '?', 'error': str(e), 'elf_bytes': os.path.getsize(full), 'params': []})
        return out

    def pick_file(self, title: str, ext: str) -> str | None:
        if self.window is not None:
            try:
                import webview
                res = self.window.create_file_dialog(webview.FileDialog.OPEN, allow_multiple=False,
                                                      file_types=(f'{ext.upper()} (*.{ext})',))
                if res and len(res) > 0:
                    return res[0]
                return None
            except Exception:
                pass
        # Fallback to native macOS osascript dialog
        try:
            script = f'POSIX path of (choose file with prompt "{title}" of type {{"{ext}"}})'
            r = subprocess.run(['osascript', '-e', script], capture_output=True, text=True)
            if r.returncode == 0 and r.stdout.strip():
                return r.stdout.strip()
        except Exception:
            pass
        return None

    def pick_folder(self, title: str) -> str | None:
        if self.window is not None:
            try:
                import webview
                res = self.window.create_file_dialog(webview.FileDialog.FOLDER, directory=self.out_dir)
                if res and len(res) > 0:
                    return res[0]
                return None
            except Exception:
                pass
        try:
            script = f'POSIX path of (choose folder with prompt "{title}")'
            r = subprocess.run(['osascript', '-e', script], capture_output=True, text=True)
            if r.returncode == 0 and r.stdout.strip():
                return r.stdout.strip().rstrip('/')
        except Exception:
            pass
        return None


STATE = AppState()


class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        pass  # keep stdout clean

    def _send_json(self, obj: dict, code: int = 200) -> None:
        raw = json.dumps(obj, ensure_ascii=False).encode('utf-8')
        self.send_response(code)
        self.send_header('Content-Type', 'application/json; charset=utf-8')
        self.send_header('Content-Length', str(len(raw)))
        self.send_header('Cache-Control', 'no-store')
        self.end_headers()
        self.wfile.write(raw)

    def _read_json(self) -> dict:
        n = int(self.headers.get('Content-Length', '0') or '0')
        if n <= 0:
            return {}
        return json.loads(self.rfile.read(n).decode('utf-8'))

    def do_GET(self) -> None:
        path = urlparse(self.path).path
        if path == '/' or path == '/index.html':
            html = open(os.path.join(UI_DIR, 'index.html'), 'rb').read()
            self.send_response(200)
            self.send_header('Content-Type', 'text/html; charset=utf-8')
            self.send_header('Content-Length', str(len(html)))
            self.send_header('Cache-Control', 'no-store')
            self.end_headers()
            self.wfile.write(html)
            return

        if path == '/api/catalog':
            self._send_json({
                'status': STATE.env_status(),
                'boutique': STATE.list_boutique(),
                'airwindows': STATE.list_airwindows(),
                'faust': STATE.list_faust(),
                'generated': STATE.list_generated(),
            })
            return

        if path == '/api/generated':
            self._send_json({'out_dir': STATE.out_dir, 'generated': STATE.list_generated()})
            return

        if path == '/api/read-dsp':
            # Load a preset or Guitarix .dsp source into the built-in FAUST editor
            from urllib.parse import parse_qs
            qs = parse_qs(urlparse(self.path).query)
            fp = (qs.get('path') or [''])[0]
            if not fp or not os.path.isfile(fp) or not fp.endswith('.dsp'):
                self._send_json({'error': 'Arquivo .dsp inválido'}, 400)
                return
            self._send_json({'path': fp, 'name': os.path.splitext(os.path.basename(fp))[0],
                             'code': open(fp, 'r', encoding='utf-8', errors='replace').read()})
            return

        self.send_response(404)
        self.end_headers()

    def do_POST(self) -> None:
        path = urlparse(self.path).path
        try:
            body = self._read_json()

            if path == '/api/build/airwindows':
                plugin = body.get('plugin', '').strip()
                if not plugin:
                    self._send_json({'error': 'Informe o plugin Airwindows'}, 400)
                    return
                menu = body.get('menu') or None
                name = (body.get('name') or '').strip() or None
                category = (body.get('category') or '').strip() or None
                verify = bool(body.get('verify', True))
                stem = clean_stem('aw_' + (name or plugin))
                out_elf = os.path.join(STATE.out_dir, f'{stem}.elf')
                with STATE._lock:
                    info = build_airwindows_elf(plugin, out_elf=out_elf, menu=menu, name=name, category=category)
                    v = verify_elf(info['path']) if verify else None
                menu_tag = MENUS[info['menu']] if info['menu'] < len(MENUS) else str(info['menu'])
                self._send_json({
                    'ok': True,
                    'info': {
                        'path': info['path'],
                        'file': os.path.basename(info['path']),
                        'name': info['name'],
                        'menu': menu_tag,
                        'id': f"{info['id']:#010x}",
                        'elf_bytes': info['elf_bytes'],
                        'state': info['state'],
                        'buffer': info['buffer'],
                        'params': info['params'],
                    },
                    'verify': v,
                    'generated': STATE.list_generated(),
                })
                return

            if path == '/api/build/faust':
                dsp_path = (body.get('dsp_path') or '').strip()
                dsp_code = body.get('dsp_code')
                menu = body.get('menu') or None
                name = (body.get('name') or '').strip() or None
                category = (body.get('category') or '').strip() or None
                verify = bool(body.get('verify', True))

                with STATE._lock:
                    if dsp_code is not None and dsp_code.strip():
                        stem_base = clean_stem(name or 'custom_faust')
                        with tempfile.TemporaryDirectory(prefix='wvfaust_ed_') as td:
                            tmp_dsp = os.path.join(td, f'{stem_base}.dsp')
                            open(tmp_dsp, 'w', encoding='utf-8').write(dsp_code)
                            out_elf = os.path.join(STATE.out_dir, f'f_{stem_base}.elf')
                            info = build_faust_elf(tmp_dsp, out_elf=out_elf, menu=menu, name=name, category=category)
                    else:
                        if not dsp_path:
                            self._send_json({'error': 'Informe um arquivo .dsp ou código FAUST'}, 400)
                            return
                        base = os.path.splitext(os.path.basename(dsp_path))[0]
                        stem = clean_stem(base if (base.startswith('bp_') or base.startswith('bp2_')) else ('f_' + (name or base)))
                        out_elf = os.path.join(STATE.out_dir, f'{stem}.elf')
                        info = build_faust_elf(dsp_path, out_elf=out_elf, menu=menu, name=name, category=category)
                    v = verify_elf(info['path']) if verify else None

                menu_tag = MENUS[info['menu']] if info['menu'] < len(MENUS) else str(info['menu'])
                self._send_json({
                    'ok': True,
                    'info': {
                        'path': info['path'],
                        'file': os.path.basename(info['path']),
                        'name': info['name'],
                        'menu': menu_tag,
                        'id': f"{info['id']:#010x}",
                        'elf_bytes': info['elf_bytes'],
                        'state': info['state'],
                        'buffer': info['buffer'],
                        'params': info['params'],
                    },
                    'verify': v,
                    'generated': STATE.list_generated(),
                })
                return

            if path == '/api/build/c':
                c_path = (body.get('c_path') or '').strip()
                symbol = (body.get('symbol') or '').strip()
                menu = (body.get('menu') or '').strip().upper() or None
                name = (body.get('name') or '').strip() or None
                category = (body.get('category') or '').strip() or None
                verify = bool(body.get('verify', True))

                if not c_path or not os.path.isfile(c_path) or not c_path.endswith('.c'):
                    self._send_json({'error': 'Arquivo .c inválido'}, 400)
                    return
                src = open(c_path, 'r', encoding='utf-8', errors='replace').read()
                if not symbol:
                    m_sym = re.search(r'const\s+struct\s+wvfx_desc\s+(\w+)\s*=', src)
                    if not m_sym:
                        self._send_json({'error': 'Descritor wvfx_desc não encontrado no arquivo .c'}, 400)
                        return
                    symbol = m_sym.group(1)

                base = os.path.splitext(os.path.basename(c_path))[0]
                stem = clean_stem(base if (base.startswith('bp_') or base.startswith('bp2_')) else ('c_' + base))
                out_elf = os.path.join(STATE.out_dir, f'{stem}.elf')

                with STATE._lock:
                    compile_src = c_path
                    tmp_dir_ctx = None
                    try:
                        # Apply optional custom display name / menu / category edits on a temp copy
                        patched = src
                        if name:
                            safe_name = name.replace('\\', '').replace('"', '')[:23]
                            patched = re.sub(r'(\.name\s*=\s*)"[^"]*"', rf'\1"{safe_name}"', patched, count=1)
                        if menu and menu in MENUS:
                            patched = re.sub(r'(\.menu\s*=\s*)WVFX_\w+', rf'\1WVFX_{menu}', patched, count=1)
                        if category:
                            safe_cat = category.replace('\\', '').replace('"', '')[:15]
                            patched = re.sub(r'(\.category\s*=\s*)"[^"]*"', rf'\1"{safe_cat}"', patched, count=1)
                        if patched != src:
                            tmp_dir_ctx = tempfile.TemporaryDirectory(prefix='wvc_ed_')
                            compile_src = os.path.join(tmp_dir_ctx.name, os.path.basename(c_path))
                            open(compile_src, 'w', encoding='utf-8').write(patched)
                        info = compile_and_link(compile_src, symbol, out_elf, is_cpp=False)
                    finally:
                        if tmp_dir_ctx is not None:
                            tmp_dir_ctx.cleanup()
                    v = verify_elf(info['path']) if verify else None

                data = open(info['path'], 'rb').read()
                desc = wvfx.describe(data)
                menu_tag = MENUS[desc['menu']] if desc['menu'] < len(MENUS) else str(desc['menu'])
                self._send_json({
                    'ok': True,
                    'info': {
                        'path': info['path'],
                        'file': os.path.basename(info['path']),
                        'name': desc['name'],
                        'menu': menu_tag,
                        'id': f"{desc['id']:#010x}",
                        'elf_bytes': len(data),
                        'state': desc['state'],
                        'buffer': desc['buffer'],
                        'params': desc['params'],
                    },
                    'verify': v,
                    'generated': STATE.list_generated(),
                })
                return

            if path == '/api/verify':
                elf_path = body.get('elf_path', '')
                if not elf_path or not os.path.isfile(elf_path):
                    self._send_json({'error': 'Arquivo .elf não encontrado'}, 400)
                    return
                with STATE._lock:
                    data = open(elf_path, 'rb').read()
                    info = wvfx.describe(data)
                    v = verify_elf(elf_path)
                menu_tag = MENUS[info['menu']] if info['menu'] < len(MENUS) else str(info['menu'])
                self._send_json({
                    'ok': True,
                    'info': {
                        'path': elf_path,
                        'file': os.path.basename(elf_path),
                        'name': info['name'],
                        'menu': menu_tag,
                        'id': f"{info['id']:#010x}",
                        'elf_bytes': len(data),
                        'state': info['state'],
                        'buffer': info['buffer'],
                        'params': info['params'],
                    },
                    'verify': v,
                })
                return

            if path == '/api/pack':
                elfs = body.get('elf_paths') or []
                lib_name = (body.get('lib_name') or 'WaveOD_Custom_Pack.bin').strip()
                if not lib_name.endswith('.bin'):
                    lib_name += '.bin'
                valid = [p for p in elfs if os.path.isfile(p) and p.endswith('.elf')]
                if not valid:
                    self._send_json({'error': 'Selecione pelo menos um arquivo .elf'}, 400)
                    return
                out_bin = os.path.join(STATE.out_dir, os.path.basename(lib_name))
                cmd = [sys.executable, os.path.join(TOOLS_DIR, 'wvfx.py'), 'lib', out_bin] + valid
                r = subprocess.run(cmd, capture_output=True, text=True)
                if r.returncode != 0:
                    self._send_json({'error': (r.stderr or r.stdout).strip()}, 500)
                    return
                self._send_json({'ok': True, 'path': out_bin, 'count': len(valid), 'bytes': os.path.getsize(out_bin)})
                return

            if path == '/api/delete-elf':
                elf_path = body.get('elf_path', '')
                if elf_path and os.path.abspath(elf_path).startswith(os.path.abspath(STATE.out_dir)) and elf_path.endswith('.elf'):
                    if os.path.isfile(elf_path):
                        os.remove(elf_path)
                self._send_json({'ok': True, 'generated': STATE.list_generated()})
                return

            if path == '/api/pick-dsp':
                fp = STATE.pick_file('Escolha um arquivo FAUST (.dsp)', 'dsp')
                if not fp:
                    self._send_json({'cancelled': True})
                    return
                code = open(fp, 'r', encoding='utf-8', errors='replace').read()
                self._send_json({'path': fp, 'name': os.path.splitext(os.path.basename(fp))[0], 'code': code})
                return

            if path == '/api/pick-elf':
                fp = STATE.pick_file('Escolha um módulo WaveOD (.elf) para validar', 'elf')
                if not fp:
                    self._send_json({'cancelled': True})
                    return
                self._send_json({'path': fp})
                return

            if path == '/api/pick-folder':
                d = STATE.pick_folder('Escolha a pasta de saída dos arquivos .elf')
                if not d:
                    self._send_json({'cancelled': True})
                    return
                os.makedirs(d, exist_ok=True)
                STATE.out_dir = d
                self._send_json({'out_dir': STATE.out_dir, 'generated': STATE.list_generated()})
                return

            if path == '/api/open-output':
                target = body.get('path') or STATE.out_dir
                if os.path.isfile(target):
                    subprocess.Popen(['open', '-R', target])
                else:
                    os.makedirs(STATE.out_dir, exist_ok=True)
                    subprocess.Popen(['open', STATE.out_dir])
                self._send_json({'ok': True})
                return

            self._send_json({'error': 'Rota desconhecida'}, 404)
        except Exception as e:
            self._send_json({'error': str(e), 'trace': traceback.format_exc()[-800:]}, 500)


def main() -> None:
    ap = argparse.ArgumentParser(description='WaveOD ELF Generator Desktop App')
    ap.add_argument('--server-only', action='store_true', help='Run local HTTP server without opening pywebview')
    ap.add_argument('--port', type=int, default=0, help='HTTP port (0 = automatic)')
    a = ap.parse_args()

    srv = ThreadingHTTPServer(('127.0.0.1', a.port), Handler)
    port = srv.server_address[1]
    url = f'http://127.0.0.1:{port}/'
    t = threading.Thread(target=srv.serve_forever, daemon=True)
    t.start()

    if a.server_only:
        print(f'WaveOD ELF Generator server ready at {url}', flush=True)
        try:
            t.join()
        except KeyboardInterrupt:
            pass
        return

    try:
        import webview
        win = webview.create_window(
            'WaveOD ELF Generator MOD',
            url,
            width=1260,
            height=780,
            min_size=(1020, 640),
            background_color='#0d0d0c',
        )
        STATE.window = win
        webview.start()
    except Exception:
        import webbrowser
        print(f'Abrindo no navegador: {url}', flush=True)
        webbrowser.open(url)
        try:
            t.join()
        except KeyboardInterrupt:
            pass
    finally:
        srv.shutdown()


if __name__ == '__main__':
    main()
