# Mapa de Propriedade — Fork vs Upstream (Marcos)

> **Para quem:** qualquer pessoa ou agente que precise resolver conflitos ao trazer a `main` do Marcos
> (`origin/main`) para o fork. Este documento diz **o que é do fork**, **o que é do Marcos** e **onde
> os dois mexem juntos** — para que a decisão em cada conflito seja imediata, não uma investigação.
>
> Complementa [`syncing-the-fork.md`](syncing-the-fork.md) (o *como* sincronizar) e
> [`AGENTS.md`](../AGENTS.md) (Regra 0). Este documento é o *o quê*.

## Os dois lados

| Remote | De quem | Papel |
|--------|---------|-------|
| `origin` | `zxmarcos/waveod` | Fonte do firmware C/C++, do waveod Studio (Svelte + Python) e dos efeitos built-in |
| `fork` | `PedroCamargo-dev/waveod` | App Android nativo, wvlib, elfgen/fwemu, docs/manuais pt-BR, site, i18n estendida |

A `main` do fork **contém** a `main` do Marcos inteira e, por cima, o trabalho do fork. Quando o
Marcos publica algo novo, o merge traz as mudanças dele; onde ambos mexeram nas mesmas linhas, o git
para e pede decisão. Este mapa diz qual lado preservar em cada zona.

---

## Zonas exclusivas do fork (nunca descarte)

Estes diretórios **não existem** no upstream do Marcos. Se aparecerem num conflito, é porque o git
confundiu caminhos; mantenha tudo.

| Diretório | O que é |
|-----------|---------|
| `android/` | App Android nativo inteiro (Kotlin/Compose, core, toolchain, testes) |
| `tools/elfgen/` | Gerador de ELF para efeitos (aw_shim, presets_c, presets_dsp, ui) |
| `tools/fwemu/` | Emulador de firmware |
| `docs/superpowers/` | Specs e plans de design |
| `docs/images/android-mobile/` | Screenshots do app Android |
| `.claude/`, `.opencode/` | Agentes e skills para IA (waveod-effect-engineer, waveod-ui-designer) |
| `AGENTS.md`, `CLAUDE.md` | Regras do projeto para agentes |
| `AUDITORIA_PRODUTO.md`, `MOD_PORT.md` | Docs internos do fork |
| `assets/logo/pedro_camargo.jpeg` | Foto do fork (o `waveod_logo.png` é dos dois) |

> ⚠️ **Atualizado em 21/12/2026.** `site/`, `i18n/`, `fwports/`, `docs/manual/pt-br/`, `blobs/`,
> `CHANGELOG.pt-BR.md`, `NOTES.md`, `assets/logo/waveod_logo.png` e o wvlib do Studio **também existem no
> upstream** — deixaram de ser exclusivos do fork. Em conflito neles, integre os dois lados. O `param_cell`
> citado abaixo não existe: os widgets próprios do fork são `param_bar` e `home_card`.

> ⚠️ **Regra:** se um arquivo está nesta lista e o merge pede resolução, **mantenha a versão do fork**.
> O Marcos não tem esses arquivos; qualquer "conflito" aqui é artefato de renomeação ou movimento.

---

## Zonas exclusivas do Marcos (aceite a versão dele)

Estes diretórios são mantidos pelo Marcos e o fork **não modifica**. Aceite a versão do upstream
sem revisão.

| Diretório | O que é |
|-----------|---------|
| `third_party/lvgl/` | Biblioteca LVGL vendored |
| `third_party/nam/` | NAM (Neural Amp Modeler) + Eigen + nlohmann |
| `src/blocks/amps/` | Amplificadores built-in (81 arquivos compartilhados, mas a fonte é o Marcos) |
| `config/freestanding/` | Headers freestanding para o firmware |

> ⚠️ **Exceção:** se o fork adicionou algo próprio dentro dessas zonas (raro), o diff mostra. Na
> dúvida, compare com `git diff origin/main -- <arquivo>` antes de aceitar cegamente.

---

## Zonas de sobreposição (decisão necessária)

Aqui **ambos mexem**. São ~600 arquivos fora `third_party/`. A tabela abaixo agrupa por área e diz
a regra de resolução.

> **Novas zonas (merge de 21/12/2026):** o upstream trouxe `src/model/io_volume.*`, `src/model/eq_profile.*`,
> `src/ui/screens/scr_volumes.c`, `src/blocks/pro_eq.c`, `src/fw/fw_update.*`, `src/editor/wv_fw_msgs.c`,
> `src/ui/update_screen.*`, `src/dsp/halfband.h`, `studio/waveod_studio/native.py` e testes novos. O fork tem o
> modelo de trechos (`src/model/trecho.*`), o Android e o elfgen; a UI do fork é a base. O `fw-lite` empresta o
> buffer pool como RAM do update; o registro de settings é lido pelo tamanho (18 bytes do fork, 16..27 do upstream).

### Firmware (`src/`)

| Área | Arquivos | Regra de resolução |
|------|----------|-------------------|
| `src/blocks/amps/` | 81 | Aceite o Marcos (fonte dele). Se o fork adicionou amps novos, mantenha os additions |
| `src/model/` | 34 | **Ambos mexem.** Compare linha a linha: o Marcos muda structs de preset/chain, o fork pode ter campos extras para wvlib/Android |
| `src/engine/` | 34 | **Ambos mexem.** O engine é o coração do DSP; o Marcos otimiza, o fork pode ter hooks para elfgen |
| `src/fw/` | 34 | **Ambos mexem.** Firmware principal; verifique se o fork tem patches para QME-200 |
| `src/board/qme200/` | 27 | **Fork-heavy.** O QME-200 é o hardware do fork; mantenha as adaptações do fork e integre melhorias genéricas do Marcos |
| `src/blocks/drives/` | 27 | Ambos adicionam/modificam drives. Mantenha os do fork, aceite novos do Marcos |
| `src/blocks/mods/` | 26 | Mesma lógica: mantenha fork, aceite novos do Marcos |
| `src/ui/screens/` | 25 | **Ambos mexem.** UI LVGL do pedal; o fork ajusta layout/cores, o Marcos muda telas. Integre ambos |
| `src/ui/` (raiz) | 23 | Widgets, fonts, images do pedal; mesma lógica de screens |
| `src/blocks/delays/` | 18 | Mantenha fork, aceite novos do Marcos |
| `src/editor/` | 16 | Editor de presets; ambos podem ter mudanças |
| `src/blocks/dyn/` | 16 | Dynamics (compressor, gate); mesma lógica |
| `src/dsp/` | 15 | DSP core; o Marcos é a fonte primária, mas verifique patches do fork |
| `src/blocks/reverbs/` | 15 | Mantenha fork, aceite novos do Marcos |
| `src/platform/` | 14 | Abstrações de hardware; o fork tem QME-200, o Marcos tem outras boards |
| `src/host/` | 13 | Host build; ambos mexem para compilar no PC |
| `src/ui/widgets/` | 13 | Widgets LVGL customizados do fork |
| `src/blocks/fx/` | 11 | Efeitos diversos; mantenha fork, aceite novos |
| `src/blocks/circuits/` | 9 | Circuit models; mesma lógica |
| `src/usb/`, `src/sdk/`, `src/nam/`, `src/app/`, `src/input/`, `src/midi/` | ≤8 cada | Verifique caso a caso; geralmente o Marcos é a fonte |
| `src/blocks/{wah,eq,shifter,modfx,clone,synth}/` | ≤7 cada | Mantenha fork, aceite novos do Marcos |

### Studio (`studio/`)

| Área | Arquivos | Regra de resolução |
|------|----------|-------------------|
| `studio/ui/src/components/` | 37 | **Ambos mexem.** UI Svelte do Studio; o fork adiciona wvlib tab, o Marcos muda componentes base. Integre ambos |
| `studio/ui/src/lib/` | 30 | Libs compartilhadas do Studio; mesma lógica |
| `studio/waveod_studio/` | 27 | Backend Python; wvlib.py/wvstore.py existem nos dois. O fork tem blockpaste.py, rawmidi.py, errors.py; o upstream tem native.py (`.prst`). Integre os dois |
| `studio/tests/` | 13 | Testes; ambos adicionam. Mantenha todos |
| `studio/waveod_studio/ui/` | 9 | UI legacy do Studio Python; verifique se ainda é usada |
| `studio/waveod_studio/fonts/` | 8 | Fontes do Studio; aceite o Marcos |
| `studio/packaging/` | 2 | Empacotamento; o fork pode ter ajustes Linux |

### Tools (`tools/`)

| Área | Arquivos | Regra de resolução |
|------|----------|-------------------|
| `tools/` (raiz) | 63 | Scripts Python (wvbuild.py, flash.py, i18n.py, etc.); **ambos mexem**. O fork adiciona scripts próprios, o Marcos atualiza os existentes |
| `tools/circuits/` | 5 | Modelos de circuito; mantenha fork |
| `tools/clonefit/` | 1 | Clone fit tool; mantenha fork |
| `tools/data/` | 1 | Dados auxiliares; verifique |

---

## 🛡️ Blindagem de UI — regra por arquivo

> **Por que esta seção existe:** a UI é a área mais sensível do fork. O fork fez redesigns visuais
> profundos (dock menor, cor cobalt, cards fullscreen, widget unificado de parâmetro, reatividade
> Svelte 5) que **não devem ser perdidos** num merge com o Marcos. Esta seção classifica cada
> arquivo modificado pelo fork em ambas as camadas de UI e dá a regra exata de resolução.
>
> **Como usar:** quando o `sync_upstream.sh` listar um arquivo desta seção em conflito, siga a
> regra da coluna "Resolução". Não improvise.

### Pedal (`src/ui/`) — 87 arquivos modificados pelo fork

#### Telas (`src/ui/screens/`) — alto risco

| Arquivo | Commits fork | Tipo de mudança | Resolução |
|---------|-------------|-----------------|-----------|
| `scr_settings.c` | 24 | Redesign completo (cards fullscreen, layout original restaurado) | **Mantenha o fork.** Se o Marcos adicionou novas settings, integre *dentro* do layout do fork |
| `scr_preset.c` | 17 | Widget unificado de parâmetro, bar estilo home | **Mantenha o fork.** Aceite novos campos do Marcos como adições |
| `scr_target.c` | 13 | Redesign visual | **Mantenha o fork** |
| `scr_chain.c` | 11 | Action bar sobre dock, rows centralizadas | **Mantenha o fork.** Se o Marcos mudou a lógica da chain, integre a lógica, não o layout |
| `scr_looper.c` | 10 | Ajustes visuais | **Mantenha o fork** |
| `scr_browse.c` | 9 | Ajustes | **Mantenha o fork** |
| `scr_drum.c` | 8 | Ajustes | **Mantenha o fork** |
| `scr_tuner.c` | 7 | Três views do tuner | **Mantenha o fork** |
| `scr_eq.c` | 7 | Ajustes | **Mantenha o fork** |
| `scr_scene.c` | 6 | Ajustes | **Mantenha o fork** |
| `scr_stomp.c` | 5 | Ajustes | **Mantenha o fork** |
| `scr_menu.c` | 5 | Ajustes | **Mantenha o fork** |
| `scr_presets.c` | 4 | Ajustes | **Mantenha o fork** |
| `scr_assign.c`, `scr_bank.c`, `scr_control_map.c`, `scr_controls.c`, `scr_exp_cal.c`, `scr_latency.c`, `scr_link.c`, `scr_mic.c`, `scr_mods.c`, `scr_name.c`, `scr_save.c` | ≤4 cada | Ajustes pontuais | **Mantenha o fork.** Se o Marcos adicionou telas novas neste grupo, aceite como adição |

> ⚠️ **`scr_edit.c` foi removido no fork.** A edição de um bloco foi consolidada na `scr_chain.c` (★, `Mic` e
> `Spectrum` na barra; páginas no dock; MENU apertar troca a página e abre o microfone nas páginas do mic). Num merge
> com o Marcos, **não reintroduza** o arquivo: se ele trouxer trabalho novo ali, porte para a `scr_chain.c`.

#### Widgets (`src/ui/widgets/`) — médio risco

| Arquivo | Commits fork | Tipo de mudança | Resolução |
|---------|-------------|-----------------|-----------|
| `top_bar.c` / `.h` | 14 / 6 | Redesign da barra superior | **Mantenha o fork** |
| `dock.c` / `.h` | 6 | Dock menor (footer) | **Mantenha o fork** |
| `home_card.c` | 4 | Cards estilo home | **Mantenha o fork** |
| `param_bar.c` | 3 | Bar de parâmetro | **Mantenha o fork** |
| `fs_keys.c` | 3 | Teclas de footswitch | **Mantenha o fork** |
| `card_row.c` | 3 | Rows de card | **Mantenha o fork** |
| `block_pills.c` | 3 | Pills de bloco | **Mantenha o fork** |
| `analyzer.c/.h`, `block.c/.h`, `list_col.c`, `mod_graph.c/.h`, `row_list.c/.h`, `sheet.c` | ≤2 cada | Ajustes | **Mantenha o fork** |

#### Core da UI (`src/ui/`) — alto risco

| Arquivo | Commits fork | Tipo de mudança | Resolução |
|---------|-------------|-----------------|-----------|
| `ui.c` | 19 | Inicialização, fluxo de telas | **Mantenha o fork.** Se o Marcos adicionou novas telas/hooks, integre como adição |
| `i18n_msgs.c` / `.h` | 18 / 18 | Mensagens i18n do pedal | **Mantenha o fork.** Aceite novas mensagens do Marcos como adições |
| `theme.c` / `.h` | 9 / 9 | Cor cobalt (#0047AB), accent unificado | **Mantenha o fork** |
| `icons.c` / `.h` | 9 / 9 | Ícones customizados | **Mantenha o fork** |
| `i18n.c` / `.h` | ≤4 | Lógica i18n | **Mantenha o fork** |
| `alert.c/.h`, `boot.c/.h`, `diag_panel.c/.h`, `footswitch.c/.h`, `gesture.c/.h`, `leds.c/.h`, `midi_control.c`, `sdram_code.h`, `ui.h`, `ui_internal.h` | ≤4 cada | Ajustes pontuais | **Mantenha o fork** |

#### Fontes (`src/ui/fonts/`) — baixo risco

| Arquivo | Resolução |
|---------|-----------|
| Todas as fontes (`font_hero_76.c`, `font_letter_26.c`, etc.) | **Mantenha o fork.** Se o Marcos adicionar fontes novas, aceite como adição |

#### Imagens (`src/ui/images/`) — baixo risco

| Arquivo | Resolução |
|---------|-----------|
| `logo.c/.h` | **Mantenha o fork** (logo do fork) |
| `icons.c/.h` | **Mantenha o fork** (já listado acima) |

### Studio (`studio/ui/`) — 90 arquivos modificados pelo fork

#### Componentes Svelte — alto risco

| Arquivo | Tipo de mudança | Resolução |
|---------|-----------------|-----------|
| `WvlibView.svelte`, `wvlib.svelte.ts` | wvlib no Studio (compartilhado com o upstream desde dezembro) | **Integre os dois lados** |
| `Grid.svelte`, `MiniGrid.svelte` | Grade responsiva do fork | **Mantenha o fork** |
| `EffectsScreen.svelte`, `PresetsScreen.svelte`, `GlobalScreen.svelte` | Redesign + reatividade Svelte 5 | **Mantenha o fork.** Integre novas props do Marcos |
| `BlockMenu.svelte`, `Browser.svelte`, `ParamPanel.svelte` | Ajustes de layout | **Mantenha o fork** |
| `ConnectScreen.svelte`, `PedalScreen.svelte`, `StatusBar.svelte`, `TopBar.svelte` | Ajustes | **Mantenha o fork** |
| `ControlsEditor.svelte`, `EqPanel.svelte`, `Knob.svelte`, `ModKnobs.svelte`, `ModWave.svelte` | Ajustes | **Mantenha o fork** |
| `DrumsScreen.svelte`, `DrumRoll.svelte`, `DrumImport.svelte` | Ajustes | **Mantenha o fork** |
| `NamScreen.svelte`, `IrsScreen.svelte`, `PerfScreen.svelte` | Ajustes | **Mantenha o fork** |
| `FirmwareSheet.svelte`, `UpdateSheet.svelte`, `ModuleSheet.svelte` | Ajustes | **Mantenha o fork** |
| `Dialog.svelte`, `LevelDialog.svelte`, `LevelField.svelte`, `Toast.svelte` | Ajustes | **Mantenha o fork** |
| `Icon.svelte`, `PresetBar.svelte`, `PresetDetail.svelte`, `MicEditor.svelte`, `PackImport.svelte`, `ReampPanel.svelte` | Ajustes | **Mantenha o fork** |
| `App.svelte` | Estrutura raiz | **Mantenha o fork.** Se o Marcos adicionou rotas/telas, integre como adição |

#### Libs TypeScript — alto risco

| Arquivo | Commits fork | Tipo de mudança | Resolução |
|---------|-------------|-----------------|-----------|
| `strings.ts` (i18n) | 35 | Catálogo de strings do Studio | **Mantenha o fork.** Aceite novas strings do Marcos como adições |
| `store.svelte.ts` | 24 | Reatividade Svelte 5 | **Mantenha o fork** |
| `globalset.ts` | 12 | Global settings | **Mantenha o fork** |
| `pedal.svelte.ts`, `fx.svelte.ts`, `globals.svelte.ts`, `level.svelte.ts`, `nam.svelte.ts`, `irs.svelte.ts`, `perf.svelte.ts`, `reamp.svelte.ts`, `updates.svelte.ts`, `drums.svelte.ts` | ≤1 cada | Stores Svelte 5 | **Mantenha o fork** |
| `api.ts`, `native.ts`, `ctl.svelte.ts`, `demo.ts`, `floating.ts`, `format.ts`, `irmath.ts`, `menus.ts`, `modwave.ts`, `route.ts`, `types.ts`, `wires.ts`, `adsr.ts`, `cabmic.ts`, `cabmic_tables.ts`, `controls.ts` | ≤1 cada | Utils e tipos | **Mantenha o fork** |
| `i18n.svelte.ts` | 0 (fork-only) | I18n reativo | **Mantenha o fork** |
| `native.test.ts` | 1 | Teste | **Mantenha o fork** |

#### Config e assets — baixo risco

| Arquivo | Resolução |
|---------|-----------|
| `package.json`, `package-lock.json` | **Integre ambos:** mantenha deps do fork, aceite novas do Marcos |
| `app.css` | **Mantenha o fork** (estilos globais customizados) |
| `index.html`, `main.ts` | **Mantenha o fork** |
| `svelte.config.js`, `tsconfig.json`, `vite.config.ts` | **Mantenha o fork** |
| `gen_cabmic.py` | **Mantenha o fork** |
| Fontes em `src/assets/fonts/` | **Mantenha o fork** |
| `mark.png` | **Mantenha o fork** |

### Sincronização Studio ↔ APK Android

> **Regra obrigatória:** toda alteração na UI do waveod Studio (`studio/ui/`) **deve ser espelhada**
> na UI nativa do app Android (`android/app/src/main/kotlin/.../ui/`). O APK não empacota o Svelte
> do Studio — ele tem sua própria UI em Kotlin/Compose que **replica** a lógica, o layout e os
> valores visuais do Studio. A sincronização é manual via referências cruzadas nos comentários do
> código Kotlin. Quando você mudar algo no Studio, verifique se o mesmo conceito existe no APK e
> atualize lá também.

#### Pontos de acoplamento conhecidos

| Arquivo Studio (fonte) | Arquivo APK (réplica) | O que é compartilhado |
|------------------------|----------------------|----------------------|
| `studio/ui/src/components/Grid.svelte` + `lib/wires.ts` | `android/.../ui/ChainStage.kt`, `ChainGrid.kt` | Medidas da grade da cadeia (YS, BUSES), curvas dos fios SVG, pílulas IN/OUT, diamantes de divisão/junção |
| `studio/ui/src/lib/menus.ts` | `android/.../ui/Theme.kt`, `ChainGrid.kt` | Os 16 menus do pedal, cores escuras por menu, ícones SVG de linha (24×24, round caps) |
| `studio/ui/src/components/PresetBar.svelte` | `android/.../ui/Screens.kt` | Layout da barra de preset (.row3, espaçamento 6px à esquerda) |
| `studio/ui/src/components/ControlsEditor.svelte` + `controls.py` | `android/.../ui/ControlsScreen.kt` | Ligações "tecla → ação" do preset |
| `studio/ui/src/lib/i18n/strings.ts` | `i18n/*/` + `android/.../i18n/` | Catálogo de strings (Studio usa diretamente; APK usa via i18n catalog) |
| `studio/ui/src/lib/types.ts` | `android/core/.../protocol/` | Tipos de dados do protocolo pedal↔app |

#### Checklist ao alterar a UI do Studio

1. **Identifique** qual componente/lib do Studio foi modificado
2. **Verifique** na tabela acima se há um arquivo correspondente no APK
3. **Se sim:** replique a mudança no arquivo Kotlin/Compose correspondente
4. **Se não:** avalie se o APK precisa dessa feature; se sim, implemente; se não, documente a divergência
5. **Teste** ambos: `python3 tools/wvbuild.py host && build/host/waveod-tests` (pedal) + build do APK
6. **Commit** ambas as mudanças juntas quando possível, para manter o histórico sincronizado

> ⚠️ **Divergências silenciosas são bugs.** Se o Studio mostra um layout e o APK mostra outro, o
> usuário percebe inconsistência. Trate a sincronização como parte da definição de "pronto" para
> qualquer mudança de UI.

### Resumo da blindagem

| Camada | Arquivos blindados | Regra padrão |
|--------|--------------------|-------------| 
| `src/ui/screens/` | 25 telas | Mantenha o fork; integre adições do Marcos |
| `src/ui/widgets/` | 16 widgets | Mantenha o fork |
| `src/ui/` (core) | 20 arquivos | Mantenha o fork; integre adições |
| `src/ui/fonts/` | 12 fontes | Mantenha o fork; aceite adições |
| `studio/ui/src/components/` | 37 componentes | Mantenha o fork; integre adições |
| `studio/ui/src/lib/` | 30 libs | Mantenha o fork; integre adições |
| `studio/ui/` (config/assets) | 13 arquivos | Mantenha o fork; integre deps |
| **Total** | **~153 arquivos** | |

> ⚠️ **Regra de ouro da UI:** em qualquer conflito nestes 153 arquivos, a versão do fork é a
> base. O Marcos pode ter adicionado funcionalidades novas — essas entram como **adições** sobre
> o layout/reatividade do fork, nunca como substituição. Se tiver dúvida, abra o diff lado a lado
> (`git diff origin/main -- <arquivo>`) e verifique se a mudança do Marcos é uma adição ou uma
> modificação estrutural. Adição → aceite. Modificação estrutural → mantenha o fork e adapte.

---

### Documentação e config

| Área | Regra |
|------|-------|
| `docs/manual/*.md` (en) | Ambos atualizam; integre mudanças do Marcos e preserve adições do fork |
| `docs/manual/images/` | 85 imagens compartilhadas; aceite novas do Marcos, mantenha as do fork |
| `docs/*.md` (técnico) | Ambos escrevem; mantenha adições do fork, aceite updates do Marcos |
| `docs/images/` | Screenshots; mesma lógica |
| `cmake/`, `CMakeLists.txt`, `CMakePresets.json` | Build system; **ambos mexem**. Integre cuidadosamente |
| `config/lv_conf.h` | Config LVGL; ambos podem ajustar |
| `tests/` | 36 arquivos; mantenha todos os testes de ambos os lados |
| `VERSION`, `CHANGELOG.md` | Atualize para refletir o merge |

---

## Checklist de resolução de conflitos

Quando o `tools/sync_upstream.sh` parar com conflitos:

1. **Identifique a zona** de cada arquivo conflitante na tabela acima
2. **Zona exclusiva do fork** → mantenha sua versão (`git checkout --ours <arquivo>`)
3. **Zona exclusiva do Marcos** → aceite a versão dele (`git checkout --theirs <arquivo>`)
4. **Zona de sobreposição** → abra o diff, integre manualmente:
   - O Marcos adicionou algo novo? **Aceite.**
   - O fork tem algo que o Marcos não tem? **Mantenha.**
   - Ambos mudaram a mesma coisa? **Compare e escolha a versão mais completa**, ou combine
5. **Nunca use `--ours` ou `--theirs` em lote** — um merge silencioso já apagou trabalho do fork
6. Após resolver: `git add <arquivos> && git commit && tools/sync_upstream.sh`

### Comando rápido para classificar conflitos

```bash
# Lista os arquivos em conflito durante um merge
git diff --name-only --diff-filter=U

# Para cada arquivo, veja se existe só no fork, só no Marcos, ou em ambos:
# (substitua <arquivo> pelo caminho)
git ls-tree origin/main -- <arquivo>   # existe no Marcos?
git log --oneline origin/main..HEAD -- <arquivo>   # o fork mudou?
```

Se o arquivo existe no Marcos **e** o fork tem commits próprios nele → zona de sobreposição →
resolução manual. Se só o fork tem → mantenha. Se só o Marcos tem → aceite.

---

## Manutenção deste mapa

Este documento reflete o estado da `main` em **dezembro de 2026**. Quando novas zonas forem criadas
(ex: um novo subdiretório em `src/blocks/`, um novo módulo no Studio), atualize a tabela
correspondente. A forma mais segura de verificar se o mapa ainda está correto:

```bash
# Re-gere a lista de sobreposição
git fetch origin --tags && git fetch fork
git log --oneline origin/main..HEAD --name-only --pretty=format: | sort -u > /tmp/fork_files.txt
git ls-tree -r --name-only origin/main | sort -u > /tmp/upstream_files.txt
comm -12 /tmp/fork_files.txt /tmp/upstream_files.txt | grep '^src/' | wc -l
# Compare com os números deste documento; discrepâncias significam que o mapa precisa de update
```

---

## Relacionados

- [`syncing-the-fork.md`](syncing-the-fork.md) — o processo de sincronização
- [`AGENTS.md`](../AGENTS.md) — Regra 0 e regras gerais do projeto
- [`.github/workflows/upstream-sync.yml`](../.github/workflows/upstream-sync.yml) — automação diária