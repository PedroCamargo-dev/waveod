# 8. Moduladores

Um modulador gira knobs para você. Cada preset tem quatro, `MOD 1` a `MOD 4`, e cada um pode mover quantos knobs
quiser dos blocos do preset: uma varredura lenta em um filtro, um tremolo em um bloco de volume, um padrão em
degraus, ou um swell quando você pisa em um footswitch. Para os detalhes técnicos, veja
[a referência dos moduladores](../../modulators.md).

Há quatro tipos:

| Tipo | O que faz |
|---|---|
| `LFO` | Uma onda que se repete sozinha: senoidal, triangular, quadrada, dente de serra ou aleatória. |
| `ENVELOPE` | Segue a força com que você toca: sobe quando você ataca forte, desce enquanto a nota morre. |
| `SEQUENCE` | Até 16 passos, um depois do outro, como um step sequencer. |
| `ADSR` | Uma forma que toca quando você pisa em um footswitch ou manda um MIDI CC: ela sobe, desce até um nível, fica nele enquanto você segura e depois some. |

Os moduladores são parte do preset e são salvos com ele. Eles recomeçam do início cada vez que o preset carrega. Um
knob que um modulador move mantém o seu próprio valor guardado, então salvar nunca guarda "onde quer que o modulador
estivesse naquele momento". Na tela de edição o knob mostra o valor em movimento, e o seu canto mostra o nome do
modulador (`MOD 1`).

## Os cartões dos moduladores

![A página CONTROLS · MODULATORS](../images/08_controls_mods.png)

A segunda página da tela CONTROLS (veja [Footswitches, pedais e MIDI](07-controls.md)) tem um cartão para cada
modulador: o seu tipo e velocidade, um pequeno desenho ao vivo e o primeiro knob que ele move (`NO LINKS` quando não
há nenhum, `+1` e assim por diante quando há mais). Um modulador que está `OFF` fica cinza.

| Controle | O que faz |
|---|---|
| Deslizar para o lado, ou tocar em um segmento embaixo | Alterna entre as duas páginas. |
| **knob MENU**: girar | Destaca um cartão. Girar além de `KNOBS` na primeira página traz você para cá. |
| **knob MENU**: apertar | Abre a tela MODULATORS nesse modulador. |
| Tocar em um cartão | Abre a tela MODULATORS nele. |
| O botão de visualização (canto superior direito), ou segurar **CTRL** | A visualização em lista, onde os moduladores são as linhas `MODULATORS`. |
| **EXIT**, **‹** ou **CTRL** | Volta. |

## A tela MODULATORS

![A tela MODULATORS com o MOD 1 como LFO](../images/08_lfo.png)

Um modulador de cada vez. Em cima, uma aba por modulador com o seu tipo (`MOD 1 LFO`) e uma barra mostrando o valor
dele agora. Abaixo, um desenho do que ele está fazendo, com uma linha de texto: o tipo e a velocidade à esquerda, o
valor agora em % à direita. Depois vêm as linhas: `TYPE`, os ajustes daquele tipo e os knobs que ele move (linhas
`TO`). Um modulador novo está `OFF`: gire o **knob 1** em `TYPE` para começar.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Seleciona uma linha. |
| **knob 1** | Muda o valor da linha selecionada. |
| **knob MENU**: apertar | Ao soltar: avança o valor. Em uma linha `TO` ou `TRIGGER`: abre a linha em `WHERE TO`. Em `+ NEW LINK`: liga um knob. Em `+ TRIGGER`: espera um disparo (ADSR). |
| Segurar o **knob MENU** | Remove o link ou o disparo selecionado (`LINK REMOVED`). |
| **knob 2** | O modulador anterior ou o próximo. |
| **EFX** | O próximo modulador. |
| Tocar em uma aba | Aquele modulador. |
| Tocar no desenho | `LFO`: a próxima forma. `SEQUENCE`: ajusta o passo sob o seu dedo (arraste para desenhar vários). `ADSR`: toca uma vez. |
| Tocar em uma linha | Seleciona a linha. Tocar de novo: o mesmo que apertar o **knob MENU**. |
| Arrastar uma linha para o lado | O mesmo que girar o **knob 1**. |
| Segurar uma linha `TO` ou `TRIGGER` | Remove a linha. |
| Arrastar as linhas para cima ou para baixo | Rola a lista. |
| **EXIT**, **‹** ou **CTRL** | Volta. |

As alterações tocam na hora e são salvas com o preset.

### LFO

O LFO aparece acima. O desenho mostra dois ciclos da onda, com um ponto correndo por ela.

| Ajuste | O que faz |
|---|---|
| `SHAPE` | `SINE`, `TRIANGLE`, `SQUARE`, `SAW UP`, `SAW DOWN`, `RANDOM` (um valor novo a cada ciclo), `SMOOTH RANDOM`. |
| `SYNC` | `FREE`, ou uma figura de nota do andamento: `1/1` a `1/16` (`D` = pontuada, `T` = tercina). |
| `RATE` | A velocidade quando `SYNC` está em `FREE`: `0.05 Hz` a `20.00 Hz`. |
| `START PHASE` | Onde a onda começa quando o preset carrega, `0%` a `95%`. |

### ENVELOPE

![O MOD 1 como ENVELOPE](../images/08_env.png)

O envelope segue o nível da sua guitarra no início da cadeia. O desenho mostra os seus últimos segundos. Sem a
guitarra tocando, ele fica parado em `0%`.

| Ajuste | O que faz |
|---|---|
| `SENSITIVITY` | Mais faz ele chegar ao topo tocando mais leve: `-20 dB` a `+40 dB`. |
| `ATTACK` | A rapidez com que ele sobe: `1 ms` a `2000 ms`. |
| `RELEASE` | A rapidez com que ele volta a descer: `10 ms` a `5000 ms`. |

### SEQUENCE

![O MOD 1 como SEQUENCE](../images/08_seq.png)

A sequência toca os seus passos um depois do outro e recomeça. O desenho mostra uma barra por passo; o passo que está
tocando fica aceso, e o passo da linha selecionada fica contornado. Toque ou arraste no desenho para ajustar os passos
à mão.

| Ajuste | O que faz |
|---|---|
| `SYNC` | `FREE`, ou um passo por figura de nota do andamento. |
| `RATE` | Passos por segundo quando `SYNC` está em `FREE`. |
| `STEPS` | Quantos passos: 1 a 16. |
| `GLIDE` | `0%` pula de passo em passo; mais desliza para o próximo passo. |
| `STEP 1`, `STEP 2`... | O valor de cada passo, `0%` a `100%`. |

### ADSR

![Um ADSR tocando, disparado pelo footswitch A](../../images/pedal_adsr.png)

O ADSR fica parado em 0 até algo dispará-lo. Então ele sobe até o topo (`ATTACK`), desce até o nível de `SUSTAIN`
(`DECAY`), fica ali e volta a 0 (`RELEASE`). O desenho mostra a forma e um ponto onde ele está agora.
Toque no desenho para ouvir uma vez sem footswitch.

| Ajuste | O que faz |
|---|---|
| `MODE` | `HOLD`: fica no sustain enquanto você segura o footswitch pisado, e some quando você solta. `LATCH`: uma pisada começa, a próxima pisada faz sumir. `ONE SHOT`: cada pisada toca a forma inteira, não importa quanto tempo você segure. |
| `ATTACK`, `DECAY`, `RELEASE` | Os tempos das três rampas: `0 ms` a `10.00 s`. |
| `ATTACK CURVE`, `DECAY CURVE`, `RELEASE CURVE` | `STRAIGHT`, ou `-100` (começa devagar) a `+100` (começa rápido). |
| `SUSTAIN` | O nível em que ele fica: `0%` a `100%`. |
| `HOLD TIME` | Só em `ONE SHOT`: quanto tempo ele fica no sustain. |
| `RETRIGGER` | Quando é disparado de novo enquanto toca: `FROM WHERE IT IS` (sem pulo) ou `FROM 0`. |

As linhas `TRIGGER` abaixo dos ajustes listam o que o dispara, por exemplo `A · WHILE HELD`. O texto sobre o
desenho diz `ADSR · NO TRIGGER: + TRIGGER BELOW` até ele ter um.

### Como disparar um ADSR por um footswitch

1. Selecione `+ TRIGGER` e aperte o **knob MENU**. A tela diz `STEP ON A FOOTSWITCH OR SEND A MIDI CC`.
2. Pise em um footswitch, aperte a chave da ponta ou mande um MIDI CC. Uma nova linha `TRIGGER` aparece.
3. Um disparo por footswitch funciona no modo dos footswitches em que a pedaleira está agora (`TRIGGER · PRESET`), e
   age `WHILE HELD`. Gire o **knob 1** na linha para ter `PRESS` ou `HOLD` em vez disso.

Um pedal de expressão não pode disparar um ADSR (`A PEDAL CAN'T TRIGGER AN ADSR`). Um MIDI CC o segura a partir do
valor 64. Você também pode criar um disparo a partir de qualquer link de footswitch ou de MIDI CC: em `WHERE TO`,
escolha `Modulator` e depois o modulador. Se esse modulador está `OFF`, ele vira um ADSR (`MOD 1 IS NOW AN ADSR`). Se
é de outro tipo, a pedaleira avisa (`MOD 1 IS NOT AN ADSR: IT WON'T TRIGGER`): mude o `TYPE` dele para `ADSR`.

Um disparo toma o lugar do footswitch naquele modo, neste preset. Por exemplo, um disparo em **A** criado no modo
`PRESET` faz com que **A** não carregue mais o preset A enquanto este preset toca. Um footswitch segurado para um ADSR
também não tem pisada longa.

## Ligando um modulador a um knob

![WHERE TO para o MOD 1](../images/08_where_to.png)

Selecione `+ NEW LINK` na tela MODULATORS e aperte o **knob MENU**. `WHERE TO` abre só com os blocos da cadeia e os
seus knobs. Escolha um bloco e depois um knob. Embaixo, `MOD 0%` e `MOD 100%` definem o valor do knob quando o
modulador está no mínimo e no máximo, e `CURVE` define como ele se move entre os dois (`LINEAR`, `SLOW`, `FAST`). Por
exemplo, `MOD 0%` = 0 e `MOD 100%` = 100 em um bloco de volume fazem um tremolo completo; 60 e 100 fazem um tremolo
suave.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Move o cursor pelos blocos e pelos seus knobs. |
| **knob MENU**: apertar | Pega o knob sob o cursor (ao soltar). |
| Segurar o **knob MENU** | Remove o link. |
| **knob 1** | Antes de escolher um knob: o bloco. Depois: o valor de `MOD 0%`. |
| **knob 2** | Antes de escolher um knob: move o cursor. Depois: o valor de `MOD 100%`. |
| **knob 3** | `CURVE`. |
| Tocar em um bloco e depois em um knob | Escolhe o knob. |
| Tocar em uma curva | Escolhe a curva. |
| Arrastar uma coluna para cima ou para baixo | Rola a coluna. |
| Arrastar um valor para o lado | Muda o valor. |
| **EXIT** ou **‹** | Volta. Um link novo sem knob escolhido é descartado. |

O link aparece na tela MODULATORS como uma linha `TO`, como `VOL VOLUME 0 » 100`. Um modulador pode ter muitas
linhas `TO`, e vários moduladores podem mover knobs diferentes do mesmo preset.
