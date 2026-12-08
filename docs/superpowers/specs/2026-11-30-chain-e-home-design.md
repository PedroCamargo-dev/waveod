# A cadeia é a home (mudança de navegação)

Data: 2026-11-30 · Estado: aprovado pelo usuário · Superfície: pedaleira (`src/ui`)

## Intenção

O pedal liga na CHAIN; a partir de agora ela também é **a home**: `EXIT` / `‹`, segurar `EXIT` e o CC de MIDI
que vai para a home voltam para a chain, e não mais para a aba do modo (PRESET / STOMP / CENAS). Na própria chain
**destravada**, `EXIT` religa a trava (volta ao `SÓ VISUALIZAÇÃO`).

Motivo: com a cadeia como primeira tela, o gesto de "voltar" tem de voltar para ela; hoje ele caía no PRESET, o que
o usuário leu como "nunca volta para a chain".

## O que muda

1. `ui_mode_tab()` vira **`ui_home()`** e devolve `SCR_CHAIN`. Os quatro usos (o `ui_back`, segurar `EXIT`, o CC de
   home em `midi_control.c`, e o realce do botão do modo em `top_bar.c`) passam a apontar para a chain. O comentário
   de `ui_internal.h` acompanha.
2. `ui_back()`, com a pilha vazia: se já está na chain, **religa a trava** (`chain_locked = 1`, `rev++`) e não navega;
   senão, `show(ui_home())`.
3. A aba do modo continua a re-armar a trava ao ser mostrada (`show()`), então PRESET / STOMP / CENAS → `EXIT` → chain
   **travada**. O destrave segue pegajoso enquanto você não passar por uma aba de modo.
4. A home do preset fica a **um toque** no botão do modo na barra do topo (o seletor) ou pela tecla customizável/MIDI.
   Os footswitches continuam trocando preset sem sair da chain.
5. `EXIT` dentro de uma tela aberta a partir da chain (EDIT, MODELS…) continua voltando para a chain pela pilha, sem
   destravar nem travar.

## Fora de escopo

- Nada muda no boot, no desenho da chain, no selo, no EFX das abas, nem na regra de re-arme.
- Nada muda em quem não usa navegação: footswitches, MIDI de preset, knobs.

## Aceite

- Boot → chain travada. `EXIT` na chain travada: nada muda visualmente; na chain destravada: volta o selo.
- `EXIT` a partir de PRESET/STOMP/CENAS (mostradas pelo botão do modo) → chain **travada**.
- `EDIT` aberto a partir da chain → `EXIT` → chain, ainda destravada.
- Segurar `EXIT` de qualquer tela → chain.
- Doc: `docs/controls.md` (a frase "home is the tab of the footswitch mode" e as menções ao `EXIT`) e a spec da
  cadeia inicial travada atualizadas.
- `python3 tools/i18n.py check --strict`, a suíte (0 falhas), simulador com as capturas acima e emulador ARM.
