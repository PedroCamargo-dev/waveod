# Copiar e colar bloco entre presets · Duplicar preset

Data: 2026-12-03 · Estado: aprovado pelo usuário · Superfície: waveod Studio (`studio/ui`, `studio/waveod_studio`)

## Intenção

Quem monta presets para tocar ao vivo perde tempo refazendo à mão um bloco já ajustado (um Reverb
Cloud A com High Cut, Low Cut, Predelay e Mix finos, por exemplo) em cada preset que precisa dele.
O Studio passa a ter um **clipboard de bloco**: copiar o bloco do preset que está sendo editado — com
os knobs como estão agora, inclusive ajustes ainda não salvos — e colar em outro preset **sem abrir
nem trocar o preset ativo**. O gesto de copiar é o do editor: botão direito no bloco da grade, botão
no painel de parâmetros, ou `Ctrl+C`; o de colar, um botão no detalhe do preset de destino (ou
`Ctrl+V` na grade, para o preset ativo).

O segundo pedido — duplicar um preset inteiro levando Controles e MIDI — **já existe**: “Copiar para…”
(`PresetDetail`) e a folha “Salvar” com outro slot copiam o preset cru, e o `presets_copy` do firmware
mantém tudo (chunks `SCENES`, `CONTROLS` e `MODS`). Para o uso descrito, falta só o atalho de um clique;
esta entrega acrescenta **Duplicar** para o primeiro slot vazio.

## Objetivos

- Copiar modelo, estado ligado/desligado e os valores dos knobs de um bloco do preset **ativo**.
- Colar num preset **armazenado** sem carregá-lo: silencioso, sem trocar o preset que está soando.
- Colar no preset ativo como edição viva normal (suja, salvável), sem escrever no flash.
- Regra de destino previsível: **mesmo efeito → substitui os knobs**; senão **entra no primeiro slot
  vazio** (no preset armazenado, no fim da cadeia; na grade, na célula viva, como o navegador).
- Mensagens claras quando não dá (cadeia cheia, preset vazio, efeito ausente, destino ativo, bloco de
  roteamento).
- “Duplicar” um preset para o primeiro slot vazio, incluindo Controles, MIDI, cenas e moduladores.

## Não-objetivos

- Levar variações por cena ou links de Controles do bloco de origem. O destino mantém os dele; é a
  mesma regra do pedal ao trocar um efeito (`preset_scene_forget` / `preset_controls_forget`).
- Copiar de um preset **armazenado** sem abri-lo: o clip vem sempre do preset em edição. Para copiar
  de outro preset, ative-o (ou use “Salvar”/“Duplicar” e edite a cópia).
- Substituir no preset armazenado um bloco de **modelo diferente** (só mesmo modelo ou acrescentar).
- Criar um preset novo colando num slot vazio (usar “Importar” ou “Salvar”).
- Copiar Split / Path B / Merge (menu 7, `kind === 'routing'`) ou um bloco `missing`: recusado na
  interface e no backend (não são efeitos de catálogo comuns).
- Clipboard entre execuções do app (vive na memória do Studio).
- Mudança de firmware ou de protocolo. A escrita usa `GET`/`PUT` (protocolo 15).
- “Desfazer” a duplicação ou a colagem armazenada.

## Estado atual (o que já existe)

- `webapp.copy` → `Pedal.copy` → comando `COPY` do firmware → `presets_copy`, documentado como
  *“everything kept”*. `wvpreset.py` mostra os chunks `CONTROLS` (11) e `MODS` (12) no blob.
- `PresetDetail` oferece “Copiar para…” e a folha “Salvar” aceita outro slot.
- `block(slot)` devolve todos os parâmetros do bloco ativo em ordem de biblioteca, cada um com `knob`
  (posição 0..14), `value` e `default`. `EDIT_REPLACE`/`EDIT_PLACE` e `EDIT_PARAM` são o caminho vivo.
- O armazenamento do preset é `"WP"` + chunks; `wvpreset.Preset` já decodifica/reencoda e preserva
  chunks desconhecidos. `webapp.rename` e `write_controls` já fazem `GET` → decodifica → altera → `PUT`.
- `MAIN` = volume, pan, BPM, FX loop, grupo do EXP, `count`, `order[12]`.
- `SLOT` = slot, on, menu, index, id, n, knobs[15] (índice = posição do knob).
- `QK` = `target[3]`, `param[3]`; `EXP` = 9 × {slot, param, min, max}; `ROUTE` = stored, mode,
  split, merge, `cell[12]`, `joint[6]`; `CTRL` = `member[5][12]`; `FS` = `function[2][26]`.
- `rig_place`/`rig_insert` chamam `preset_unassign_slot` (limpa `ctrl`, `qk`, `exp`, cenas e links),
  `load_defaults`, `scene_all(1)` e deixam a célula `-1` para o `route_fit` posicionar.
- `webapp.put` grava e, se o índice for o ativo, recarrega o rig: por isso a colagem armazenada nunca
  é usada no preset ativo.

## Abordagens consideradas

| | Como | Por que não |
|---|---|---|
| **A. Cirurgia no preset armazenado (escolhida)** | `GET` → decodifica `.wvp` → altera chunks → `PUT` | Espelha a manutenção do firmware no `.wvp`; o teste no emulador é a garantia. Silenciosa e sem firmware novo |
| B. Comando novo no firmware | Protocolo 16, helpers `preset_*` | Semântica canônica, mas acopla a feature a um firmware novo e exige protocolo + emulador + gating |
| C. Encenar no rig vivo | carrega destino, edita, salva, recarrega origem | Troca o preset ativo (corte no som) e exige salvar as edições atuais; ruim para tocar ao vivo |

**A** foi escolhida pelo usuário. A colagem no preset ativo continua sendo o caminho vivo normal, então
C não é necessário.

## Desenho

### 1. Clip

```ts
export interface BlockClip {
  menu: number; index: number; id: number; on: boolean;
  knobs: number[];       // 15 posições (0..14), como o SLOT do .wvp
  name: string;          // só para as mensagens da interface
}
```

Captura em `store.svelte.ts` (`copyBlock`):

1. Recusa `kind === 'routing'` (Split / Path B / Merge) e `'missing'`.
2. Garante os parâmetros do bloco selecionado (`paramsFor === slot`, senão `fetchParams`).
3. Preenche `knobs[14]` com zero; para cada parâmetro, `knobs[p.knob] = p.value`.
4. Guarda `menu`, `index`, `id`, `on` e `name` do bloco.
5. Toast “Bloco ‘X’ copiado” com o preset de origem.

O clip sobrevive a trocas de preset, de tela e a reconexões. Se o pedal cair, a colagem valida de novo.

### 2. Colar no preset ativo (vivo)

Alvo, nesta ordem: célula selecionada → bloco selecionado → automático.

- **Célula selecionada**: `EDIT_PLACE` do modelo copiado naquela célula.
- **Bloco selecionado**: `EDIT_REPLACE` naquele slot, **mesmo que o modelo seja outro** — o usuário
  apontou o alvo, como ao arrastar um modelo do navegador para cima do bloco; o pedal faz a limpeza e
  a revalidação do `rig_replace`.
- **Automático** (nada selecionado): se a cadeia já tem o mesmo modelo, substitui o primeiro na ordem
  da cadeia (regra do item 3); senão usa a primeira célula viva (`firstFreeCell`, como o navegador
  quando nenhuma célula está escolhida). Para escolher a posição, selecione a célula antes de colar.

Depois do `EDIT_PLACE`/`EDIT_REPLACE`, para cada parâmetro do bloco resultante faz `EDIT_PARAM` com o
valor do clip na posição `p.knob`; por fim `EDIT_ON` com o estado copiado. Atualiza o rig, seleciona o
bloco novo e mostra “Bloco ‘X’ colado em 01A; salve para gravar”. Tudo passa pela fila normal
(`run`/`edit`), então o poll não pisa no meio. `Ctrl+V` na grade chama esse caminho; na tela Presets o
botão do detalhe chama o caminho armazenado, exceto quando o preset escolhido é o ativo — aí usa o
**automático**, ignorando a seleção da grade (que não está visível naquela tela).

### 3. Colar num preset armazenado (backend)

Novo módulo `studio/waveod_studio/blockpaste.py` com a regra pura de merge, e em `webapp.py`:

```py
def paste_block(self, index, block):
    """o bloco copiado (menu, index, id, on, knobs[15]) no preset armazenado `index`; devolve
    dict(slot, replaced). Não é usado no preset ativo."""
```

Guards (levantam `RuntimeError` com chave de i18n):

- `index` fora de 0..239, ou preset vazio (`origin == PRESET_EMPTY` (2)): `py.block_paste_empty`.
  Um preset **válido de cadeia vazia** (`MAIN` com `count 0`, nenhum `SLOT`) é aceito: o bloco entra
  no slot 0. O `get` do pedal devolve um blob válido até para um lugar vazio; o guard não pode ser
  “sem `SLOT`”.
- destino é o preset ativo: `py.block_paste_active` (a interface usa o caminho vivo).
- `menu` fora de 0..15, `id`/`index` sem item no catálogo do pedal: `py.block_paste_missing`.
- item do catálogo é `routing` (Split / Path B / Merge) ou `missing`: `py.block_paste_routing` /
  `py.block_paste_missing`. O item é procurado em `p.catalog(menu)` por `id` (fallback `index`); é o
  mesmo catálogo que o navegador usa.
- sem slot vazio e sem o mesmo modelo: `py.block_paste_full`.

Merge (`blockpaste.paste(pr, clip)`):

1. **Mesmo modelo** — procura no `pr.chain()` um slot com `menu` igual e `id` igual (fallback por
   `index` quando `id` é 0). Se achar: reescreve só o `SLOT` daquele slot com `on` e os 15 knobs do
   clip. Nada mais muda (parâmetros, links, cenas e QK/EXP continuam válidos para o mesmo modelo).
   Retorna `(slot, True)`.
2. **Acrescentar** — senão, primeiro slot 0..11 sem chunk `SLOT` (senão erro):
   - `set_slot` (remove um `SLOT` antigo daquele índice, se houver, e acrescenta o novo);
   - `MAIN`: `order += [slot]`, `count += 1` (preserva volume, pan, BPM, FX loop e grupo do EXP);
   - `ROUTE`, se existir: `cell[slot] = -1` (o `route_fit` do pedal posiciona na lane do anterior);
   - `SCENES`, se existir: remove `params` daquele slot; em todas as 4 cenas, liga/desliga o bit do
     slot conforme o `on` copiado;
   - `CONTROLS`, se existir: remove **só** os links com `slot == slot` **e** ação `PARAM` ou `BLOCK`
     (a regra do `preset_controls_forget`, chamada pelo `preset_unassign_slot`); em links MIDI o campo
     `slot` é o canal (0..15), não um slot de bloco — uma limpeza por `slot` apagaria MIDI;
   - `QK`, se existir: `target[i] == slot` → `-1`, `param[i] = 0`;
   - `EXP`, se existir: `slot == slot` → `slot = -1`, `param = 0`, `min = 0`, `max = 100`;
   - `CTRL` (formato legado), se existir: zera a coluna `slot` da matriz `member[5][12]` (o `fs` fica:
     uma função de footswitch pode apontar para o slot, como no `rig_place` do pedal);
   - retorna `(slot, False)`.

Helpers novos em `wvpreset.py` (puros, testáveis sem pedal): `set_main`, `set_slot`,
`set_route_cell`, `set_ctrl_column`, `set_qk_forget`, `set_exp_forget`. `set_scenes` e `set_controls`
já existem. O merge nunca descarta chunks desconhecidos nem reordena os existentes além do necessário.

`webapp.paste_block` faz `GET`, decodifica, chama o merge, reencoda e `PUT`. Depois o `store` esquece
o detalhe do destino, relê se ele estiver escolhido e mostra o toast (“colado em 03B” ou “por cima de
‘Cloud A’ em 03B”).

### 4. Duplicar preset (atalho do item 2)

Em `PresetDetail`, botão **Duplicar** para preset não vazio:

- destino = primeiro slot `isVacant`; sem nenhum → toast “não há slot vazio”.
- fonte **ativa**: `studio.save(dst)` (leva as edições vivas, Controles, cenas e moduladores).
- fonte **armazenada**: `studio.copyPreset(src, dst)` (cópia crua, tudo junto).
- `picked = dst`; o nome é mantido (o rótulo 01A..60D distingue; renomeie à vontade).

Sem confirmação: o destino está vazio; não há nada a destruir. Sem desfazer.

### 5. Interface

- **Grade**: botão direito num bloco abre um menu compacto ancorado no ponteiro com “Copiar bloco”,
  “Colar bloco” (desabilitado sem clip), “Ligar/desligar” e “Remover”. `Esc`/clique fora fecham;
  setas navegam. O menu seleciona o bloco antes de copiar (para os parâmetros carregarem). Blocos
  `routing` (Split / Path B / Merge) e `missing` mostram “Copiar bloco” desabilitado.
- **Painel de parâmetros**: botão “Copiar” ao lado de “Microfone”/“Remover”; escondido nos blocos
  `routing`/`missing`. `copyBlock` também recusa, para o caso de o atalho `Ctrl+C` ser usado.
- **Detalhe do preset**: no rodapé, “Colar bloco” quando há clip. Uma linha de dica mostra o efeito
  copiado e o que vai acontecer: “Vai substituir ‘Cloud A’” ou “Vai entrar no primeiro slot vazio”.
  Se o preset escolhido for o ativo, o botão usa a colagem viva e lembra de salvar.
- **Atalhos**: `Ctrl+C` copia o bloco selecionado na grade; `Ctrl+V` cola no alvo da grade. Ignorados
  em inputs, com diálogo/progresso abertos, fora da grade ou com o editor de controles aberto.
- **Ícones**: acrescentar `copy` e `paste` ao `ICONS` (`lib/menus.ts`), no traço 24×24 do resto.
- **Toasts**: copiado, colado (com destino), recusas. A ação “Abrir” não é incluída.

### 6. i18n

Textos novos no catálogo (`i18n/<lang>/studio-presets.json`, backend em `studio-backend.json`), nas
cinco línguas, com `python tools/i18n.py gen` e `check --strict`. Chaves previstas:

`studio.grid.copy_block`, `copy_block_title`, `paste_block`, `paste_block_title`,
`studio.params.copy_block`, `copy_block_title`,
`studio.preset.duplicate`, `duplicate_title`, `paste_block`, `paste_block_title`,
`paste_will_replace`, `paste_will_add`, `paste_on_live`,
`studio.store.block_copied`, `block_pasted`, `block_pasted_replaced`, `block_pasted_live`,
`block_paste_full`, `block_paste_empty`, `block_paste_missing`, `block_copy_routing`, `duplicated`,
`duplicate_full`, `studio.py.block_paste_active`, `block_paste_empty`, `block_paste_full`,
`block_paste_missing`, `block_paste_routing`, `block_clip_bad`.

### 7. Backend e tipos

- `api.ts` (`Backend` e `PyApi`): `pasteBlock(index, block): Promise<{ slot: number; replaced: boolean }>`
  ↔ `paste_block(index, block)`.
- `types.ts`: `BlockClip` e `BlockPaste`.
- `demo.ts`: `pasteBlock` atualiza o rig/detalhe de demonstração (mesma regra), para a tela funcionar
  no navegador e nas capturas; a colagem viva já é coberta pelos `edit` existentes.

## Testes

1. **`studio/tests/test_block_paste.py`** (sem pedal): monta presets `.wvp` com `wvpreset`, chama
   `blockpaste.paste`:
   - mesmo modelo: knobs/on trocados, nenhum slot novo, `SLOT`/`MAIN`/links intactos; as **outras**
     cenas ficam como estavam (a cena ativa é re-derivada do bloco no `decode`, ver riscos);
   - links de MIDI com `slot` igual ao slot reaproveitado **não** são tocados; links `PARAM`/`BLOCK`
     desse slot são removidos;
   - modelo novo: primeiro slot vazio, `MAIN.order/count`, `SLOT`, `ROUTE.cell = -1`, cena com o bit,
     `CONTROLS`/`QK`/`EXP`/`CTRL` limpos para o slot, chunks que o `wvpreset` não conhece preservados
     (só no teste offline: o `GET` do pedal já reencoda o que o firmware conhece);
   - preset válido de cadeia vazia entra no slot 0; lugar vazio (`origin 2`) recusado;
   - cadeia cheia, modelo ausente, item `routing`/`missing`, clip malformado e destino ativo recusados;
   - preset legado (`CTRL`/`FS`, sem `CONTROLS`) continua válido;
   - `decode(encode())` estável.
2. **`studio/tests/test_emulator.py`**: grava dois presets no emulador, chama a colagem armazenada,
   carrega o destino e confere `rig()` (modelo, knobs, on, posição), que a origem não mudou, que o
   preset ativo continuou o mesmo, que as outras cenas e os links de MIDI do destino continuam
   funcionando e que a cena ativa reflete o bloco colado.
3. **`cd studio/ui && npm run check`**.
4. **`python3 tools/i18n.py check --strict`**.
5. Manual no modo demonstração: copiar na grade, colar num card, abrir o destino, conferir knobs;
   colar no ativo e salvar; duplicar e conferir Controles/MIDI.

## Aceite

- Copiar pela grade (botão direito), pelo painel e por `Ctrl+C`; toast com o nome. Blocos `routing`
  (Split / Path B / Merge) e `missing` não podem ser copiados (item desabilitado e recusa no backend).
- Colar num preset armazenado **não** troca o preset ativo nem interrompe o som; o detalhe do destino
  se atualiza.
- Mesmo efeito no destino → knobs substituídos, sem bloco duplicado; as outras cenas e os links de
  MIDI/Controles ficam como estavam (a cena ativa reflete o bloco, como o `decode` do pedal faz).
- Sem o mesmo efeito e com slot vazio → bloco acrescentado ligado, presente nas 4 cenas e visível na
  cadeia; o destino mantém Controles/MIDI/cenas/nome.
- Cadeia cheia, preset vazio, efeito ausente e destino ativo → mensagem clara e nada escrito.
- Colar no ativo via `Ctrl+V` → edição viva, marcador de sujo, salvar persiste. Com um bloco
  selecionado, substitui aquele alvo mesmo de outro modelo; sem seleção, substitui o mesmo modelo ou
  entra na primeira célula viva.
- Duplicar → cópia no primeiro slot vazio com Controles e MIDI (conferir no editor de Controles e com
  um CC de MIDI).
- `i18n check --strict` limpo, `npm run check` limpo, testes acima verdes.

## Riscos e decisões deixadas ao construtor

- O merge em Python espelha a manutenção do firmware (`rig_place`/`preset_unassign_slot`). O teste no
  emulador é o contrato; se o firmware mudar a semântica dos chunks, o Studio precisa acompanhar.
- `PUT` grava flash (o áudio continua, como em `rig_save`). Só ocorre com o destino **não** ativo.
- **O `GET`/`PUT` normaliza o preset.** O `GET` decodifica, roda `rig_resolve` e reencoda: um bloco de
  módulo ausente no destino já não está lá quando o merge o lê (mesmo comportamento de `rename` e
  `write_controls`; a colagem não o ressuscita), e um chunk que o firmware não conhece já some antes.
  A preservação de chunks é uma garantia do merge offline, não do caminho pelo pedal.
- No `decode` do pedal, a cena **ativa** tem `on` e valores de parâmetro de cena re-derivados do
  `SLOT`; por isso a colagem “mesmo modelo” muda a cena ativa e deixa as outras três como estavam.
  Os testes e o aceite acima refletem isso.
- O visual exato do menu de contexto e da dica fica com a skill `waveod-ui-design`; estrutura, textos
  e estados acima são o contrato.
- A duplicação não tem desfazer; o destino é sempre um slot vazio.
- Se o efeito copiado não existir na biblioteca do pedal, a colagem é recusada em vez de criar um
  bloco “missing”.
