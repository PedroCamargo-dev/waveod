# Copiar/colar bloco entre presets · Plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Dar ao waveod Studio um clipboard de bloco — copiar modelo, estado e knobs do preset editado e colar num preset armazenado sem trocar o preset ativo — e um atalho “Duplicar” para presets.

**Architecture:** O merge do bloco acontece no backend Python sobre o `.wvp` (`GET` → decodifica → altera chunks → `PUT`), silencioso e sem firmware novo; a colagem no preset ativo usa os `EDIT_*` existentes. A interface ganha menu de contexto na grade, botão no painel e botão no detalhe do preset.

**Tech Stack:** Python 3 (waveod_studio, testes em script), Svelte 5 + TypeScript, `tools/i18n.py` para o catálogo.

**Spec:** `docs/superpowers/specs/2026-12-03-copiar-colar-bloco-design.md`

## Global Constraints

- Nenhuma mudança de firmware ou protocolo: a escrita usa `GET`/`PUT` (protocolo 15).
- O merge nunca toca em links `MIDI`: neles `slot` é o canal (0..15), não um slot de bloco.
- `PUT` só com destino **não** ativo; o preset ativo usa os `EDIT_*` (edição viva, suja, salvável).
- Preset vazio = `origin == 2` (`PRESET_EMPTY`); preset válido de cadeia vazia (`MAIN.count 0`, sem `SLOT`) é aceito.
- Clip sempre com 15 posições de knob (0..14); knobs finitos.
- Split / Path B / Merge (`kind === 'routing'`) e blocos `missing` não podem ser copiados nem colados.
- Todo texto de interface vem do catálogo `i18n/`, nas cinco línguas; `python3 tools/i18n.py check --strict` limpo.
- Sem dependências novas. TypeScript estrito (`npm run check`).
- Não tocar no arquivo não rastreado `menu_drives.png.png`.

## Review Focus

1. **Link MIDI com `slot` = canal:** uma colagem que reaproveita o slot 3 não pode apagar o link `MIDI CC` do canal 3. Teste na Task 2.
2. **Lugar vazio × preset de cadeia vazia:** `origin 2` é recusado; `MAIN.count 0` com `origin 0/1` aceita o bloco no slot 0. Teste na Task 2.
3. **Mesmo modelo repetido no destino:** substitui o primeiro na ordem da cadeia, sem criar um segundo. Teste na Task 2.
4. **Clip malformado:** knobs com tamanho ≠ 15, `NaN`, `menu` fora de 0..15, `on` inválido. Teste na Task 2.
5. **Destino ativo com edições não salvas:** o backend recusa; a interface desvia para o caminho vivo. Teste na Task 2 e comportamento na Task 5.
6. **Bloco desligado copiado:** o estado `on = 0` chega ao destino; a cena ativa reflete isso. Teste na Task 2.
7. **Roteamento e missing:** copiar/colar recusado, com item desabilitado na interface. Teste na Task 2 e Task 6.
8. **Cadeia cheia e catálogo ausente:** nada é escrito e a mensagem é clara. Teste na Task 2.
9. **`GET` normaliza o preset:** bloco de módulo ausente já não aparece; documentar no teste do emulador (Task 8) e não prometer ressuscitá-lo.
10. **Bloco sem parâmetros carregados:** `copyBlock` busca antes de copiar, para o clip não sair vazio. Verificação na Task 5.

---

## Estrutura de arquivos

| Arquivo | Responsabilidade |
|---|---|
| `studio/waveod_studio/wvpreset.py` | setters de chunk: `MAIN`, `SLOT`, `ROUTE.cell`, `QK`, `EXP`, `CTRL` |
| `studio/waveod_studio/blockpaste.py` | regra pura de colagem (mesmo modelo / acrescentar) e guards |
| `studio/waveod_studio/webapp.py` | RPC `paste_block` (fino, sob `_call`) |
| `studio/tests/test_block_paste.py` | testes puros do formato, do merge e dos guards |
| `studio/ui/src/lib/types.ts` | `BlockClip`, `BlockPaste` |
| `studio/ui/src/lib/api.ts` | `pasteBlock` / `paste_block` |
| `studio/ui/src/lib/demo.ts` | demonstração da colagem e do “Duplicar” |
| `studio/ui/src/lib/store.svelte.ts` | clipboard, colagem viva/armazenada, duplicar |
| `studio/ui/src/lib/menus.ts` | ícones `copy` e `paste` |
| `studio/ui/src/components/BlockMenu.svelte` | menu de contexto do bloco |
| `studio/ui/src/components/Grid.svelte` | botão direito e alvo do `Ctrl+V` |
| `studio/ui/src/components/ParamPanel.svelte` | botão “Copiar” |
| `studio/ui/src/components/PresetDetail.svelte` | “Colar bloco”, dica e “Duplicar” |
| `studio/ui/src/App.svelte` | `Ctrl+C` / `Ctrl+V` |
| `i18n/<lang>/studio-presets.json`, `studio-backend.json` | textos novos, cinco línguas |
| `studio/tests/test_emulator.py` | verificação contra o firmware no emulador |

---

### Task 1: Setters de chunk no `wvpreset`

**Files:**
- Modify: `studio/waveod_studio/wvpreset.py`
- Test: `studio/tests/test_block_paste.py` (criar)

**Interfaces:**
- Produces:
  - `Preset.set_main(m: dict) -> None` (volume, pan, bpm, fx_loop, exp_group, count, order)
  - `Preset.set_slot(slot: int, on: int, menu: int, index: int, id: int, knobs: list[float]) -> None`
  - `Preset.set_route_cell(slot: int, cell: int) -> None`
  - `Preset.forget_qk(slot: int) -> None`
  - `Preset.forget_exp(slot: int) -> None`
  - `Preset.set_ctrl_column(slot: int) -> None`

- [ ] **Step 1: Escrever os testes que falham**

Criar `studio/tests/test_block_paste.py` no estilo dos testes existentes (`check()`, `main()`, sem pytest):

```python
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio import i18n, wvpreset as WP   # noqa: E402
i18n.set_language('pt-BR')
failed = 0
def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what)); failed += not cond

def main():
    p = WP.Preset()
    p.set_main(dict(volume=42, pan=-3, bpm=140, fx_loop=1, exp_group=1, count=2, order=[1, 4] + [-1] * 10))
    q = WP.Preset.decode(p.encode())
    check(q.main() == dict(volume=42, pan=-3, bpm=140, fx_loop=1, exp_group=1, count=2, order=[1, 4]),
          'MAIN ida e volta')
    p.set_slot(3, 0, 8, 5, 0x12345678, [float(i) for i in range(15)])
    q = WP.Preset.decode(p.encode())
    s = next(x for x in q.slots() if x.slot == 3)
    check(s.on == 0 and s.menu == 8 and s.index == 5 and s.id == 0x12345678 and s.knobs == [float(i) for i in range(15)],
          'SLOT com 15 knobs e estado desligado')
    p.set_chunk(99, b'abc')                      # um chunk que o wvpreset não conhece
    p.set_slot(3, 1, 8, 5, 0x12345678, [1.0] * 15)
    q = WP.Preset.decode(p.encode())
    check(q.chunk(99) == b'abc', 'chunk desconhecido preservado')
    check(len([x for x in q.slots() if x.slot == 3]) == 1, 'set_slot não duplica o SLOT')
```

Acrescentar as asserções de `ROUTE.cell`, `QK`, `EXP` e `CTRL` construindo os chunks com `set_chunk` e lendo os bytes de volta:

```python
    route = struct.pack('<4b12b6B', 0, 1, 1, 4, *([-1] * 12), *([50] * 6))
    p.set_chunk(WP.ROUTE, route); p.set_route_cell(3, 7)
    check(struct.unpack_from('<b', p.chunk(WP.ROUTE), 4 + 3)[0] == 7, 'ROUTE.cell escrito')
    p.set_chunk(WP.QK, struct.pack('<3b3b', 3, 1, -1, 0, 0, 0)); p.forget_qk(3)
    check(struct.unpack('<3b3b', p.chunk(WP.QK)) == (-1, 1, -1, 0, 0, 0), 'QK do slot esquecido')
    exp = bytearray(90)
    for n in range(9): struct.pack_into('<bbff', exp, n * 10, 3, 2, 0.0, 10.0)
    p.set_chunk(WP.EXP, bytes(exp)); p.forget_exp(3)
    check(struct.unpack_from('<bbff', p.chunk(WP.EXP), 30) == (-1, 0, 0.0, 100.0), 'EXP do slot esquecido')
    ctrl = bytearray(60); ctrl[3] = 1; ctrl[12 + 3] = 1
    p.set_chunk(WP.CTRL, bytes(ctrl)); p.set_ctrl_column(3)
    check(p.chunk(WP.CTRL)[3] == 0 and p.chunk(WP.CTRL)[15] == 0, 'coluna do CTRL zerada')
```

- [ ] **Step 2: Rodar e ver falhar**

Run: `cd studio && python3 tests/test_block_paste.py`
Expected: FAIL/erro `AttributeError: 'Preset' object has no attribute 'set_main'`.

- [ ] **Step 3: Implementar os setters em `wvpreset.py`**

`set_main` reescreve o chunk `MAIN` com `<BbHBBB12b`; `set_slot` remove os chunks `SLOT` cujo primeiro byte é `slot` e acrescenta `<BBbhIB` + 15 floats (zeros se faltar); `set_route_cell` altera `body[4+slot]` do `ROUTE` (no-op sem chunk); `forget_qk` zera `target[i] == slot` e `param[i]`; `forget_exp` limpa as 9 entradas `<bbff>` com `slot == slot` para `(-1, 0, 0.0, 100.0)`; `set_ctrl_column` zera `body[c*12+slot]` para `c` 0..4.

- [ ] **Step 4: Rodar e ver passar**

Run: `cd studio && python3 tests/test_block_paste.py`
Expected: todas as linhas `ok`, `failed == 0` (o `main` termina com `sys.exit(1 if failed else 0)`).

- [ ] **Step 5: Commit**

```bash
git add studio/waveod_studio/wvpreset.py studio/tests/test_block_paste.py
git commit -m "feat(studio): setters de chunk do preset para colar bloco"
```

---

### Task 2: Regra de colagem e RPC `paste_block`

**Files:**
- Create: `studio/waveod_studio/blockpaste.py`
- Modify: `studio/waveod_studio/webapp.py` (import e método `paste_block`)
- Test: `studio/tests/test_block_paste.py` (estender)

**Interfaces:**
- Consumes: `Preset.set_*` da Task 1; `waveod_studio.controls` (`Link`, `Table`, `PARAM`, `BLOCK`, `MIDI`); `waveod_studio.i18n.tr`.
- Produces: `blockpaste.paste(p, index: int, clip: dict) -> dict` com `{"slot": int, "replaced": bool}`. `p` precisa de `get(index)`, `put(index, data)`, `rig()`, `catalog(menu)`. `webapp.Api.paste_block(index, block)` delega a ele.

- [ ] **Step 1: Escrever o teste que falha (mesmo modelo + guards)**

No `test_block_paste.py`, criar um pedal falso e um helper de preset:

```python
class Fake:
    def __init__(self, pr, origin=0, active=99, catalog=None):
        self.data = pr.encode(); self.origin = origin; self.active = active
        self.catalog_items = catalog or []; self.puts = []
    def get(self, index): return self.origin, self.data
    def put(self, index, data): self.data = data; self.puts.append(index)
    def rig(self): return {'index': self.active}
    def catalog(self, menu): return self.catalog_items

def clip(menu=8, index=5, id_=0x1234, on=1):
    return dict(menu=menu, index=index, id=id_, on=on, knobs=[float(i) for i in range(15)])
```

Testar: destino com o mesmo `id` em dois slots → substitui o primeiro da cadeia, `replaced is True`, `slot` certo, knobs trocados, e **todos** os links (inclusive MIDI/PARAM/BLOCK) intactos; `origin=2` recusado; `active == index` recusado; catálogo `routing`/`missing` recusado; cadeia cheia recusada; clip com `knobs` de 14 ou `NaN` recusado; `on=0` preservado.

- [ ] **Step 2: Rodar e ver falhar**

Run: `cd studio && python3 tests/test_block_paste.py`
Expected: erro `ModuleNotFoundError: waveod_studio.blockpaste` (ou `AttributeError`).

- [ ] **Step 3: Implementar `blockpaste.paste` (mesmo modelo + guards)**

Ordem: valida `index` 0..239 → `origin, data = p.get(index)` → `origin == 2` → `p.rig()['index'] == index` → valida o clip (`menu` 0..15, `knobs` 15 finitos, `on` 0/1) → procura o item em `p.catalog(menu)` por `id` (fallback `index`) e recusa `kind in ('routing', 'missing')` → decodifica `WP.Preset` → procura o mesmo modelo em `pr.chain()` (`menu` e `id`; fallback `index` quando `id == 0`) → `pr.set_slot(...)` com os knobs do clip → `p.put(index, pr.encode())`. Erros com `RuntimeError(tr('py.block_paste_*'))`.

Em `webapp.py`:

```python
def paste_block(self, index, block):
    """o bloco copiado (menu, index, id, on, knobs[15]) no preset armazenado `index`; dict(slot, replaced).
    Nunca no preset ativo (a interface usa os EDIT_*)."""
    i, clip = int(index), dict(block or {})
    return self._call(lambda p: BP.paste(p, i, clip))
```

- [ ] **Step 4: Rodar e ver passar o mesmo modelo**

Run: `cd studio && python3 tests/test_block_paste.py`
Expected: os casos de mesmo modelo e guards `ok`.

- [ ] **Step 5: Escrever os testes que falham (acrescentar + limpeza)**

Destino com slot 3 vazio, `MAIN.count 0` e `origin 0/1`, `ROUTE.cell[3] = 5`, cena com params do slot 3, `CONTROLS` com link MIDI de canal 3, link `PARAM` slot 3 e link `BLOCK` slot 3, `QK`/`EXP`/`CTRL` apontando para o slot 3. Depois de colar um modelo novo:
- `replaced is False`, `slot == 3`, `MAIN.count == 1`, `order[0] == 3`, `ROUTE.cell[3] == -1`;
- o link MIDI continua, os links `PARAM`/`BLOCK` do slot 3 somem;
- `QK`/`EXP`/`CTRL` limpos, cena com o bit do slot conforme o `on` copiado, `params` do slot 3 removidos;
- preset legado (`CTRL`/`FS`, sem `CONTROLS`) continua válido e a coluna `CTRL` zerada;
- cadeia cheia com 12 slots recusada; chunk desconhecido preservado.

- [ ] **Step 6: Rodar e ver falhar**

Run: `cd studio && python3 tests/test_block_paste.py`
Expected: os novos casos `FAIL` (o merge ainda não acrescenta).

- [ ] **Step 7: Implementar o caminho de acrescentar**

`blockpaste.paste`, sem mesmo modelo: primeiro slot 0..11 sem `SLOT` (senão `py.block_paste_full`); `set_slot`; `set_main` com `order + [slot]` e `count + 1` (sem chunk `MAIN`, usar os padrões: volume 50, pan 0, BPM 120, FX loop 0, EXP 0, `count 0`, `order [-1]*12`); `set_route_cell(slot, -1)`; se houver `SCENES`, remover params do slot e ajustar o bit nas 4 cenas; se houver `CONTROLS`, remover só `slot == slot` com ação `PARAM`/`BLOCK`; `forget_qk`, `forget_exp`, `set_ctrl_column`; `p.put`.

- [ ] **Step 8: Rodar e ver passar**

Run: `cd studio && python3 tests/test_block_paste.py`
Expected: todas as linhas `ok`.

Verificar também que o RPC existe e importa:

Run: `cd studio && python3 -c "from waveod_studio import webapp; assert hasattr(webapp.Api, 'paste_block')"`
Expected: sem saída.

- [ ] **Step 9: Commit**

```bash
git add studio/waveod_studio/blockpaste.py studio/waveod_studio/webapp.py studio/tests/test_block_paste.py
git commit -m "feat(studio): colar bloco num preset armazenado"
```

---

### Task 3: Tipos, API e demonstração

**Files:**
- Modify: `studio/ui/src/lib/types.ts`
- Modify: `studio/ui/src/lib/api.ts`
- Modify: `studio/ui/src/lib/demo.ts`
- Verify: `cd studio/ui && npm run check`

**Interfaces:**
- Produces: `BlockClip { menu, index, id, on, knobs: number[], name }`; `BlockPaste { slot: number; replaced: boolean }`; `Backend.pasteBlock(index, block): Promise<BlockPaste>`; `PyApi.paste_block(index, block)`; `DemoBackend.pasteBlock`.

- [ ] **Step 1: Adicionar os tipos**

Em `types.ts`, `BlockClip` e `BlockPaste` exatamente como na spec (knobs de 15 posições).

- [ ] **Step 2: Ligar a API**

Em `Backend` e `PyApi`, `pasteBlock` ↔ `paste_block`; em `PyBackend`, `pasteBlock(index, block) { return this.api.paste_block(index, block); }`.

- [ ] **Step 3: Implementar na demonstração**

Em `demo.ts`: extrair `private rigAt(index)` (cache ou clone de `FIX.rigs[src]`/`empty`) e usar em `cur()`; guardar um overlay `private pastedDetails = new Map<number, PresetDetail>()` consultado por `preset()`; `pasteBlock(index, block)` recusa o ativo, encontra o mesmo modelo (troca knobs/on no rig do destino) ou o primeiro slot livre (acrescenta bloco, `order`, cena, `cell`), atualiza o overlay/detalhe e devolve `{slot, replaced}`.

- [ ] **Step 4: Verificar**

Run: `cd studio/ui && npm run check`
Expected: sem erros.

- [ ] **Step 5: Commit**

```bash
git add studio/ui/src/lib/types.ts studio/ui/src/lib/api.ts studio/ui/src/lib/demo.ts
git commit -m "feat(studio): API e demonstração da colagem de bloco"
```

---

### Task 4: Catálogo i18n

**Files:**
- Modify: `i18n/en/studio-presets.json`, `i18n/pt-BR/studio-presets.json`, `i18n/es/studio-presets.json`, `i18n/de/studio-presets.json`, `i18n/it/studio-presets.json`
- Modify: `i18n/*/studio-backend.json`
- Generated: `studio/ui/src/lib/i18n/strings.ts`, `studio/waveod_studio/i18n_strings.py`

**Interfaces:**
- Produces: as chaves usadas pelas Tasks 5–7 (`t('grid.copy_block')`, etc.).

- [ ] **Step 1: Acrescentar as chaves nas cinco línguas**

Textos de referência (inglês), chaves completas `studio.*` no JSON; a interface usa sem o prefixo:

| Chave | Inglês |
|---|---|
| `studio.grid.copy_block` | Copy block |
| `studio.grid.copy_block_title` | Copy this block's effect and settings |
| `studio.grid.paste_block` | Paste block |
| `studio.grid.paste_block_title` | Paste “{name}” here in the chain |
| `studio.params.copy_block` | Copy |
| `studio.params.copy_block_title` | Copy the block with its current settings |
| `studio.preset.duplicate` | Duplicate |
| `studio.preset.duplicate_title` | Copy this preset into the first empty slot |
| `studio.preset.paste_block` | Paste block |
| `studio.preset.paste_block_title` | Paste “{name}” into {label} |
| `studio.preset.paste_will_replace` | Will replace “{block}” |
| `studio.preset.paste_will_add` | Will go to the end of the chain |
| `studio.preset.paste_on_live` | On the active preset: it becomes an edit; save to keep it |
| `studio.store.block_copied` | Block “{name}” copied from {label} |
| `studio.store.block_pasted` | Block “{name}” pasted into {label} |
| `studio.store.block_pasted_replaced` | “{name}” settings pasted over “{block}” in {label} |
| `studio.store.block_pasted_live` | Block “{name}” pasted into {label}; save to keep it |
| `studio.store.block_paste_full` | The chain of {label} already has 12 blocks |
| `studio.store.block_paste_empty` | {label} is empty: nothing to paste into |
| `studio.store.block_paste_missing` | “{name}” is not in this pedal's effect library |
| `studio.store.block_copy_routing` | Split, Path B and Merge are not effects: they cannot be copied |
| `studio.store.duplicated` | Preset duplicated into {label} |
| `studio.store.duplicate_full` | There is no empty slot to duplicate into |
| `studio.py.block_paste_active` | This is the active preset: paste uses the live edit and you save afterwards. |
| `studio.py.block_paste_empty` | Slot {label} is empty. |
| `studio.py.block_paste_full` | The chain of {label} already has 12 blocks. |
| `studio.py.block_paste_missing` | The copied effect is not in this pedal's library. |
| `studio.py.block_paste_routing` | Split, Path B and Merge are not effects: they cannot be copied. |
| `studio.py.block_clip_bad` | The copied block is incomplete or invalid. |

Traduzir para pt-BR, es, de e it mantendo os placeholders (`{name}`, `{label}`, `{block}`). O texto
de pt-BR segue o tom do resto do arquivo (“bloco”, “cadeia”, “preset”).

- [ ] **Step 2: Gerar e checar**

Run: `python3 tools/i18n.py gen && python3 tools/i18n.py check --strict`
Expected: `gen` reescreve os arquivos gerados; `check` sem erros.

- [ ] **Step 3: Commit**

```bash
git add i18n studio/ui/src/lib/i18n/strings.ts studio/waveod_studio/i18n_strings.py
git commit -m "i18n(studio): textos de copiar/colar bloco e duplicar preset"
```

---

### Task 5: Estado do Studio (clipboard e ações)

**Files:**
- Modify: `studio/ui/src/lib/store.svelte.ts`
- Verify: `cd studio/ui && npm run check`

**Interfaces:**
- Consumes: `BlockClip` (Task 3); `Backend.pasteBlock` (Task 3); `EDIT`, `stepped`, `isVacant`, `presetLabel` já existentes.
- Produces:
  - `blockClip = $state<BlockClip | null>(null)`
  - `copyBlock(slot?: number): Promise<void>`
  - `pasteBlockLive(auto?: boolean): Promise<void>`
  - `pasteBlockInto(index: number): Promise<void>`
  - `duplicatePreset(src: number): Promise<void>`

- [ ] **Step 1: `copyBlock`**

Garante `paramsFor === slot` (senão `fetchParams`), recusa `kind === 'routing'`/`'missing'` com `t('store.block_copy_routing')`, monta `knobs[15]` (zeros; `knobs[p.knob] = p.value`), guarda `menu/index/id/on/name` e mostra `t('store.block_copied', {name, label: presetLabel(rig.index)})`.

- [ ] **Step 2: `pasteBlockLive(auto = false)`**

Sem clip, sai. Com `auto`, ignora a seleção. Sem `auto`: célula selecionada → `EDIT_PLACE`; bloco selecionado → `EDIT_REPLACE` (qualquer modelo); senão automático: mesmo modelo em `rig.blocks` (primeiro na ordem) → `EDIT_REPLACE`; senão `firstFreeCell()` → `EDIT_PLACE`; sem célula → `t('store.block_paste_full')`. Depois do `edit`, `refresh(true)`, `backend.block(slot)` e, para cada parâmetro, `edit(EDIT.PARAM, slot, p.k, 0, stepped(p, clip.knobs[p.knob]), true)`; `EDIT.ON` com `clip.on`; `refresh(true)`; `select({kind:'block', slot})`; toast `t('store.block_pasted_live', ...)`.

- [ ] **Step 3: `pasteBlockInto(index)`**

Sem clip, sai. Se `index === rig?.index` → `pasteBlockLive(true)`. Se `isVacant(presets[index])` → `t('store.block_paste_empty')`. Senão `change` com `backend.pasteBlock(index, $state.snapshot(clip))`; ao voltar `{slot, replaced}`, `forget([index])`, relê o detalhe se `picked === index`, e mostra `block_pasted` ou `block_pasted_replaced` conforme `replaced`.

- [ ] **Step 4: `duplicatePreset(src)`**

Primeiro índice `isVacant`; sem nenhum → `t('store.duplicate_full')`. Se `rig?.index === src` → `save(dst)` (leva edições vivas e Controles); senão `copyPreset(src, dst)`. `picked = dst`; toast `t('store.duplicated', {label: presetLabel(dst)})`.

- [ ] **Step 5: Verificar**

Run: `cd studio/ui && npm run check`
Expected: sem erros de tipo.

- [ ] **Step 6: Commit**

```bash
git add studio/ui/src/lib/store.svelte.ts
git commit -m "feat(studio): clipboard de bloco, colagem e duplicar preset"
```

---

### Task 6: Ícones, menu de contexto, grade e atalhos

**Files:**
- Modify: `studio/ui/src/lib/menus.ts`
- Create: `studio/ui/src/components/BlockMenu.svelte`
- Modify: `studio/ui/src/components/Grid.svelte`
- Modify: `studio/ui/src/components/ParamPanel.svelte`
- Modify: `studio/ui/src/App.svelte`
- Verify: `cd studio/ui && npm run check`

**Interfaces:**
- Consumes: `studio.copyBlock`, `studio.pasteBlockLive`, `studio.blockClip`, `studio.selectedBlock`.
- Produces: `BlockMenu` com props `{ x: number; y: number; onclose: () => void }`; ícones `copy` e `paste`.

- [ ] **Step 1: Ícones**

Acrescentar `copy` e `paste` ao `ICONS` em `menus.ts`, no traço 24×24 do resto (dois retângulos sobrepostos e uma prancheta, por exemplo).

- [ ] **Step 2: `BlockMenu.svelte`**

Menu compacto posicionado em `x/y`, com “Copiar bloco”, “Colar bloco” (desabilitado sem `blockClip`), “Ligar/desligar” e “Remover”; `Esc` e clique fora fecham; setas navegam. Copiar chama `studio.copyBlock()` e fecha; colar chama `studio.pasteBlockLive()`.

- [ ] **Step 3: Grade**

Em `Grid.svelte`, `oncontextmenu` no bloco: `preventDefault`, seleciona o bloco (para os parâmetros carregarem) e abre `BlockMenu` nas coordenadas do ponteiro. Blocos `routing`/`missing` mostram “Copiar bloco” desabilitado.

- [ ] **Step 4: Painel**

Em `ParamPanel.svelte`, botão “Copiar” (ícone `copy`) ao lado de “Microfone”/“Remover”; escondido em `routing`/`missing`; `onclick={() => studio.copyBlock()}`.

- [ ] **Step 5: Atalhos**

Em `App.svelte` (`key`), na tela `grid` e sem input: `Ctrl/Cmd+C` → `copyBlock()`; `Ctrl/Cmd+V` → `pasteBlockLive()`, com `preventDefault`. Não capturar com diálogo/progresso/editor de controles abertos.

- [ ] **Step 6: Verificar**

Run: `cd studio/ui && npm run check`
Expected: sem erros. No modo demonstração: botão direito na grade abre o menu; copiar mostra o toast; `Ctrl+V` cola no ponto selecionado.

- [ ] **Step 7: Commit**

```bash
git add studio/ui/src/lib/menus.ts studio/ui/src/components/BlockMenu.svelte studio/ui/src/components/Grid.svelte studio/ui/src/components/ParamPanel.svelte studio/ui/src/App.svelte
git commit -m "feat(studio): menu e atalhos de copiar/colar bloco"
```

---

### Task 7: Detalhe do preset (colar e duplicar)

**Files:**
- Modify: `studio/ui/src/components/PresetDetail.svelte`
- Verify: `cd studio/ui && npm run check`

**Interfaces:**
- Consumes: `studio.blockClip`, `studio.pasteBlockInto`, `studio.duplicatePreset`, `d.blocks`.

- [ ] **Step 1: Calcular a dica**

Com `blockClip` e o detalhe `d`: se existe bloco com `menu/id` iguais, `paste_will_replace` com o nome dele; senão `paste_will_add`. Se o preset é o ativo, `paste_on_live`.

- [ ] **Step 2: Rodapé**

Acrescentar “Colar bloco” (desabilitado sem clip) e “Duplicar” ao rodapé de ações, sem empurrar os botões existentes para fora. “Colar” chama `studio.pasteBlockInto(i)`; “Duplicar” chama `studio.duplicatePreset(i)`.

- [ ] **Step 3: Verificar**

Run: `cd studio/ui && npm run check`
Expected: sem erros. No modo demonstração: copiar um bloco, escolher outro preset e colar; o detalhe atualiza; “Duplicar” cria a cópia no primeiro slot vazio.

- [ ] **Step 4: Commit**

```bash
git add studio/ui/src/components/PresetDetail.svelte
git commit -m "feat(studio): colar bloco e duplicar preset no detalhe"
```

---

### Task 8: Emulador e verificação final

**Files:**
- Modify: `studio/tests/test_emulator.py`
- Verify: todos os comandos abaixo

**Interfaces:**
- Consumes: `blockpaste.paste`, `wvpreset`, `protocol.Pedal`.

- [ ] **Step 1: Teste no emulador**

Adicionar ao `test_emulator.py` uma função `check_block_paste(pedal)` (chamada no `main`, junto das outras) que:
1. lê um preset de origem e um destino não vazios com `pedal.get(index)` e `wvpreset.Preset.decode`; pega um `Slot` de origem (`menu/index/id/on/knobs`) para montar o clip;
2. chama `blockpaste.paste(pedal, dst, clip)` com o destino **não** ativo;
3. `pedal.load(dst)` e confere em `pedal.rig()` o modelo, os knobs, o `on` e a posição;
4. confere que o preset ativo não mudou antes/depois e que a origem está igual;
5. cola o mesmo modelo numa segunda chamada e confere que não há bloco duplicado e que os links de MIDI/Controles do destino continuam. Se o `GET` do destino já tiver removido um bloco de módulo ausente, registrar no comentário do teste que a colagem usa o preset como o pedal o resolve e não o ressuscita.

Run: `cd studio && python3 tests/test_emulator.py ../out/WAVEOD.bin` (ou o binário do build)
Expected: as linhas novas `ok`, `0 falhas`.

- [ ] **Step 2: Suíte pura e interface**

Run:
```bash
cd studio && python3 tests/test_block_paste.py && python3 tests/test_controls_web.py
cd studio/ui && npm run check
python3 tools/i18n.py check --strict
```
Expected: testes sem `FAIL`, `npm run check` limpo, i18n sem erros.

- [ ] **Step 3: Aceite manual no modo demonstração**

`cd studio/ui && npm run dev`; conferir: copiar por botão direito/painel/`Ctrl+C`; colar num card e ver o detalhe; mesmo modelo substitui; sem mesmo modelo acrescenta no fim; cadeia cheia/vazio/ativo recusam; `Ctrl+V` no ativo suja e salva; “Duplicar” leva Controles e MIDI (abrir o editor de Controles e conferir um CC).

- [ ] **Step 4: Commit final**

```bash
git add studio/tests/test_emulator.py
git commit -m "test(studio): colagem de bloco no emulador"
```

---

## Auto-revisão do plano

- **Cobertura da spec:** clipboard (Tasks 3–5), colagem armazenada (Tasks 1–2), colagem viva (Task 5), UI (Tasks 6–7), duplicar (Tasks 5 e 7), i18n (Task 4), testes/emulador (Tasks 2 e 8), riscos de MIDI/vazio/roteamento/GET (Task 2 e Review Focus).
- **Sem placeholders:** cada task tem arquivos, assinaturas, passos e comandos; os textos do catálogo estão na tabela.
- **Consistência de tipos:** `BlockClip`, `BlockPaste`, `pasteBlock`/`paste_block`, `blockpaste.paste` e os setters aparecem com os mesmos nomes em todas as tasks.
- **Proporção:** o plano descreve decisões e testes; os corpos ficam com o implementador.
