"""O cliente do wvlib (wvstore) contra um servidor HTTP local: lista, download e erros. Sem internet."""
import json, os, sys, threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio import i18n, wvstore  # noqa: E402
from waveod_studio.i18n import tr  # noqa: E402

i18n.set_language('pt-BR')
failed = 0
def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond

ELF = b'\x7fELF-fake'
ITEM = dict(slug='pack-test', name='Pack Test', menu='DRV', description='d', fileName='pack_test.elf',
            fileSize=len(ELF), abi=1, downloads=2, rating=dict(avg=4.5, count=1),
            author=dict(handle='dhymmy', name='Dhy'), createdAt='2026-12-06T00:00:00.000Z',
            download='/api/fx/pack-test/download')
ENVELOPE = dict(v=1, total=1, menus=dict(DRV=1), items=[ITEM])

class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.server.fail:
            self.send_response(503); self.end_headers(); return
        if self.server.slow:
            time.sleep(0.6)
        if self.path.startswith('/api/effects'):
            body = self.server.body
        elif self.path == '/api/fx/pack-test/download':
            body = self.server.elf
        elif self.path == '/api/fx/huge/download':
            body = b'\0' * (wvstore.MAX_ELF + 1)
        else:
            self.send_response(404); self.end_headers(); return
        self.send_response(200)
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)
    def log_message(self, *a):
        pass

def main():
    srv = ThreadingHTTPServer(('127.0.0.1', 0), Handler)
    srv.body, srv.elf, srv.fail, srv.slow = json.dumps(ENVELOPE).encode(), ELF, False, False
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    os.environ['WAVEOD_WVLIB_URL'] = 'http://127.0.0.1:%d' % srv.server_address[1]
    try:
        r = wvstore.list_effects()
        check(r['items'][0]['slug'] == 'pack-test' and r['menus'] == {'DRV': 1}, 'lista normalizada')
        check(r['items'][0]['rating'] == {'avg': 4.5, 'count': 1}, 'nota lida')
        check(wvstore.download('pack-test') == ELF, 'download do .elf')

        srv.fail = True
        try:
            wvstore.list_effects(); check(False, '503 levanta StoreError')
        except wvstore.StoreError as e:
            check(str(e) == tr('py.wvlib_http', status=503), '503 diz o status')
        srv.fail = False

        srv.body = b'not json'
        try:
            wvstore.list_effects(); check(False, 'JSON inválido levanta StoreError')
        except wvstore.StoreError as e:
            check(str(e) == tr('py.wvlib_answer'), 'resposta inválida diz o que houve')
        srv.body = json.dumps(ENVELOPE).encode()

        old, wvstore.TIMEOUT, srv.slow = wvstore.TIMEOUT, 0.2, True
        try:
            try:
                wvstore.list_effects(); check(False, 'timeout levanta StoreError')
            except wvstore.StoreError as e:
                check(str(e) == tr('py.wvlib_offline'), 'timeout diz fora do ar')
        finally:
            wvstore.TIMEOUT, srv.slow = old, False

        try:
            wvstore.download('huge'); check(False, 'grande demais recusa')
        except wvstore.StoreError as e:
            check(str(e) == tr('py.wvlib_too_big', max=wvstore.MAX_ELF // 1024), 'teto de 512 KB')
        try:
            wvstore.download('Bad Slug'); check(False, 'slug inválido recusa')
        except wvstore.StoreError as e:
            check(str(e) == tr('py.wvlib_bad_slug'), 'slug inválido diz o motivo')
    finally:
        srv.shutdown()
        os.environ.pop('WAVEOD_WVLIB_URL', None)
    return 0 if not failed else 1

if __name__ == '__main__':
    sys.exit(main())
