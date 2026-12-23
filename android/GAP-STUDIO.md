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
| Botão **CONTROLES** (ícone de link) | `PresetBar.svelte` | editor aberto do preset (menu ⋮ da grade, ⋮ de cada preset, painel do preset) | ✅ |
| Campos **BPM** e **VOL** editáveis | `PresetBar.svelte`, `LevelField.svelte` | adicionados agora (abrem o diálogo) | ✅ |
| **Diamantes** de split/merge no fio, clicáveis | `Grid.svelte`, `wires.ts` | desenhados e clicáveis | ✅ |
| Rótulos **CAMINHO A / CAMINHO B** | `Grid.svelte` | desenhados acima das linhas | ✅ |
| **Painel ROTEAMENTO** embaixo (Equilíbrio, Nível A/B; Mistura, Pan A/B) | `ParamPanel.svelte` | `JointPanel` inline | ✅ |
| Pontas de linha (IN/RTN/AUX, OUT/SND) com anel/pílula | `Grid.svelte` | IN/OUT; sem as pontas por linha | parcial |
| Inserir bloco **na lacuna** (arrastar) | `Grid.svelte`, `routeInsert` | arrastar na borda insere; diálogo também | ✅ |
| Parâmetros com **opções nomeadas** (ex.: tipo de delay) | `ParamPanel.svelte` | lista + switch + slider | ✅ |
| Editor de microfone A/B do gabinete | `MicEditor.svelte` | folha “Microfone…” do gabinete | ✅ |
| Marcar valor **por cena** | `ParamPanel.svelte` | botão CENA em cada parâmetro | ✅ |
| Marcar/editar valor **por cena** | `ParamPanel.svelte` | não | ❌ |
| Arrastar split/merge, soltar bloco em gap | `Grid.svelte` | não | ❌ |

## CONTROLES — implementada

Implementado no app: tabela por modo (PRESET/STOMP/CENAS), ligações de **função, bloco, parâmetro (solto/
apertado), cena e MIDI CC** criadas e editadas, adicionar/remover, gravar, **tabela global**, **folha Teclas e
LEDs** (nome, cor do LED, cor nas cenas, **nome e cores da segunda função** e modo livre/alternado por modo),
**editor de moduladores** (LFO/Envelope/Sequência/ADSR) com as **curvas do ADSR**, o **modo Pick** e o nível da
palhetada, **editor de barras dos 16 passos**, **microfone A/B** e a marcação de **valor por cena** (CENA,
protocolo 10+). O editor não é uma aba: abre do preset (⋮ da grade e ⋮ de cada preset) e a tabela global dos botões
“Controles globais” (Presets e Global), como o Studio.

## P1 — outras telas

| Tela | O que o Studio tem e o app não |
|---|---|
| **Presets** | busca ✅, duplicar ✅, **detalhes** (cadeia, cenas, controles) ✅, salvar-como pela barra ✅ |
| **Efeitos** | a folha do módulo mostra **faixa e padrão** de cada parâmetro (como o Studio; os valores vêm do ELF) ✅ |
| **NAM / Clone** | **progresso por passos do clonefit** ✅, renomear sem regravar ✅, apagar ✅ |
| **IRs** | **gráfico de resposta em frequência** ✅ + impulso, detalhes de corte/reamostragem ✅ |
| **Capturas** | as 50 memórias: lista (nome, modo) ✅, detalhes (fonte, nível, taps, taxa) ✅, renomear ✅, apagar ✅; os pacotes `.wvpack` levam e trazem as capturas (`tcap/NN.bin`) ✅; gravar um `.tcap` e exportar o FIR ficam no Studio |
| **Bateria** | **desenho do padrão** (roll) ✅, escolha do padrão do banco; importar MIDI ✅ |
| **Global** | **EQ gráfico** ✅; nomes/faixas das 31 bandas ✅; **perfis de EQ** (tocar, renomear, copiar) e saídas do EQ ✅; **Volumes e MASTER** ✅; **temperatura da CPU** ✅; idioma do app ainda não |
| **Desempenho** | **gráfico do histórico** ✅, bench ✅, bench de `.c` ✅ |
| **Pedal** | checagem de release/“Check now” na tela, reamp/level ✅ (movidos para o cabeçalho) |
| **Shell** | **idioma do app**: cinco línguas (en, pt-BR, es, de, it) na casca, cabeçalhos e painéis, com seletor guardado ✅; **checagem de atualização no start + marca no topo** ✅; os formulários profundos ainda em PT |

## O que já está coberto

- Dez telas nativas, abas visíveis, cabeçalho único, seções, status bar só com conexão.
- Cadeia com tiles quadrados, ícones e cores do pedal, fios, IN/OUT, células vazias, arrastar/mover,
  inserir, copiar/colar, 3 linhas, roteamento completo (Série/Paralelo/Dual, níveis/pan) pela folha.
- Presets (carregar, renomear, copiar, mover, backup/restore, packs, favoritos), Efeitos + wvlib,
  NAM/Clone, IRs (importar/normalizar/renomear/apagar), Capturas (lista, detalhes, renomear, apagar),
  Bateria (tocar, MIDI, renomear, esvaziar),
  Global (todos os ajustes, com nomes; bank/standby), Desempenho, Pedal (firmware, dump, latência),
  Reamp, Level, updater.

## Ordem de correção proposta

1. Cadeia P0 que falta: **diamantes + CAMINHO A/B + painel ROTEAMENTO** e **opções nomeadas** nos
   parâmetros; salvar-como e lista de presets na barra.
2. **Tela CONTROLES** (leitura + edição de funções/links + gravar).
3. Global com **EQ gráfico** e IR com **resposta**; Bateria com **roll**; Desempenho com **histórico**;
   editor de microfone.
4. Idioma, busca de presets, duplicar.
