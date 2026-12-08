# 7. Footswitches, pedais e MIDI

Este capítulo mostra como decidir o que fazem os footswitches, os pedais de expressão e as mensagens MIDI.

A ideia é simples. Um **controle** é algo que você pisa, move ou envia: um footswitch, um par de footswitches, a
chave da ponta, um pedal de expressão, um CC MIDI ou um modulador. Cada controle tem **links**, e cada link vai para
um **destino**: um bloco (ligado ou desligado), um knob de um bloco, uma cena, uma função como `TAP` ou `TUNER`, ou
uma mensagem MIDI enviada para fora. Um controle pode ter muitos links, então uma só pisada pode ligar um drive,
desligar um chorus e aumentar o feedback do delay ao mesmo tempo.

Cada preset tem seus próprios links, salvos com o preset. Há também um conjunto global de links que todos os presets
compartilham (veja [Controles globais](#controles-globais)). Os moduladores têm um capítulo próprio:
[Moduladores](08-modulators.md). Para os detalhes técnicos, veja [a referência dos controles](../../controls.md).

## A tela CONTROLS

![A tela CONTROLS no modo STOMP](../images/07_controls_cards.png)

Aperte **CTRL** na tela `PRESET`, `STOMP` ou `SCENES`, ou toque em `CONTROLS` na tela MENU. Os cartões ficam onde
os controles estão na pedaleira: **A** a **D** embaixo, **BANK −** e **BANK +** acima de **C** e **D**, e os dois
pedais de expressão acima de **A** e **B**. Cada cartão lista o que o seu controle faz, uma linha por link, e quantos
links ele tem. `HOLD` na frente de uma linha quer dizer que ela age numa pisada longa. No cartão `EXP 1`, `A` e `B`
são os dois grupos do pedal e `TOE` é a chave da ponta dele.

O título mostra qual modo dos footswitches você está vendo (por exemplo `CONTROLS · STOMP MODE`). As linhas cinza vêm
dos links globais. Abaixo dos cartões, a barra `MIDI` lista os CCs MIDI que têm links, e `KNOBS` mostra o que os três
knobs rápidos ajustam. Uma segunda página traz os moduladores.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Destaca um cartão, depois `MIDI`, `KNOBS` e os quatro moduladores (a página acompanha). |
| **knob MENU**: apertar | Abre os links do controle destacado. `MIDI` abre o primeiro CC que tem links (ou o CC 1). `KNOBS` abre os knobs rápidos. |
| Tocar num cartão | Abre os links dele. |
| **EFX** | Mostra o próximo modo dos footswitches: `PRESET MODE`, `STOMP MODE`, `SCENES MODE`. Só muda o que você vê. |
| **EXP** | Abre os links do `EXP 1`. |
| O botão de visualização (no alto, à direita), ou segure **CTRL** | Passa para a visualização em lista. A pedaleira lembra a sua escolha. |
| Deslizar para o lado, ou tocar num segmento embaixo | A outra página (`CONTROLS · MODULATORS`). |
| **EXIT**, **‹** ou **CTRL** | Volta. |

## A visualização em lista

![A visualização em lista da tela CONTROLS](../images/07_controls_list.png)

As mesmas informações em forma de lista: uma linha por controle, em grupos (`FOOTSWITCHES`, `PAIRS`, `EXPRESSION`,
`MODULATORS`, `MIDI`, e `KNOBS` no fim). Cada linha mostra os dois primeiros links, e `+2` e assim por diante para os
outros. Uma linha cinza com a etiqueta `G` toca links do conjunto global. `NO LINKS` quer dizer que o controle não
faz nada neste modo. `NOTHING (NO GLOBALS)` quer dizer que o preset bloqueia os links globais de propósito.

O grupo `PAIRS` traz `A + B`, `B + C`, `C + D` e `BANK − & +` (dois footswitches pisados juntos). Os links `PRESS` de um par agem quando você o solta, por mais que o tenha
segurado; os links `HOLD` agem quando os dois ficam pisados por um instante (e aí nada mais ao soltar), os
`WHILE HELD` enquanto os dois estão pisados. No `PRESET MODE`
ele também traz `ACTIVE PRESET`: o que acontece quando você pisa no footswitch do preset que já está tocando.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Move o cursor. |
| **knob MENU**: apertar | Abre os links da linha. |
| Tocar numa linha | Abre os links dela. |
| Arrastar para cima ou para baixo | Rola a lista. |
| **EFX** | Mostra o próximo modo dos footswitches. |
| **EXP** | Abre os links do `EXP 1`. |
| O botão de visualização, ou segure **CTRL** | Volta para os cartões. |
| **EXIT**, **‹** ou **CTRL** | Volta. |

## Os links de um controle

![Os links do footswitch A no modo STOMP](../images/07_links.png)

Esta tela lista os links de um controle. O título diz que tipo de controle ele é: `FOOTSWITCHES · STOMP MODE` para um
footswitch (os links dele são diferentes em cada modo dos footswitches), `PEDALS · ALL MODES` para a chave da ponta e
os pedais de expressão, `MIDI · ALL MODES` para um CC MIDI.

As linhas:

- `KEY`: o controle e quantos links ele tem (`A · 1`).
- `CARD NAME`: o nome no cartão do footswitch na tela `STOMP`, com até 8 caracteres. `(AUTOMATIC)` usa o nome do
  primeiro link.
- `COLOR`: a cor do cartão e da luz do footswitch. `AUTOMATIC` usa a cor da categoria do primeiro bloco. O modo
  `SCENES` tem uma cor própria para cada footswitch (escolha com o modo `SCENES` na tela): a luz da cena e o cartão
  dela na aba `SCENES` usam essa cor enquanto a cena toca; lá, `AUTOMATIC` é ciano. Os modos `PRESET` e `STOMP`
  dividem a outra.
- `MODE`: `FREE` ou `ALTERNATE` (veja [Modos dos footswitches](#modos-dos-footswitches-free-e-alternate)).
  `GLOBAL · FREE` quer dizer que o preset segue a configuração global.
- Uma linha por link. O título dela diz quando ela age: `PRESS`, `HOLD` (uma pisada longa) ou `WHILE HELD` para um
  footswitch, `PEDAL` para um pedal, `MIDI` para um CC. Linhas `GLOBAL · PRESS` são links globais tocando neste
  preset.
- `+ NEW LINK`: acrescenta um link.

`CARD NAME`, `COLOR` e `MODE` mostram `-` para tudo o que não for um único footswitch.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Seleciona uma linha. |
| **knob MENU**: apertar | Ao soltar: em `KEY`, aprende o controle (próxima seção). Em `CARD NAME`: digite um nome. Em `COLOR` ou `MODE`: a próxima opção. Num link: abre o link (`WHERE TO`). Em `+ NEW LINK`: acrescenta um. Numa linha `GLOBAL ·`: copia esses links para o preset (`COPIED TO THE PRESET`) e abre o link. |
| **knob 1** | Muda a linha selecionada: outro controle em `KEY`, a cor, o modo. |
| Segurar o **knob MENU** | Remove o link selecionado (`LINK REMOVED`). Numa linha `GLOBAL ·`: este preset deixa de tocar esses links globais; a linha passa a mostrar `NOTHING (NO GLOBALS)` (`NO GLOBALS IN THIS PRESET`). |
| **EFX** | O mesmo controle no próximo modo dos footswitches. |
| **EXIT** | Para de aprender; fora isso, volta. |
| **CTRL** ou **‹** | Volta. |
| Tocar numa linha | Seleciona a linha. Toque de novo: o mesmo que apertar o **knob MENU**. |
| Arrastar uma linha para o lado | O mesmo que girar o **knob 1**. |
| Segurar um link | Remove o link. |
| Arrastar para cima ou para baixo | Rola a lista. |

### Como escolher um controle usando-o

1. Selecione `KEY` e aperte o **knob MENU**. A linha mostra `PRESS, MOVE A PEDAL OR SEND A CC`.
2. Pise num footswitch, mova um pedal, aperte a chave da ponta ou envie um CC MIDI do seu controlador.
3. A tela passa a mostrar os links desse controle. Aperte **EXIT** para parar de esperar.

Com o **knob 1** em `KEY` você também pode passar por todos os controles: `A` a `D`, `BANK −`, `BANK +`, os pares,
`ACTIVE PRESET AGAIN`, `EXP 1 TOE`, `EXP 1A`, `EXP 1B`, `EXP 2`, `EXT. FS 1`, `EXT. FS 2` e `MIDI CC 1` a
`MIDI CC 127`.

## Para onde vai um link (WHERE TO)

![WHERE TO do footswitch A](../images/07_where_to.png)

Esta tela abre quando você abre um link ou acrescenta um. Ela tem três colunas, como o navegador de efeitos:

1. **Onde**: os blocos da cadeia, depois `Scenes`, `Functions`, `Modulator` e `MIDI`. Um pedal só oferece blocos
   e `MIDI`.
2. **O quê**: para um bloco, `TURN BLOCK ON`, `TURN BLOCK OFF` e os knobs dele; para o bloco de um pedal,
   `ON WHEN MOVED` e `WITH THE GROUP`; as quatro cenas, `NEXT SCENE` e `PREVIOUS SCENE`; as funções (abaixo);
   `SEND CC` e `SEND PC`.
3. **Quando**: para um footswitch, `PRESS`, `HOLD` ou `WHILE DOWN`. Para um pedal ou um CC MIDI, a curva: `LINEAR`,
   `SLOW` ou `FAST`.

Escolher algo muda o link na hora, então você ouve o resultado imediatamente. O título dá o nome do controle e do
modo (`A · STOMP » WHERE TO`).

Como um link de footswitch age:

- `PRESS`: cada pisada inverte o link. Com `TURN BLOCK ON` o bloco liga, e depois desliga na pisada seguinte.
  `TURN BLOCK OFF` faz o contrário, então uma pisada pode ligar um bloco e desligar outro.
- `HOLD`: o mesmo, numa pisada longa.
- `WHILE DOWN`: ligado só enquanto o seu pé mantém o footswitch pisado; volta quando você solta.

Todos os links de bloco e de knob de um footswitch compartilham um único estado ligado/desligado, então sempre mudam
juntos.

![Um link de knob: os valores embaixo](../images/07_where_to_param.png)

Quando o link move um knob, os dois valores dele aparecem embaixo: `OFF` e `ON` para um footswitch (o valor antes e
depois da pisada), `HEEL` e `TOE` para um pedal, `AT 0` e `AT 127` para um CC MIDI. O terceiro valor é `WHEN` ou
`CURVE`.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Move o cursor por todas as opções, um destino depois do outro. |
| **knob MENU**: apertar | Escolhe a opção sob o cursor (ao soltar). |
| Segurar o **knob MENU** | Remove o link (`LINK REMOVED`) e volta. |
| **knob 1** | Num link de knob: o valor `OFF` / `HEEL` / `AT 0`. Num link MIDI: o número do CC ou do PC. Fora isso: o destino. |
| **knob 2** | Num link de knob: o valor `ON` / `TOE` / `AT 127`. Num link MIDI: o canal. Fora isso: move o cursor. |
| **knob 3** | `WHEN` ou `CURVE`. |
| Tocar num destino | Mostra as opções dele. |
| Tocar numa opção | Escolhe a opção. |
| Tocar num `WHEN` ou numa curva | Escolhe. |
| Arrastar uma coluna para cima ou para baixo | Rola a coluna. |
| Arrastar um valor para o lado | Muda o valor. |
| **EXIT** ou **‹** | Volta. Um link novo sem nada escolhido é descartado. |

`NONE (REMOVE)`, a primeira das funções, também remove o link. A chave da ponta e os footswitches em `ALTERNATE` não
têm a coluna `WHEN`: eles só agem quando são pisados.

### As funções

| Função | O que faz |
|---|---|
| `TAP` | Tap tempo. |
| `TUNER` | Abre o afinador. |
| `LOOPER` | Abre o looper. |
| `DRUMS` | Inicia ou para a bateria eletrônica. |
| `RHYTHM -`, `RHYTHM +` | O padrão de bateria anterior ou o seguinte. |
| `EXP A/B` | Alterna o EXP 1 entre os grupos A e B dele. |
| `PRESET -`, `PRESET +` | O preset anterior ou o seguinte. Repete enquanto você segura. |
| `BANK -`, `BANK +` | A tela BANK no banco anterior ou no seguinte, ou esse banco na hora com `BANK SELECT` em `INSTANT` ([Tocando ao vivo](02-playing-live.md)). Repete enquanto você segura. |
| `BANKS` | Abre a tela BANK no banco que está tocando. |
| `PRESET A` a `PRESET D` | Carrega esse preset do banco atual. |
| `MODE` | O próximo modo dos footswitches: `PRESET`, `STOMP`, `SCENES`. |

### Links de saída MIDI

![Um link de saída MIDI](../images/07_midi_out.png)

Escolha `MIDI`, depois `SEND CC` ou `SEND PC`, para enviar uma mensagem a outros equipamentos. A pedaleira envia a
mensagem pelas duas saídas MIDI (o jack TRS e o USB). Os valores embaixo são o número, o `CHANNEL`, `WHEN` ou `CURVE`
e, para um CC, os dois valores dele (`OFF` e `ON`, ou `HEEL` e `TOE`).

- A partir de um footswitch, um CC alterna entre os seus dois valores como um bloco, e a luz do footswitch mostra
  isso. Um PC é enviado a cada pisada.
- A partir de um pedal ou de um CC MIDI, um CC acompanha a posição, do primeiro valor até o segundo.

Os dois valores do CC só mudam se você os arrastar para o lado.

## O que controla este knob (FROM WHERE)

![FROM WHERE do GAIN do drive, depois de criar um link com o footswitch B](../images/07_from_where.png)

O jeito mais rápido de criar um link para um knob. Na tela de edição de um bloco, segure o valor de um knob, ou
aperte **EXP** para usar o último knob que você girou. Veja [Editando um bloco](05-editing-blocks.md).

A tela mostra os footswitches e os pedais como a tela CONTROLS. Os cartões que já movem este knob ficam acesos, com
os seus valores (`20 » 100`). Os outros mostram `+` e quantos links já têm (`IN USE: 1`). Enquanto a tela está
aberta, a pedaleira espera por você:

- Pise num footswitch (segure-o para um link `HOLD`). O link começa no valor atual do knob e vai até a outra ponta da
  faixa dele. Os links de footswitch criados aqui funcionam no modo `STOMP`.
- Mova um pedal de expressão: ele percorre a faixa inteira, do calcanhar à ponta, em todos os modos.
- Envie um CC MIDI: ele percorre a faixa inteira, de 0 a 127.

Depois, `WHERE TO` abre no link novo para você ajustar os valores dele.

| Controle | O que faz |
|---|---|
| Pisar num footswitch, mover um pedal, enviar um CC | Cria um link dele com este knob. |
| **knob MENU**: girar | Destaca um cartão (`MIDI` por último). |
| **knob MENU**: apertar | Ao soltar: abre o link do cartão; um link novo, se o cartão não estiver aceso. Em `MIDI`: um lembrete para enviar um CC. |
| Tocar num cartão | O mesmo que apertar o **knob MENU**. |
| Segurar o **knob MENU** | Remove o link do cartão destacado com este knob. |
| Segurar um cartão | Remove todos os links dele com este knob. |
| **knob 1** | Outro knob do mesmo bloco. |
| **EFX**, ou toque em `VALUE PER SCENE` | Dá a este knob um valor próprio em cada cena, ou não (veja [Cenas](06-scenes.md)). |
| **EXIT**, **‹** ou **EXP** | Volta. |

Na tela de edição, um canto de cada knob diz o que o move: um footswitch, um pedal, um modulador ou `SCENE`.

## Modos dos footswitches: FREE e ALTERNATE

![Footswitch A em ALTERNATE](../images/07_alternate.png)

Cada footswitch tem um `MODE` em cada modo dos footswitches:

- `FREE` (o padrão): os links dele agem como foram configurados: `PRESS`, `HOLD` e `WHILE HELD`.
- `ALTERNATE`: o footswitch tem duas funções, `FUNCTION 1` e `FUNCTION 2`, cada uma com os seus próprios links.
  Segure-o por dois segundos para passar para a outra função; a tela mostra `A: FUNCTION 2`. Uma pisada mais curta é
  uma pisada normal, por mais que você segure. Só os links `PRESS` agem, então a tela marca os outros como
  `HOLD · OFF`. Mudar o modo mostra `ALTERNATE: ONLY PRESS LINKS ACT` quando isso faz diferença. Enquanto a outra
  função não tem links, o footswitch não passa para ela: segurá-lo vale como uma pisada normal.

A função em que um footswitch está continua a mesma quando você troca de preset.

### Como fazer um footswitch com duas funções

1. Na tela CONTROLS, aperte **EFX** até o título mostrar o modo que você quer, e abra o footswitch.
2. Selecione `MODE` e gire o **knob 1** até `ALTERNATE`.
3. Acrescente links em `+ NEW LINK · FUNCTION 1` e `+ NEW LINK · FUNCTION 2`.
4. Salve o preset.

### Quando um footswitch age

Um footswitch age no momento em que você pisa nele, a não ser que ele ainda possa virar outra coisa: uma pisada longa
(ele tem links `HOLD`), uma troca de função (`ALTERNATE`) ou um par. Nesse caso ele age quando você solta, ou um
instante depois da pisada quando só um par é possível. Com os links globais de fábrica, `A` a `D` no modo `PRESET`
agem quando você solta.

## Os pedais de expressão

![Os links do EXP 1A](../images/07_exp_links.png)

O pedal embutido é o **EXP 1**. Ele tem dois grupos de links, `EXP 1A` e `EXP 1B`. A chave da ponta (pise com força
na ponta) alterna entre eles; essa é a função de fábrica do `EXP 1 TOE`. A luz EXP mostra o grupo: verde para A,
vermelha para B. Um segundo pedal no **jack EXP 2** é o `EXP 2`. Os links dos pedais são os mesmos em todos os modos
dos footswitches.

Aperte **EXP** em quase qualquer tela para abrir os links do grupo atual do EXP 1.

![Um link de pedal em WHERE TO](../images/07_where_to_pedal.png)

O que um link de pedal pode fazer:

- Mover um knob do valor `HEEL` até o valor `TOE` dele. A `CURVE` decide como: `LINEAR`, `SLOW` (ajuste mais fino
  perto do calcanhar) ou `FAST` (ajuste mais fino perto da ponta). Um pedal pode mover quantos knobs você quiser.
- `ON WHEN MOVED`: o bloco liga assim que o pedal sai do calcanhar, e desliga depois de meio segundo de volta no
  calcanhar. É o clássico wah que liga sozinho.
- `WITH THE GROUP` (só EXP 1A e 1B): o bloco fica ligado enquanto o EXP 1 está nesse grupo, e desligado no outro.
- `SEND CC`: um CC MIDI que acompanha o pedal.

Mover um pedal não é uma edição: o preset não mostra alterações não salvas, e as cenas mantêm os seus valores.

### O jack EXP 2

Em GLOBAL › `EXP 2 / EXT. FS`, `EXP 2 JACK` define o que está conectado: `PEDAL`, `1 FOOTSWITCH` ou
`2 FOOTSWITCHES`. Como footswitches, `EXT. FS 1` e `EXT. FS 2` são controles como **A** a **D**: dê links a eles na tela de
controles (no grupo `FOOTSWITCHES`, ou aprenda pisando em um), com `PRESS`, `HOLD` e `WHILE HELD`. Os links deles
são os mesmos em todos os modos dos footswitches. Um sem links executa a função que o GLOBAL dá a ele, em todos os
presets, quando você solta. Veja [Configurações globais](12-global.md).

## Calibrando os pedais de expressão

![A calibração do EXP](../images/07_exp_cal.png)

Se um pedal não alcança a faixa inteira, ou se a chave da ponta muda sozinha, calibre-o. Abra GLOBAL, selecione o
cartão `EXP PEDALS` e aperte o **knob MENU** (ou toque ali na configuração `EXP 1` ou `EXP 2`).

O desenho se move junto com o pedal. A barra embaixo mostra o curso inteiro do pedal, a faixa calibrada, onde o pedal
está agora (branco) e onde a chave da ponta começa (vermelho). Os pedais não movem nada enquanto esta tela está
aberta.

| Controle | O que faz |
|---|---|
| **knob MENU**: apertar, ou toque no botão | `CALIBRATE`, depois `NEXT`, depois `SAVE`. |
| **knob MENU**: girar, ou toque em `EXP 1` / `EXP 2` | Escolhe o pedal (não durante as etapas). |
| **knobs 1, 2, 3** | Ajuste fino do calcanhar, da ponta e do ponto da chave da ponta, um passo de cada vez. |
| **EXIT** ou **GLOBAL** | Durante as etapas: cancela, nada muda. Fora isso: volta. |

### Como calibrar um pedal

1. Aperte o **knob MENU** (`CALIBRATE`).
2. Leve o pedal todo para trás, até o calcanhar, e aperte o **knob MENU** (`NEXT`).
3. Empurre o pedal até o fim, na ponta, sem acionar a chave da ponta, e aperte o **knob MENU**. No EXP 2 isso é
   `SAVE` e pronto.
4. Só no EXP 1: pise com força na ponta, até passar pela chave, solte e aperte o **knob MENU** (`SAVE`).

`Range too short: start again from the heel` quer dizer que o pedal quase não se moveu. Se você pular a chave da
ponta na etapa 4, o ponto antigo da chave continua valendo (`EXP 1 calibrated · switch not pressed`). A calibração é
guardada quando você sai da tela.

## Os knobs rápidos e o EXP 1

![A tela QUICK KNOBS AND EXP 1](../images/07_quick_knobs.png)

Os três knobs rápidos são os **knobs 1, 2, 3** na tela `PRESET`. Aqui você escolhe o que cada um ajusta, e em qual
grupo o EXP 1 começa quando o preset carrega. Abra esta tela com `KNOBS` na tela CONTROLS, ou segure o dedo num knob
rápido na tela `PRESET`. As alterações são salvas com o preset.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Seleciona uma linha. |
| **knob 1** | Em `KNOB 1` a `KNOB 3`: o que ele ajusta: um bloco, `PRESET BPM`, `PRESET VOLUME`, ou `-` para nada. Em `EXP 1 STARTS ON`: `A` ou `B`. |
| **knob 2** | O knob do bloco. |
| **knob MENU**: apertar | A próxima opção, como o **knob 1**. |
| Tocar numa linha | Seleciona a linha. Toque de novo: a próxima opção. |
| Arrastar uma linha para o lado | O mesmo que girar o **knob 1**. |
| **EXIT**, **‹** ou **CTRL** | Volta. |

## MIDI

Um CC MIDI é um controle como um footswitch, o mesmo em todos os modos dos footswitches. Dê links a um CC na tela
CONTROLS (`MIDI`, depois aprenda o CC em `KEY`), ou envie o CC enquanto `FROM WHERE` estiver aberta. Os CCs 0, 68 e
69 não podem ter links.

O que o valor de um CC faz com os links dele:

- Knobs e CCs de saída MIDI acompanham o valor: 0 é o valor `AT 0`, 127 é o valor `AT 127`.
- Blocos ligam de 64 para cima e desligam abaixo disso (`TURN BLOCK OFF`: ao contrário).
- Funções, cenas e program changes são executados quando o valor é 64 ou mais.

Um CC com links faz o que os links dele dizem, no lugar da sua função fixa, abaixo.

### Mensagens MIDI fixas

A pedaleira escuta nos canais definidos em GLOBAL › `MIDI` (veja [Configurações globais](12-global.md)). Um program
change 0–119 carrega os presets `01A` a `30D`; depois de CC 0 = 1, ele carrega `31A` a `60D`.

| CC | O que faz |
|---|---|
| 7 | Volume do preset (0–100). |
| 11 | Posição do EXP 1 (0–100). |
| 13 | Grupo do EXP 1: A abaixo de 64, B a partir de 64. |
| 16, 18, 20 | Knob rápido 1, 2, 3 para uma posição (0–100 % da faixa dele). |
| 17, 19, 21 | Knob rápido 1, 2, 3 um passo para baixo (abaixo de 64) ou para cima. |
| 22, 23 | Próximo banco / banco anterior, na hora (seja qual for o `BANK SELECT`). Com a tela BANK aberta: o banco que ela mostra. |
| 24, 25 | Próximo preset / preset anterior. |
| 26, 27, 28 | A tela BANK: abre (64 para cima) ou volta para a tela inicial. Com ela aberta, 26 e 27 mostram o próximo banco e o anterior. |
| 29 | Modo `PRESET` (abaixo de 64) ou modo `STOMP`. |
| 30 | Cena 1–4 (valores 0–3). |
| 31 | Modo dos footswitches: 0 `PRESET`, 1 `STOMP`, 2 `SCENES`, 3–127 o próximo. |
| 43–54 | O bloco na posição 1–12 da cadeia: desliga (abaixo de 64) ou liga. |
| 58, 59, 92 | Afinador, looper, bateria eletrônica: abre (64 para cima) ou volta para a tela inicial. |
| 60–67 | Looper: 60 gravar / overdub, 61 gravação automática, 62 parar (abaixo de 64) / tocar, 63 desfazer / refazer, 64 apagar, 65 / 66 nível de gravação / de reprodução, 67 `POST` (abaixo de 64) / `PRE`. |
| 68, 69 | Andamento: o CC 69 é o BPM. Depois de CC 68 = 1, o CC 69 soma 128 (até CC 68 = 0). |
| 70 | Tap tempo. |
| 71–74 | O que os footswitches A–D fazem no modo `STOMP`. |
| 75, 76, 77 | Reverso, meia velocidade e sincronização do looper: desliga (abaixo de 64) ou liga. |
| 93 | Bateria eletrônica: para (abaixo de 64) ou toca. |
| 94 | Padrão de bateria (0–99; 100–119 para os seus próprios ritmos 1–20). |
| 95 | Volume da bateria. |

## Controles globais

![A tela GLOBAL CONTROLS](../images/07_global_controls.png)

Os links globais pertencem à pedaleira, não a um preset. Eles guardam tudo o que não tem nada a ver com os blocos de
um preset: funções, cenas e saída MIDI. De fábrica, eles fazem as tarefas de sempre:

- Modo `PRESET`: **A** a **D** carregam os presets A a D do banco; **BANK −** e **BANK +** trocam de banco.
- Modo `SCENES`: **A** a **D** chamam as cenas 1 a 4; **BANK −** e **BANK +** trocam de banco, como nos
  outros modos.
- Em todos os modos: `A + B` abre o afinador, `C + D` o looper, `BANK − & +` troca o modo dos footswitches.
- A chave da ponta alterna o EXP 1 entre A e B.

Um preset toca os links globais de um controle, a não ser que tenha links próprios ali (para o mesmo tipo de pisada).
Assim, um preset com um link `BANK +` próprio toca só esse; todos os outros presets mantêm o `BANK +` global.

Abra-os em GLOBAL › `CONTROLS` › `LINKS`. A tela é a tela CONTROLS com o título `GLOBAL CONTROLS`, sem `KNOBS` e sem
os moduladores; `WHERE TO` não oferece blocos nem `Modulator`. Remover um link global remove esse link de todos os
modos dos footswitches em que ele está (`REMOVED IN EVERY MODE`). Os links globais são guardados quando você sai
dessas telas.

### Como mudar um link global só para um preset

1. Abra os links do controle na tela CONTROLS do preset. Os links globais dele aparecem como linhas `GLOBAL · PRESS`
   (ou `GLOBAL · HOLD`).
2. Selecione a linha e aperte o **knob MENU**. Os links são copiados para o preset (`COPIED TO THE PRESET`) e
   `WHERE TO` abre.
3. Escolha o novo destino. Acrescentar um link com `+ NEW LINK` também copia antes os links `PRESS` globais, então o
   link novo se junta a eles.
4. Salve o preset. Os outros presets mantêm os links globais. Para trazê-los de volta a este preset, remova os links
   próprios dele nesse controle.

Para desligar um link global em um só preset, sem um novo destino, selecione a linha `GLOBAL ·` dele e segure o
**knob MENU** em vez de apertar: a linha passa a mostrar `NOTHING (NO GLOBALS)`. Salve o preset.
