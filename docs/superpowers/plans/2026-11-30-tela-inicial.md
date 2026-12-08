# TELA INICIAL — Implementation Plan

> **Status:** implemented (2026-11-30/12-01), then **removed** by `dba269e` ("sync the firmware sources with
> Marcos' main"). The part still wanted (boot on a chosen footswitch mode) came back on 2026-12-08 in
> `2026-12-08-modo-inicial-design.md`; the chain pages are not back. The unchecked steps below are the record of
> the original attempt, not an outstanding task.

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Um ajuste GLOBAL › TELA › TELA INICIAL (5 opções, padrão CADEIA) decide a tela do boot e a home do `EXIT`.

**Architecture:** `settings.home_page` (append-only no registro) → `ui_home()` devolve a tela; o boot monta a tela,
aplica o modo quando é cadeia e trava; `ui_back()` religa a trava na cadeia quando a home é cadeia.

**Tech Stack:** C11, LVGL 9, catálogo i18n em JSON + `tools/i18n.py`, simulador `waveod-sim`, emulador ARM.

**Spec:** `docs/superpowers/specs/2026-11-30-tela-inicial-design.md`

## Global Constraints

- `settings.home_page` é append-only no fim de `struct stored` (`src/model/settings.c`); registro antigo lê 0 =
  CADEIA, o padrão novo — nenhum outro campo muda.
- O boot e `ui_home()` leem o mesmo mapeamento; nada redefine a home em outro lugar.
- Trava (`chain_locked`) só é escrita onde já é: boot, aba de modo (`show`), EFX, selo, EFX/BPM de aba e o `EXIT`
  na home-cadeia.
- Texto de tela só pelo catálogo (5 idiomas) + `python3 tools/i18n.py gen`; os gerados entram no commit.
- Nada muda na cadeia desenhada, no selo, no EFX das abas, nos footswitches ou no boot travado da cadeia.

---

### Task 1: O ajuste TELA INICIAL

**Files:**
- Modify: `src/model/settings.h`, `src/model/settings.c`
- Modify: `src/ui/ui.c` (boot e `ui_back`), `src/ui/ui_internal.h` (`ui_home` comentário)
- Modify: `src/ui/screens/scr_settings.c` (linha nova em GLOBAL › TELA)
- Modify: `i18n/{en,pt-BR,es,de,it}/fw-settings.json` + gerados (`src/ui/i18n_msgs.c/.h`)
- Modify: `docs/controls.md`, `docs/superpowers/specs/2026-11-29-cadeia-inicial-travada-design.md`

**Interfaces:**
- Produces: `uint8_t home_page` em `struct settings` (0 CADEIA, 1 CADEIA·STOMP, 2 STOMP, 3 CENAS, 4 PRESET);
  `enum screen_id ui_home(void)` passa a mapear a página.
- Consumes: `ui_ctx.settings`, `ui_ctx.chain_locked`, `show(id)`, `footswitch_set_mode(ui, mode)`.

- [ ] **Step 1: O campo, sem quebrar registro antigo**

Em `src/model/settings.h`, depois de `ctl_list`:

```c
    uint8_t home_page;                      /* the page the pedal boots on and the home of EXIT (SETTINGS_HOME_*) */
```

e:

```c
#define SETTINGS_HOME_CHAIN       0         /* the chain, footswitches in preset mode (the default) */
#define SETTINGS_HOME_CHAIN_STOMP 1         /* the chain, footswitches in stomp mode */
#define SETTINGS_HOME_STOMP       2
#define SETTINGS_HOME_SCENES      3
#define SETTINGS_HOME_PRESET      4
#define SETTINGS_HOME_PAGES       5
```

Em `src/model/settings.c`: `uint8_t home_page;` no fim de `struct stored`; copiar em `to_stored`; ler em
`settings_load` com `s->home_page = o.home_page < SETTINGS_HOME_PAGES ? o.home_page : 0;`; acrescentar ao
`defaults` e à comparação de "nada a salvar" em `settings_save`.

- [ ] **Step 2: `ui_home()` e o boot**

Em `src/ui/ui.c`:

```c
enum screen_id ui_home(void)
{
    switch (ui_context()->settings->home_page) {
    case SETTINGS_HOME_CHAIN_STOMP: return SCR_CHAIN;
    case SETTINGS_HOME_STOMP:       return SCR_STOMP;
    case SETTINGS_HOME_SCENES:      return SCR_SCENE;
    case SETTINGS_HOME_PRESET:      return SCR_PRESET;
    default:                        return SCR_CHAIN;
    }
}
```

No `ui_init()`, no lugar do boot atual: montar o modo a partir da página (cadeia-STOMP → `FS_MODE_STOMP`; as outras
páginas → o modo que `show()` já aplica na aba; cadeia → o modo salvo), `ctx.chain_locked = 1` quando a página é uma
cadeia, e `show(ui_home())`.

No `ui_back()`, o caso da cadeia no topo fica:

```c
    if (ctx.current == SCR_CHAIN) {
        if (ui_home() != SCR_CHAIN)                 /* home is another page: go there */
            show(ui_home());
        else if (!ctx.chain_locked) {               /* home is the chain: EXIT puts it back in view only */
            ctx.chain_locked = 1;
            ctx.rev++;
        }
        return;
    }
```

- [ ] **Step 3: A linha em GLOBAL › TELA**

Em `src/ui/screens/scr_settings.c`: um `R_HOME_PAGE` no enum, ao lado de `R_LANGUAGE`, com nome
`MSG_SETTINGS_HOME_PAGE`, os cinco valores (`MSG_SETTINGS_HOME_CHAIN`, `MSG_SETTINGS_HOME_CHAIN_STOMP`,
`MSG_TOP_MODE_STOMP`, `MSG_TOP_MODE_SCENES`, `MSG_TOP_MODE_PRESET`) e o ciclo gravando `settings_touch()`.

- [ ] **Step 4: Os textos**

Em `i18n/<lang>/fw-settings.json`, três chaves por idioma:

| chave | en | pt-BR | es | de | it |
|---|---|---|---|---|---|
| `fw.settings.home_page` | INITIAL PAGE | TELA INICIAL | PANTALLA INICIAL | STARTSEITE | PAGINA INIZIALE |
| `fw.settings.home_chain` | CHAIN | CADEIA | CADENA | KETTE | CATENA |
| `fw.settings.home_chain_stomp` | CHAIN · STOMP | CADEIA · STOMP | CADENA · STOMP | KETTE · STOMP | CATENA · STOMP |

Run: `python3 tools/i18n.py gen && python3 tools/i18n.py check --strict`.

- [ ] **Step 5: Build e as capturas**

Run: `python3 tools/wvbuild.py fw && python3 tools/wvbuild.py host`

Run: `build/host/waveod-sim --fw blobs/QME-200_FW_USB_V1.2.2.bin --out out/shots wait:3200 shot:home_30_boot press:MENU wait:400 shot:home_31_menu tap:70,60 wait:400 shot:home_32_global tap:<a linha TELA> wait:300 shot:home_33_row`

Expected: `home_30_boot` na cadeia travada (padrão CADEIA); a linha TELA INICIAL visível com `CADEIA`, os cinco
valores ao ciclar (uma captura por valor, se possível), e `EXIT` a partir de GLOBAL caindo na página escolhida (prova
ao vivo de `ui_home()` para pelo menos CADEIA, PRESET e CADEIA · STOMP).

- [ ] **Step 6: A página CADEIA · STOMP no boot**

Provar que o modo é aplicado: com `home_page = 1`, o boot tem de abrir a cadeia **travada** e um footswitch tem de
ligar/desligar um bloco (não trocar preset). Use o caminho que conseguir (ajustar o ajuste pela tela e relançar o
simulador com o flash que ele gravou, ou um build temporário com o padrão em 1) e **documente o caminho** no
relatório. Se não houver caminho honesto, diga isso — não invente evidência.

- [ ] **Step 7: Suíte e emulador**

Run: `python3 tools/i18n.py check --strict && build/host/waveod-tests blobs/QME-200_FW_USB_V1.2.2.bin`
Run: `python3 tools/run_linux.py package && python3 tools/emu.py out/QME-200_waveod.bin wait:2800 shot:home_emu_boot`

- [ ] **Step 8: Documentação**

`docs/controls.md`: a home agora é a **página escolhida** (GLOBAL › TELA › TELA INICIAL); corrigir as duas frases que
a re-review apontou (`:21` "always sits at the top level" e `:477-478` "(EFX, BPM / VOL)" → só o EFX deixa a aba
atrás, o BPM / VOL usa `ui_tab`); a linha nova na tabela do GLOBAL. Na spec da cadeia travada
(`2026-11-29-cadeia-inicial-travada-design.md`), corrigir "toda entrada na chain volta travada" e o re-lock sem o
qualificador de topo, apontando para a spec desta mudança.

- [ ] **Step 9: Commit**

```bash
git commit -m "ui: TELA INICIAL (boot e home do EXIT) com cinco páginas"
```
