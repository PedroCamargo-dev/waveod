# AGENTS.md — regras do waveod

Este repositório é um fork de `zxmarcos/waveod` (remote `origin`). A `main` do fork **contém** a `main`
do Marcos e, por cima, o trabalho do fork: app Android nativo, wvlib, elfgen/fwemu, docs e manuais em
pt-BR. A `main` do Marcos é a fonte do firmware e do waveod Studio.

## Regra 0 — Marcos primeiro, sempre

**Antes de implementar qualquer coisa nova** (feature, correção, refactor, doc, release), a base de
trabalho precisa já conter o que o Marcos publicou:

1. `tools/sync_upstream.sh --check` — mostra o que há de novo no `origin/main`.
2. Traga `origin/main` **antes** de escrever código:
   - na `main`: `tools/sync_upstream.sh`;
   - numa branch de trabalho: `git fetch origin && git merge origin/main`.
3. Só então crie a branch e implemente.

Isso vale para **todo** trabalho, não apenas quando o pedido é "sincronizar". Nunca comece a implementar
sobre uma base atrasada em relação ao Marcos.

Em conflito, resolva mantendo o trabalho do fork **e** a mudança do Marcos — nunca `--ours`/`--theirs`
cegos (um merge silencioso já apagou trabalho do fork uma vez). Detalhes e o que é preservado:
[`docs/syncing-the-fork.md`](docs/syncing-the-fork.md).

Automação: `.github/workflows/upstream-sync.yml` roda todo dia às 06:00 UTC, faz o merge num branch
`sync/marcos` e abre um PR. Mesmo com o bot, a regra acima continua valendo na máquina local.

## Outras regras do projeto

- **Textos de interface:** só no catálogo `i18n/<lang>/*.json`; nada de texto no código. Ver
  [`docs/i18n.md`](docs/i18n.md) e `.claude/README.md`.
- **Papéis:** efeitos → `waveod-effect-engineer`; interface (LVGL e Studio) → `waveod-ui-designer`.
- **Build e testes (Linux):** `python3 tools/wvbuild.py host && build/host/waveod-tests`;
  catálogo: `python3 tools/i18n.py check --strict`.
- **Porta USB do pedal é exclusiva:** feche o Studio antes de gravar (`python3 tools/flash.py probe`
  responde "porta em uso" se outro programa a segura).
