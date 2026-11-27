# Agentes e skills do waveod

Dois papéis, cada um com uma skill de processo:

| Papel | Agente | Skill |
|---|---|---|
| Criar/portar/medir efeitos | `.claude/agents/waveod-effect-engineer.md` | `.claude/skills/waveod-effects/SKILL.md` |
| Editar a interface (pedaleira LVGL e Studio Svelte) | `.claude/agents/waveod-ui-designer.md` | `.claude/skills/waveod-ui-design/SKILL.md` |

## Como usar

- No Claude Code, o agente é escolhido pelo nome (`waveod-effect-engineer`, `waveod-ui-designer`).
- No **OpenCode V2**, os mesmos agentes estão em `.opencode/agents/` (`mode: all`), e as skills são
  descobertas automaticamente em `.claude/skills` (compatibilidade documentada do OpenCode).
- A skill também pode ser carregada diretamente (`waveod-effects`, `waveod-ui-design`).
- Os dois guias práticos ficam em `docs/criando_efeitos.md` e `docs/editando_interface.md`.

## Regra dos dois

Nenhum dos dois começa a implementar antes do **gate de descoberta**:

- efeitos: nome, menu, diferencial, **esquema elétrico**/pesquisa, parâmetros, entrega, id, aceite;
- interface: superfície, tela/componente, objetivo, estados, restrições, o que não pode mudar, aceite.

## Textos: o catálogo manda (v0.1.2)

Desde a v0.1.2 **nenhum texto de interface é escrito no código**. O catálogo é `i18n/<lang>/*.json`
(en, pt-BR, es, de, it) e a referência é `docs/i18n.md`.

- **Pedaleira (C):** `#include "ui/i18n.h"`; `T(MSG_...)` no lugar do texto; tabelas de textos viram
  `uint16_t` de ids lidos com `T(names[i])`; formatos ficam `lv_snprintf(out, size, T(MSG_X), a, b)`.
  Chaves `fw.*` (pedal) e `shared.*` (o pedal e o Studio mostram igual).
- **Studio (Svelte):** `import { t, tn, num, decimal } from '../lib/i18n.svelte'`; `t('area.key')` para
  `studio.area.key`; as chaves são tipadas e uma chave inexistente quebra `npm run check`.
- **Backend (Python):** `from waveod_studio.i18n import tr`; `tr('area.key', name=...)`.
- Depois de mexer no catálogo: `python3 tools/i18n.py gen` (commitando os gerados) e
  `python3 tools/i18n.py check --strict` (é o que o CI roda).
- **Não se traduz:** nome de efeito, nome/valor de parâmetro, unidades (Hz, dB, ms, BPM) e termos de
  produto (MIDI, CC, EXP, MOD). Esses continuam como o descritor do bloco os escreve.

## Build, teste e pedal (Linux)

```bash
python3 tools/wvbuild.py host && build/host/waveod-tests   # testes de PC
python3 tools/run_linux.py all                            # fw + host + testes + update
python3 tools/run_linux.py emu                            # emulador ARM (screenshots)
python3 tools/run_linux.py studio                         # Studio headless (EmuTransport)
python3 tools/i18n.py check --strict                      # catálogo (CI)
python3 tools/flash.py flash --jump --yes                  # gravar no pedal
```

> ⚠️ A porta USB do pedal é exclusiva: feche o Studio antes de gravar (`flash.py probe` responde
> "porta em uso" se outro programa a segura), e reabra depois.

## Design

A skill de interface exige carregar `impeccable` e `design-taste-frontend` antes de propor ou editar
componentes; `frontend-design` também, se existir no harness. O design da pedaleira é LVGL 480 × 272;
o do Studio é Svelte/CSS 1440 × 900. Não são a mesma superfície.
