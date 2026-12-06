# wvlib no waveod Studio — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Trazer a biblioteca do wvlib para uma aba do waveod Studio: listar, buscar, instalar um `.elf` na biblioteca do pedal e, com um clique, colocá-lo num bloco do preset atual para tocar.

**Architecture:** O wvlib ganha uma rota JSON de leitura (`GET /api/effects`) e mantém o download existente. O Studio busca pelo Python (`urllib`, sem CORS), valida com `wvlib.describe`, grava pela biblioteca existente (`_install_elfs`) e a página põe o modelo num bloco usando as edições live que já existem. Duas abas novas de código: `wvstore.py` (rede) e `wvlib.svelte.ts` + `WvlibScreen.svelte` (UI), mais a folha de confirmação compartilhada com a aba Efeitos.

**Tech Stack:** Next.js 16 App Router + Drizzle (wvlib); Python 3.10 stdlib + Svelte 5/Vite/TypeScript (Studio).

**Spec:** `docs/superpowers/specs/2026-12-05-wvlib-no-studio-design.md`

## Global Constraints

- **Studio core é só stdlib**: `urllib.request`/`urllib.error`; nada de `requests`.
- **wvlib**: nenhuma dependência nova; a rota roda em `runtime = 'nodejs'`, só leitura, sem sessão.
- **Endereço**: `WAVEOD_WVLIB_URL` (padrão `https://wvlib.vercel.app`), lido a cada chamada.
- **Limites**: timeout 8 s; `.elf` até 512 KB; JSON até 1 MB; lista até 60 itens; `q` até 80 caracteres.
- **Sem capas, login, voto, upload ou denúncia** no v1; a nota é só leitura.
- **Cinco línguas**: todo texto novo no catálogo `i18n/`; `python tools/i18n.py gen` e `check --strict` antes de entregar.
- **Identidade**: tokens de `studio/DESIGN.md`; cores/ícones dos menus; nada de cor solta no componente.
- **Instalar**: validar com `wvlib.describe`; perguntar antes de gravar; nunca trocar um bloco que o usuário não apontou.
- **Testes**: `wvlib` com vitest (`npm test`); Studio com scripts (`python tests/<nome>.py`); UI com `npm run check` e o render.

## Review Focus

1. **wvlib fora do ar, lento ou com o banco caído** — a aba mostra o cartão de erro com "Recarregar", nunca uma lista vazia nem um spinner eterno; a chamada de rede não entra na fila do pedal. (Task 3: timeout/503; Task 7: demo `?wvlib=offline`.)
2. **Arquivo que não é um módulo waveod** (`.bin` renomeado, truncado, ABI errada) — a prévia mostra o erro na folha e não oferece instalar; nada é gravado. (Task 4: ELF inválido.)
3. **Flash cheia ou módulo maior que a capacidade** — a escrita recusa com motivo, a biblioteca fica como estava e a UI diz o que houve. (Task 4: `FakePedal` com capacidade pequena.)
4. **Cadeia cheia, bloco selecionado SEND/RTN ou catálogo sem o id recém-instalado** — o módulo fica instalado, mas o toast diz "instalado, não colocado"; nunca se anuncia o bloco. (Task 7: demo com a cadeia cheia e com um SEND/RTN selecionado.)
5. **Busca sem resultado, nome longo e a décima aba em 1100 px nas cinco línguas** — estado vazio legível, sem overflow, e a barra superior cabe. (Task 7: demo 1440/1100 + `i18n check`; Task 1: `limit`/`q` clampados.)

---

## File Structure

**wvlib (`~/projects/wvlib`)**
- `lib/effects.ts` — acrescenta `description` e `abi` ao `listEffects` (a lista da API precisa deles).
- `lib/effects-api.ts` — **novo**: parser de query, mapa `EffectListItem → ApiEffect`, envelope. Puro, testável sem banco.
- `app/api/effects/route.ts` — **novo**: a rota JSON de leitura.
- `tests/effects-api.test.ts` — **novo**.
- `tests/effects-route.test.ts` — **novo** (mocks de `@/lib/effects`).
- `vitest.config.ts` — alias `@` para o vitest.

**Studio, Python (`~/projects/waveod/studio`)**
- `waveod_studio/wvstore.py` — **novo**: cliente HTTP do wvlib.
- `waveod_studio/webapp.py` — métodos `wvlib_*` e o `_install_elfs` compartilhado.
- `tests/test_wvlib_store.py` — **novo**: servidor HTTP local + `FakePedal`.

**Studio, UI (`~/projects/waveod/studio/ui`)**
- `src/lib/types.ts` — `WvlibItem`, `WvlibList`; `ModulePick` ganha `slug?`/`source?` e `path?`.
- `src/lib/api.ts` — três métodos no bridge.
- `src/lib/demo.ts` — fixture e simulação de install/preview; `?wvlib=offline`.
- `src/lib/wvlib.svelte.ts` — **novo**: estado da aba.
- `src/lib/store.svelte.ts` — `Screen` ganha `'wvlib'`; `placeModel`; demoSetup.
- `src/lib/fx.svelte.ts` — `install()` ignora picks sem `path`.
- `src/components/ModuleSheet.svelte` — **novo**: a folha compartilhada.
- `src/components/EffectsScreen.svelte` — passa a usar o `ModuleSheet`.
- `src/components/WvlibScreen.svelte` — **novo**: a aba.
- `src/components/TopBar.svelte` — a aba e o ajuste de 1100.
- `src/App.svelte` — a rota da tela.
- `i18n/<lang>/studio-media.json`, `studio-backend.json`, `studio-shell.json` — textos.

**Gerados (commitados):** `studio/ui/src/lib/i18n/strings.ts`, `studio/waveod_studio/i18n_strings.py` (e o que mais `tools/i18n.py gen` mudar).

---

### Task 1: wvlib — a forma da API, pura

**Files:**
- Modify: `lib/effects.ts:24-42` (tipo `EffectListItem`) e `lib/effects.ts:70-94` (select de `listEffects`)
- Create: `lib/effects-api.ts`
- Test: `tests/effects-api.test.ts`

**Interfaces:**
- Consumes: `EffectListItem`, `isMenu`.
- Produces:
  - `parseQuery(params: URLSearchParams): { ok: true; q: string; menu: string; limit: number } | { ok: false; error: string }`
  - `apiItem(row: EffectListItem): ApiEffect`
  - `envelope(items: ApiEffect[], total: number, menus: Record<string, number>): { v: 1; total: number; menus: Record<string, number>; items: ApiEffect[] }`
  - `type ApiEffect = { slug: string; name: string; menu: string; description: string; fileName: string; fileSize: number; abi: number; downloads: number; rating: { avg: number | null; count: number }; author: { handle: string; name: string }; createdAt: string; download: string }`

- [ ] **Step 1: Write the failing test**

```ts
// tests/effects-api.test.ts
import { describe, expect, it } from "vitest";
import { apiItem, envelope, parseQuery } from "../lib/effects-api";
import type { EffectListItem } from "../lib/effects";

const row: EffectListItem = {
  id: "x", slug: "ch1-boss", name: "CH1 BOSS", menu: "MOD", description: "Clássico Chorus Boss CH1",
  coverKey: "k", fileName: "VTG CH1.elf", fileSize: 2662, abi: 1, downloads: 0,
  createdAt: new Date("2026-12-06T00:00:00.000Z"), authorHandle: "dhymmy", authorName: "Dhy",
  ratingAvg: null, ratingCount: 0,
};

describe("parseQuery", () => {
  it("trims q and clamps limit", () => {
    expect(parseQuery(new URLSearchParams(""))).toMatchObject({ ok: true, limit: 48 });
    expect(parseQuery(new URLSearchParams("q=%20drive%20&limit=999"))).toEqual({ ok: true, q: "drive", menu: "", limit: 60 });
    expect(parseQuery(new URLSearchParams("limit=0"))).toMatchObject({ ok: true, limit: 1 });
    expect(parseQuery(new URLSearchParams("limit=abc"))).toMatchObject({ ok: true, limit: 48 });
  });
  it("keeps a valid menu and refuses an unknown one", () => {
    expect(parseQuery(new URLSearchParams("menu=MOD"))).toMatchObject({ ok: true, menu: "MOD" });
    expect(parseQuery(new URLSearchParams("menu=NOPE"))).toEqual({ ok: false, error: "menu inválido" });
  });
});

describe("apiItem", () => {
  it("maps the row to the public shape, null rating included", () => {
    const x = apiItem(row);
    expect(x.rating).toEqual({ avg: null, count: 0 });
    expect(x.author).toEqual({ handle: "dhymmy", name: "Dhy" });
    expect(x.download).toBe("/api/fx/ch1-boss/download");
    expect(x.createdAt).toBe("2026-12-06T00:00:00.000Z");
    expect(x.description).toBe("Clássico Chorus Boss CH1");
    expect(x.abi).toBe(1);
  });
});

describe("envelope", () => {
  it("wraps items with v, total and menus", () => {
    expect(envelope([apiItem(row)], 1, { MOD: 1 })).toMatchObject({ v: 1, total: 1, menus: { MOD: 1 } });
  });
});
```

- [ ] **Step 2: Run test to verify it fails**

Run: `cd ~/projects/wvlib && npm test -- tests/effects-api.test.ts`
Expected: FAIL — `lib/effects-api` has no exported `parseQuery`.

- [ ] **Step 3: Implement**

Em `lib/effects.ts`, acrescente `description: string; abi: number` ao `EffectListItem` e `description: effects.description, abi: effects.abi` ao select de `listEffects`.

Em `lib/effects-api.ts`, implemente as três funções. `parseQuery` usa `isMenu` (`./menu`), `q` = `trim().slice(0, 80)`, `limit` = o parâmetro ausente ou não finito vale 48; presente, `Number` truncado e limitado a 1..60 (`limit=0` → 1). `apiItem` converte a data com `toISOString()`, monta `rating`/`author` e `download = "/api/fx/" + row.slug + "/download"`. `envelope` devolve `{ v: 1, total, menus, items }`.

- [ ] **Step 4: Run test to verify it passes**

Run: `cd ~/projects/wvlib && npm test -- tests/effects-api.test.ts`
Expected: PASS (todos os casos).

- [ ] **Step 5: Commit**

```bash
cd ~/projects/wvlib
git add lib/effects.ts lib/effects-api.ts tests/effects-api.test.ts
git commit -m "feat(api): forma pública da lista de efeitos"
```

---

### Task 2: wvlib — `GET /api/effects`

**Files:**
- Create: `app/api/effects/route.ts`
- Test: `tests/effects-route.test.ts`
- Modify: `vitest.config.ts` (alias `@`)

**Interfaces:**
- Consumes: `parseQuery`, `apiItem`, `envelope` (Task 1); `listEffects`, `countEffects`, `menuCounts`.
- Produces: a rota responde `200` com o envelope, `400` com `{ error }` para menu inválido, `503` com `{ error }` quando o banco falha.

- [ ] **Step 1: Write the failing test**

```ts
// tests/effects-route.test.ts
import { beforeEach, describe, expect, it, vi } from "vitest";

vi.mock("@/lib/effects", () => ({ listEffects: vi.fn(), countEffects: vi.fn(), menuCounts: vi.fn() }));

import { GET } from "../app/api/effects/route";
import { listEffects, countEffects, menuCounts } from "@/lib/effects";

const row = {
  id: "x", slug: "ch1-boss", name: "CH1 BOSS", menu: "MOD", description: "d", coverKey: "k",
  fileName: "VTG CH1.elf", fileSize: 2662, abi: 1, downloads: 0, createdAt: new Date("2026-12-06T00:00:00Z"),
  authorHandle: "dhymmy", authorName: "Dhy", ratingAvg: null, ratingCount: 0,
};

beforeEach(() => {
  vi.mocked(listEffects).mockResolvedValue([row] as never);
  vi.mocked(countEffects).mockResolvedValue(1);
  vi.mocked(menuCounts).mockResolvedValue({ MOD: 1 });
});

describe("GET /api/effects", () => {
  it("returns the envelope and clamps the limit", async () => {
    const res = await GET(new Request("http://x/api/effects?menu=MOD&limit=999"));
    expect(res.status).toBe(200);
    expect(await res.json()).toMatchObject({ v: 1, total: 1, menus: { MOD: 1 } });
    expect(vi.mocked(listEffects)).toHaveBeenCalledWith({ q: "", menu: "MOD", limit: 60 });
  });
  it("refuses an unknown menu", async () => {
    const res = await GET(new Request("http://x/api/effects?menu=NOPE"));
    expect(res.status).toBe(400);
    expect(vi.mocked(listEffects)).not.toHaveBeenCalled();
  });
  it("answers 503 when the database fails", async () => {
    vi.mocked(listEffects).mockRejectedValue(new Error("db"));
    const res = await GET(new Request("http://x/api/effects"));
    expect(res.status).toBe(503);
  });
});
```

- [ ] **Step 2: Run test to verify it fails**

Run: `npm test -- tests/effects-route.test.ts`
Expected: FAIL — `app/api/effects/route` não existe (e o alias `@` ainda não resolve).

- [ ] **Step 3: Implement**

Em `vitest.config.ts`, adicione `resolve: { alias: { "@": fileURLToPath(new URL(".", import.meta.url)) } }`.

Em `app/api/effects/route.ts`:

```ts
export const runtime = "nodejs";
export const dynamic = "force-dynamic";

export async function GET(request: Request) {
  const q = parseQuery(new URL(request.url).searchParams);
  if (!q.ok) return NextResponse.json({ error: q.error }, { status: 400 });
  try {
    const [items, total, menus] = await Promise.all([
      listEffects({ q: q.q, menu: q.menu || undefined, limit: q.limit }),
      countEffects(q.q, q.menu || undefined),
      menuCounts(),
    ]);
    return NextResponse.json(envelope(items.map(apiItem), total, menus), {
      headers: { "Cache-Control": "public, s-maxage=60, stale-while-revalidate=300" },
    });
  } catch (err) {
    console.error("wvlib: GET /api/effects", err);
    return NextResponse.json({ error: "O banco de dados não respondeu." }, { status: 503 });
  }
}
```

- [ ] **Step 4: Run tests and the build**

Run: `npm test` → expected: PASS.
Run: `npm run build` → expected: exits 0 (a rota é dinâmica; sem banco o build não a executa).

- [ ] **Step 5: Commit**

```bash
cd ~/projects/wvlib
git add app/api/effects/route.ts tests/effects-route.test.ts vitest.config.ts
git commit -m "feat(api): GET /api/effects lê a biblioteca"
```

---

### Task 3: Studio — cliente `wvstore.py`

**Files:**
- Create: `waveod_studio/wvstore.py`
- Test: `tests/test_wvlib_store.py`
- Modify: `i18n/{en,pt-BR,es,de,it}/studio-backend.json` (chaves `studio.py.wvlib_*`)

**Interfaces:**
- Consumes: `tr`.
- Produces:
  - `class StoreError(RuntimeError)`
  - `list_effects(q: str = "", menu: str = "") -> dict` (`{v, total, menus, items}` normalizado)
  - `download(slug: str) -> bytes`
  - `MAX_ELF = 512 * 1024`, `MAX_JSON = 1024 * 1024`, `TIMEOUT = 8.0`, `base() -> str`

- [ ] **Step 1: Write the failing test**

```python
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
```

- [ ] **Step 2: Run test to verify it fails**

Run: `cd ~/projects/waveod/studio && python tests/test_wvlib_store.py`
Expected: FAIL — `No module named waveod_studio.wvstore`.

- [ ] **Step 3: Implement**

Antes do teste, acrescente as chaves em `i18n/*/studio-backend.json` e rode `python tools/i18n.py gen`:

| chave | en | pt-BR |
|---|---|---|
| `studio.py.wvlib_offline` | wvlib did not answer. Check the connection. | O wvlib não respondeu. Confira a conexão. |
| `studio.py.wvlib_http` | wvlib answered with an error ({status}). | O wvlib respondeu com um erro ({status}). |
| `studio.py.wvlib_answer` | wvlib sent an answer the Studio does not understand. | O wvlib mandou uma resposta que o Studio não entende. |
| `studio.py.wvlib_too_big` | The module is larger than {max} KB. | O módulo é maior que {max} KB. |
| `studio.py.wvlib_bad_slug` | Invalid effect address. | Endereço de efeito inválido. |

(es/de/it: mesmo sentido, no tom das chaves `studio.fx.*` ao lado.)

Em `waveod_studio/wvstore.py`:

```python
"""A biblioteca da comunidade (wvlib) pela sua API de leitura: a lista de efeitos e o .elf."""
import json, os, re, urllib.error, urllib.parse, urllib.request
from waveod_studio.i18n import tr

DEFAULT = 'https://wvlib.vercel.app'
TIMEOUT = 8.0
MAX_ELF = 512 * 1024
MAX_JSON = 1024 * 1024
SLUG = re.compile(r'^[a-z0-9][a-z0-9-]{0,79}$')

class StoreError(RuntimeError):
    pass

def base():
    return (os.environ.get('WAVEOD_WVLIB_URL') or DEFAULT).rstrip('/')

def _get(path, limit, too_big):
    req = urllib.request.Request(base() + path, headers={'Accept': 'application/json',
                                                         'User-Agent': 'waveod-studio/0.3'})
    try:
        with urllib.request.urlopen(req, timeout=TIMEOUT) as r:
            data = r.read(limit + 1)
    except urllib.error.HTTPError as e:
        raise StoreError(tr('py.wvlib_http', status=e.code)) from None
    except (urllib.error.URLError, TimeoutError, OSError):
        raise StoreError(tr('py.wvlib_offline')) from None
    if len(data) > limit:
        raise StoreError(tr(too_big, max=MAX_ELF // 1024))
    return data
```

`list_effects` monta a query com `urlencode`, lê com `MAX_JSON`/`py.wvlib_answer`, faz `json.loads` (erro → `py.wvlib_answer`), exige `v == 1` e `items` como lista; normaliza cada item (`slug` válido, textos cortados, inteiros/float seguros; item inválido sai) e devolve `{v: 1, total, menus, items}`. `download` valida o slug com `SLUG` (`py.wvlib_bad_slug`), lê `"/api/fx/%s/download" % urllib.parse.quote(slug, safe='')` com `MAX_ELF`/`py.wvlib_too_big` e devolve os bytes.

- [ ] **Step 4: Run test and i18n check**

Run: `python tests/test_wvlib_store.py` → expected: todos os `ok`.
Run: `cd ~/projects/waveod && python tools/i18n.py check --strict` → expected: sem erros.

- [ ] **Step 5: Commit**

```bash
cd ~/projects/waveod
git add studio/waveod_studio/wvstore.py studio/tests/test_wvlib_store.py i18n tools studio/waveod_studio/i18n_strings.py studio/ui/src/lib/i18n/strings.ts
git commit -m "feat(studio): cliente da API do wvlib"
```

---

### Task 4: Studio — `webapp.Api` instala e pré-visualiza

**Files:**
- Modify: `waveod_studio/webapp.py` (`Api.__init__`, `install_modules`, novos `wvlib_*`)
- Test: `tests/test_wvlib_store.py` (acrescenta `FakePedal` e os casos de instalação)

**Interfaces:**
- Consumes: `wvstore`, `wvlib.describe`, `Library`, `module_view`, `_lib_now`, `_written`, `_long`.
- Produces:
  - `Api.wvlib_list(q='', menu='') -> dict`
  - `Api.wvlib_preview(slug, file='') -> dict` (`module_view` + `slug`, `file`, `source`, `error`)
  - `Api.wvlib_install(slug) -> { library: dict, module: dict }`
  - `Api._install_elfs(elfs: list[bytes]) -> dict` (biblioteca, como `_library`)
  - `Api.install_modules(paths)` mantém o comportamento atual.

- [ ] **Step 1: Write the failing test (append to `tests/test_wvlib_store.py`)**

```python
import tempfile
from waveod_studio import protocol as P, webapp, wvlib
import test_pack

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
    srv.elf = elf
    api._wvlib.clear()

    small = FakePedal(capacity=512); api._pedal = small; api._wvlib.clear()
    try:
        api.wvlib_install('pack-test'); check(False, 'flash cheia recusa')
    except RuntimeError as e:
        check('KB' in str(e), 'flash cheia diz o motivo: %s' % e)
```

No `main()`, depois dos casos do cliente e antes do `finally`: `tmp = tempfile.mkdtemp(prefix='wvlib_')`; `install_cases(srv, tmp)`.

- [ ] **Step 2: Run test to verify it fails**

Run: `python tests/test_wvlib_store.py`
Expected: FAIL — `Api` has no attribute `wvlib_preview`.

- [ ] **Step 3: Implement**

Em `webapp.py`:
- import `from waveod_studio import wvstore`.
- em `Api.__init__`: `self._wvlib = {}` (cache dos últimos 4 ELFs) e um `_remember` que descarta o mais antigo.
- `wvlib_list` chama `wvstore.list_effects` e converte `StoreError` em `RuntimeError(str(e))` (é rede, não toca no pedal).
- `wvlib_preview` baixa, `WL.describe`; `LibraryError` vira `{'slug', 'file', 'error'}` (sem gravar); sucesso guarda os bytes e devolve `dict(module_view(m), slug=..., file=..., source='wvlib', error='')`.
- `wvlib_install` usa o cache (ou baixa de novo), descreve, chama `_install_elfs([elf])` e devolve `{library, module}`.
- extraia de `install_modules` o `_install_elfs(elfs)`: `_lib_now`, `lib.add` (LibraryError → `RuntimeError`), `write_library`, `_written`; `install_modules` só lê os arquivos e chama o helper.

- [ ] **Step 4: Run test to verify it passes**

Run: `python tests/test_wvlib_store.py` → expected: todos os `ok` (ou o caso de instalação pulado sem toolchain).

- [ ] **Step 5: Commit**

```bash
cd ~/projects/waveod
git add studio/waveod_studio/webapp.py studio/tests/test_wvlib_store.py
git commit -m "feat(studio): prévia e instalação de um efeito do wvlib"
```

---

### Task 5: Studio — tipos, bridge e demonstração

**Files:**
- Modify: `ui/src/lib/types.ts` (`WvlibItem`, `WvlibList`, `ModulePick`)
- Modify: `ui/src/lib/api.ts` (`Backend`, `PyApi`, `PyBackend`)
- Modify: `ui/src/lib/demo.ts` (fixture + métodos + `?wvlib=offline`)
- Modify: `ui/src/lib/fx.svelte.ts` (`install()` só com `path`)

**Interfaces:**
- Produces (no `Backend`, no `PyApi` e no `PyBackend`):
  - `wvlibList(q: string, menu: string): Promise<WvlibList>`
  - `wvlibPreview(slug: string, file: string): Promise<ModulePick>`
  - `wvlibInstall(slug: string): Promise<{ library: FxLibrary; module: FxModule }>`

- [ ] **Step 1: Add the interface and types only**

Em `types.ts`: `WvlibItem`/`WvlibList` exatamente como `ApiEffect`/envelope da Task 1, e `ModulePick = Partial<FxModule> & { path?: string; slug?: string; source?: 'file' | 'wvlib'; file: string; error: string }`.

Em `api.ts`: os três métodos no `Backend` e no `PyApi` (nomes Python `wvlib_list`, `wvlib_preview`, `wvlib_install`), sem implementar no `PyBackend`/`DemoBackend` ainda.

- [ ] **Step 2: Run check to verify it fails**

Run: `cd ~/projects/waveod/studio/ui && npm run check`
Expected: FAIL — `DemoBackend`/`PyBackend` não implementam os métodos.

- [ ] **Step 3: Implement the bridge and the demonstration**

Em `api.ts`, `PyBackend`: os três métodos chamando o `PyApi`. Importe `WvlibList`.
Em `fx.svelte.ts`, `install()`:
```ts
const paths = good.map((p) => p.path).filter((p): p is string => !!p);
if (!paths.length) return;
this.take(await studio.callLong(t('fx.writing'), (b) => b.installModules(paths)));
```
Em `demo.ts`, um fixture `WV_ITEMS` com três efeitos (BD-2 Blues U, Julia Chorus, Arena; os dois primeiros com os dados reais do site e o terceiro com descrição de demonstração marcada em comentário) e:
- `wvlibList`: filtra por `menu`/`q`, devolve `{v:1,total,menus,items}`.
- `wvlibPreview`: id `0x57000000 | (menu << 16) | 1`, `name`, `menu`, `size`, `params: []`, `slug`, `source: 'wvlib'`, `file`, `error: ''`.
- `wvlibInstall`: usa `wvlibPreview`, troca o módulo de mesmo id em `this.lib`, recalcula `used` e devolve `{library, module}`.
- No construtor/`connectBackend`, `?wvlib=offline` faz `wvlibList` rejeitar com `Error`.

- [ ] **Step 4: Run check to verify it passes**

Run: `npm run check` → expected: 0 erros.

- [ ] **Step 5: Commit**

```bash
cd ~/projects/waveod
git add studio/ui/src/lib/types.ts studio/ui/src/lib/api.ts studio/ui/src/lib/demo.ts studio/ui/src/lib/fx.svelte.ts
git commit -m "feat(studio): bridge e demonstração do wvlib"
```

---

### Task 6: Studio — a folha de confirmação compartilhada

**Files:**
- Create: `ui/src/components/ModuleSheet.svelte`
- Modify: `ui/src/components/EffectsScreen.svelte` (usa o componente; remove a folha inline)

**Interfaces:**
- Produces: `ModuleSheet` com props
  `{ picks: ModulePick[]; title: string; hint: string; hintError?: string; note?: string; installLabel: string; onInstall: () => void; onCancel: () => void }`.
- Consumes: `effects.installed`, `menuInfo`, `kb`, `t`, `tn`.

- [ ] **Step 1: Extract**

Mova de `EffectsScreen.svelte` para `ModuleSheet.svelte`: o `{#if}` do `veil`/`sheet`, a lista de picks (ícone, nome, info, novo/substitui), o hint, o rodapé e os estilos `.veil`, `.sheet`, `.ic`, `.txt`, `.state`, `.hint`, `.bad`, `.sheet footer …`. A lista usa `{#each picks as p (p.slug ?? p.path ?? p.file)}` — um pick do wvlib não tem `path`. O componente calcula `good = picks.filter(p => !p.error)`, desabilita o primário sem `good`, mostra `hintError` quando há erro e `note` quando não vazio; Escape e o foco inicial como hoje.

Em `EffectsScreen.svelte`, troque o bloco da folha por:
```svelte
{#if effects.picks}
  <ModuleSheet picks={effects.picks} title={t('fx.confirm_title')} hint={t('fx.hint')}
               hintError={t('fx.hint_errors')} installLabel={tn('fx.install_n', good.length)}
               onInstall={() => effects.install()} onCancel={() => (effects.picks = null)} />
{/if}
```

- [ ] **Step 2: Run check and build**

Run: `npm run check` → expected: 0 erros.
Run: `npm run build` → expected: exits 0.
Abra `npm run dev`, entre em Efeitos: a tela continua igual; a folha (que a demo não abre, porque não há arquivos) é exercitada pela aba wvlib na Task 7.

- [ ] **Step 3: Commit**

```bash
cd ~/projects/waveod
git add studio/ui/src/components/ModuleSheet.svelte studio/ui/src/components/EffectsScreen.svelte
git commit -m "refactor(studio): folha de confirmação compartilhada"
```

---

### Task 7: Studio — a aba wvlib

**Files:**
- Create: `ui/src/lib/wvlib.svelte.ts`
- Create: `ui/src/components/WvlibScreen.svelte`
- Modify: `ui/src/lib/store.svelte.ts` (`Screen`, `demoSetup`, `placeModel`)
- Modify: `ui/src/components/TopBar.svelte` (aba + `@media (max-width: 1260px)`)
- Modify: `ui/src/App.svelte` (render)
- Modify: `i18n/{en,pt-BR,es,de,it}/studio-media.json` + `studio-shell.json`

**Interfaces:**
- Consumes: `studio` (incl. `placeModel`), `BACKEND`, `ModuleSheet`, `menuInfo`, `MENUS`, `kb`.
- Produces:
  - `Studio.placeModel(menu: number, index: number): Promise<number>` (slot, ou `-1`)
  - `wvlib` store: `enter()`, `load()`, `search(text)`, `filter(menu)`, `preview(test)`, `install()`, `items`, `menus`, `total`, `error`, `picks`, `picked`, `test`.

- [ ] **Step 1: Write the store and the `placeModel`**

`store.svelte.ts`: `Screen` passa a incluir `'wvlib'`; `demoSetup` aceita `'wvlib'`; adicione:
```ts
/** um modelo no bloco selecionado (quando aceita modelo) ou no primeiro cell vazio; o slot, ou -1 */
async placeModel(menu: number, index: number): Promise<number> {
  const sel = this.selection;
  if (sel?.kind === 'block') {
    const b = this.rig?.blocks.find((x) => x.slot === sel.slot);
    if (b && b.kind !== 'routing') {
      await this.replaceAt(b.slot, menu, index);
      await this.select({ kind: 'block', slot: b.slot });
      return b.slot;
    }
  }
  const cell = this.firstFreeCell();
  if (cell < 0) return -1;
  const r = await this.edit(EDIT.PLACE, cell, menu, index);
  await this.refresh(true);
  if (!r || r.result < 0) return -1;
  await this.select({ kind: 'block', slot: r.result });
  return r.result;
}
```

`wvlib.svelte.ts`: os campos de estado; `enter()` carrega uma vez; `load()` usa `studio.direct((b) => b.wvlibList(q, menu))` e normaliza o tag `CLONE` do wvlib para `CLN` (o Studio usa `CLN`; sem isso um efeito Clone não acha menu nem filtro): `items.map(x => ({ ...x, menu: x.menu === 'CLONE' ? 'CLN' : x.menu }))` e o mesmo para as chaves de `menus`; guarda `items/total/menus`, escolhe o primeiro item se o atual sumiu, e o erro em `error` (com `errorText`); `search` com debounce de 250 ms; `filter`; `preview(test)` chama `studio.direct((b) => b.wvlibPreview(slug, fileName))` e põe em `picks`; `install()`:
1. `picks = null`; `callLong(t('fx.writing'), (b) => b.wvlibInstall(slug))`;
2. `studio.libraryGen++`; `studio.reloadCatalogs([menu])` (menu do `MENUS.find(m => m.tag === item.menu)`);
3. `test` falso → toast `t('fx.installed', { names: module.name })`;
4. `test` verdadeiro → `menu = MENUS.find(m => m.tag === item.menu)?.menu ?? -1`; se `menu < 0` → `t('wvlib.not_placed', …)`; acha o catálogo pelo `id` (se não achar, `studio.reloadCatalogs([menu])` uma vez mais e procura de novo); sem item → `t('wvlib.not_placed', { name, menu: menuInfo(menu).name })`; `placeModel` devolve `-1` → `t('wvlib.full', { name })`; senão garante `on` (se `!blk.on`, `studio.toggle(slot)`), seleciona e diz `t('wvlib.placed', { name })`.

- [ ] **Step 2: Write the screen**

`WvlibScreen.svelte` na estrutura do mockup aprovado:
- cabeçalho: `h1` "wvlib", subtítulo, busca (`wvlib.search`), "Recarregar" (`wvlib.load`);
- filtros: "Todos" + `MENUS.filter(m => (wvlib.menus[m.tag] ?? 0) > 0)` com contagem, `aria-current`;
- lista de 320 px, agrupada por menu (`menuInfo`), linha de 54 px com nome, `@autor`, nota e downloads; selecionada com `raised` + `inset 1px`;
- detalhe: badge do menu, nome, autor, fatos (arquivo, tamanho, ABI, downloads, nota, publicado), "Sobre este efeito", "No pedal…", aviso de terceiros, botões "Instalar" (`wvlib.preview(false)`) e "Instalar e testar" (`wvlib.preview(true)`);
- vazio, carregando e fora do ar (com "Recarregar"); none dos textos é literal — só `t`/`tn`/`num`;
- `ModuleSheet` com `title={t('wvlib.confirm_title')}`, `hint={t('wvlib.confirm_hint')}`, `note={t('wvlib.confirm_notice')}`, `installLabel={wvlib.test ? t('wvlib.install_test') : t('wvlib.install')}`.

- [ ] **Step 3: Wire the tab**

`TopBar.svelte`: acrescente `{ id: 'wvlib', label: 'tab.wvlib', ready: true }` depois de `effects`. No `@media (max-width: 1260px)`, troque por:
```css
.top { gap: 18px; }
.brand { width: auto; }
nav button { padding: 0 9px; font-size: 14px; letter-spacing: 0.05em; }
```
`App.svelte`: importe e renderize `<WvlibScreen />` para `studio.screen === 'wvlib'`.

- [ ] **Step 4: Add the texts and generate**

Em `i18n/*/studio-shell.json`: `"studio.tab.wvlib": "wvlib"`.
Em `i18n/*/studio-media.json`, as chaves abaixo (en / pt-BR; es/de/it no mesmo sentido):

| chave | en | pt-BR |
|---|---|---|
| `studio.wvlib.sub` | The community's effects, straight to the pedal | A biblioteca da comunidade, direto no pedal |
| `studio.wvlib.search` | Search name or author | Buscar nome ou autor |
| `studio.wvlib.reload` | Reload | Recarregar |
| `studio.wvlib.all` | All | Todos |
| `studio.wvlib.filters` | Filter by menu | Filtrar por menu |
| `studio.wvlib.list` | Community effects | Efeitos da comunidade |
| `studio.wvlib.loading` | Reading wvlib… | Lendo o wvlib… |
| `studio.wvlib.empty_title` | Nothing with this filter | Nada com esse filtro |
| `studio.wvlib.empty_text` | Try another menu or clear the search. | Tente outro menu ou limpe a busca. |
| `studio.wvlib.offline_title` | wvlib did not answer | O wvlib não respondeu |
| `studio.wvlib.offline_text` | Check the connection and try again. The Studio keeps working; the Efeitos tab still installs an .elf from disk. | Confira a conexão e tente de novo. O Studio continua funcionando; a aba Efeitos ainda instala um .elf escolhido do disco. |
| `studio.wvlib.by` | by | por |
| `studio.wvlib.downloads` | Downloads | Downloads |
| `studio.wvlib.rating` | Rating | Nota |
| `studio.wvlib.no_rating` | no rating | sem nota |
| `studio.wvlib.notes_one` | {n} rating | {n} nota |
| `studio.wvlib.notes_other` | {n} ratings | {n} notas |
| `studio.wvlib.published` | Published | Publicado |
| `studio.wvlib.file` | File | Arquivo |
| `studio.wvlib.size` | Size | Tamanho |
| `studio.wvlib.abi` | ABI | ABI |
| `studio.wvlib.about` | About this effect | Sobre este efeito |
| `studio.wvlib.where` | On the pedal: menu {menu}, after the original effects. The module goes into any preset. | No pedal: menu {menu}, depois dos efeitos originais. O módulo entra em qualquer preset. |
| `studio.wvlib.notice` | Third-party module. wvlib checks the format, the architecture and the WVFX descriptor — not the sound or the intention of the code. Installing it is on you. | Módulo de terceiros. O wvlib confere o formato, a arquitetura e o descritor WVFX — não o som nem a intenção do código. Instalar no pedal é por sua conta. |
| `studio.wvlib.install` | Install | Instalar |
| `studio.wvlib.install_test` | Install and try | Instalar e testar |
| `studio.wvlib.confirm_title` | Install from wvlib? | Instalar do wvlib? |
| `studio.wvlib.confirm_hint` | Writes to the pedal's flash; the sound drops for a moment. Install and try also puts the effect in an empty block of the current preset — or replaces the selected block. | Grava na flash do pedal; o som some por instantes. Instalar e testar também coloca o efeito num bloco vazio do preset atual — ou substitui o bloco selecionado. |
| `studio.wvlib.confirm_notice` | Third-party module: the Studio checks the format and the descriptor, not the sound. | Módulo de terceiros: o Studio confere o formato e o descritor, não o som. |
| `studio.wvlib.placed` | {name} in the block — just play | {name} no bloco — é só tocar |
| `studio.wvlib.full` | The chain is full: {name} was installed, but there is no free block. | A cadeia está cheia: {name} foi instalado, mas não há bloco livre. |
| `studio.wvlib.not_placed` | {name} was installed, but it did not go into a block. Open the grid and choose it in {menu}. | {name} foi instalado, mas não entrou num bloco. Abra a grade e escolha em {menu}. |

Rode `python tools/i18n.py gen` e `python tools/i18n.py check --strict`.

- [ ] **Step 5: Verify in the render**

Run: `npm run check` → 0 erros.
Run: `npm run build` → exits 0.
Run: `npm run dev` e abra:
- `http://localhost:5173/?screen=wvlib` em 1440×900 e 1100×720: a aba cabe, a lista/detalhe batem com o mockup, nenhum texto corta;
- clique "Instalar e testar": a folha abre com "novo"; confirme: o efeito entra na biblioteca da demo e num bloco, o toast diz "no bloco — é só tocar";
- `?screen=wvlib&wvlib=offline`: o cartão de fora do ar com "Recarregar";
- selecione um bloco SEND/RTN e teste: cai para um cell vazio; encha a cadeia (12 blocos) e teste: toast `wvlib.full`, nada substituído.

- [ ] **Step 6: Commit**

```bash
cd ~/projects/waveod
git add studio/ui/src/lib/wvlib.svelte.ts studio/ui/src/lib/store.svelte.ts \
        studio/ui/src/components/WvlibScreen.svelte studio/ui/src/components/TopBar.svelte studio/ui/src/App.svelte \
        studio/ui/src/lib/i18n/strings.ts studio/waveod_studio/i18n_strings.py i18n
git commit -m "feat(studio): aba wvlib com instalar e testar"
```

---

### Task 8: Verificação final

**Files:** nenhum novo (só correções que os testes apontarem).

- [ ] **Step 1: Rode tudo**

```bash
cd ~/projects/wvlib && npm test && npm run build
cd ~/projects/waveod && python tools/i18n.py check --strict
cd ~/projects/waveod/studio && python tests/test_wvlib_store.py && python tests/test_pack.py
cd ~/projects/waveod/studio/ui && npm run check && npm run build
```

Expected: vitest verde; build do wvlib e do Studio em 0; `test_wvlib_store` e `test_pack` sem `FAIL`; `i18n check --strict` sem erros.

- [ ] **Step 2: Render final**

Com `npm run dev`, confirme 1440×900 e 1100×720 em pt-BR e no idioma mais longo (`?lang=de`), a folha aberta, o vazio (busca sem resultado) e o fora do ar. Salve os prints em `docs/images/` só se o repo já guardar prints de tela; senão, descreva o que verificou.

- [ ] **Step 3: Com o pedal (quando houver)**

Com o pedal na USB: abra a aba, instale o BD-2 Blues U, clique "Instalar e testar", confirme que o bloco aparece na grade, ligado e selecionado; toque. Remova o módulo pela aba Efeitos e confirme que ele some do browser. Se não houver pedal, registre a pendência no handoff.

- [ ] **Step 4: Commit final**

Se a verificação corrigiu algo, `git add` só os arquivos alterados (o Studio, o `i18n` e este plano) e commite:

```bash
cd ~/projects/waveod
git add studio i18n docs/superpowers/plans/2026-12-06-wvlib-no-studio.md
git commit -m "test: verificação do wvlib no Studio"
```

---

## Release

- **wvlib em produção**: publicar a branch `feat/public-api` no `wvlib.vercel.app`. Enquanto isso não acontece,
  `https://wvlib.vercel.app/api/effects` responde **404**: a aba wvlib mostra o cartão de fora do ar (com o motivo
  em letra miúda embaixo do texto) e o download do `.elf` continua funcionando pela aba Efeitos.
- `WAVEOD_WVLIB_URL` pode apontar para um preview do deploy enquanto a produção não sobe (o `wvstore` usa essa
  variável como base da API).
- Com o pedal e o site no ar, repetir o "instalar e testar" da Task 8 (Passo 3): instalar, cair num bloco ligado e
  selecionado, e remover pela aba Efeitos para conferir que some do browser.

---

## Self-Review Notes

- **Cobertura da spec**: API (Tasks 1–2), cliente Python (3), backend (4), aba/estado/folha (5–7), textos (3 e 7), testes e render (8). Não há capas/login/upload — fora do escopo por decisão.
- **Consistência de tipos**: `WvlibItem` (TS) espelha `ApiEffect` (wvlib) e o envelope de `wvstore`; `ModulePick` ganha `slug?`/`source?`/`path?` nas Tasks 5–7; `placeModel` devolve slot ou `-1`, usado só na Task 7.
- **Pontos deixados ao construtor**: nomes internos do `wvstore` (helpers de normalização), textos exatos das três línguas restantes, e o fixture exato da demo (desde que os três itens existam).
