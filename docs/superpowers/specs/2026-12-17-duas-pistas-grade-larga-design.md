# Duas pistas com grade larga — desenho

## Intenção e porquê

Montar no pedal o preset do print do Matribox II PRO: `GATE 1 · COMP 1 · Auto Swell · Superner`,
o ramal com **SUPER 2 OD + SUPER 3X2** na pista A e **B-MAN N + B-MAN 600B** na pista B, e
`B-Boost · GUITAR EQ 1 · Aeria · VOL` depois do merge. São 12 blocos: a linha precisa de **10 posições**
(4 antes + 2 na pista A + 4 depois) e a linha de baixo de 2.

A grade fixa de 2×6 não comporta. O trabalho já existe numa branch local (`fix/dynamic-grid`), 20 commits
atrás da `main`; falta atualizar, completar o Studio e o app Android, polir a rolagem e documentar.

## O que já está feito (branch)

- Grade que cresce de 6 até 12 colunas, gravada no preset (bits altos do byte de modo e chunk `T_ROUTE`).
- Pista B só entre os dois ◆ (o ramal), com o fio descendo e subindo reto.
- `Position` nos cards do split/merge (mover com o knob, sem arrastar o losango).
- Migração: um preset salvo no layout antigo reencosta os blocos da linha de baixo no ramal.
- Modelo experimental de **trechos** (`src/model/trecho.*`) e testes: fica como base da Opção 2, sem tela,
  sem formato de preset e sem uso no áudio.

## Decisões

### A grade rola; não encolhe

A tela tem 480 px. Dez colunas de blocos legíveis não cabem: encolher daria ~34 px por bloco (nome ilegível).
A grade mantém o passo de 66 px e mostra **6 colunas por vez**. A janela anda o mínimo para manter a seleção
visível (uma coluna por passo do MENU ou toque).

### Como a janela anda

- **Seleção:** MENU/toque num bloco ou ◆ move a janela quando a seleção cruza a borda.
- **Arrasto:** um bloco levado à borda esquerda/direita rola uma coluna e os alvos de soltura acompanham.
- **Sem swipe no fundo:** um arrasto que começa num bloco move o bloco; o swipe livre foi removido na branch
  porque roubava esse gesto. O arrasto continua sendo a forma de mover blocos.
- **Bordas:** setas `‹ ›` no fio quando há colunas fora da janela; um trilho fino embaixo da grade mostra a
  posição (janela de 6 num total de N). Sem texto novo no catálogo.
- **Pontas:** IN/OUT aparecem só quando a janela está no começo/fim da cadeia; no meio, o fio segue até a
  borda com a seta. Isso também tira a colisão do ◆ do merge com a pílula OUT quando o merge cai no fim.

### Studio mostra a grade inteira

A janela do PC tem largura: o Studio desenha as N colunas de uma vez (a grade cresce e o painel rola se
precisar), sem a janela de 6 do pedal.

### Android rola como o pedal

A tela do celular é estreita: mesma janela de 6 colunas, com a seleção movendo a janela.

### Preset e compatibilidade

A largura vai no próprio registro (como na branch). Presets antigos sem largura abrem com 6 colunas e são
migrados ao carregar. Firmware antigo lê um preset novo como série — o comportamento atual.

## Escopo

1. Atualizar `fix/dynamic-grid` sobre a `main` atual (merge; só `studio/waveod_studio/webapp.py` se sobrepõe).
2. Polir a rolagem no pedal: autoscroll no arrasto, setas de borda, trilho de posição, pontas só no fim.
3. Studio: `cols` no protocolo, `route.ts`/`Grid.svelte`/`wires.ts`/webapp com N colunas.
4. Android: `ChainStage`/`ChainFlow` com N colunas e a janela de 6.
5. Manual, CHANGELOG (pt/en) e imagens.
6. Testes: host lite/full, `i18n.py check --strict`, testes do Studio e do Android.

## Fora de escopo

- Trechos como modelo de preset (formato, migração, tela, Studio, app) — fica para a Opção 2.
- Split que termina no OUT, vários ramais por preset, Dual L/R novo.

## Testes de aceite

- O preset “Super Hard” monta no pedal: 10 colunas, ramal com 2+2, merge, 4 blocos depois; toca igual.
- A janela rola ao selecionar e ao arrastar para a borda; as setas e o trilho indicam o resto.
- Studio e Android mostram o mesmo preset sem perder bloco nem pista.
- Preset antigo de “Duas pistas” abre com os blocos da linha 2 dentro do ramal e o mesmo som.
- `build/host-lite/waveod-tests` e `build/host-full/waveod-tests` verdes; catálogo estrito verde.

## Decisões que ficam com o construtor

- Desenho exato do trilho de posição (segmentos ou uma barra fina) e das setas de borda.
- Se o Studio escala a grade para caber ou rola o painel com a largura natural.
- Se o Android usa a mesma janela de 6 ou uma de 4 com blocos maiores.
