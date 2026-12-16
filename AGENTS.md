# AGENTS.md — regras do waveod

Este repositório é um fork de `zxmarcos/waveod` (remote `origin`). A `main` do fork **contém** a `main`
do Marcos e, por cima, o trabalho do fork: app Android nativo, wvlib, elfgen/fwemu, docs e manuais em
pt-BR. A `main` do Marcos é a fonte do firmware e do waveod Studio.

## Regra 0 — sempre em cima da branch mais atualizada

**Nunca implemente sobre uma branch atrasada.** Antes de qualquer coisa nova (feature, correção, refactor,
doc, release), a base precisa ser a mais atualizada que existe — o Marcos **e** o fork:

1. `git fetch origin --tags && git fetch fork` — busca os dois remotes.
2. `tools/sync_upstream.sh --check` — mostra o que o Marcos publicou de novo.
3. Atualize a base **antes** de escrever código:
   - na `main`: `tools/sync_upstream.sh` — traz o Marcos, faz o merge e empurra para `fork/main`;
   - numa branch de trabalho: `git merge origin/main` (o Marcos) **e** `git merge fork/main` (o fork),
     ou rebase sobre a `main` já atualizada.
4. Crie a branch a partir da `main` atualizada (nunca de uma branch velha) e só então implemente.

Vale para **todo** trabalho, não apenas quando o pedido é "sincronizar". Se a branch em que você está
ficou atrás da `main`, atualize-a (merge ou rebase) antes de continuar.

### Cuidado: "N commits à frente" engana depois de squash

Uma branch pode parecer "à frente da main" e **não ter nenhum trabalho único**: um squash merge (PR)
não deixa os commits originais como ancestrais, então `git rev-list` conta a mais e até `git cherry`
marca `+` (ele compara patch-id, que um squash não reproduz). Antes de concluir que há trabalho a
recuperar, compare **conteúdo**:

```bash
mb=$(git merge-base main <branch>)
files=$(git diff --name-only $mb..<branch>)
git diff main <branch> -- $files      # vazio = já está tudo na main → branch redundante
```

Se a branch for ancestral da `main` ou esse diff vier vazio, ela é uma foto antiga: trabalhe pela
`main` e descarte. Nunca faça merge "para não perder" — isso duplica história e pode reintroduzir
código velho.

Em conflito, resolva mantendo o trabalho do fork **e** a mudança do Marcos — nunca `--ours`/`--theirs`
cegos (um merge silencioso já apagou trabalho do fork uma vez). O **mapa de propriedade** em
[`docs/ownership-map.md`](docs/ownership-map.md) diz, para cada diretório, se é exclusivo do fork,
exclusivo do Marcos ou zona de sobreposição — consulte antes de resolver. Detalhes do processo:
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

## Refactors e mudanças de semântica

Antes de mudar o significado de um campo, flag, enum ou estado existente — e em todo refactor de telas,
navegação ou fluxo:

- **Audite todos os usos** do símbolo e liste os casos especiais que dependem do significado antigo.
- **Não sobrecarregue um campo com dois significados**: se precisa de "abre a tela X" e "tem página própria",
  são dois conceitos — use dois campos ou um sentinela explícito.
- **Migre cada caso especial explicitamente**; não conte com o `default` de um `switch`.
- **Só está pronto com um check que falha se o caso especial sumir** (`tests/test_*.c` ou `tools/check_*.py`).
- Se algo "sumiu" depois de um refactor, a primeira suspeita é campo sobrecarregado ou caso especial não migrado.

Exemplo: na v0.6.7 o `open` do cartão de ajustes significava "o que o toque abre" e virou "a tela que abre no
lugar da página do grupo". O Tuner tinha as duas coisas (`open = R_TUNER` + linhas próprias) e ficou sem página
(A4, som ao afinar e as três opções de visor) até o `f39c3b0`. O guard é `tools/check_settings_tuner.py`.

## Looper e Drum — opcionais via CMake presets

Os módulos **looper** e **drum machine** são opcionais, controlados pela flag
`WAVEOD_ENABLE_LOOPER_DRUM` no CMake. Dois presets estão disponíveis:

- **`fw-lite`** (padrão): sem looper/drum; a memória liberada vai em parte para os pools dos efeitos:
  buffer de 6,8 MiB para 10,9 MiB (`0xADF000`, até `0x81E00000`) e estado de 272 KB para 320 KB (a OCRAM
  que o `.bss` deixou livre; 4 capturas de Clone caem de ~95% para ~81% — ver `src/engine/pools.c`)
- **`fw-full`**: com looper/drum, funcionalidade completa

### Build commands

```bash
# Firmware lite (sem looper/drum)
cmake --preset fw-lite && cmake --build --preset fw-lite

# Firmware full (com looper/drum)
cmake --preset fw-full && cmake --build --preset fw-full

# Testes em ambas as configurações
cmake --preset host-lite && cmake --build --preset host-lite && build/host-lite/waveod-tests
cmake --preset host-full && cmake --build --preset host-full && build/host-full/waveod-tests
```

### Código condicional

Todo o código looper/drum no firmware é envolvido em `#ifdef WAVEOD_ENABLE_LOOPER_DRUM`.
Os seguintes elementos **NÃO** são guardados e sempre compilam (backward compat):
- Enum values `FSF_LOOPER=5`, `FSF_DRUM=6`, `FSF_DRUM_NEXT=18`, `FSF_DRUM_PREV=19` em `src/fw/preset_format.h`
- Campos do struct globals (`loop_rec`, `loop_play`, `drum_genre`, etc.) em `src/fw/globals_format.h/c`
- `BTN_DRUM = 1u << 4` em `src/platform/controls.h`
- Entradas `FSF_LOOPER`/`FSF_DRUM*` em `src/model/assign.c`

### Linker script

O linker script é gerado via `configure_file` a partir de `qme200.ld.in`. As seções
`.looper` e `.drum_pack` só aparecem no firmware full.

### Studio e Android

O Studio (Python/Svelte) e o APK Android **não** usam guards condicionais. Eles
funcionam com qualquer firmware — comandos de drum/looper simplesmente não têm efeito
quando o firmware lite está instalado.
