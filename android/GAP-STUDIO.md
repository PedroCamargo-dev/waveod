# Lacunas do app Android em relação ao waveod Studio

Auditoria feita sobre o código do Studio (`studio/ui/src/`) e do app (`android/app/src/main/kotlin/`).
O que já está igual não aparece aqui; o que está listado é o que **falta ou difere**.

## P0 — a cadeia (a tela principal)

| Recurso do Studio | Onde | No app | Estado |
|---|---|---|---|
| Setas ‹ › de preset anterior/seguinte | `PresetBar.svelte` | adicionadas agora | ✅ |
| Botão do preset abre lista **com busca** | `PresetBar.svelte` | `PresetListSheet` na barra | ✅ |
| Salvar abre folha com **nome + destino** | `PresetBar.svelte` | `SaveDialog` | ✅ |
| Menu de cenas (copiar, renomear, voltar) | `PresetBar.svelte` | `ScenesSheet` (⋯) | ✅ |
| Modos Série/Paralelo/Dual + **ROW 3** | `PresetBar.svelte` | segmento + folha Roteamento | ✅ / parcial |
| Botão **CONTROLES** (ícone de link) | `PresetBar.svelte` | tela **Controles** (aba CTRL) | ✅ |
| Campos **BPM** e **VOL** editáveis | `PresetBar.svelte`, `LevelField.svelte` | adicionados agora (abrem o diálogo) | ✅ |
| **Diamantes** de split/merge no fio, clicáveis | `Grid.svelte`, `wires.ts` | desenhados e clicáveis | ✅ |
| Rótulos **CAMINHO A / CAMINHO B** | `Grid.svelte` | desenhados acima das linhas | ✅ |
| **Painel ROTEAMENTO** embaixo (Equilíbrio, Nível A/B; Mistura, Pan A/B) | `ParamPanel.svelte` | `JointPanel` inline | ✅ |
| Pontas de linha (IN/RTN/AUX, OUT/SND) com anel/pílula | `Grid.svelte` | IN/OUT; sem as pontas por linha | parcial |
| Inserir bloco **na lacuna** (arrastar) | `Grid.svelte`, `routeInsert` | arrastar na borda insere; diálogo também | ✅ |
| Parâmetros com **opções nomeadas** (ex.: tipo de delay) | `ParamPanel.svelte` | lista + switch + slider | ✅ |
| Editor de microfone A/B do gabinete | `MicEditor.svelte` | não | ❌ |
| Marcar/editar valor **por cena** | `ParamPanel.svelte` | não | ❌ |
| Arrastar split/merge, soltar bloco em gap | `Grid.svelte` | não | ❌ |

## P0 — tela CONTROLES (inexistente no app)

O Studio tem `ControlsEditor.svelte` + `controls.py`: tabela de ligações por modo (PRESET/STOMP/CENAS) para
A–D, BANK, combos, PRESET ATIVO, bico do EXP 1, EXP 1A/1B/2, MOD 1–4, FS EXT. 1/2 e MIDI CC; ação
(FUNÇÃO, BLOCO, PARÂMETRO, CENA, MIDI), quando (apertar/segurar/pisando), curva (linear/lenta/rápida),
nome e cor do LED, tabela global. O app tem o backend (`controls`, `writeControls`) e o codec
(`ControlsCodec`), mas **nenhuma tela**.

## P1 — outras telas

| Tela | O que o Studio tem e o app não |
|---|---|
| **Presets** | busca ✅, duplicar ✅, detalhe do preset, salvar-como pela barra ✅ |
| **Efeitos** | editar os parâmetros de um módulo instalado (o app só lista/instala/remove) |
| **NAM / Clone** | progresso do clonefit detalhado (o app tem a chamada), renomear sem regravar ✅, apagar ✅ |
| **IRs** | **gráfico de resposta em frequência** ✅ + impulso, detalhes de corte/reamostragem ✅ |
| **Bateria** | **desenho do padrão** (roll) ✅, escolha do padrão do banco; importar MIDI ✅ |
| **Global** | **EQ gráfico** ✅; nomes/faixas das 31 bandas ✅; **temperatura da CPU** ✅; idioma do app ainda não |
| **Desempenho** | **gráfico do histórico** ✅, bench ✅, bench de `.c` ✅ |
| **Pedal** | checagem de release/“Check now” na tela, reamp/level ✅ (movidos para o cabeçalho) |
| **Shell** | **idioma do app** ainda só PT (o idioma do pedal já está no Global); pill de atualização ✅ |

## O que já está coberto

- Nove telas nativas, abas visíveis, cabeçalho único, seções, status bar só com conexão.
- Cadeia com tiles quadrados, ícones e cores do pedal, fios, IN/OUT, células vazias, arrastar/mover,
  inserir, copiar/colar, 3 linhas, roteamento completo (Série/Paralelo/Dual, níveis/pan) pela folha.
- Presets (carregar, renomear, copiar, mover, backup/restore, packs, favoritos), Efeitos + wvlib,
  NAM/Clone, IRs (importar/normalizar/renomear/apagar), Bateria (tocar, MIDI, renomear, esvaziar),
  Global (todos os ajustes, com nomes; bank/standby), Desempenho, Pedal (firmware, dump, latência),
  Reamp, Level, updater.

## Ordem de correção proposta

1. Cadeia P0 que falta: **diamantes + CAMINHO A/B + painel ROTEAMENTO** e **opções nomeadas** nos
   parâmetros; salvar-como e lista de presets na barra.
2. **Tela CONTROLES** (leitura + edição de funções/links + gravar).
3. Global com **EQ gráfico** e IR com **resposta**; Bateria com **roll**; Desempenho com **histórico**;
   editor de microfone.
4. Idioma, busca de presets, duplicar.
