"""waveod Studio as an app that needs no Python, zipped for a release: on Windows a folder with waveod-studio.exe,
on macOS waveod-studio.app (built on each system: PyInstaller does not cross-build).

    python tools/package_studio.py OUT.zip [--clonefit PATH] [--keep-ui]

1. the interface: studio/ui, npm ci + npm run build -> studio/waveod_studio/web, and fwports' (fwports/ui ->
   fwports/fwports/web, on the Studio's node_modules: the same packages) (--keep-ui: the ones built already);
2. the NAM -> Clone converter: tools/clonefit built by tools/wvbuild.py (clang++), or --clonefit an existing one;
3. PyInstaller: one folder (macOS: an .app), no console, the icon, the interface and the fonts as data, the
   converter beside the app's files (waveod_studio/clonefit.py finds it there), and fwports (docs/fwports.md) with
   its page, its tables, Unicorn and Capstone: the same executable runs it with --fwports (packaging/launcher.py);
   on Windows the executable's Control Flow Guard is cleared, as python.exe has it (no_cfg: Unicorn needs it);
4. the zip: waveod-studio/ with the app and LEIA-ME.txt (macOS: made by ditto, which keeps the bundle's links and
   permissions).

Needs Node.js (npm), PyInstaller, pywebview, sounddevice (re-amping: PortAudio comes with it), unicorn and capstone
(fwports) in this Python, and clang++ unless --clonefit; on macOS also Pillow
(the icon goes from .ico to .icns). The window is WebView2 on Windows (part of Windows 10 and 11) and WebKit on
macOS; the pedal's MIDI is winmm or CoreMIDI (usb/htmidi.py, usb/coremidi.py). Work files go to work/studio
(git-ignored).
"""
import argparse
import os
import shutil
import subprocess
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import wvbuild                                                      # noqa: E402

STUDIO = os.path.join(ROOT, 'studio')
UI = os.path.join(STUDIO, 'ui')
PKG = os.path.join(STUDIO, 'waveod_studio')
FWPORTS = os.path.join(ROOT, 'fwports')
FW_UI = os.path.join(FWPORTS, 'ui')
FW_PKG = os.path.join(FWPORTS, 'fwports')
WORK = os.path.join(ROOT, 'work', 'studio')
NAME = 'waveod-studio'

MAC = sys.platform == 'darwin'

README = """waveod Studio {version}

The PC app of waveod, the open firmware for the Sonicake Matribox II Pro (QME-200).

Open waveod-studio.exe. No installation and no Python needed (Windows 10 or 11; the window uses Microsoft
Edge WebView2, which comes with Windows). Windows may warn that the app is from an unknown publisher (it is
not signed): More info > Run anyway.

Connect the pedal by USB with the waveod firmware installed; close the stock PC editor first, it holds the
pedal's MIDI port.

fwports (experimental) comes with it: Effects > Effects from other firmware... turns the effects of a GP-200 or
Matribox II (QME-100) update file of your own into modules for the pedal (docs/fwports.md in the repository).

Source, firmware and documentation: https://github.com/zxmarcos/waveod
MIT licence; the parts from others keep their own terms (THIRD_PARTY.md in the repository).
"""

README_MAC = """waveod Studio {version} for macOS

The PC app of waveod, the open firmware for the Sonicake Matribox II Pro (QME-200).

Drag waveod-studio.app to Applications (or anywhere) and open it. No Python needed (macOS 11 or later, Apple
silicon). The app is not signed by a registered developer: the first time, right-click it > Open > Open (or allow
it in System Settings > Privacy & Security). If macOS says the app is damaged, it is the quarantine flag of the
download: run  xattr -dr com.apple.quarantine /path/to/waveod-studio.app  once.

Connect the pedal by USB with the waveod firmware installed; macOS sees it as a MIDI device (no driver).

fwports (experimental) comes with it: Effects > Effects from other firmware... turns the effects of a GP-200 or
Matribox II (QME-100) update file of your own into modules for the pedal (docs/fwports.md in the repository).

Source, firmware and documentation: https://github.com/zxmarcos/waveod
MIT licence; the parts from others keep their own terms (THIRD_PARTY.md in the repository).
"""


def run(cmd, **kw):
    print('>', ' '.join(cmd), flush=True)
    subprocess.run(cmd, check=True, **kw)


def version():
    with open(os.path.join(ROOT, 'VERSION')) as f:
        return f.read().strip()


def build_ui():
    npm = shutil.which('npm.cmd') or shutil.which('npm')
    if not npm:
        sys.exit('npm não encontrado: instale o Node.js')
    run([npm, 'ci', '--no-audit', '--no-fund'], cwd=UI)
    run([npm, 'run', 'build'], cwd=UI)
    link_modules()
    run([npm, 'run', 'build'], cwd=FW_UI)


def no_cfg(exe):
    """clear Control Flow Guard (IMAGE_DLLCHARACTERISTICS_GUARD_CF) in the app's executable, as python.exe has it.
    PyInstaller's bootloader is built with /guard:cf, and in a CFG process Windows checks every longjmp's target:
    Unicorn (fwports' emulator) leaves its generated code by longjmp, which Windows then ends with a fail-fast
    (0xC0000409, FAST_FAIL_INVALID_SET_OF_CONTEXT) at the first instruction it runs"""
    import struct
    with open(exe, 'r+b') as f:
        b = f.read(4096)
        pe = struct.unpack_from('<I', b, 0x3C)[0]
        if b[pe:pe + 4] != b'PE\0\0':
            sys.exit('%s: não é um executável PE' % exe)
        at = pe + 24 + 70                       # the optional header's DllCharacteristics (PE32 and PE32+ alike)
        v = struct.unpack_from('<H', b, at)[0]
        f.seek(at)
        f.write(struct.pack('<H', v & ~0x4000))


def link_modules():
    """fwports/ui/node_modules -> studio/ui/node_modules (a junction on Windows, a symlink elsewhere): fwports' page
    is built with the same packages as the Studio's and has no lock file of its own"""
    link = os.path.join(FW_UI, 'node_modules')
    if os.path.exists(link):
        return
    if os.path.islink(link):                    # a link to nothing
        os.remove(link)
    target = os.path.join(UI, 'node_modules')
    if os.name == 'nt':
        import _winapi
        _winapi.CreateJunction(target, link)
    else:
        os.symlink(target, link)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('out', help='the zip to write')
    ap.add_argument('--clonefit', help='a converter already built (default: build it with tools/wvbuild.py)')
    ap.add_argument('--keep-ui', action='store_true', help='use the interface built already')
    a = ap.parse_args()
    if os.name != 'nt' and not MAC:
        sys.exit('o app é para Windows ou macOS')
    v = version()

    if not a.keep_ui:
        build_ui()
    if not os.path.exists(os.path.join(PKG, 'web', 'index.html')):
        sys.exit('a interface não está gerada (studio/waveod_studio/web)')
    if not os.path.exists(os.path.join(FW_PKG, 'web', 'index.html')):
        sys.exit('a página do fwports não está gerada (fwports/fwports/web)')
    clonefit = os.path.abspath(a.clonefit) if a.clonefit else wvbuild.clonefit(quiet=False)

    shutil.rmtree(WORK, ignore_errors=True)
    os.makedirs(WORK)
    sep = os.pathsep
    mac = ['--osx-bundle-identifier', 'waveod.studio'] if MAC else []
    run([sys.executable, '-m', 'PyInstaller', '--noconfirm', '--clean', '--windowed', '--name', NAME, *mac,
         '--icon', os.path.join(STUDIO, 'packaging', 'waveod-studio.ico'),
         '--paths', STUDIO, '--paths', FWPORTS,
         '--add-data', '%s%swaveod_studio/web' % (os.path.join(PKG, 'web'), sep),
         '--add-data', '%s%swaveod_studio/fonts' % (os.path.join(PKG, 'fonts'), sep),
         '--collect-submodules', 'fwports',
         '--add-data', '%s%sfwports/web' % (os.path.join(FW_PKG, 'web'), sep),
         '--add-data', '%s%sfwports/data' % (os.path.join(FW_PKG, 'data'), sep),
         *[x for m in ('unicorn', 'capstone')                  # code and shared library, not unicorn.lib (50 MB)
           for x in ('--collect-submodules', m, '--collect-binaries', m)],
         '--add-binary', '%s%s.' % (clonefit, sep),
         '--exclude-module', 'numpy',          # sounddevice (re-amping) needs it only for its NumPy streams
         '--distpath', os.path.join(WORK, 'dist'), '--workpath', os.path.join(WORK, 'build'),
         '--specpath', WORK,
         os.path.join(STUDIO, 'packaging', 'launcher.py')],
        cwd=WORK)                                   # not the root: its fwports/ would pass for the package

    out = os.path.abspath(a.out)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    if MAC:                                     # waveod-studio/{waveod-studio.app, LEIA-ME.txt}
        stage = os.path.join(WORK, 'zip', NAME)
        os.makedirs(stage)
        os.rename(os.path.join(WORK, 'dist', NAME + '.app'), os.path.join(stage, NAME + '.app'))
        with open(os.path.join(stage, 'LEIA-ME.txt'), 'w', encoding='utf-8') as f:
            f.write(README_MAC.format(version='v' + v))
        if os.path.exists(out):
            os.remove(out)
        run(['ditto', '-c', '-k', '--sequesterRsrc', '--keepParent', stage, out])
        print('%s: waveod Studio v%s for macOS, %.1f MB' % (out, v, os.path.getsize(out) / 1e6))
        return
    app = os.path.join(WORK, 'dist', NAME)
    no_cfg(os.path.join(app, NAME + '.exe'))
    with open(os.path.join(app, 'LEIA-ME.txt'), 'w', encoding='utf-8', newline='\r\n') as f:
        f.write(README.format(version='v' + v))
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for base, _, files in os.walk(app):
            for name in files:
                full = os.path.join(base, name)
                z.write(full, os.path.join(NAME, os.path.relpath(full, app)))
    print('%s: waveod Studio v%s, %.1f MB' % (out, v, os.path.getsize(out) / 1e6))


if __name__ == '__main__':
    main()
