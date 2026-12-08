# Cadeia inicial travada — Implementation Plan

> **Status:** implemented (2026-11-30/12-01); the unchecked steps below are the record of the plan, not an
> outstanding task. The screens were captured with `waveod-sim` and `tools/emu.py`.

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** O pedal liga na aba CHAIN, travada em modo só visualização, destravando pelo selo ou pelo EFX.

**Architecture:** Um único estado no contexto da UI (`ui_ctx.chain_locked`) diz se a chain está travada. A tela da
chain lê esse estado no `refresh` (barra + rodapé) e nos handlers (nada de edição). O boot abre a CHAIN; a home
re-arma a trava; o EFX abre a chain já destravada.

**Tech Stack:** C11, LVGL 9, CMake (presets `fw` e `host`), simulador `build/host/waveod-sim`, catálogo i18n em
JSON + `tools/i18n.py`, ícones por `tools/mkicons.py`.

**Spec:** `docs/superpowers/specs/2026-11-29-cadeia-inicial-travada-design.md`

## Global Constraints

- Tela 480 × 272; código das telas roda da SDRAM — `#include "ui/sdram_code.h"` por último.
- Objetos LVGL criados só em `create`; `refresh` atualiza texto/cor/posição.
- Cor e fonte só por `theme.h` (`C_BG`, `C_LINE`, `C_WIRE`, `C_DIM`, `C_LABEL`, `C_TEXT`, `C_OFF`, `C_BORDER_OFF`,
  `font_tag_12`, `font_label_12`, `font_body_14`); âmbar só em ação.
- Todo texto de tela vem do catálogo: `i18n/<lang>/fw-*.json` nos 5 idiomas → `python3 tools/i18n.py gen` →
  `python3 tools/i18n.py check --strict`; `src/ui/i18n_msgs.*` gerados entram no commit.
- Paridade toque ↔ botão/encoder em toda ação.
- Nada de `malloc` por frame, nada de bloqueio em `refresh`.
- A grade 2×6, os fios, os modos de roteamento e o fluxo de edição **não mudam**.

## Review Focus

- **Modo salvo dos footswitches no boot:** abrir na CHAIN não pode perder o modo salvo (preset / stomp / cenas);
  um footswitch na chain travada continua trocando de preset.
- **Idioma trocado com a tela aberta:** `relang()` reconstrói as telas e chama `enter`; a trava precisa sobreviver
  (estado no ctx, `enter` não re-trava) e o selo precisa nascer no idioma novo.
- **Chegada travada com o modo tempo/volume aberto de antes:** a barra tem de mostrar o selo, nunca o TAP TEMPO.
- **Paridade toque ↔ encoder travada:** tocar um bloco e girar o MENU fazem o mesmo (seleciona e mostra os
  parâmetros; não editam).
- **EFX na chain destravada:** continua ligando/desligando o bloco; destravar não pode engolir o ON/OFF.

---

### Task 1: Textos e ícone

**Files:**
- Modify: `i18n/en/fw-chain.json`, `i18n/pt-BR/fw-chain.json`, `i18n/es/fw-chain.json`, `i18n/de/fw-chain.json`, `i18n/it/fw-chain.json`
- Generated: `src/ui/i18n_msgs.c`, `src/ui/i18n_msgs.h`
- Modify: `tools/mkicons.py` (lista `SINGLE`)
- Generated: `src/ui/images/icons.c`, `src/ui/images/icons.h`

**Interfaces:**
- Produces: `MSG_CHAIN_VIEW_ONLY`, `MSG_CHAIN_VIEW_HINT` (enum em `src/ui/i18n_msgs.h`) e `icon_lock`
  (`const lv_image_dsc_t`, 14 px) para as Tasks 3 e 4.

- [ ] **Step 1: Acrescentar as duas chaves nos 5 catálogos**

Valores exatos (upper case, como a tela mostra):

| chave | en | pt-BR | es | de | it |
|---|---|---|---|---|---|
| `fw.chain.view_only` | VIEW ONLY | SÓ VISUALIZAÇÃO | SÓLO LECTURA | NUR ANSICHT | SOLA VISTA |
| `fw.chain.view_hint` | TAP THE LOCK OR EFX TO EDIT | TOQUE NO CADEADO OU EFX PARA EDITAR | TOCA EL CANDADO O EFX PARA EDITAR | SCHLOSS ODER EFX ZUM BEARBEITEN | TOCCA IL LUCCHETTO O EFX PER MODIFICARE |

- [ ] **Step 2: Gerar e conferir o catálogo**

Run: `python3 tools/i18n.py gen && python3 tools/i18n.py check --strict`
Expected: `check` sem erro; `grep -c "MSG_CHAIN_VIEW_ONLY\|MSG_CHAIN_VIEW_HINT" src/ui/i18n_msgs.h` → 2.

- [ ] **Step 3: O ícone de cadeado**

Em `tools/mkicons.py`, na lista `SINGLE`, acrescentar:

```python
    ('lock', 'M7 10V7a5 5 0 0 1 10 0v3M5 10h14v10H5z', 14, 2.2),
```

- [ ] **Step 4: Gerar os ícones**

Run: `python3 tools/mkicons.py && grep -n "icon_lock" src/ui/images/icons.h`
Expected: `extern const lv_image_dsc_t icon_lock;`.

- [ ] **Step 5: Compilar o firmware com os gerados novos**

Run: `python3 tools/wvbuild.py fw`
Expected: `Linking C executable waveod.elf` sem erro.

- [ ] **Step 6: Commit**

```bash
git add i18n tools/mkicons.py src/ui/i18n_msgs.c src/ui/i18n_msgs.h src/ui/images/icons.c src/ui/images/icons.h
git commit -m "i18n: cadeia travada, selo e dica; ícone de cadeado"
```

---

### Task 2: Estado da trava e boot na CHAIN

**Files:**
- Modify: `src/ui/ui_internal.h` (struct `ui_ctx`, depois de `int scene_mode;`)
- Modify: `src/ui/ui.c` (`show()`, `ui_init()`)

**Interfaces:**
- Produces: `struct ui_ctx.chain_locked` (`uint8_t`). Vale 1 quando a chain abre travada: posto no boot, re-armado
  ao mostrar uma aba de modo (PRESET / STOMP / CENAS) e zerado por quem pede edição (Task 3, selo; Task 5, EFX).
- Consumes: nada.

- [ ] **Step 1: Ver o estado atual (vermelho)**

Run: `mkdir -p out/shots && python3 tools/wvbuild.py host && build/host/waveod-sim --fw blobs/QME-200_FW_USB_V1.2.2.bin --out out/shots wait:3200 shot:10_boot`
Expected: `out/shots/10_boot.png` mostra a home PRESET (número grande, nome do preset, 3 knobs). É o que esta task
muda.

- [ ] **Step 2: O campo no contexto**

Em `src/ui/ui_internal.h`, depois de `int scene_mode;`:

```c
    uint8_t chain_locked;           /* CHAIN opens read-only: the selo or EFX unlocks it (scr_chain.c) */
```

- [ ] **Step 3: A home re-arma a trava**

Em `show()` (`src/ui/ui.c`), no ramo que já trata as abas de modo:

```c
    if (id == SCR_PRESET || id == SCR_STOMP || id == SCR_SCENE) {       /* the footswitches follow the tab */
        footswitch_set_mode(&ctx, id == SCR_SCENE ? FS_MODE_SCENE : id == SCR_STOMP ? FS_MODE_STOMP : FS_MODE_PRESET);
        ctx.chain_locked = 1;
    }
```

- [ ] **Step 4: O boot na CHAIN, com o modo salvo dos footswitches**

Em `ui_init()`, substituir a última linha (`/* the mode the pedal was left in */ show(...);`) por:

```c
    /* the pedal starts on the chain, read-only (scr_chain.c); the footswitches keep the mode it was left in */
    footswitch_set_mode(&ctx, settings->scene_mode ? FS_MODE_SCENE
                        : globals->fs_group == FS_STOMP ? FS_MODE_STOMP : FS_MODE_PRESET);
    ctx.chain_locked = 1;
    show(SCR_CHAIN);
```

- [ ] **Step 5: Ver o boot na CHAIN (verde), e o footswitch ainda trocando preset**

Run: `python3 tools/wvbuild.py host && build/host/waveod-sim --fw blobs/QME-200_FW_USB_V1.2.2.bin --out out/shots wait:3200 shot:20_boot_chains press:B wait:300 shot:21_next_preset`
Expected: `20_boot_chains.png` mostra a grade 2×6 com fios; `21_next_preset.png` mostra outro preset (a grade muda).

- [ ] **Step 6: Commit**

```bash
git add src/ui/ui_internal.h src/ui/ui.c
git commit -m "ui: o pedal liga na cadeia (estado da trava no contexto)"
```

---

### Task 3: A barra travada (selo, dica e rodapé em leitura)

**Files:**
- Modify: `src/ui/screens/scr_chain.c` (struct de estado, `create_bar`, `refresh_bar`, `refresh_params`, `refresh`)

**Interfaces:**
- Consumes: `ui->chain_locked` (Task 2), `MSG_CHAIN_VIEW_ONLY` / `MSG_CHAIN_VIEW_HINT` / `icon_lock` (Task 1),
  `outlined()` e `theme_box()` já existentes na tela.
- Produces: `static void on_unlock(...)` — o handler do selo — que faz `ui->chain_locked = 0; ui->rev++;`.

- [ ] **Step 1: Ver o estado atual (vermelho)**

Run: `build/host/waveod-sim --fw blobs/QME-200_FW_USB_V1.2.2.bin --out out/shots wait:3200 shot:30_locked_bar`
Expected: a chain aberta no boot ainda mostra a barra de edição (ON/OFF, modelo, EDIT), não o selo.

- [ ] **Step 2: Os objetos da barra travada**

No `struct` de estado da tela (o de `s`), acrescentar:

```c
    lv_obj_t *view, *view_hint, *view_icon, *view_text, *view_chip;
```

Em `create_bar()`, no fim: `s.view = theme_box(root, 0, y, UI_W, h, C_BG);` e, dentro dele:

```c
    s.view_hint = theme_label(s.view, &font_tag_12, C_DIM, 1);
    lv_label_set_text(s.view_hint, T(MSG_CHAIN_VIEW_HINT));
    lv_obj_align(s.view_hint, LV_ALIGN_LEFT_MID, UI_PAD, 0);
    s.view_chip = outlined(s.view, UI_W - UI_PAD - 148, (h - CHIP_H) / 2, 148, CHIP_H, 4);
    s.view_icon = theme_icon(s.view_chip, &icon_lock, C_LABEL);
    lv_obj_align(s.view_icon, LV_ALIGN_LEFT_MID, 10, 0);
    s.view_text = theme_label(s.view_chip, &font_tag_12, C_LABEL, 1);
    lv_label_set_text(s.view_text, T(MSG_CHAIN_VIEW_ONLY));
    lv_obj_align(s.view_text, LV_ALIGN_LEFT_MID, 30, 0);
    gesture_bind(s.view_chip, on_unlock, 0);
    lv_obj_add_event_cb(s.view_chip, chip_pressing, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(s.view_chip, chip_release, LV_EVENT_RELEASED, NULL);
```

com o handler do selo e o realce de pressão:

```c
static void on_unlock(struct ui_ctx *ui, const struct gesture *g);      /* tap: chain_locked = 0, ui->rev++ */
static void chip_pressing(lv_event_t *e);                                  /* border C_LABEL, bg 0x161514 */
static void chip_release(lv_event_t *e);                                /* border C_WIRE, bg C_BG */
```

- [ ] **Step 3: A barra travada no refresh**

No começo de `refresh_bar()`, depois de calcular `dragging`:

```c
    if (ui->chain_locked) {                     /* read-only: the selo and the way in, nothing to press */
        show(s.view, 1);
        show(s.fx, 0); show(s.jt, 0); show(s.tempo, 0); show(s.message, 0); show(s.drag_bar, 0);
        theme_set_bg(s.bar_line, C_LINE);
        return;
    }
    show(s.view, 0);
```

- [ ] **Step 4: O rodapé com cara de leitura**

Em `refresh_params()`, no ramo do bloco (o `param_cell_set` final), trocar as cores quando travada:

```c
        int locked = ui->chain_locked;
        param_cell_set(c, label, scene ? T(MSG_CHAIN_SCENE) : "", p.text, ui_param_frac(&p),
                       C_LABEL, locked ? C_LABEL : C_TEXT, locked ? C_BORDER_OFF : slot_color(ui, slot));
```

- [ ] **Step 5: Travada, o BPM / VOL não abre tempo e volume**

Em `refresh()`, no bloco de `ui->tempo_request`: quando `ui->chain_locked`, apenas zerar o pedido. Logo depois,
se `sel.kind == SEL_TEMPO` com a tela travada, chamar `tempo_close(ui)` (o modo tempo/volume não pode sobreviver
a uma chegada travada).

- [ ] **Step 6: Ver a barra travada e o selo destravando (verde)**

Run: `build/host/waveod-sim --fw blobs/QME-200_FW_USB_V1.2.2.bin --out out/shots wait:3200 shot:40_locked tap:400,182 wait:300 shot:41_unlocked`
Expected: `40_locked.png` mostra a dica à esquerda, o selo com cadeado à direita, os parâmetros em cinza;
`41_unlocked.png` volta a mostrar ON/OFF · modelo · EDIT.

Depois, a chegada travada com o tempo/volume aberto de antes (a barra nunca mostra TAP TEMPO travada):

Run: `build/host/waveod-sim --fw blobs/QME-200_FW_USB_V1.2.2.bin --out out/shots wait:3200 tap:400,182 wait:200 tap:310,22 wait:300 shot:42_tempo press:EXIT wait:200 press:MENU wait:300 shot:43_locked_again`
Expected: `43_locked_again.png` mostra o selo e os parâmetros do bloco — não o TAP TEMPO (se o toque em 390,22 não
pegar o BPM / VOL, a tela fica no bloco e a asserção continua valendo).

- [ ] **Step 7: Commit**

```bash
git add src/ui/screens/scr_chain.c
git commit -m "ui: a cadeia travada mostra o selo e o rodapé em leitura"
```

---

### Task 4: Travada, a tela não edita

**Files:**
- Modify: `src/ui/screens/scr_chain.c` (`on_cell`, `on_joint`, `on_pill`, `on_power`, `on_model`, `on_edit`,
  `on_mode`, `on_param`, `on_page`, `input`)

**Interfaces:**
- Consumes: `ui->chain_locked` (Task 2); o selo já destrava (Task 3).
- Produces: nada para as outras tasks.

- [ ] **Step 1: Ver o furo (vermelho)**

Run: `build/host/waveod-sim --fw blobs/QME-200_FW_USB_V1.2.2.bin --out out/shots wait:3200 tap:80,90 tap:80,90 wait:200 shot:50_edit_leak`
Expected: com dois toques no bloco o simulador abre a tela EDIT — a trava ainda não segura nada.

- [ ] **Step 2: Os guards nos gestos**

Em cada um destes handlers, primeira linha:

```c
    if (ui->chain_locked)
        return;
```

`on_joint`, `on_pill`, `on_power`, `on_model`, `on_edit`, `on_mode`, `on_param`, `on_page`. Em `on_cell`, o `TAP`
continua selecionando e os outros gestos param:

```c
    case GESTURE_TAP:
        if (ui->chain_locked) {
            choose(ui, SEL_CELL, cell);             /* locked: select only, never edit */
            break;
        }
        /* ... o comportamento de hoje, inalterado ... */
    case GESTURE_LONG:
    case GESTURE_DRAG:
    case GESTURE_DRAG_END:
        if (ui->chain_locked)
            return;
        /* ... inalterado ... */
```

- [ ] **Step 3: O teclado travado**

Em `input()`, logo depois do bloco do giro do MENU (`step`) e antes dos knobs:

```c
    if (ui->chain_locked) {                         /* read-only: nothing edits; EXIT and the footswitches stay */
        if (ui_pressed(ev, BTN_EFX)) {
            ui->chain_locked = 0;
            ui->rev++;
            return 1;
        }
        return 0;                                   /* not consumed: the global handlers (EXIT, SAVE...) still run */
    }
```

Devolver 0 (e não 1) é o ponto: em `ui_input`, o EXIT só é tratado quando a tela devolve 0 — travar o resto não
pode trancar o músico dentro da tela.

- [ ] **Step 4: Ver que nada muda (verde)**

Run: `build/host/waveod-sim --fw blobs/QME-200_FW_USB_V1.2.2.bin --out out/shots wait:3200 shot:60_before drag:70,72:200,150 wait:200 hold:MENU wait:200 turn:K1:4 wait:200 press:MENU wait:300 press:CTRL wait:300 shot:61_after_edits tap:80,90 wait:200 tap:80,90 wait:300 shot:62_tap_selects press:EXIT wait:300 shot:63_home tap:400,182 wait:300 shot:64_selo`
Expected: `61_after_edits.png` igual a `60_before.png` a menos dos medidores da barra do topo (as 5 ações que editam
não fazem nada); `62_tap_selects.png` ainda na chain, com o anel de seleção e o selo — nunca o EDIT; `63_home.png` na
home (o EXIT continua saindo); `64_selo.png` destravado (EDIT de volta).

- [ ] **Step 5: Commit**

```bash
git add src/ui/screens/scr_chain.c
git commit -m "ui: a cadeia travada ignora toque, arrasto, knobs e MENU"
```

---

### Task 5: EFX abre a chain para editar

**Files:**
- Modify: `src/ui/screens/scr_preset.c` (`input()`, o ramo do `BTN_EFX`)

**Interfaces:**
- Consumes: `ui->chain_locked` (Task 2), `ui_go(SCR_CHAIN)`.
- Produces: nada para as outras tasks. STOMP e CENAS herdam por delegarem a `screen_preset.input`.

- [ ] **Step 1: Trocar o ciclo de modo pela chain editável**

```c
    if (ui_pressed(ev, BTN_EFX)) {                  /* edit the chain: it opens unlocked */
        ui->chain_locked = 0;
        ui_go(SCR_CHAIN);
        return 1;
    }
```

Substitui o `ui_set_mode((footswitch_mode(ui) + 1) % 3);`. A troca de modo continua no botão do modo (barra do
topo) e nas funções customizáveis — não mexer nelas.

- [ ] **Step 2: Ver o EFX da home abrindo o EDIT (verde)**

Run: `build/host/waveod-sim --fw blobs/QME-200_FW_USB_V1.2.2.bin --out out/shots wait:3200 press:EXIT wait:200 shot:70_home press:EFX wait:300 shot:71_efx_edit`
Expected: `70_home.png` = home PRESET; `71_efx_edit.png` = a chain **sem** o selo (barra de edição).

- [ ] **Step 3: Ver que o EFX na chain destravada continua ON/OFF**

Run: `build/host/waveod-sim --fw blobs/QME-200_FW_USB_V1.2.2.bin --out out/shots wait:3200 press:EFX wait:300 shot:72_chain press:EFX wait:300 shot:73_block_off`
Expected: `73_block_off.png` mostra o bloco selecionado com OFF na barra (o ON/OFF não foi engolido).

- [ ] **Step 4: Commit**

```bash
git add src/ui/screens/scr_preset.c
git commit -m "ui: EFX abre a cadeia pronta para editar"
```

---

### Task 6: Documentação e entrega

**Files:**
- Modify: `docs/controls.md` (linha 60-62: onde o pedal começa; §01 Preset: a linha do EFX; §02 Stomp e §Cenas: o
  EFX; §05 Chain: o estado travado e o selo)
- Modify: `docs/verification.md` (a linha da navegação do "Fluxo de Uso": boot na chain travada)
- Modify: `docs/superpowers/specs/2026-11-29-cadeia-inicial-travada-design.md` (estado: implementado)

**Interfaces:**
- Consumes: tudo acima. Produces: nada.

- [ ] **Step 1: `docs/controls.md`**

- Onde diz que o pedal começa no modo em que foi deixado: o pedal **liga na CHAIN travada**; o modo dos
  footswitches continua o que foi deixado (settings/globais).
- §01 Preset, linha do EFX: `| EFX | The chain, ready to edit |` (no lugar do ciclo de modos).
- §02 Stomp e §Cenas: "EFX goes to the next mode" → "EFX opens the chain ready to edit; the mode chooser is the
  mode button in the top bar".
- §05 Chain: um parágrafo novo com o estado travado (selo, o que fica inerte, toque/EFX destrava, o rodapé é
  leitura, o BPM / VOL não abre enquanto travada).

- [ ] **Step 2: `docs/verification.md`**

Na tabela da navegação, acrescentar: boot na chain travada; selo destrava; EFX nas três abas abre editando;
toque/arrasto/knobs inertes na travada — verificado com `waveod-sim` e `tools/emu.py`.

- [ ] **Step 3: Os 5 idiomas sem clipping**

Run: `for L in 0 1 2 3 4; do build/host/waveod-sim --fw blobs/QME-200_FW_USB_V1.2.2.bin --lang $L --out out/shots wait:3200 shot:80_lang$L; done`
Expected: em cada um, o selo e a dica cabem (sem corte e sem sobreposição).

- [ ] **Step 4: O catálogo e a suíte completa**

Run: `python3 tools/i18n.py check --strict && python3 tools/wvbuild.py host && build/host/waveod-tests blobs/QME-200_FW_USB_V1.2.2.bin`
Expected: `check` limpo; a suíte termina em `0 failed`.

- [ ] **Step 5: O emulador ARM**

Run: `python3 tools/run_linux.py package && python3 tools/emu.py out/QME-200_waveod.bin shot:boot tap:400,182 shot:unlocked`
Expected: o boot emulado mostra a chain travada e o toque no selo destrava.

- [ ] **Step 6: Commit**

```bash
git add docs/controls.md docs/verification.md docs/superpowers/specs/2026-11-29-cadeia-inicial-travada-design.md
git commit -m "docs: a cadeia no boot, travada, e o EFX que abre para editar"
```

- [ ] **Step 7: Gravar no pedal (só com o pedal conectado)**

Run: `python3 tools/flash.py probe && python3 tools/flash.py flash --jump --yes`
Expected: o pedal reinicia na chain travada; o selo destrava; o EFX nas três abas abre editando; o footswitch
continua trocando de preset.
