# 5. Editando um bloco

A tela EDIT mostra todos os ajustes de um bloco. Este capítulo trata dessa tela, do analisador de espectro que você
pode abrir nela e da tela MIC dos blocos de gabinete e de IR. O que os ajustes de cada efeito fazem não é tratado aqui.

## A tela EDIT

![A tela EDIT de um amplificador](../images/05_edit.png)

Abra a tela pela tela CHAIN: toque de novo no bloco selecionado, toque em `EDIT` ou aperte o **knob MENU** (veja
[A cadeia](04-chain.md)). O título mostra a posição do bloco e, quando há mais de uma página, a página:
`EDIT · SERIES · 5 · PAGE 1/2`.

De cima para baixo:

- **A faixa**: todos os blocos da cadeia, por tipo (`DYN`, `DRV`, `AMP`...). A barra abaixo de cada um fica colorida
  quando o bloco está ligado, e cinza quando está desligado. O bloco que você está editando tem um contorno branco.
- **O cabeçalho**: o tipo do bloco, o efeito dele (`Brit 50JP ▾`), depois ★, `FFT`, `MIC` (só nos blocos de gabinete
  e de IR) e `ON` / `OFF`.
- **Os ajustes**, em linhas de três, duas linhas por página. A linha ativa tem uma barra colorida à esquerda; os
  **knobs 1, 2, 3** mudam os três valores dela.

Uma palavra no canto superior direito de um ajuste diz o que mais o move: `SCENE` quando ele tem um valor próprio em
cada cena ([Cenas](06-scenes.md)), ou o nome de um footswitch ou pedal ligado a ele, por exemplo `EXP 1A`. Um `+`
depois do nome quer dizer que há mais de um.

| Controle | O que faz |
|---|---|
| Tocar num bloco da faixa | Passa a editar esse bloco. |
| Segurar um bloco da faixa | Liga ou desliga o bloco: uma barra se enche ao longo dele, e o bloco muda quando ela se completa. |
| Tocar no nome do efeito | Escolhe outro efeito (SELECT EFFECT, veja [A cadeia](04-chain.md#select-effect)). |
| Tocar em ★ | Salva o bloco como favorito: digite um nome e depois aperte **SAVE** ou toque em `OK`. |
| Tocar em `FFT` | Mostra ou esconde o analisador de espectro (abaixo). |
| Tocar em `MIC` | Abre a tela MIC (blocos de gabinete e de IR, abaixo). |
| Tocar em `ON` / `OFF` | Liga ou desliga o bloco. |
| Tocar numa linha | Torna essa a linha ativa. |
| Arrastar um valor para a esquerda ou para a direita | Muda o valor: para a direita aumenta. |
| Deslizar os ajustes para cima ou para baixo | A próxima página ou a anterior. |
| Segurar um valor | Escolhe o que o controla: um footswitch, um pedal, uma mensagem MIDI ou as cenas. Veja [Controles](07-controls.md). |
| **knob MENU**: girar | Escolhe a linha ativa. Depois da última linha, volta para a primeira. |
| **knob MENU**: apertar | A próxima linha. Nas linhas do microfone de um bloco de gabinete ou de IR: abre a tela MIC. |
| **knobs 1, 2, 3** | Mudam os três valores da linha ativa. |
| **EFX** | Liga ou desliga o bloco. |
| **CTRL** | Escolhe outro efeito (SELECT EFFECT). |
| **EXP** | Escolhe o que controla o último valor que você girou (o mesmo que segurar o valor). |
| **EXIT** ou **‹** | Volta. |

### Como salvar um bloco como favorito

1. Ajuste o bloco do jeito que você gosta.
2. Toque em ★ no cabeçalho. A tela `NEW FAVORITE` abre com o nome do efeito.
3. Digite um nome (veja [Salvar e dar nome aos presets](03-saving.md) para o teclado) e aperte **SAVE** ou toque em `OK`.
   Aparecem `Favorite saved:` e o nome.

Você vai encontrá-lo em ★ `FAVORITES` na tela SELECT EFFECT ([A cadeia](04-chain.md#favorites)).

## O analisador de espectro

![O analisador de espectro na tela EDIT](../../images/pedal_spectrum.png)

Toque em `FFT` para ver o que o bloco faz com o seu som enquanto você toca e gira os knobs dele. A metade de cima da
tela mostra o som que entra no bloco (`BEFORE`, uma linha cinza) e o que sai dele (`AFTER`, preenchido com a cor do
bloco), das notas graves à esquerda às agudas à direita. A faixa some, e a linha ativa fica embaixo, nos três knobs;
o título mostra a linha, por exemplo `EDIT · SERIES · 5 · ROW 1/3`.

O analisador fica ligado em todos os blocos que você editar, até você tocar em `FFT` de novo. Mais detalhes:
[Analisador de espectro](../../spectrum.md).

| Controle | O que faz |
|---|---|
| Tocar em `FFT` | Esconde o analisador. |
| Tocar em `BEFORE` `AFTER` | Mostra o preset inteiro em vez disso: `INPUT` (a sua guitarra) e `OUTPUT` (o fim da cadeia). Toque de novo para voltar. |
| Tocar no gráfico | Mostra um cursor com a frequência e os dois níveis. Toque de novo para escondê-lo. |
| Segurar o gráfico | Congela o gráfico (`PAUSED`). Segure de novo para ele voltar a andar. |
| Deslizar os ajustes para cima ou para baixo | A próxima linha ou a anterior. |
| **knob MENU**: girar | Escolhe a linha. |
| **knobs 1, 2, 3** | Mudam os três valores da linha. |

## A tela MIC

![A tela MIC](../../images/pedal_mic.png)

![A tela EDIT de um gabinete, com MIC](../images/05_edit_cab.png)

Os blocos de gabinete e de IR têm um botão `MIC` no cabeçalho e linhas de ajustes do microfone (`MIC POSITION`,
`MIC DISTANCE`, `MIC ANGLE` e outros). A tela MIC deixa você posicionar à mão o microfone na frente do
alto-falante. Abra a tela com `MIC`, ou apertando o **knob MENU** numa das linhas do microfone.

O título diz o nome do microfone e do gabinete, por exemplo `MIC A · Brit MD 4x12`. A vista da esquerda mostra o
alto-falante de frente, a da direita de lado, com o tipo de microfone no canto (`Original` é o microfone com que o
gabinete foi gravado). Embaixo ficam `POSITION`, `DISTANCE` e `ANGLE`, e uma linha que mostra como o som muda em
comparação com o gabinete do jeito que foi gravado.

Há dois microfones, `A` e `B`. O microfone B fica em `OFF` até você ligá-lo nas linhas dele, na tela EDIT. Mais
detalhes: [Motor de Cab / IR e o microfone virtual](../../cab.md).

| Controle | O que faz |
|---|---|
| Tocar em `A` ou `B` | Escolhe qual microfone você está posicionando. |
| Arrastar o microfone na vista de frente | `POSITION`: do centro do alto-falante até a borda. |
| Arrastar o microfone na vista de lado | Para os lados: `DISTANCE` do alto-falante. Para cima ou para baixo: `POSITION`. |
| Arrastar a traseira do microfone na vista de lado | `ANGLE`. |
| Tocar no tipo de microfone | O próximo tipo de microfone. |
| Tocar no microfone apagado | Passa para esse microfone. |
| Segurar o microfone | Volta o microfone para onde ele começou (o tipo continua). |
| **knobs 1, 2, 3** | `POSITION`, `DISTANCE`, `ANGLE`. |
| **knob MENU**: girar | O tipo de microfone. |
| **knob MENU**: apertar | O outro microfone. |
| **EFX** | Volta o microfone para onde ele começou (o tipo continua). |
| **EXIT** ou **‹** | Volta para a tela EDIT. |
