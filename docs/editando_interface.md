# Mapa: editar a interface da pedaleira

> A interface da pedaleira é **LVGL 9** em `src/ui/` (480 × 272). A interface do **waveod Studio** (PC) é
> Svelte em `studio/ui/` e é outra coisa — o mapa dela está no fim, para não misturar.

O caminho mental é:

```
tema/paleta → tela (src/ui/screens) → widgets → input/touch → build → screenshot no simulador/emulador → flash
```

---

## 1. Onde cada coisa mora

| Caminho | O que é |
|---|---|
| `src/ui/ui.c` | gerencia as telas, o display LVGL, o toast, a pilha de navegação e o `ui_tick()` do loop principal |
| `src/ui/ui_internal.h` | `enum screen_id`, `struct screen`, `struct ui_ctx` e a API de navegação (`ui_go`, `ui_back`, `ui_tab`) |
| `src/ui/ui.h` | API pública da UI (`ui_init`, `ui_input`, `ui_tick`, `ui_notice`, `ui_alert`) |
| `src/ui/theme.h` / `theme.c` | paleta (`C_*`), tamanhos (`UI_W`, `UI_H`, `UI_PAD`, `UI_TOPBAR_H`), fontes e helpers |
| `src/ui/screens/scr_*.c` | uma tela por arquivo (PRESET, STOMP, CHAIN, EDIT, MENU, SETTINGS...) |
| `src/ui/widgets/` | widgets reutilizáveis: `top_bar`, `param_cell`, `row_list`, `block`, `analyzer` |
| `src/ui/gesture.h` / `gesture.c` | toque: tap, long press, drag, swipe |
| `src/ui/fonts/` | fontes C geradas por `tools/mkfonts.py` |
| `src/ui/images/` | ícones e logo gerados por `tools/mkicons.py` / `tools/mkimages.py` |
| `src/app/app.c` | loop principal: chama `ui_init()` e `ui_tick()` |
| `cmake/sources.cmake` | lista de fontes do firmware; **toda tela nova entra aqui** |
| `config/lv_conf.h` | configuração do LVGL (gerada por `tools/mkconf.py`) |
| `docs/controls.md` | o que cada botão/encoder faz em cada tela |
| `docs/architecture.md` | arquitetura, memória (SDRAM/OCRAM) e integração com o modelo |

---

## 2. Como uma tela funciona

Toda tela é um `struct screen` (`src/ui/ui_internal.h`):

```c
struct screen {
    void (*create)(struct ui_ctx *ui, lv_obj_t *root);               /* constrói os objetos LVGL (uma vez) */
    void (*enter)(struct ui_ctx *ui);                                /* opcional: ao abrir */
    void (*refresh)(struct ui_ctx *ui);                              /* redesenha o estado atual */
    int  (*input)(struct ui_ctx *ui, const struct input_event *ev);  /* 1 = consumiu o evento */
    void (*leave)(struct ui_ctx *ui);                                /* opcional: ao sair */
    void (*tick)(struct ui_ctx *ui);                                 /* opcional: periódico */
};
```

Exemplo real mínimo: `src/ui/screens/scr_menu.c`.

- `create` monta os objetos uma vez (labels, caixas, ícones, binds de gesto).
- `refresh` só atualiza textos/cores/posições; é chamado quando `ui->rev` muda.
- `input` trata encoder e botões; retorne `1` quando consumir.
- `tick` roda a cada volta do loop (medidores, animações); não bloqueie.
- `leave` cancela drag/estado temporário.

O estado da tela fica em um `static` próprio, de preferência em `SDRAM_BSS` (a tela roda da SDRAM):

```c
#include "platform/sdram.h"
#include "ui/sdram_code.h"     /* sempre o último include: esta tela roda da SDRAM */

static struct {
    lv_obj_t *label;
    int sel;
} s SDRAM_BSS;
```

### Navegação

| Função | Efeito |
|---|---|
| `ui_go(id)` | abre a tela empilhando a atual; `‹`/EXIT voltam |
| `ui_back()` | volta um nível; sem pilha, volta para a tela do modo atual |
| `ui_tab(id)` | mostra uma tela de topo (PRESET/STOMP/CENAS/CHAIN/TUNER) e limpa a pilha |
| `ui_changed()` | o rig mudou: recalcula estado derivado e redesenha |
| `ui_toast(texto)` | mensagem curta no rodapé |

Regra do design: **navegar não muda o modo dos footswitches**; só escolher um modo (aba, o seletor de modo da
barra do topo, os footswitches, MIDI) muda.

---

## 3. Mudar o visual sem criar tela

### Cores e medidas

Em `src/ui/theme.h`:

```c
#define C_BG        0x0A0A09
#define C_TEXT      0xEDEBE6
#define C_ACCENT    0xF2AF48      /* âmbar */
#define C_TUNED     0x75DF8F      /* verde */
#define C_CLIP      0xFB5855      /* vermelho */
#define UI_W        480
#define UI_H        272
#define UI_PAD      14
#define UI_TOPBAR_H 44
```

Use `rgb(C_ACCENT)`, `theme_menu_color(menu)` / `theme_menu_dim(menu)` para a cor da categoria.

### Helpers de desenho

```c
lv_obj_t *theme_box(lv_obj_t *parent, int x, int y, int w, int h, uint32_t bg);
void theme_face(lv_obj_t *root);          /* a face perfurada: pontos de 8 em 8 px sobre a tela toda */
lv_obj_t *theme_frame(lv_obj_t *parent, int x, int y, int w, int h, int radius, uint32_t line);
                                          /* um cartão que é janela na face: sem fundo, uma linha de 1 px */
lv_obj_t *theme_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, int letter_space);
lv_obj_t *theme_icon(lv_obj_t *parent, const lv_image_dsc_t *icon, uint32_t color);
void theme_set_text(lv_obj_t *label, const char *text);   /* só muda se diferente */
void theme_set_color(lv_obj_t *obj, uint32_t color);
void theme_set_bg(lv_obj_t *obj, uint32_t color);
void theme_set_border(lv_obj_t *obj, uint32_t color);
```

### Widgets prontos

| Widget | Uso |
|---|---|
| `widgets/top_bar.h` | barra superior: menu, modo, preset, andamento / volume, cena, SAVE, medidores |
| `widgets/home_card.h` | os cartões das telas iniciais: badge numerada na cor da tecla, célula e nome centrados, barra |
| `widgets/fs_keys.h` | as peças das telas iniciais: o canto do preset e os cartões das chaves (vistas da cadeia) |
| `widgets/dock.h` | os três knobs da tela inicial (as outras telas) |
| `widgets/strip.h` | a cadeia como fileira de blocos (a tela da cadeia) |
| `widgets/tile.h` | um bloco da cadeia, com anel de seleção e barra de hold |
| `widgets/segs.h` | segmentos de texto na barra superior (páginas, modos) |
| `widgets/sheet.h` | folha que sobe da base (o seletor de modo, o menu da cena) |
| `widgets/analyzer.h` | analisador de espectro |

### Fontes, ícones e logo

```bash
python3 tools/mkfonts.py          # precisa de Node/npx; gera src/ui/fonts/*.c
                                  # (font_letter_44 e font_stencil_30/76: as letras das telas iniciais e o número
                                  #  do preset, Saira Stencil One, OFL em assets/fonts/src/)
python3 tools/mkicons.py          # sem dependências; gera src/ui/images/icons.c/.h
python3 tools/mkimages.py         # precisa de Pillow; gera o logo do boot
```

- Fontes: edite `assets/fonts/src`, ajuste `FONTS` em `tools/mkfonts.py`, rode e **commite** os `.c` gerados.
- Ícones: adicione o path SVG em `tools/mkicons.py` (`SINGLE` ou `CATEGORIES`), rode e use o nome em
  `src/ui/images/icons.h`.
- Logo: troque `assets/logo/waveod_logo.png` e rode `mkimages.py`.

---

## 4. Criar uma tela nova — passo a passo

Vamos criar uma tela `MEU PAINEL`, aberta pelo MENU.

### 4.1 Declarar o id e o `screen`

Em `src/ui/ui_internal.h`:

```c
enum screen_id {
    ...
    SCR_PRESETS, SCR_MENU,
    SCR_MYSCREEN,                 /* novo */
    SCR_COUNT
};

extern const struct screen screen_myscreen;
```

### 4.2 Escrever a tela

`src/ui/screens/scr_myscreen.c`:

```c
#include "ui/i18n.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"
#include "ui/widgets/top_bar.h"
#include "platform/sdram.h"
#include "ui/sdram_code.h"        /* último */

static struct {
    lv_obj_t *title, *value;
    int n;
} s SDRAM_BSS;

static void create(struct ui_ctx *ui, lv_obj_t *root)
{
    (void)ui;
    s.title = theme_label(root, &font_title_40, C_TEXT, 0);
    theme_set_text(s.title, T(MSG_MYSCREEN_TITLE));   /* a chave vai em i18n/<lang>/fw-screens.json */
    lv_obj_align(s.title, LV_ALIGN_TOP_LEFT, UI_PAD, UI_TOPBAR_H + 18);

    s.value = theme_label(root, &font_value_26, C_ACCENT, 0);
    lv_obj_align(s.value, LV_ALIGN_BOTTOM_LEFT, UI_PAD, -UI_PAD);
}

static void refresh(struct ui_ctx *ui)
{
    (void)ui;
    top_bar_sub(T(MSG_MYSCREEN_TITLE));
    char text[24];
    lv_snprintf(text, sizeof text, T(MSG_MYSCREEN_VALUE), s.n);
    theme_set_text(s.value, text);
}

static int input(struct ui_ctx *ui, const struct input_event *ev)
{
    int d = ui_turned(ev, ENC_MENU);
    if (d) {
        s.n += d;
        ui->rev++;                /* pede refresh */
        return 1;
    }
    return 0;
}

const struct screen screen_myscreen = { create, 0, refresh, input, 0, 0 };
```

### 4.3 Registrar no gerenciador

Em `src/ui/ui.c`, no array `screens[]`:

```c
[SCR_MYSCREEN] = &screen_myscreen,
```

### 4.4 Adicionar ao build

Em `cmake/sources.cmake`, junto das outras telas:

```cmake
    ui/screens/scr_myscreen.c
```

### 4.5 Abrir a tela

Opção A — de qualquer lugar:

```c
ui_go(SCR_MYSCREEN);      /* ‹/EXIT voltam */
```

Opção B — como card do MENU (`src/ui/screens/scr_menu.c`):

```c
#define CARDS 9            /* era 8 */

static const struct {
    uint16_t name;             /* id do catálogo (T() mostra no idioma atual) */
    const lv_image_dsc_t *icon;
    enum screen_id id;
    int tab;
} items[CARDS] = {
    ...
    { MSG_MYSCREEN_TITLE, &icon_g_eq, SCR_MYSCREEN, 0 },
};
```

Se quiser um ícone novo, gere em `tools/mkicons.py` e use `&icon_...` de `ui/images/icons.h`.

> O MENU usa uma grade 4 × 2; ao passar de 8 cards, ajuste `CARD_W`/`CARD_H`/`GRID_GAP` para caber.

### 4.6 Build e screenshot

```bash
# firmware
python3 tools/wvbuild.py fw

# simulador de PC (mais rápido para iterar). Ele não cria a pasta: crie antes.
python3 tools/wvbuild.py host
mkdir -p out/shots
build/host/waveod-sim --fw blobs/QME-200_FW_USB_V1.2.2.bin --out out/shots \
    wait:3000 shot:preset tap:17,22 wait:300 shot:menu \
    turn:MENU:8 press:MENU wait:300 shot:meu_painel
```

O `tap:17,22` é o ≡ no canto superior esquerdo (abre o MENU); `turn:MENU:8` seleciona o 9º card e
`press:MENU` o abre. Ajuste se o seu card estiver em outra posição.

Comandos úteis do simulador:

```text
press:B      hold:B       (B = MENU EXIT EFX SAVE DRUM GLOBAL CTRL EXP A B C D UP DOWN)
turn:E:N     (E = MENU K1 K2 K3)
tap:X,Y      long:X,Y     drag:X0,Y0:X1,Y1
down:X,Y     move:X,Y     up
wait:MS      shot:NOME
```

O emulador ARM roda o firmware de verdade:

```bash
python3 tools/run_linux.py package
python3 tools/emu.py out/QME-200_waveod.bin shot:boot press:MENU shot:menu
```

Para gravar no pedal, use o comando já validado:

```bash
python3 tools/flash.py flash --jump --yes
```

---

## 5. Toque e controles

O toque é uma camada sobre o LVGL (`src/ui/gesture.h`):

```c
gesture_bind(obj, handler, tag);                 /* tap / long / drag */
gesture_bind_hold(obj, handler, tag, track);     /* segurar preenche uma barra; solta = tap */
gesture_bind_drag(obj, handler, tag, hold_ms);   /* segurar para arrastar */
```

O handler recebe:

```c
struct gesture {
    enum gesture_kind kind;   /* TAP, LONG, DRAG, DRAG_END */
    int tag;                  /* o que você passou no bind */
    int x, y, dx, dy;
    int first, vertical, held;
};
```

Helpers: `gesture_swipe_x(g)`, `gesture_swipe_y(g)`.

Para manter a paridade com os controles físicos:

- `ui_turned(ev, ENC_x)` — detentes do encoder;
- `ui_pressed(ev, BTN_x)` — botão pressionado;
- `ui_param_drag(ui, slot, k, g)` — arrastar = girar knob;
- `ui_volume_drag`, `ui_bpm_drag` — gestos do volume/tempo.

Regra do projeto: **toda ação de toque tem um equivalente em botão/encoder** (documentado em
`docs/controls.md`).

---

## 6. Cuidados que evitam dor de cabeça

| Cuidado | Por quê |
|---|---|
| `#include "ui/sdram_code.h"` por último | a tela roda da SDRAM; o pragma vale para o arquivo |
| Estado em `SDRAM_BSS` | a `.bss` da OCRAM é curta; o que é da UI vai para SDRAM |
| Criar objetos só em `create` | `refresh` roda muitas vezes; recriar vaza memória e pisca |
| `theme_set_text` / `theme_set_color` | só redesenha quando muda |
| `ui->rev++` ou `ui_changed()` | é o que faz o `refresh` ser chamado |
| Não bloquear em `tick`/`refresh` | o loop principal também cuida de áudio/USB |
| Alvos de toque ≥ ~9 mm | o painel é 480 × 272; o topo tem 44 px |
| Textos vêm do catálogo | `T(MSG_...)` no lugar do literal; chave em `i18n/<lang>/*.json`, `i18n.py gen` + `check --strict` |
| Sem `malloc` por frame | memória e fragmentação; reuse objetos |

---

## 7. Mapa da interface do Studio (PC)

Se você quer editar a interface do **editor no PC**, não é `src/ui`; é `studio/ui` (Svelte 5 + Vite):

| Caminho | O que é |
|---|---|
| `studio/ui/src/App.svelte` | decide qual tela aparece (`studio.screen`) e monta o layout |
| `studio/ui/src/components/*.svelte` | telas/componentes (Grid, PresetsScreen, EffectsScreen, PerfScreen...) |
| `studio/ui/src/lib/api.ts` | a única ponte com o Python; em browser usa `demo.ts` |
| `studio/ui/src/lib/*.svelte.ts` | estado reativo (store, pedal, fx, drums, nam...) |
| `studio/waveod_studio/webapp.py` | `class Api`: os métodos que o JavaScript chama (`rig()`, `edit()`, `library()`...) |
| `studio/ui/vite.config.ts` | build para `studio/waveod_studio/web/` |
| `studio/ui/package.json` | `npm run dev`, `npm run build`, `npm run check` |

Fluxo de desenvolvimento:

```bash
cd studio/ui
npm install
npm run dev                 # Vite em http://localhost:5173

# em outro terminal:
cd ../..
python3 -m waveod_studio --web --dev    # a janela usa o servidor do Vite (recarrega ao salvar)
```

Para gerar a página que o app usa:

```bash
cd studio/ui && npm run build
```

Regras:

- Toda chamada ao pedal passa por `lib/api.ts` → `webapp.py` (`Api`). Não abra MIDI direto no componente.
- Para uma tela nova: crie o componente, adicione o caso em `App.svelte`, e um botão/aba em
  `components/TopBar.svelte` que mude `studio.screen`.
- O backend de demonstração (`lib/demo.ts`) permite trabalhar só no navegador, sem pedal.
- O visual do Studio segue o mesmo mundo da pedaleira (quase preto, âmbar, Barlow Semi Condensed + Plex Mono),
  mas o layout é 1440 × 900, não 480 × 272.

---

## 8. Checklist final

- [ ] A tela compila e aparece pelo caminho real (MENU ou `ui_go`).
- [ ] `create` só cria; `refresh` só atualiza.
- [ ] O estado está em `SDRAM_BSS` e o include de SDRAM é o último.
- [ ] Encoder e botões fazem o mesmo que o toque.
- [ ] Testei no simulador com `shot:` em pelo menos 2 estados.
- [ ] Testei no emulador ARM (`tools/emu.py`) antes de gravar.
- [ ] O firmware novo foi gravado com `tools/flash.py flash --jump --yes`.
- [ ] Se mexi em fonte/ícone, rodei o gerador e commitei os `.c`.
