# 12. Configurações globais

As configurações globais são as mesmas para todos os presets: a entrada e as saídas, o áudio USB, o MIDI, o
afinador, a tela e assim por diante. Este capítulo também trata do GLOBAL EQ na saída da pedaleira e do teste de
latência.

## GLOBAL

![GLOBAL, primeira página](../images/12_global.png)

Aperte **GLOBAL** (ou toque em `GLOBAL` na tela MENU). Os ajustes estão agrupados em doze cartões, seis por página; a
barra abaixo dos cartões mostra em que página você está. Cada cartão mostra o nome dele e o valor em que está ajustado.
Os ajustes do cartão selecionado ficam nas três caixas embaixo, nos **knobs 1, 2, 3**; quando um cartão tem mais de três,
**‹** e **›** ao lado das caixas mostram os outros.

As mudanças são ouvidas na hora. A pedaleira guarda tudo quando você sai da tela.

![GLOBAL, segunda página, com PRESETS selecionado](../images/12_global_page2.png)

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Seleciona um cartão (a página acompanha). |
| **knob MENU**: apertar | Abre o que o cartão abre (o afinador, a calibração dos pedais, o GLOBAL EQ, os links globais, o teste de latência), ou mostra os próximos ajustes do cartão. |
| **knobs 1, 2, 3** | Mudam o ajuste acima deles. |
| **EXIT**, **GLOBAL** ou **‹** na barra superior | Volta. Se o painel de diagnóstico estiver à mostra, **EXIT** e **GLOBAL** escondem o painel primeiro. |
| Tocar em um cartão | Seleciona o cartão. Tocar de novo: o mesmo que apertar o **knob MENU**. |
| Deslizar os cartões para o lado | A outra página. |
| Tocar em um ajuste | Abre o ajuste (`OPEN »`, `EDIT »`), ou passa para o próximo valor dele. |
| Arrastar um ajuste para o lado | Muda o ajuste. |
| Tocar em **‹** ou **›** ao lado das caixas | Os outros ajustes do cartão. |
| Outros botões, footswitches | Como em todas as telas (veja [Primeiros passos](01-getting-around.md)). |

### `IN / OUT`

| Ajuste | O que faz |
|---|---|
| `INPUT` | `ACOUSTIC`, `GUITAR` ou `LINE`: ajusta a entrada para o que você liga nela (um violão, uma guitarra ou uma fonte de nível de linha). |
| `IN LEVEL` | O nível da entrada, de −20 a +20 dB, antes dos efeitos. |
| `CAB ON OUTPUTS` | `L AND R`, `L ONLY`, `R ONLY` ou `NONE`: quais saídas recebem os blocos Cab e IR. A outra saída recebe o mesmo som sem eles, por exemplo para alimentar um amplificador de guitarra de verdade. Veja [o bloco Cab](../../cab.md). |
| `AUX IN LEVEL` | O volume do jack AUX IN, de 0 a 100. |

### `TUNER`

| Ajuste | O que faz |
|---|---|
| `TUNER` | `OPEN »` abre o afinador (veja [Afinador](09-tuner.md)). |
| `A4 REFERENCE` | A afinação de referência do afinador, de 430 a 450 Hz. |
| `TUNER AUDIO` | `MUTE` silencia a saída enquanto o afinador está aberto; `ON` deixa o som passar. |
| `DISPLAY` | `NEEDLE`, `STROBE` ou `POLY`: como o afinador mostra a nota, ou as seis cordas juntas. |

Neste cartão, apertar o **knob MENU** abre o afinador; para chegar a `DISPLAY`, toque em **›**.

### `USB AUDIO`

| Ajuste | O que faz |
|---|---|
| `CHANNELS` | `6 IN / 4 OUT` (o ajuste de fábrica) ou `2 IN / 2 OUT`: quantos canais de áudio o computador vê. Depois de uma mudança, o computador encontra a pedaleira de novo. `2 IN / 2 OUT` é só áudio: não há MIDI USB, então o waveod Studio não consegue se conectar. |
| `REC LEVEL` | O nível dos canais de gravação 1 e 2 no computador, de −20 a +20 dB. |
| `PC RETURN` | O nível do som do computador nas saídas da pedaleira, de −20 a +20 dB. |
| `RECORDING 1 / 2` | `DRY / DRY`, `WET / DRY`, `DRY / WET` ou `WET / WET`: se os canais de gravação 1 e 2 recebem a guitarra seca ou o som com efeitos. |
| `AUX IN REC` | `ON` mistura também o jack AUX IN na gravação. |

### `EXP PEDALS`

| Ajuste | O que faz |
|---|---|
| `EXP 1`, `EXP 2` | A faixa calibrada de cada pedal (`0 – 200`), e uma barra que acompanha o pedal quando você o move. Toque para calibrar esse pedal. |
| `CALIBRATE` | `OPEN »` abre a calibração (também com o **knob MENU**). Veja [Controles](07-controls.md). |

### `GLOBAL EQ`

| Ajuste | O que faz |
|---|---|
| `GLOBAL EQ` | `ON` ou `OFF`: o EQ inteiro na saída da pedaleira. |
| `BANDS` | `EDIT »` abre a tela GLOBAL EQ (abaixo; também com o **knob MENU**). |

### `EXP 2 / EXT. FS`

| Ajuste | O que faz |
|---|---|
| `EXP 2 JACK` | O que está ligado no **jack EXP 2**: `PEDAL` (um pedal de expressão), `1 FOOTSWITCH` ou `2 FOOTSWITCHES`. Ajustado como entrada de footswitch, o jack deixa de mover os links do EXP 2. |
| `EXT. FS 1` | O que o primeiro footswitch externo faz quando não tem links na tela de controles ([Controles](07-controls.md)), quando você o solta: `-` (nada), `CTRL 1` a `CTRL 4` (o que **A** a **D** fazem no modo `STOMP`), `TAP`, `LOOPER`, `DRUMS`, `RHYTHM -`, `RHYTHM +`, `TUNER`, `EXP A/B`, `PRESET -`, `PRESET +`, `BANK -`, `BANK +`, `PRESET A` a `PRESET D`, `MODE` (o próximo modo dos footswitches). |
| `EXT. FS 2` | O mesmo para o segundo footswitch (só com `2 FOOTSWITCHES`). |

### `MIDI`

| Ajuste | O que faz |
|---|---|
| `INPUT` | `TRS ONLY`, `USB ONLY` ou `TRS AND USB`: de onde a pedaleira recebe program changes e control changes MIDI. |
| `TRS CHANNEL`, `USB CHANNEL` | O canal MIDI que cada porta escuta: `OMNI` (todos) ou de 1 a 16. |
| `TEMPO SOURCE` | Quem define o andamento. `INTERNAL`: o tap tempo, não o clock MIDI. `TRS CLOCK` ou `USB CLOCK`: só o clock MIDI dessa porta. `EXTERNAL CLOCK`: só o clock MIDI, de qualquer uma das portas. `INTERNAL + CLOCK`: os dois. Quando o tap tempo não é permitido, um toque mostra `TEMPO: EXTERNAL MIDI CLOCK`. |
| `SEND CLOCK` | `OFF`, `TRS`, `USB` ou `TRS AND USB`: envia clock MIDI no andamento atual. |

### `PRESETS`

| Ajuste | O que faz |
|---|---|
| `GLOBAL TEMPO` | `OFF`, ou de 40 a 300 BPM. Enquanto está ligado, todos os presets usam este andamento em vez do próprio. |
| `SPILLOVER` | `OFF`, `UP TO 2 s`, `UP TO 5 s`, `UP TO 10 s` (o ajuste de fábrica) ou `UP TO 20 s`: quando você troca de preset, os delays e reverbs do preset que você deixou continuam soando por no máximo esse tempo. Vale a partir da próxima troca de preset. Veja [Spillover](../../spillover.md). |
| `KNOBS IN SCENE` | `AUTO` (o ajuste de fábrica): um parâmetro que você gira enquanto as cenas estão em uso ganha um valor próprio em cada cena. `MANUAL`: só os parâmetros ajustados como `VALUE PER SCENE: YES` ganham. Veja [Cenas](06-scenes.md). |
| `CAB / IR ENGINE` | `WAVEOD` (o ajuste de fábrica) ou `ORIGINAL`: o motor de som dos blocos Cab e IR. O preset recarrega quando você muda isso. Veja [o bloco Cab](../../cab.md). |
| `BANK SELECT` | `WAIT` (o ajuste de fábrica): **BANK −** e **BANK +** abrem a tela BANK, e o preset que está tocando continua até você escolher outro com **A**–**D** ([Tocando ao vivo](02-playing-live.md)). `INSTANT`: eles carregam na hora o preset com a mesma letra no próximo banco. O firmware original guarda o mesmo ajuste. |

### `CONTROLS`

| Ajuste | O que faz |
|---|---|
| `LINKS` | O número de links globais (`24 »`); abre os links. Os links globais funcionam em todos os presets, onde o preset não tiver um link próprio. Veja [Controles](07-controls.md). |

### `DISPLAY`

![DISPLAY, os ajustes da segunda página: LANGUAGE e SCENE SCREEN em CHAIN + BANK](../images/12_global_display.png)

| Ajuste | O que faz |
|---|---|
| `BRIGHTNESS` | O brilho da tela, de 10 a 100 % (60 % de fábrica). |
| `SCREEN TIMEOUT` | `NEVER` (o ajuste de fábrica), ou 1, 5, 10, 30 ou 60 minutos: se nenhum controle for tocado por esse tempo, a tela apaga para poupar o display. O próximo controle a acende de novo. Um footswitch também faz o que faz, então a música continua; um knob, botão ou toque só acende a tela. Mexer no knob MASTER ou num pedal de expressão também a acende. O firmware original guarda o mesmo ajuste (o Display Time dele). |
| `TOUCH MARK` | `ON` mostra uma marca e a posição dela sob o seu dedo, para testar a tela sensível ao toque. |
| `IDIOMA` | `ENGLISH`, `PORTUGUÊS`, `ESPAÑOL`, `DEUTSCH` ou `ITALIANO`: o idioma das telas. Elas mudam na hora. |
| `TELA INICIAL` | `ÚLTIMO USADO` (o ajuste de fábrica): o pedal abre no modo de footswitch em que foi deixado. `PRESET`, `STOMP` ou `CENAS`: ele sempre abre nesse modo, qualquer que estivesse em uso quando foi desligado, e o `EXIT` (sem tela atrás) e o `EXIT` segurado vão para lá. Lido na partida. |
| `SCENE SCREEN` | `CARDS` (o ajuste de fábrica), `CHAIN` ou `CHAIN + BANK`: o visual da tela SCENES. `CHAIN` mostra um mapa pequeno da cadeia sobre as quatro cenas, cada bloco aceso quando está ligado; `CHAIN + BANK` também põe BANK − e BANK + sobre C e D ([Tocando ao vivo](02-playing-live.md#a-tela-scenes)). |

### `LATENCY`

| Ajuste | O que faz |
|---|---|
| `TEST` | O último resultado (`3.47 ms »`), ou `MEASURE »` antes do primeiro teste. Abre o teste de latência (abaixo). |

### `SYSTEM`

| Ajuste | O que faz |
|---|---|
| `CPU TEMP.` | A temperatura do processador, com a mais alta desde que a pedaleira ligou (`MAX 57°`). Fica vermelha a partir de 85 °C. |
| `CPU CLOCK` | `600 MHz` (o ajuste de fábrica, o clock do firmware original), `696 MHz`, `720 MHz`, ou os experimentais `792 MHz` e `816 MHz`: um processador mais rápido dá mais espaço aos efeitos (veja [Overclock](#overclock) abaixo). |
| `CPU/RAM/FLASH` | Os clocks do processador, da memória e da flash, em MHz, como a pedaleira os mede. Só para leitura. |
| `BOOTLOADER` | Se a parte da pedaleira que instala as atualizações de firmware está protegida contra ser sobrescrita: `PROTECTED`, `UNPROTECTED`, `FAILED` ou `UNSUPPORTED`. Só para leitura. |
| `DIAGNOSTICS` | `SHOWN` põe um painel de detalhes técnicos sobre a tela, para diagnosticar problemas. **EXIT** esconde o painel. |
| `PROTECTION` | Testa a proteção contra travamentos da pedaleira. Escolha `FAULT`, `HANG` ou `HANG, NO IRQ` com o knob e depois toque no ajuste: a pedaleira trava de propósito, reinicia e diz o que aconteceu. Seus ajustes são guardados antes, mas as alterações não salvas do preset se perdem. |
| `VERSION` | A versão do firmware. |

### Calibração dos pedais

`EXP PEDALS` › `CALIBRATE` ajusta a faixa dos pedais de expressão. [Controles](07-controls.md) explica isso.

### Overclock

`SYSTEM` › `CPU CLOCK` ajusta a velocidade do processador. O firmware original o roda a 600 MHz; um clock mais rápido
dá a todos os efeitos mais espaço na mesma proporção: cerca de 20 % a mais a 720 MHz, 36 % a mais a 816 MHz. Um
preset que sobrecarrega a 600 MHz (a pedaleira desliga os blocos) pode tocar num clock mais rápido. O clock muda na
hora, sem reiniciar, e a pedaleira o mantém quando você a desliga.

Todo clock acima de 600 MHz passa do que o fabricante do chip garante e precisa de uma tensão de núcleo maior: o chip
esquenta mais e pode durar menos. 792 e 816 MHz são experimentais. Por isso o primeiro passo acima de 600 MHz mostra
um aviso e depois abre o [teclado de nomes](03-saving.md#o-teclado-de-nomes) com o título `TYPE TURBO · 696 MHz` (o
clock escolhido): digite `TURBO` e toque em `OK`. Outra palavra troca o contador por um `TYPE TURBO` vermelho;
**EXIT** deixa o clock em 600 MHz. Passar de um clock rápido para outro, ou voltar a 600 MHz, não pede confirmação.

A pedaleira volta sozinha a 600 MHz, e diz por quê na partida ou na hora:

- **Quente demais.** Quando `CPU TEMP.` fica em 85 °C ou mais por 3 segundos com o overclock ligado, a pedaleira
  cai para 600 MHz e mostra `CPU TOO HOT`. Ligue o overclock de novo quando ela esfriar.
- **Quente demais mesmo.** A 95 °C a proteção do próprio chip reinicia a pedaleira, qualquer que seja o clock. Ela
  volta a 600 MHz e diz que o processador superaqueceu. Essa proteção liga depois que o chip passou por menos de 80 °C.
- **Depois de um travamento.** Um travamento com o overclock ligado, ou um reinício pelo watchdog do chip, traz a
  pedaleira de volta a 600 MHz.
- **A pedido.** Segure **EXIT** enquanto liga a pedaleira: ela parte a 600 MHz (e em modo seguro, sem o preset de
  partida).

## GLOBAL EQ

![O GLOBAL EQ, com a banda 2 elevada](../images/12_eq.png)

Um EQ na saída da pedaleira, depois dos efeitos, para todos os presets: use-o para adaptar a pedaleira a uma sala,
a um PA ou a fones de ouvido sem mexer nos seus presets. Abra-o com `GLOBAL EQ` na tela MENU, ou em GLOBAL ›
`GLOBAL EQ` › `BANDS`.

Ele tem nove estágios, na faixa abaixo da linha de cima: `L.CUT` (corte de graves), `L.SHF` (shelf de graves), `B1`
a `B4` (bandas 1 a 4), `H.SHF` (shelf de agudos), `H.CUT` (corte de agudos) e `LEVEL`. A barra de um estágio fica
acesa enquanto ele está ligado. O gráfico mostra a curva do EQ de 20 Hz a 20 kHz, com um ponto redondo por estágio
na frequência e no ganho dele; `LEVEL 50` fica no canto superior direito. As caixas embaixo são `FREQUENCY`, `Q` (a
largura da banda) e `GAIN` do estágio selecionado. `L.CUT` e `H.CUT` mostram `OFF` no fim da faixa deles.

A linha de cima mostra o nome do estágio selecionado e quatro botões: `FLAT`, `FFT`, `EQ ON` / `EQ OFF` (o EQ
inteiro) e `ON` / `OFF` (o estágio selecionado).

- `FFT`: atrás da curva, uma imagem do que você está tocando: a linha é o som que entra no EQ, a área preenchida é
  o som que sai. Fica ligado quando a pedaleira liga.
- `FLAT`: segure para deixar o EQ plano: todos os ganhos em 0 dB, os dois cortes desligados e o nível em 50 (as
  frequências, o Q e quais estágios estão ligados não mudam). O botão passa a mostrar `UNDO`: toque nele para ter o
  seu EQ de volta. Qualquer outra mudança torna o EQ plano definitivo.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Seleciona um estágio. |
| **knob MENU**: apertar | Liga ou desliga o estágio. |
| **knob 1** | `FREQUENCY` (no estágio `LEVEL`: o nível). |
| **knob 2** | `Q`. |
| **knob 3** | `GAIN`. |
| **EFX** | Liga ou desliga o EQ inteiro (`EQ ON` / `EQ OFF`). |
| **CTRL** | Liga ou desliga o `FFT`. |
| **EXIT**, **GLOBAL** ou **‹** | Volta. |
| Tocar em um estágio, ou no ponto dele no gráfico | Seleciona o estágio. |
| Segurar um estágio | Liga ou desliga o estágio (quando a barra abaixo dele se completa). |
| Arrastar um ponto | Para o lado: a frequência; para cima ou para baixo: o ganho. Um estágio desligado é ligado. Arraste o corte de graves ou o de agudos até a borda do gráfico para desligá-lo. |
| Tocar em `FFT`, `EQ ON` / `EQ OFF`, `ON` / `OFF` | O mesmo que **CTRL**, **EFX** e apertar o **knob MENU**. |
| Segurar `FLAT` | Deixa o EQ plano. Um toque só mostra `Hold FLAT to flatten the EQ`. |
| Tocar em `UNDO` | Põe o EQ de volta como estava antes do `FLAT`. |
| Arrastar uma caixa para o lado | Muda o valor. |
| Outros botões, footswitches | Como em todas as telas (veja [Primeiros passos](01-getting-around.md)). |

## LATENCY

![O teste de latência, depois de um teste com cabo](../images/12_latency.png)

Latência é o pouco tempo que o som leva para atravessar a pedaleira, da entrada até a saída. Esta tela mede essa
latência. Abra-a em GLOBAL › `LATENCY`.

Escolha um teste na fileira de cima:

- `OUTPUT L` ou `OUTPUT R` (`» INPUT`): com um cabo dessa saída até o jack INPUT, mede a pedaleira inteira, sem os
  efeitos.
- `FX SEND` (`» FX RETURN`): o mesmo, pelos jacks do loop de efeitos.
- `OUTPUT L` (`» AUX IN`): o mesmo, da saída L até o jack AUX IN. O nível do AUX IN no GLOBAL não muda o
  resultado.
- `PRESET` (`NO CABLE`): o que o preset ativo acrescenta por cima. O sinal de teste passa pelo preset em vez de um
  cabo, e as saídas ficam mudas. Com delays ou reverbs no preset, vale o primeiro som forte.

A linha abaixo dos cartões diz o que ligar. Os testes com cabo tocam uma varredura curta pela saída (você a ouve como
um clique) e procuram por ela na entrada. Ela começa baixa e fica mais alta se nada voltar. São feitas oito
medições; os tracinhos abaixo do botão vão se preenchendo à medida que elas terminam.

O resultado aparece em números grandes (`3.47 ms`), com o mesmo valor em amostras abaixo
(`153.0 SAMPLES AT 44.1 kHz`). Com cabo, a barra mostra as duas partes: os buffers de áudio da pedaleira
(`BUFFERS 124 · 2.81 ms`) e os conversores (`CONVERTERS 29.0 · 0.66 ms`); com `PRESET`, `THE PRESET ADDS` e quanto
o preset acrescenta. A última linha mostra a faixa das medições, o nível do teste e o quanto as medições coincidiram
(`8 RUNS FROM 153.0 TO 153.0 · -30 dBFS · MATCH 100%`).

Outros resultados:

- `· UNSTABLE` depois das amostras: as medições não bateram. Tente de novo.
- `NO SIGNAL`: com cabo, `NOTHING CAME BACK, NOT EVEN AT -10 dBFS: CHECK THE CABLE`; com `PRESET`,
  `THE PRESET LET NOTHING THROUGH (GATE? VOLUME?)`.
- `CLIPPED`: a entrada saturou mesmo no nível mais baixo: `USE THE LINE INPUT (GLOBAL » IN / OUT)` (não aparece
  para o AUX IN, que não tem tipo de entrada).
- `CANCELED`: você parou o teste.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar, **knobs 1, 2, 3** | Escolhem o teste (não com um teste rodando). |
| **knob MENU**: apertar | `MEASURE`; `CANCEL` com um teste rodando. |
| Tocar em um teste | Escolhe o teste. |
| Tocar em `MEASURE` / `CANCEL` | Inicia ou para o teste. |
| **EXIT**, **GLOBAL** ou **‹** | Volta ao GLOBAL. Um teste que estiver rodando para. |
| Outros botões, footswitches | Como em todas as telas (veja [Primeiros passos](01-getting-around.md)). |

Um teste iniciado pelo waveod Studio no computador também aparece aqui.

### Como medir a latência da pedaleira

1. Desligue o amplificador e tire os fones de ouvido: o teste faz um clique.
2. Ligue um cabo da saída L ao jack INPUT.
3. Aperte **GLOBAL**, selecione `LATENCY` e aperte o **knob MENU**.
4. Escolha `OUTPUT L` e aperte o **knob MENU** para começar.
5. Espere as oito medições e depois leia o resultado.

Se aparecer `CLIPPED`, ajuste GLOBAL › `IN / OUT` › `INPUT` para `LINE` e tente de novo (depois volte o ajuste).

Enquanto o cabo estiver ligado, a saída da pedaleira volta para a própria entrada. O teste emudece o preset enquanto
roda, mas antes e depois dele o preset pode realimentar e apitar: deixe o **MASTER** baixo. Com o cabo no AUX IN isso
acontece quando o `AUX IN LEVEL` está aberto ou quando uma fileira do preset começa em `AUX`.

### Como medir o que um preset acrescenta

1. Carregue o preset.
2. Abra o teste de latência, escolha `PRESET` e aperte o **knob MENU**. Não precisa de cabo.
3. O resultado é o tempo que o preset acrescenta à latência da própria pedaleira.
