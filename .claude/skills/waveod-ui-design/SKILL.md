---
name: waveod-ui-design
description: Use when changing, designing, redesigning, polishing or reviewing the waveod pedal interface (LVGL, src/ui, 480x272) or waveod Studio (Svelte, studio/ui): screens, components, theme, icons, layout, touch, visual design, screen texts and the i18n catalog. (alterar interface, tela, componente, design, UI da pedaleira, Studio, texto, tradução)
---

# waveod UI design

## O que esta skill faz

Transforma um pedido de interface em uma mudança implementada, testada e vista no render — não em um
mock solto. Cobre duas superfícies com a mesma disciplina de design e implementações diferentes:

| Superfície | Onde | Tecnologia | Tamanho |
|---|---|---|---|
| Pedaleira | `src/ui/` | C + LVGL 9 | 480 × 272, toque + encoders |
| waveod Studio | `studio/ui/` | Svelte 5 + Vite + CSS | janela 1440 × 900 (mín. 1100 × 720) |

## Quando usar

Use quando o pedido for:

- criar, redesenhar, reorganizar ou polir uma tela da pedaleira;
- mudar um componente (bloco, card, knob, lista, barra, botão, modal, empty state);
- ajustar tema, cores, tipografia, ícones, espaçamento ou hierarquia;
- revisar/usar `impeccable`, `design-taste-frontend` ou “front-end design” em uma dessas interfaces;
- traduzir uma referência visual para LVGL ou para o Studio.

Não use para: lógica de áudio/DSP (use `waveod-effects`), protocolo USB, ou mudanças de firmware sem UI.

---

## 1. Gate de descoberta — antes de propor ou editar

Não escreva código nem escolha direção visual antes de responder:

1. **Qual superfície?** pedaleira (`src/ui`) ou Studio (`studio/ui`)? As duas?
2. **Qual tela/componente?** caminho, nome, screenshot atual se existir.
3. **Qual trabalho o usuário faz ali?** palco, ensaio, edição em casa, ajuste rápido?
4. **O que está errado hoje?** densidade, hierarquia, alvo de toque, texto, cor, fluxo?
5. **O que não pode mudar?** identidade da marca, navegação, paridade botão/encoder, dados, API.
6. **Estados e faixas reais:** vazio, cheio, selecionado, on/off, erro, carregando, nome longo, 12 blocos.
7. **Critério de aceite:** o que precisa ser verdade para considerar pronto?

Se o pedido for “deixa mais bonito” ou “moderniza”, pergunte **o que** deve melhorar e **para quem**. Não
invente um objetivo.

---

## 2. Skills de design obrigatórias

Antes de propor direção ou editar componente, carregue e siga:

1. **`impeccable`** — é a skill principal de craft/design.
   - Superfície nova ou mundo visual em dúvida: use `shape` (descoberta) antes de codar.
   - Antes de qualquer edição de UI: leia `reference/craft-floor.md` (contraste, spacing, type, motion,
     estados, cópia, bans).
   - Revisão: `critique` (UX) e `audit` (a11y/perf/responsivo); acabamento: `polish`.
   - Modo do Studio/pedaleira: **Operate** (o usuário completa uma tarefa); precisão e escaneabilidade
     vêm antes de expressão.
2. **`design-taste-frontend`** — é a skill de **taste/anti-slop**.
   - Use em qualquer mudança de componente visual, não só em landing page.
   - Aplique os princípios: um sistema, bordas iguais, tipografia com hierarquia, ícones reais, estados
     reais, micro-interações discretas, sem “cara de IA”.
   - Atenção: a skill tem viés de landing page (1440, hero, fotos). Na pedaleira e em app Operate,
     **não copie** hero/fotografia; traduza os princípios para o contexto de instrumento.
3. **Frontend design** — se o harness tiver uma skill `frontend-design`, carregue-a também. Se não,
   `impeccable` + `design-taste-frontend` cobrem o papel. Não parafraseie nenhuma delas de memória.

Regra: **não proponha “um visual novo” sem ter carregado as skills**. Se elas não estiverem disponíveis,
diga isso e siga os princípios documentados nesta skill.

---

## 3. Identidade: preservar ou substituir

- **Refinamento preserva** a identidade, o comportamento, a cópia e tudo fora do escopo.
- **Redesenho substitui** o mundo visual, mas mantém verdade do produto, conteúdo, função e restrições.
- Sem pedido explícito de redesenho, trate como refinamento.
- Para o Studio, `studio/PRODUCT.md` e `studio/DESIGN.md` são a autoridade. Para a pedaleira,
  `src/ui/theme.h` e os comentários de design das telas são a autoridade.
- Nunca troque a paleta âmbar/quase-preto, Barlow Semi Condensed ou os ícones lineares por “um tema
  moderno” genérico sem o usuário pedir.

Leia sempre:

- Pedaleira: `src/ui/theme.h`, `src/ui/theme.c`, `docs/editando_interface.md`, `docs/controls.md`,
  `docs/i18n.md` (todo texto de tela vem do catálogo).
- Studio: `studio/PRODUCT.md`, `studio/DESIGN.md`, `studio/ui/src/App.svelte`, `studio/ui/src/lib/api.ts`,
  `studio/ui/src/lib/i18n.svelte.ts`.
- Referência visual: `docs/images/pedal_chain.png`, `docs/images/pedal_preset.png`, etc.

---

## 4. Traduzir design para cada superfície

### 4.1 Pedaleira (LVGL, 480 × 272)

Não existe CSS. Tokens e primitivas são C:

| Intenção | Como fazer |
|---|---|
| Cor de fundo/superfície | `C_BG`, `C_LINE`, `C_TRACK`, `C_WIRE` em `theme.h` |
| Texto | `C_TEXT`, `C_LABEL`, `C_DIM` |
| Ação/acento | `C_ACCENT` (âmbar) |
| Categoria de efeito | `theme_menu_color(menu)` / `theme_menu_dim(menu)` |
| Caixa/retângulo | `theme_box(parent, x, y, w, h, bg)` |
| Texto | `theme_label(parent, &font_*, color, letter_space)` |
| Ícone | `theme_icon(parent, &icon_*, color)` (A8, recolorido) |
| Parâmetro | `widgets/param_cell.h` |
| Bloco da cadeia | `widgets/block.h` |
| Lista | `widgets/row_list.h` |
| Barra superior | `widgets/top_bar.h` |
| Moduladores (MOD 1-4) | `screens/scr_mods.c` + `widgets/mod_graph.h` (desenho do LFO/envelope/sequência) |
| Toque | `gesture_bind`, `gesture_bind_hold`, `gesture_bind_drag` |
| Estado da tela | `static ... SDRAM_BSS` + `#include "ui/sdram_code.h"` por último |

Regras:

- A tela roda da **SDRAM**; `ui/sdram_code.h` é o último include.
- Objetos LVGL são criados uma vez em `create`; `refresh` só atualiza texto/cor/posição.
- `refresh` é chamado quando `ui->rev` muda; use `theme_set_text`/`theme_set_color`.
- Alvo de toque ≥ ~44 px (≈9 mm); não encolha botão para “caber mais”.
- Toda ação de toque precisa de equivalente em botão/encoder (`docs/controls.md`).
- **Textos só pelo catálogo** (`docs/i18n.md`): `#include "ui/i18n.h"` e `T(MSG_...)`; nunca um literal na
  tela (nem português nem inglês). Chave nova vai em `i18n/<lang>/fw-*.json` nos 5 idiomas →
  `python3 tools/i18n.py gen` (commite `src/ui/i18n_msgs.*`) → `python3 tools/i18n.py check --strict`.
  Tabela de textos vira `uint16_t` de ids com `T(names[i])`; formato: `lv_snprintf(out, size, T(MSG_X), a)`.
  O idioma é a setting 40 (GLOBAL › TELA › IDIOMA) e `ui.c` reconstrói as telas quando muda.
- Sem `malloc` por frame, sem bloqueio em `tick`/`refresh`.
- Fonte/ícone novos: `tools/mkfonts.py` / `tools/mkicons.py`; commite os `.c` gerados.

### 4.2 Studio (Svelte + CSS)

- Tokens vêm de `studio/DESIGN.md` (cores, tipografia, raios, spacing, componentes).
- Use variáveis CSS/`var(--...)` e classes existentes; não espalhe hex aleatório.
- Componentes em `studio/ui/src/components/*.svelte`; estado em `lib/*.svelte.ts`. Moduladores: `ModKnobs.svelte`,
  `ModWave.svelte` e `lib/modwave.ts`.
- Toda chamada ao pedal passa por `lib/api.ts` → `webapp.py` (`class Api`). Nunca abra MIDI no componente.
- Svelte 5: `$state`, `$derived`, `$effect`; evite reatividade duplicada.
- Ícones: `components/Icon.svelte` e o conjunto existente; não use emoji como ícone.
- **Textos só pelo catálogo**: `import { t, tn, num, decimal } from '../lib/i18n.svelte'`; `t('area.key')`
  para `studio.area.key` (as chaves são tipadas: uma inexistente quebra `npm run check`). Chave nova em
  `i18n/<lang>/studio-*.json` nos 5 idiomas → `python3 tools/i18n.py gen`. Nada de string solta no
  componente; números com `num`/`decimal` (vírgula no pt-BR). Listas de rótulos viram getters/funções.
- Controles nomeiam a ação; erros nomeiam o problema e a recuperação.
- `studio/ui/package.json`: `npm run dev`, `npm run build`, `npm run check`.

---

## 5. Fluxo de trabalho

1. **Descoberta** (seção 1). Pergunte em rodadas de 2–3 perguntas; não despeje questionário.
2. **Carregue as skills de design** (seção 2). Leia a identidade (seção 3).
3. **Inspecione o estado atual**: abra a tela/componente, tire screenshot, leia o código real.
4. **Escreva um brief curto**: objetivo, usuário, o que muda, o que não muda, estados, aceite.
5. **Direção visual**: se for refinamento, proponha 1–2 ajustes dentro do mundo atual; se for redesenho,
   peça confirmação antes de trocar a identidade.
6. **Implemente** pelo mapa da superfície (seção 4). Para componente novo, defina:
   - anatomia (partes), estados (default/hover/focus/pressed/selected/disabled/error/empty/loading),
   - tamanhos, spacing, tipografia, papéis de cor, motion,
   - equivalente em botão/encoder (pedaleira) ou teclado/focus (Studio).
7. **Verifique visualmente** (seção 6). Corrija o que o render mostra, não o que o código promete.
8. **Teste e entregue** (seção 7).

---

## 6. Verificação visual — sem screenshot, não está pronto

### Pedaleira

```bash
python3 tools/wvbuild.py host
mkdir -p out/shots
build/host/waveod-sim --fw blobs/QME-200_FW_USB_V1.2.2.bin --out out/shots \
  wait:3000 shot:00_home tap:17,22 wait:300 shot:01_menu
```

- Abra os PNGs e olhe em 480 × 272.
- Matriz mínima: vazio, cheio, selecionado, on/off, nome longo, erro/AUSENTE, drag se houver.
- Confira: nada cortado, contraste, alvo de toque, hierarquia, textos nos 5 idiomas (troque a setting
  40 em GLOBAL › TELA › IDIOMA e veja a tela de novo; o inglês costuma ser o mais longo no pedal).
- Repita no emulador ARM quando a tela roda da SDRAM ou o comportamento depende do firmware:
  ```bash
  python3 tools/run_linux.py package
  python3 tools/emu.py out/QME-200_waveod.bin shot:boot press:MENU shot:menu
  ```
- `python3 tools/i18n.py check --strict` (é o que o CI roda) e nenhum literal novo na tela.
- Só depois grave com `python3 tools/flash.py flash --jump --yes` (feche o Studio antes: a porta USB é
  exclusiva e o `flash.py` responde "porta em uso" se outro programa a segura).

### Studio

```bash
cd studio/ui
npm run dev
# em outro terminal:
python3 -m waveod_studio --web --dev
```

- Veja em 1440 × 900 e 1100 × 720.
- Confira hover, focus, pressed, disabled, vazio, erro, loading, texto longo.
- Rode `impeccable audit`/`critique` quando aplicável; `npm run check`.
- Confira os 5 idiomas (`?lang=de`, `?lang=it`...), inclusive o mais longo; nenhum literal novo no componente.
- `python3 tools/i18n.py check --strict` antes de entregar.
- Para a página final: `npm run build` gera `studio/waveod_studio/web/`.

---

## 7. Checklist de entrega

- [ ] Superfície e objetivo claros; perguntas respondidas.
- [ ] `impeccable` e `design-taste-frontend` carregadas (e `frontend-design`, se existir).
- [ ] Identidade preservada (refinamento) ou substituição autorizada (redesenho).
- [ ] Tokens usados; nada de cor/fonte solta.
- [ ] Estados reais implementados.
- [ ] Paridade toque ↔ botão/encoder (pedaleira) ou teclado/focus (Studio).
- [ ] Screenshots no tamanho real, antes/depois.
- [ ] Simulador + emulador/testes quando aplicável.
- [ ] Textos só do catálogo (nenhum literal novo); `i18n.py gen` e `check --strict` passando.
- [ ] Textos nos 5 idiomas sem clipping (o inglês costuma ser o mais longo no pedal).
- [ ] Documentação atualizada (`docs/controls.md`, `docs/editando_interface.md`, `studio/DESIGN.md`).

## 8. Erros comuns (evite)

| Erro | Correção |
|---|---|
| Desenhar uma landing page em 480 × 272 | é uma UI de instrumento em modo Operate; densidade e escaneabilidade |
| Gradiente roxo, glow, glass, emoji, “✨” | banidos pelo craft floor/taste; use cor sólida e ícone real |
| Cards idênticos de ícone+título+texto como estrutura | a hierarquia vem do uso, não do container |
| Recriar objetos LVGL no `refresh` | crie no `create`; atualize só o que mudou |
| Ignorar encoder/botões | toda ação de toque tem equivalente físico |
| Hardcode de `#F2AF48`/fonte no Studio | use token de `DESIGN.md` |
| Mudar a paleta “porque ficou moderna” | refinamento preserva; redesenho só com pedido |
| Não testar nome longo/estado vazio | teste as faixas reais antes de dizer pronto |
| “Ficou bom no código” sem screenshot | verificação é no render, não na intenção |
| String solta na tela (`"PRESET VAZIO"`) | quebra os outros idiomas; use `T(MSG_...)` no pedal ou `t('area.key')` no Studio, + `i18n.py gen` |
| Texto novo só em pt-BR | faltam idiomas: preencha os 5 arquivos + `i18n.py check --strict` |
| Tela não acompanha a troca de idioma | texto fixado em `create` sem `T()`/getter: leia em `refresh` |
| Gerado defasado no commit | esqueceu o `gen`: `python3 tools/i18n.py gen` e commite os gerados |

## 9. Handoff

Entregue:

1. **Intenção**: o que o usuário precisa fazer e como a mudança ajuda.
2. **Superfície e escopo**: pedaleira/Studio; o que mudou e o que ficou intocado.
3. **Arquivos** alterados.
4. **Screenshots** (caminhos) e tamanhos verificados.
5. **Testes** rodados e resultado.
6. **Decisões de design**: tokens, estados, componentes, motion.
7. **Pendências**: o que não deu para validar (ex.: sem pedal, sem display).
