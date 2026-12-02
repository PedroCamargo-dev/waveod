"""fwports' window (docs/fwports.md): the page in fwports/ui (Svelte, built into fwports/fwports/web by `npm run build`)
in a pywebview window, like waveod Studio's; the page calls the methods of Api (window.pywebview.api).
"""
import argparse
import os
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
WEB = os.path.join(HERE, 'web')
DEV_URL = 'http://localhost:5174'
PREFS = os.path.join(os.environ.get('APPDATA', os.path.expanduser('~')), 'fwports', 'prefs.json')


def _prefs():
    import json
    try:
        with open(PREFS, encoding='utf-8') as f:
            d = json.load(f)
        return d if isinstance(d, dict) else {}
    except (OSError, ValueError):
        return {}


def _remember(key, path):
    """the file each recipe was last read from (a card opens it again at once)"""
    import json
    d = _prefs()
    d.setdefault('files', {})[key] = path
    os.makedirs(os.path.dirname(PREFS), exist_ok=True)
    with open(PREFS, 'w', encoding='utf-8') as f:
        json.dump(d, f, indent=1)


def _deps():
    out = {}
    for m in ('capstone', 'unicorn'):
        try:
            __import__(m)
            out[m] = True
        except ImportError:
            out[m] = False
    return out


class Api:
    """What the page may call: plain data back, or an exception with a message for the user."""

    def __init__(self):
        self._window = None
        self._lock = threading.Lock()
        self._run = None                            # the conversion under way, or the last one
        self._cancel = False
        self._dir = ''

    def hello(self):
        return dict(deps=_deps(), out=os.path.join(os.path.expanduser('~'), 'Documents', 'waveod', 'fwports'))

    def recipes(self):
        """the firmware files fwports knows, a card each: unit, maker, version, SHA-256, the file's name, how many
        effects it brings, and the file it was last read from (when it is still there)"""
        from fwports import firmware as F
        files = _prefs().get('files', {})
        out = []
        for r in F.RECIPES:
            path = files.get(r['key'])
            out.append(dict(key=r['key'], name=r['name'], maker=r['maker'], version=r['version'], file=r['file'],
                            sha256=r['sha256'], new=r['new'], path=path if path and os.path.isfile(path) else None))
        return out

    # ------------------------------------------------------------------ files
    def pick_firmware(self, key=''):
        """a file dialog for a firmware file (key: the card's recipe, whose file's folder it opens in)"""
        import webview
        last = _prefs().get('files', {}).get(key) if key else None
        start = os.path.dirname(last) if last and os.path.isdir(os.path.dirname(last)) else self._dir
        r = self._window.create_file_dialog(webview.FileDialog.OPEN, directory=start,
                                            file_types=('Firmware (*.bin)', 'All files (*.*)'))
        if isinstance(r, (list, tuple)):
            r = r[0] if r else None
        if r:
            self._dir = os.path.dirname(r)
        return r or None

    def pick_folder(self, start=''):
        import webview
        r = self._window.create_file_dialog(webview.FileDialog.FOLDER, directory=start or '')
        if isinstance(r, (list, tuple)):
            r = r[0] if r else None
        return r or None

    def open_folder(self, path):
        if os.path.isdir(path):
            if sys.platform == 'win32':
                os.startfile(path)                  # noqa: S606 - the user's own folder
            else:
                import subprocess
                subprocess.Popen(['open' if sys.platform == 'darwin' else 'xdg-open', path])

    # ------------------------------------------------------------------ the firmware
    def scan(self, path):
        from fwports import job
        s = job.scan(path)
        _remember(s['key'], path)
        return s

    # ------------------------------------------------------------------ the conversion
    def convert(self, path, outdir, ids, check=True):
        """start converting the effects ids (hex strings) of path into outdir; progress() follows it"""
        with self._lock:
            if self._run and self._run['running']:
                raise RuntimeError('a conversion is under way')
            self._cancel = False
            run = self._run = dict(running=True, done=0, total=len(ids), items=[], log=[], error='', outdir=outdir,
                                   started=time.time())

        def log(t):
            run['log'].append(t)

        def item(rec, done, total):
            run['items'].append(rec)
            run['done'], run['total'] = done, total

        def work():
            from fwports import job
            try:
                job.convert(path, outdir, {int(i, 16) for i in ids}, check=bool(check), log=log, on_item=item,
                            cancel=lambda: self._cancel)
            except Exception as ex:                 # noqa: BLE001 - shown on the page
                run['error'] = str(ex) or type(ex).__name__
            finally:
                run['running'] = False
        threading.Thread(target=work, daemon=True).start()

    def progress(self):
        r = self._run
        if not r:
            return None
        return dict(r, items=list(r['items']), log=r['log'][-200:])

    def cancel(self):
        self._cancel = True


def main(argv=None):
    ap = argparse.ArgumentParser(prog='python -m fwports')
    ap.add_argument('--dev', action='store_true', help='the page from Vite\'s dev server (cd fwports/ui; npm run dev)')
    ap.add_argument('--debug', action='store_true', help='the developer tools')
    a = ap.parse_args(argv)
    try:
        import webview
    except ImportError:
        print('fwports needs pywebview: pip install pywebview', file=sys.stderr)
        return 1
    index = os.path.join(WEB, 'index.html')
    if not a.dev and not os.path.exists(index):
        print('the page is not built: cd fwports/ui; npm install; npm run build', file=sys.stderr)
        return 1
    api = Api()
    window = webview.create_window('fwports', DEV_URL if a.dev else index, js_api=api, width=1180, height=800,
                                   min_size=(900, 600), background_color='#0A0A09')
    api._window = window
    webview.start(http_server=not a.dev, debug=a.debug)
    return 0
