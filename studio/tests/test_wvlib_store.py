"""O cliente do wvlib (wvstore) contra um servidor HTTP local: lista, download e erros, e o `webapp.Api` que
pré-visualiza e instala um efeito no pedal (um pedal de Python). Sem internet."""
import json, os, sys, tempfile, threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio import i18n, protocol as P, webapp, wvlib, wvstore  # noqa: E402
from waveod_studio.i18n import tr  # noqa: E402
import test_pack  # noqa: E402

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
        try:
            self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError):
            pass                    # the client gave up first (the timeout case): not an error of the server
    def log_message(self, *a):
        pass

class FakePedal:
    def __init__(self, capacity=0x10000):
        self.lib, self.writes, self.capacity = wvlib.Library(), [], capacity
    def library_info(self):
        return dict(offset=0, capacity=self.capacity, total=0, crc=0)
    def library(self, progress=None):
        return wvlib.Library(list(self.lib.modules))
    def write_library(self, img, progress=None):
        if len(img) > self.capacity:
            raise P.PedalError(tr('py.lib_too_big', size=len(img) // 1024, capacity=self.capacity // 1024))
        self.writes.append(bytes(img))
        self.lib = wvlib.Library.parse(img)
    def close(self):
        pass

def install_cases(srv, tmp):
    elf = test_pack.module_elf(tmp)
    if elf is None:
        print('     (sem toolchain: instalação pulada)')
        return
    srv.elf = elf
    webapp.Api._watch = lambda self: None
    api = webapp.Api()
    fake = FakePedal(); api._pedal = fake

    p = api.wvlib_preview('pack-test', 'pack_test.elf')
    check(p['error'] == '' and p['slug'] == 'pack-test' and p['file'] == 'pack_test.elf', 'prévia lê o descritor')
    check(p['menu'] == 3 and p['id'], 'prévia traz menu e id: %s' % p.get('hex'))

    r = api.wvlib_install('pack-test')
    check(r['module']['id'] == p['id'] and r['library']['modules'][0]['id'] == p['id'], 'instala e devolve a biblioteca')
    check(len(fake.writes) == 1 and wvlib.Library.parse(fake.writes[0]).find(p['id']) is not None, 'gravou o módulo')

    srv.elf = b'not an elf'
    api._wvlib.clear()
    bad = api.wvlib_preview('pack-test', 'x.elf')
    check(bool(bad['error']), 'ELF inválido volta com erro, sem gravar')

    # a download cut short: the ELF header is there, the sections are not; struct.error must not escape
    srv.elf = b'\x7fELF' + b'\0' * 48
    api._wvlib.clear()
    cut = api.wvlib_preview('pack-test', 'cut.elf')
    check(bool(cut['error']) and len(fake.writes) == 1, 'ELF truncado volta com erro, sem gravar')
    srv.elf = elf
    api._wvlib.clear()

    small = FakePedal(capacity=2048); api._pedal = small; api._wvlib.clear()
    try:
        api.wvlib_install('pack-test'); check(False, 'flash cheia recusa')
    except RuntimeError as e:
        check('KB' in str(e), 'flash cheia diz o motivo: %s' % e)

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

        tmp = tempfile.mkdtemp(prefix='wvlib_')
        install_cases(srv, tmp)
    finally:
        srv.shutdown()
        os.environ.pop('WAVEOD_WVLIB_URL', None)
    return 0 if not failed else 1

if __name__ == '__main__':
    sys.exit(main())
