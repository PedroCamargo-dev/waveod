# TELA INICIAL: a página do boot e a home do EXIT

Data: 2026-11-30 · Estado: aprovado pelo usuário (3 regras) · Superfície: pedaleira (`src/ui`, `src/model`)

## Intenção

O usuário escolhe **em que página o pedal liga** e para onde o `EXIT` / `‹` / segurar `EXIT` voltam. Hoje a cadeia é
fixa como home; o ajuste torna isso uma escolha, com cinco páginas — inclusive a cadeia nas duas versões de
footswitch (preset e stomp), que é como o usuário quer tocar.

## As cinco páginas (aprovadas)

| # | valor | tela | o que mostra | footswitches |
|---|---|---|---|---|
| 0 | CADEIA | `SCR_CHAIN` | grade + selo, **travada** | o modo salvo (preset ou stomp, como hoje) |
| 1 | CADEIA · STOMP | `SCR_CHAIN` | a mesma grade + selo, **travada** | ligam/desligam blocos (modo STOMP) |
| 2 | STOMP | `SCR_STOMP` | os cards dos footswitches | ligam/desligam blocos |
| 3 | CENAS | `SCR_SCENE` | as 4 cenas | trocam de cena |
| 4 | PRESET | `SCR_PRESET` | número, nome, amp/cab, knobs | trocam preset |

Padrão de fábrica: **0 — CADEIA**.

## Regras

1. A página escolhida é a tela do **boot** e a **home** (`ui_home()`): `EXIT`/`‹` com a pilha vazia, segurar `EXIT` e
   o CC de MIDI de home vão para ela.
2. Se a página é uma das duas cadeias, o boot aplica o modo de footswitch dela (PRESET ou STOMP) e abre **travada**
   (`chain_locked = 1`). O modo continua trocável na sessão (botão do modo, teclas, MIDI).
3. `EXIT` na cadeia **no topo da pilha**: se a home é uma cadeia, **religa a trava** (`SÓ VISUALIZAÇÃO`) sem navegar;
   se a home é outra página, navega para ela. Aberta sobre uma aba pelo EFX, o `EXIT` volta para essa aba (pilha).
4. **EFX não muda**: em qualquer um dos três modos (pela aba) ele abre a cadeia **editável**; na cadeia travada ele
   destrava. O selo destrava pelo toque.
5. A troca do ajuste vale **na hora** para a home e no **próximo boot** para a tela inicial; não navega sozinho.

## Onde

- `src/model/settings.h` / `settings.c`: `uint8_t home_page` (0..4) no fim do registro (append-only; registro antigo
  lê 0 = CADEIA, que é o padrão) e no `defaults`.
- `src/ui/ui_internal.h` / `ui.c`: `ui_home()` passa a devolver a tela da página; o boot monta a tela, aplica o modo e
  trava quando é cadeia; `ui_back()` ganha o caso "home é cadeia → religa".
- `src/ui/screens/scr_settings.c`: linha **TELA INICIAL** em GLOBAL › TELA, com os cinco valores.
- `i18n/*/fw-settings.json` (5 idiomas): rótulo + os dois valores novos (CADEIA, CADEIA · STOMP); PRESET / STOMP /
  CENAS reusam `fw.top.mode_*`.
- Docs: `docs/controls.md` (a home, a linha nova, o `EXIT`), a spec da cadeia travada (a home agora é configurável) e
  a desta mudança.

## Fora de escopo

- O desenho da cadeia, o selo, o EFX das abas, o boot travado da cadeia e os footswitches não mudam.
- Nada de escolher "onde liga" e "home do EXIT" separados: é um ajuste só.

## Aceite

- GLOBAL › TELA › TELA INICIAL mostra as 5 opções e cicla; o valor persiste (salvo no registro).
- Com **CADEIA**: boot travado (como hoje); `EXIT` na cadeia destravada no topo religa.
- Com **PRESET**: boot na home do preset; `EXIT` de telas sem tela atrás vai para ela; MENU ainda abre a cadeia
  travada.
- Com **CADEIA · STOMP**: boot na cadeia travada **e** footswitches no modo stomp (um footswitch liga/desliga bloco).
- `python3 tools/i18n.py check --strict`, suíte 0 falhas, simulador com as capturas, emulador ARM.
