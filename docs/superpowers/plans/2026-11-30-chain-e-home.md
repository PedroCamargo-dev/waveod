# A cadeia é a home — Implementation Plan

> **Status:** implemented (2026-11-30/12-01); the unchecked steps below are the record of the plan, not an
> outstanding task.

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** `EXIT`/`‹` e segurar `EXIT` voltam para a CHAIN (a home), e `EXIT` na chain destravada religa a trava.

**Architecture:** `ui_mode_tab()` (a função que define a home) vira `ui_home()` e devolve `SCR_CHAIN`; `ui_back()`
ganha o caso "já estou na home: religa a trava".

**Tech Stack:** C11, LVGL 9, simulador `build/host/waveod-sim`, emulador ARM `tools/emu.py`.

**Spec:** `docs/superpowers/specs/2026-11-30-chain-e-home-design.md`

## Global Constraints

- `ui_home()` devolve `SCR_CHAIN`; nenhum outro lugar redefine a home.
- A trava (`chain_locked`) só é escrita em: boot (`ui.c`), aba de modo mostrada (`show`), EFX (`scr_chain.c`), selo
  (`scr_chain.c`), EFX/BPM de uma aba (`scr_preset.c`, `top_bar.c`) e agora o `EXIT` na home (`ui_back`).
- Nada muda no desenho da chain, no boot, nas abas ou nos footswitches.
- Todo texto de tela já existe no catálogo; esta task não adiciona chave.

---

### Task 1: A cadeia é a home

**Files:**
- Modify: `src/ui/ui.c` (`ui_back`, o uso em segurar EXIT), `src/ui/ui_internal.h` (declaração/comentário),
  `src/ui/midi_control.c` (uso), `src/ui/widgets/top_bar.c` (uso)
- Modify: `docs/controls.md`, `docs/superpowers/specs/2026-11-29-cadeia-inicial-travada-design.md`

**Interfaces:**
- Produces: `enum screen_id ui_home(void);` (em `ui_internal.h`, no lugar de `ui_mode_tab`), devolvendo `SCR_CHAIN`.
- Consumes: `ui_ctx.chain_locked` (já existe), `show(id)`, `ui_tab(id)`.

- [ ] **Step 1: Ver o estado atual (vermelho)**

Run: `python3 tools/wvbuild.py host && build/host/waveod-sim --fw blobs/QME-200_FW_USB_V1.2.2.bin --out out/shots wait:3200 press:EXIT wait:300 shot:home_before_00`
Expected: `home_before_00.png` mostra a home do PRESET (número grande, nome, PRESET VOL) — o que esta task muda.

- [ ] **Step 2: `ui_home()` no lugar de `ui_mode_tab()`**

Em `src/ui/ui_internal.h`, trocar a declaração por:

```c
enum screen_id ui_home(void);                   /* the chain: home (`EXIT`, hold EXIT and the MIDI CC go there) */
```

Em `src/ui/ui.c`, a função:

```c
enum screen_id ui_home(void)
{
    return SCR_CHAIN;
}
```

e os usos: `ui_back()` (`if (ctx.current != ui_home()) show(ui_home());`) e o segurar EXIT
(`ui_tab(ui_home());`). Em `src/ui/midi_control.c` e `src/ui/widgets/top_bar.c`, trocar as chamadas de
`ui_mode_tab()` por `ui_home()`. Nenhum outro uso deve sobrar (`grep -rn "ui_mode_tab" src/` vazio).

- [ ] **Step 3: `EXIT` na home religa a trava**

No começo do `ui_back()`, antes do caso da pilha:

```c
void ui_back(void)
{
    if (ctx.depth) {
        show(ctx.stack[--ctx.depth]);
        return;
    }
    if (ctx.current == SCR_CHAIN) {              /* home: EXIT puts the chain back in view only */
        if (!ctx.chain_locked) {
            ctx.chain_locked = 1;
            ctx.rev++;
        }
        return;
    }
    show(ui_home());
}
```

- [ ] **Step 4: Build e as capturas**

Run: `python3 tools/wvbuild.py fw && python3 tools/wvbuild.py host`

Run: `build/host/waveod-sim --fw blobs/QME-200_FW_USB_V1.2.2.bin --out out/shots wait:3200 shot:home_10_boot tap:400,182 wait:300 shot:home_11_unlocked press:EXIT wait:300 shot:home_12_relocked tap:400,182 wait:300 tap:80,90 wait:300 shot:home_13_edit press:EXIT wait:300 shot:home_14_back_chain`

Expected: `home_10_boot` travada; `home_11_unlocked` com EDIT; `home_12_relocked` de volta ao selo; `home_13_edit` na
tela EDIT; `home_14_back_chain` na chain **destravada** (o EXIT do EDIT volta pela pilha, não religa).

- [ ] **Step 5: `EXIT` de uma aba de modo cai na chain travada**

Run: `build/host/waveod-sim --fw blobs/QME-200_FW_USB_V1.2.2.bin --out out/shots wait:3200 tap:100,22 wait:300 tap:40,110 wait:500 shot:home_20_tab_preset press:EXIT wait:400 shot:home_21_chain`

(abrir a aba PRESET pelo **botão do modo** na barra e pelo seletor — `cc:31:0` só troca o modo, não navega)

Expected: `home_20_tab_preset` na home do PRESET; `home_21_chain` na chain **travada**.

- [ ] **Step 6: Documentação**

- `docs/controls.md`: onde diz "‹ or EXIT go back one level. Holding EXIT goes home from anywhere. Home is the tab of
  the footswitch mode (PRESET, STOMP or CENAS)" → a home é a **CHAIN**; as abas de modo são alcançadas pelo botão do
  modo na barra (e pelas teclas/MIDI). Na seção 05 Chain: acrescentar que `EXIT` na chain destravada volta ao
  `SÓ VISUALIZAÇÃO`.
- `docs/superpowers/specs/2026-11-29-cadeia-inicial-travada-design.md`: onde afirma que `EXIT` volta para a aba do
  modo, corrigir para a nova regra, com uma linha apontando para a spec desta mudança.

- [ ] **Step 7: Suíte e emulador**

Run: `python3 tools/i18n.py check --strict && build/host/waveod-tests blobs/QME-200_FW_USB_V1.2.2.bin`

Run: `python3 tools/run_linux.py package && python3 tools/emu.py out/QME-200_waveod.bin wait:2800 shot:home_emu_boot press:EXIT wait:400 shot:home_emu_exit`

Expected: `check` limpo; suíte `0 failed`; no emulador, o boot na chain travada e o `EXIT` mantendo a chain.

- [ ] **Step 8: Commit**

```bash
git add src/ui/ui.c src/ui/ui_internal.h src/ui/midi_control.c src/ui/widgets/top_bar.c docs/controls.md docs/superpowers/specs/2026-11-29-cadeia-inicial-travada-design.md
git commit -m "ui: a cadeia é a home; EXIT nela volta ao só visualização"
```
