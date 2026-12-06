# 9. Afinador

O afinador mostra a nota que você toca e o quanto ela está longe da afinação. Ele lê uma corda por vez, ou as seis
cordas soltas de uma vez quando você faz um rasgueado nelas. Enquanto ele está aberto, a saída da pedaleira fica muda
(você pode mudar isso).

## O afinador

![O afinador, tocando um A um pouco acima do tom](../images/09_tuner.png)

Toque uma corda. A tela mostra a nota em letras grandes com a oitava ao lado (aqui `A` `2`), uma escala de −50 a +50
cents (um cent é um centésimo de semitom) com uma barra onde está a nota, a frequência à esquerda (`112.0 Hz`) e o
quanto ela está fora à direita (`+31 ¢`; `+` é acima do tom, `−` é abaixo). A nota e a barra ficam verdes quando
você está a até 3 cents, e continuam verdes até 6 cents fora (para a luz não piscar no limite); âmbar fora disso.
Sem uma nota clara, a tela mostra um traço.

A linha embaixo é um botão: mostra a frequência de referência (`A4 = 440 Hz`) e o estado do áudio, `MUTE` em âmbar
enquanto a saída está muda ou `BYPASS` enquanto o som passa. Toque nele para alternar nesta visita; o ajuste `SOM AO
AFINAR` (TUNER AUDIO) não muda. As luzes dos footswitches se apagam enquanto o afinador está aberto.

| Controle | O que faz |
|---|---|
| Tocar na escala | Alterna entre a barra e o strobe (abaixo). |
| Tocar no botão de referência | Muda a saída (`MUTE`) ou deixa o som passar (`BYPASS`), nesta visita. |
| **A**, **B**, **C**, **D** | Saem do afinador. O footswitch não faz mais nada: o preset continua o mesmo. |
| **EXIT**, **knob MENU**: apertar, **GLOBAL** | Saem do afinador. |
| A barra superior | Funciona como na tela inicial (veja [Primeiros passos](01-getting-around.md)). |
| **knobs 1, 2, 3**, **knob MENU**: girar, **BANK −**, **BANK +**, **EFX**, **CTRL**, **SAVE**, **DRUM**, **EXP** | Nada, enquanto o afinador está aberto. |

Sair leva você de volta para onde você abriu o afinador. Se você o abriu pela tela MENU, sair leva você para a tela
inicial.

### O strobe

![O strobe, tocando um A um pouco acima do tom](../images/09_tuner_strobe.png)

O strobe mostra a mesma leitura como duas faixas de listras em movimento, no lugar da escala. As listras correm para
a direita quando a nota está acima do tom e para a esquerda quando está abaixo, mais rápido quanto mais longe você
estiver. A faixa de baixo se move na metade da velocidade, para ajudar nos últimos cents. Quando a nota está
afinada, as listras ficam paradas.

Toque na escala para alternar entre a barra e o strobe, ou ajuste `DISPLAY` em GLOBAL › `TUNER`. A pedaleira lembra
a sua escolha.

### Rasgueado: as seis cordas

![A visualização de rasgueado](../../images/pedal_tuner_poly.png)

Faça um rasgueado nas seis cordas soltas e o afinador mostra todas de uma vez: seis colunas, `E` `A` `D` `G` `B` `E`,
cada uma com uma marca numa escala de −50 (embaixo) a +50 cents (em cima) e os cents logo abaixo. Uma corda fica
verde a até 3 cents e continua verde até 6 cents fora (para não piscar), âmbar fora disso; uma corda que não está
soando fica apagada. Esta visualização é para a afinação padrão, em relação à frequência de referência.

Não há nada para trocar: toque uma corda sozinha e o afinador volta para a visualização de uma nota. Enquanto ao
menos duas das quatro cordas graves ainda estiverem soando, as seis colunas ficam; um rasgueado que decai de forma
desigual não fica alternando entre as duas visualizações.

### Como abrir o afinador

- Pise em **A** e **B** juntos (nos presets de fábrica; veja [Controles](07-controls.md) para mudar isso).
- Na tela MENU, toque em `TUNER`.
- Em GLOBAL, escolha o cartão `TUNER` e aperte o **knob MENU** (ou toque em `OPEN »`).
- Qualquer footswitch, footswitch externo ou mensagem MIDI que você associar à função `TUNER` (veja
  [Controles](07-controls.md)).

### Como afinar uma corda

1. Abra o afinador.
2. Toque uma corda solta e deixe soar.
3. Gire a tarraxa até a barra ficar sobre a linha central alta e a nota ficar verde (no strobe: até as listras
   pararem).
4. Afine as outras cordas e depois aperte **EXIT**.

### Frequência de referência e saída muda

As duas ficam em GLOBAL › `TUNER` (veja [Configurações globais](12-global.md)):

- `A4 REFERENCE`: a frequência do A4, de 430 a 450 Hz (440 Hz de fábrica).
- `TUNER AUDIO`: `MUTE` silencia a saída enquanto o afinador está aberto (a configuração de fábrica); `ON` deixa você
  se ouvir enquanto afina.
