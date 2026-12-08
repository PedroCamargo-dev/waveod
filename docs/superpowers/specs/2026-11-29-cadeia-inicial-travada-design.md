# A cadeia no boot, travada (só visualização)

Data: 2026-11-29 · Estado: implementado (2026-11-30) · Superfície: pedaleira (`src/ui`)

## Intenção

Ao ligar, o pedal abre na **CHAIN** — a grade 2×6 com os fios do roteamento — em modo **só visualização**.
O músico vê a cadeia no palco sem risco de mover, apagar ou trocar um bloco sem querer; para mexer, um toque
no selo **SÓ VISUALIZAÇÃO** ou a tecla **EFX** destravam na hora, e a tela volta a ser exatamente a de hoje.

O **EFX** passa a ser a tecla de editar: na chain travada destrava; nas telas PRESET / STOMP / CENAS abre a
chain já editável. Trocar preset e banco continua como hoje (footswitches customizáveis, BANK − / +).

## Objetivos

- O boot abre a CHAIN travada, com um selo visível (cadeado + "SÓ VISUALIZAÇÃO").
- Selo (toque) ou EFX destravam na hora; depois disso nada muda no comportamento atual da chain.
- A chain entra travada no boot (quando a home é uma cadeia) e a cada chegada a uma aba de modo; e `EXIT` na chain
  destravada, **no topo da pilha**, a religa. Hoje a home é a página escolhida em GLOBAL › TELA › TELA INICIAL: ver
  a spec de 2026-11-30, `2026-11-30-chain-e-home-design.md` e `2026-11-30-tela-inicial-design.md`.
- Travada, a tela ainda serve para **conferir**: girar o MENU ou tocar um bloco seleciona; a barra e o rodapé
  mostram nome, ON/OFF e os três parâmetros do bloco, só leitura.
- EFX nas telas PRESET / STOMP / CENAS abre a chain editável.

## Não-objetivos

- Nenhum ajuste novo em GLOBAL; nada de opção "tela inicial" (superado pela spec de 2026-11-30:
  `2026-11-30-tela-inicial-design.md`).
- A grade, os fios, os três modos de roteamento e o fluxo de edição não mudam.
- A troca de modo dos footswitches continua existindo (botão do modo na barra do topo e funções customizáveis).
- O waveod Studio não muda.

## Anti-objetivos

- Uma tela gêmea só de leitura (duplicar ~1.200 linhas e manter duas iguais).
- Uma camada invisível de bloqueio sobre a grade.
- Travar por inatividade ou por tempo; trava é de navegação, não de relógio.

## Restrições

- LVGL 9, 480 × 272, toque + encoders; código de tela na SDRAM (`ui/sdram_code.h` por último).
- Objetos criados em `create`; `refresh` só atualiza texto/cor/posição.
- Todo texto pelo catálogo (5 idiomas) e `python3 tools/i18n.py gen` + `check --strict`.
- Paridade toque ↔ botão/encoder: o que o dedo faz, uma tecla também faz.
- Nada de `malloc` por frame nem bloqueio em `tap`/`refresh`.

## Abordagens consideradas

**A. Trava no estado do contexto + guards nos handlers (escolhida).** O estado mora em `struct ui_ctx`
(sobrevive ao rebuild de idioma, que chama `create` + `enter`), e cada handler da tela sai cedo enquanto
travada. ~100 linhas, tudo em `scr_chain.c` + `ui.c`; a grade e os fios não são tocados.

**B. Camada LVGL por cima.** Um objeto transparente engolindo os toques, com o selo dentro. Menos `if`
espalhado, mas uma segunda camada para manter em sincronia com layout, idioma e refresh — bug invisível
(objeto fora de posição, toque vazando) é mais provável. Rejeitada.

**C. Tela gêmea de leitura.** Duplicar o desenho e a lógica em uma `SCR_CHAIN_VIEW`. Rejeitada: duas telas
iguais divergem no primeiro ajuste.

## Decisões (aprovadas com o usuário)

1. A chain trava no boot e a cada chegada a uma aba de modo (não a cada entrada: o EFX abre destravada).
2. Travada, ainda se seleciona e se lê; edição não. Inertes: os 3 knobs, arrastar/hold, remover, ON/OFF,
   EDIT e os botões SÉRIE / PARALELO / DUAL L/R. O selo ocupa o lugar do EDIT.
3. **EFX = abrir para editar**: destrava a chain travada e abre a chain editável nas telas principais.

## Como fica

### Estado e navegação (`src/ui/ui.c`, `src/ui/ui_internal.h`)

- `struct ui_ctx` ganha `uint8_t chain_locked;` — o estado vive no contexto, não na tela, para sobreviver ao
  `relang()` (que reconstrói as telas e chama `enter`).
- `ui_init`: `ctx.chain_locked = 1;` e `show(SCR_CHAIN)` no lugar da aba do modo. Antes do `show`, chamar
  `footswitch_set_mode(&ctx, ...)` com o modo salvo (`settings->scene_mode` / `globals->fs_group`), porque
  `show` só o define nas abas de modo.
- `show`: no ramo das abas de modo (`SCR_PRESET/SCR_STOMP/SCR_SCENE`), `ctx.chain_locked = 1;` — chegar na
  aba de modo re-arma a trava.
- `ui_back`: com a pilha vazia e a cadeia no topo, o `EXIT` religa a trava (`ctx.chain_locked = 1; ctx.rev++;`)
  sem navegar. A home é `ui_home()` (que substituiu `ui_mode_tab()`); hoje é a página escolhida em
  GLOBAL › TELA › TELA INICIAL: ver `2026-11-30-chain-e-home-design.md` e `2026-11-30-tela-inicial-design.md`.
- `screen_preset.input` (STOMP e CENAS delegam para ele): EFX → `ui->chain_locked = 0; ui_go(SCR_CHAIN);`
- Selo (toque): `ui->chain_locked = 0; ui->rev++;`

### Tela (`src/ui/screens/scr_chain.c`)

- Guards `if (ui->chain_locked) return;` em `on_joint`, `on_pill`, `on_power`, `on_model`, `on_edit`,
  `on_mode`, `on_param`, `on_page` e nos gestos LONG / DRAG de `on_cell`. O TAP de `on_cell`, travado, só faz
  `choose()` (nunca `ui_edit` / `browse`).
- `input()`: girar o MENU (`step`) continua; knobs, MENU press, MENU hold e CTRL inertes; EFX destrava; EXIT
  segue global.
- `refresh_bar`: ramo travado — esconde FX / JT / modos / EDIT e desenha a faixa: à esquerda só a dica
  "TOQUE NO CADEADO OU EFX PARA EDITAR" em `C_DIM`, à direita o selo (ícone de cadeado + "SÓ VISUALIZAÇÃO");
  borda `C_WIRE`, `bar_line` em `C_LINE` (sem acento). Toque no selo = destravar.
- Rodapé: os 3 `param_cell` seguem mostrando o bloco selecionado, só leitura.
- Comentário de cabeçalho da tela atualizado (o contrato do arquivo).

### Ícone

`tools/mkicons.py`, em `SINGLE`: `('lock', 'M7 10V7a5 5 0 0 1 10 0v3M5 10h14v10H5z', 14, 2.2)`; rodar
`python3 tools/mkicons.py` e commitar `icons.c` / `icons.h`.

### Textos (5 idiomas, `i18n/<lang>/fw-chain.json`)

| chave | en | pt-BR | es | de | it |
|---|---|---|---|---|---|
| `fw.chain.view_only` | VIEW ONLY | SÓ VISUALIZAÇÃO | SÓLO LECTURA | NUR ANSICHT | SOLA VISTA |
| `fw.chain.view_hint` | TAP THE LOCK OR EFX TO EDIT | TOQUE NO CADEADO OU EFX PARA EDITAR | TOCA EL CANDADO O EFX PARA EDITAR | SCHLOSS ODER EFX ZUM BEARBEITEN | TOCCA IL LUCCHETTO O EFX PER MODIFICARE |

Depois: `python3 tools/i18n.py gen`. O gerado (`src/ui/i18n_msgs.*`) entra no commit.

### Design visual (spec do selo e da barra travada)

Mundo visual preservado: `theme.h` — âmbar só em ação/pressão, superfícies quase preto, Barlow Semi Condensed,
ícones lineares 1 px. Nada de gradiente, glow ou emoji. A barra travada usa a anatomia que a tela já tem
(`outlined()` = caixa de borda 2 px, raio 4, chip de 32 px dentro da faixa de 41 px).

- **Faixa** (y = `BAR_Y + 2`, h = `BAR_H - 3` = 41): `bg C_BG`, `bar_line` em `C_LINE` (sem o acento da borda).
- **Esquerda, x = `UI_PAD` (14)**: dica `T(MSG_CHAIN_VIEW_HINT)` em `font_tag_12`, `C_DIM`, `letter_space 1`,
  centralizada na vertical. Nada de ícone aqui (o cadeado vive no selo; repetir seria ruído).
- **Direita**: o **selo** = chip `outlined(x = UI_W - UI_PAD - 148, y = (41 - 32) / 2, w = 148, h = 32, raio 4)`,
  borda `C_WIRE`, fundo `C_BG`, ícone `icon_lock` 14 px em `C_LABEL` + `T(MSG_CHAIN_VIEW_ONLY)` em
  `font_tag_12`, `C_LABEL`, `letter_space 1`. Alvo de toque = ≈158 × 42 (≈13 × 9 mm): o chip tem 32 px de
  altura e o toque se estende 5 px além dele (`lv_obj_set_ext_click_area`), cobrindo a faixa.
  Na mesma posição do EDIT para o dedo aprender o lugar: o que muda é o texto, não o endereço.
- **Pressão**: o selo troca (borda `C_LABEL`, fundo `0x161514`) enquanto o dedo está nele — o mesmo par que a
  casa usa nos chips ativos. Sem animação além disso; o feedback é a barra virar a de edição no toque.
- **Travada, o rodapé é leitura, não convite**: os 3 `param_cell` mostram rótulo `C_LABEL`, valor `C_LABEL`
  (não `C_TEXT`) e a barrinha em `C_BORDER_OFF` (não na cor da categoria). Assim não parecem knobs ativos.
- **BPM / VOL da barra do topo**, travada, não abre o modo tempo/volume (o pedido de `tempo_request` é
  ignorado); voltam a funcionar assim que destrava.
- **Estados cobertos**: preset vazio (grade só com `+`), preset com 12 blocos, bloco desligado, nome longo,
  os 5 idiomas (de e en são os mais largos), preset paralelo e dual (a barra travada não depende do modo).

### Documentação

- `docs/controls.md`: a navegação (o pedal liga na CHAIN travada), a seção da CHAIN (selo, o que fica inerte,
  EFX), e a linha do EFX em "01 Preset".
- `docs/verification.md`: linha da matriz de navegação com o boot travado.

## Verificação e aceite

1. `python3 tools/wvbuild.py host` e `build/host/waveod-sim --fw blobs/... --out out/shots ...`:
   - boot = CHAIN travada; selo e dica legíveis a 480 × 272;
   - toque no selo = barra normal de edição; EFX na home = chain editável;
   - toques/arrasto na grade travada não mudam o preset (mesma screenshot antes/depois);
   - os 5 idiomas sem clipping (o inglês e o alemão são os mais longos).
2. `python3 tools/i18n.py check --strict`.
3. `build/host/waveod-tests blobs/QME-200_FW_USB_V1.2.2.bin` (suíte completa, 0 falhas).
4. Emulador ARM: `python3 tools/run_linux.py package` + `python3 tools/emu.py out/QME-200_waveod.bin
   shot:boot tap:<selo> shot:unlocked`.
5. Gravar com `python3 tools/flash.py flash --jump --yes` e conferir no pedal: boot travado, selo destrava,
   EFX nas três abas abre editando, troca de preset por footswitch continua.

## Fica a cargo de quem implementa

- Nomes das mensagens (`MSG_CHAIN_VIEW_ONLY`, `MSG_CHAIN_VIEW_HINT`).
- O realce de pressão do selo no código (borda `C_LABEL`, fundo `0x161514`) e o ajuste fino da largura do
  chip se algum idioma pedir 4 px a mais.
- Se a dica da esquerda também aceita toque (pode aceitar: mesma ação, alvo maior) — decisão de conforto,
  não muda o que a tela faz.
