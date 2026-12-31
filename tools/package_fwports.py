"""fwports (docs/fwports.md) as an app that needs no Python, zipped for a release on its own: on Windows a folder with
fwports.exe, on macOS fwports.app (built on each system: PyInstaller does not cross-build).

    python tools/package_fwports.py OUT.zip [--keep-ui]

1. the page: fwports/ui, npm run build -> fwports/fwports/web, on waveod Studio's packages (fwports/ui has no lock
   file of its own: its node_modules is linked to studio/ui/node_modules, installed by npm ci when missing)
   (--keep-ui: the one built already);
2. PyInstaller (fwports/packaging/launcher.py): one folder (macOS: an .app), no console, the page and the tables as
   data, Unicorn's and Capstone's code and shared libraries (not unicorn.lib, a 50 MB static library); on Windows the
   executable's Control Flow Guard is cleared, as python.exe has it (no_cfg: Unicorn needs it);
3. the zip: fwports/ with the app and LEIA-ME.txt (macOS: made by ditto, which keeps the bundle's links and
   permissions).

Needs Node.js (npm), PyInstaller, pywebview, unicorn and capstone in this Python; on macOS also Pillow (the icon goes
from .ico to .icns). Work files go to work/fwports (git-ignored).
"""
import argparse
import os
import platform
import shutil
import struct
import subprocess
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
STUDIO_UI = os.path.join(ROOT, 'studio', 'ui')
FWPORTS = os.path.join(ROOT, 'fwports')
UI = os.path.join(FWPORTS, 'ui')
PKG = os.path.join(FWPORTS, 'fwports')
ICON = os.path.join(ROOT, 'studio', 'packaging', 'waveod-studio.ico')
WORK = os.path.join(ROOT, 'work', 'fwports')
NAME = 'fwports'

MAC = sys.platform == 'darwin'
LINUX = sys.platform.startswith('linux')

README = """fwports {version} (experimental)

Turns the effects of a GP-200 (V1.8.2) or Matribox II / QME-100 (V1.3.0) update file of your own into effect
modules for waveod, the open firmware for the Sonicake Matribox II Pro (QME-200). Each module is checked bit for bit
against its original. Install the modules with waveod Studio's Effects tab (Install modules...).

Open fwports.exe. No installation and no Python needed (Windows 10 or 11; the window uses Microsoft Edge WebView2,
which comes with Windows). Windows may warn that the app is from an unknown publisher (it is not signed): More
info > Run anyway.

Nothing of those firmwares comes with fwports: it reads your own copy of the update file, on your computer.

Source and documentation: https://github.com/zxmarcos/waveod (docs/fwports.md)
MIT licence; the parts from others keep their own terms (THIRD_PARTY.md in the repository; Unicorn is GPL-2.0).
"""

README_MAC = """fwports {version} for macOS (experimental)

Turns the effects of a GP-200 (V1.8.2) or Matribox II / QME-100 (V1.3.0) update file of your own into effect
modules for waveod, the open firmware for the Sonicake Matribox II Pro (QME-200). Each module is checked bit for bit
against its original. Install the modules with waveod Studio's Effects tab (Install modules...).

Drag fwports.app to Applications (or anywhere) and open it. No Python needed (macOS 11 or later, {arch}).
The app is not signed by a registered developer: the first time, right-click it > Open > Open (or allow it in
System Settings > Privacy & Security). If macOS says the app is damaged, it is the quarantine flag of the download:
run  xattr -dr com.apple.quarantine /path/to/fwports.app  once.

Nothing of those firmwares comes with fwports: it reads your own copy of the update file, on your computer.

Source and documentation: https://github.com/zxmarcos/waveod (docs/fwports.md)
MIT licence; the parts from others keep their own terms (THIRD_PARTY.md in the repository; Unicorn is GPL-2.0).
"""

README_LINUX = """fwports {version} (experimental) for Linux

Turns the effects of a GP-200 (V1.8.2) or Matribox II / QME-100 (V1.3.0) update file
of your own into effect modules for waveod, the open firmware for the Sonicake
Matribox II Pro (QME-200). Each module is checked bit for bit against its original.
Install the modules with waveod Studio's Effects tab (Install modules...).

Run ./fwports (or the launcher in this folder). No Python needed. It uses GTK 3 and
WebKit2GTK: on Debian/Ubuntu install libgtk-3-0 and libwebkit2gtk-4.1-0; on Fedora
install gtk3 and webkit2gtk4.1.

Nothing of those firmwares comes with fwports: it reads your own copy of the update
file, on your computer.

Source and documentation: https://github.com/zxmarcos/waveod (docs/fwports.md)
MIT licence; the parts from others keep their own terms (THIRD_PARTY.md in the repository; Unicorn is GPL-2.0).
"""


def run(cmd, **kw):
    print('>', ' '.join(cmd), flush=True)
    subprocess.run(cmd, check=True, **kw)


def version():
    with open(os.path.join(ROOT, 'VERSION')) as f:
        return f.read().strip()


def unicorn_lib():
    """Linux's libunicorn.so.2 is versioned, so PyInstaller's *.so collection misses it."""
    try:
        import unicorn
    except ImportError:
        return None
    lib = os.path.join(os.path.dirname(unicorn.__file__), 'lib')
    if not os.path.isdir(lib):
        return None
    for name in sorted(os.listdir(lib)):
        if name.startswith('libunicorn.so'):
            return os.path.join(lib, name)
    return None


def link_modules():
    """fwports/ui/node_modules -> studio/ui/node_modules (a junction on Windows, a symlink elsewhere)"""
    link = os.path.join(UI, 'node_modules')
    if os.path.exists(link):
        return
    if os.path.islink(link):                    # a link to nothing
        os.remove(link)
    target = os.path.join(STUDIO_UI, 'node_modules')
    if os.name == 'nt':
        import _winapi
        _winapi.CreateJunction(target, link)
    else:
        os.symlink(target, link)


def build_ui():
    npm = shutil.which('npm.cmd') or shutil.which('npm')
    if not npm:
        sys.exit('npm não encontrado: instale o Node.js')
    if not os.path.isdir(os.path.join(STUDIO_UI, 'node_modules')):
        run([npm, 'ci', '--no-audit', '--no-fund'], cwd=STUDIO_UI)
    link_modules()
    run([npm, 'run', 'build'], cwd=UI)


def no_cfg(exe):
    """clear Control Flow Guard (IMAGE_DLLCHARACTERISTICS_GUARD_CF) in the executable, as python.exe has it.
    PyInstaller's bootloader is built with /guard:cf, and in a CFG process Windows checks every longjmp's target:
    Unicorn leaves its generated code by longjmp, which Windows then ends with a fail-fast (0xC0000409,
    FAST_FAIL_INVALID_SET_OF_CONTEXT) at the first instruction it runs"""
    with open(exe, 'r+b') as f:
        b = f.read(4096)
        pe = struct.unpack_from('<I', b, 0x3C)[0]
        if b[pe:pe + 4] != b'PE\0\0':
            sys.exit('%s: não é um executável PE' % exe)
        at = pe + 24 + 70                       # the optional header's DllCharacteristics (PE32 and PE32+ alike)
        v = struct.unpack_from('<H', b, at)[0]
        f.seek(at)
        f.write(struct.pack('<H', v & ~0x4000))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('out', help='the zip to write')
    ap.add_argument('--keep-ui', action='store_true', help='use the page built already')
    a = ap.parse_args()
    if os.name != 'nt' and not MAC and not LINUX:
        sys.exit('o app é para Windows, macOS ou Linux')
    v = version()

    if not a.keep_ui:
        build_ui()
    if not os.path.exists(os.path.join(PKG, 'web', 'index.html')):
        sys.exit('a página do fwports não está gerada (fwports/fwports/web)')

    shutil.rmtree(WORK, ignore_errors=True)
    os.makedirs(WORK)
    sep = os.pathsep
    dist = os.path.join(WORK, 'dist')
    mac = ['--osx-bundle-identifier', 'waveod.fwports'] if MAC else []
    icon = [] if LINUX else ['--icon', ICON]
    linux_hidden = (['--hidden-import=gi', '--hidden-import=gi.repository.Gtk',
                     '--hidden-import=gi.repository.WebKit2'] if LINUX else [])
    uc_lib = unicorn_lib() if LINUX else None
    extra_bin = ['--add-binary', '%s%sunicorn/lib' % (uc_lib, sep)] if uc_lib else []
    run([sys.executable, '-m', 'PyInstaller', '--noconfirm', '--clean', '--windowed', '--name', NAME, *mac,
         *icon, *linux_hidden, *extra_bin,
         '--paths', FWPORTS,
         '--collect-submodules', 'fwports',
         '--add-data', '%s%sfwports/web' % (os.path.join(PKG, 'web'), sep),
         '--add-data', '%s%sfwports/data' % (os.path.join(PKG, 'data'), sep),
         *[x for m in ('unicorn', 'capstone') for x in ('--collect-submodules', m, '--collect-binaries', m)],
         '--exclude-module', 'numpy',
         '--distpath', dist, '--workpath', os.path.join(WORK, 'build'), '--specpath', WORK,
         os.path.join(FWPORTS, 'packaging', 'launcher.py')],
        cwd=WORK)                                   # not the root: its fwports/ would pass for the package

    out = os.path.abspath(a.out)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    if MAC:                                     # fwports/{fwports.app, LEIA-ME.txt}
        stage = os.path.join(WORK, 'zip', NAME)
        os.makedirs(stage)
        os.rename(os.path.join(dist, NAME + '.app'), os.path.join(stage, NAME + '.app'))
        with open(os.path.join(stage, 'LEIA-ME.txt'), 'w', encoding='utf-8') as f:
            f.write(README_MAC.format(version='v' + v,
                                      arch='Apple silicon' if platform.machine() == 'arm64' else 'Intel'))
        if os.path.exists(out):
            os.remove(out)
        run(['ditto', '-c', '-k', '--sequesterRsrc', '--keepParent', stage, out])
        print('%s: fwports v%s for macOS, %.1f MB' % (out, v, os.path.getsize(out) / 1e6))
        return
    app = os.path.join(dist, NAME)              # fwports/{fwports[.exe], _internal, LEIA-ME.txt}
    if os.name == 'nt':
        no_cfg(os.path.join(app, NAME + '.exe'))
    readme = README_LINUX if LINUX else README
    newline = '\n' if LINUX else '\r\n'
    with open(os.path.join(app, 'LEIA-ME.txt'), 'w', encoding='utf-8', newline=newline) as f:
        f.write(readme.format(version='v' + v))
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for base, _, files in os.walk(app):
            for name in files:
                full = os.path.join(base, name)
                z.write(full, os.path.join(NAME, os.path.relpath(full, app)))
    print('%s: fwports v%s, %.1f MB' % (out, v, os.path.getsize(out) / 1e6))


if __name__ == '__main__':
    main()
