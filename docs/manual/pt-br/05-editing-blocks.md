# 5. Editando um bloco

Cada bloco da cadeia tem uma tela própria, com todos os knobs dele. Este capítulo mostra essa tela, o analisador de
espectro que você pode abrir nela e a tela do microfone dos blocos de gabinete e de IR. O que os knobs de cada efeito
fazem não está neste capítulo.

## A tela de um bloco

![A tela do amplificador do preset 01A](../images/05_edit.png)

Para abri-la:

- na cadeia, toque de novo no bloco selecionado, toque em `Edit` ou aperte o **knob MENU**
  ([A tela da cadeia](04-chain.md#a-tela-da-cadeia));
- na tela inicial do modo Presets ou do modo Cenas, toque em um bloco na linha de blocos
  ([A tela inicial do modo Presets](02-playing-live.md#a-tela-inicial-do-modo-presets),
  [A tela inicial do modo Cenas](02-playing-live.md#a-tela-inicial-do-modo-cenas));
- na tela inicial do modo Stomp, segure o cartão de um footswitch que liga e desliga um bloco
  ([A tela inicial do modo Stomp](02-playing-live.md#a-tela-inicial-do-modo-stomp)).

A barra superior mostra **‹**, o nome do efeito e, abaixo dele, a categoria e a posição do bloco na cadeia
(`Amp · place 5 of 11`). Na ponta direita fica o botão da cena, como na cadeia
([A barra superior](01-getting-around.md#a-barra-superior)).

De cima para baixo:

- **Os blocos**: todos os blocos da cadeia, cada um num pequeno retângulo com a categoria, na ordem da cadeia. O que
  você está editando tem um anel na cor dele; um bloco desligado fica cinza.
- **Uma fileira de pílulas**:
  - `On` / `Off`: na cor do bloco enquanto ele está ligado. Enquanto você edita uma cena, a pílula mostra também
    essa cena (por exemplo `C2`): ligar ou desligar o bloco passa a valer só nessa cena
    ([Onde as cenas são editadas](06-scenes.md#onde-as-cenas-são-editadas)).
  - O nome do efeito com **›**: toque nele para trocar o efeito.
  - O botão de linha, por exemplo `1/3 ›`: qual linha de knobs os cartões dos knobs mostram, e quantas linhas há.
    Ele não aparece quando o bloco tem três knobs ou menos.
  - ★: salvar o bloco como favorito ([abaixo](#como-salvar-um-bloco-como-favorito)).
  - `Mic`: só nos blocos de gabinete e de IR, a tela do microfone ([abaixo](#a-tela-do-microfone)).
  - `Spectrum`: o analisador de espectro ([abaixo](#o-analisador-de-espectro)).
- **A próxima linha**: os knobs que vêm depois da linha ativa, em cartões pequenos. A linha de texto acima deles diz o
  que apertar o **knob MENU** faz: `Next row · push MENU`, ou `Microphone · push MENU` nas linhas do microfone de um
  bloco de gabinete ou de IR. Ela não aparece quando o bloco tem uma linha só.
- **Os cartões dos knobs**: a linha ativa, três knobs. Os **knobs 1, 2, 3** giram esses knobs
  ([Os cartões dos knobs](01-getting-around.md#os-cartões-dos-knobs)). Gire um knob rápido para dar passos maiores.

Um footswitch ou uma mensagem MIDI que carrega outro preset fecha a tela do bloco (e as telas abertas a partir dela):
você volta para a tela de onde a abriu.

### O que move um knob

![O knob de posição do wah, movido pelo lado B do pedal de expressão 1](../images/05_edit_source.png)

Uma palavra em âmbar no canto superior direito de um cartão diz o que mais move aquele knob:

- o footswitch, o pedal ou o control change MIDI que o move: `A`, `EXP 1A` (pedal de expressão 1, lado A), `EXP 1B`,
  `EXP 2`, `MIDI CC 80`...;
- um modulador: `MOD 1` a `MOD 4`
  ([Fazendo um modulador mover um knob](08-modulators.md#fazendo-um-modulador-mover-um-knob));
- `Scene`: o knob tem um valor próprio em cada cena ([Knobs nas cenas](06-scenes.md#knobs-nas-cenas)).

Um `+` depois do nome quer dizer que há mais de um.

Para escolher o que move um knob, segure o cartão dele, ou aperte **EXP** depois de girar o knob. A tela
`Move a pedal or step on a switch` abre para esse knob: pise em um footswitch, mova um pedal ou mande um control
change MIDI para atribuir o knob a ele, ou ligue `Different in each scene`.
[Atribuindo um footswitch a um knob](07-controls.md#atribuindo-um-footswitch-a-um-knob) explica essa tela.

### Controles

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | Escolher a linha ativa. Depois da última linha vem a primeira de novo. |
| **knob MENU**: apertar | A próxima linha (depois da última, a primeira). Nas linhas do microfone de um bloco de gabinete ou de IR: a tela do microfone. |
| **knobs 1, 2, 3** | Mudar os três knobs da linha ativa. |
| **EFX** | Ligar ou desligar o bloco. |
| **CTRL** | Trocar o efeito: a lista de modelos (`Replace the effect`, veja [A lista de modelos](04-chain.md#a-lista-de-modelos)). |
| **EXP** | O que move um knob da linha ativa: o que está na mesma posição (1, 2 ou 3) que o knob que você girou, arrastou ou segurou por último; o knob 1 se você ainda não mexeu em nenhum. |
| **EXIT** ou **‹** | Voltar para a tela de onde você veio. |
| Tocar em um bloco | Editar esse bloco no lugar deste. |
| Segurar um bloco | Ligar ou desligar o bloco: uma barra cresce ao longo da parte de baixo dele, e o bloco liga ou desliga quando ela se completa (meio segundo). |
| Tocar em `On` / `Off` | Ligar ou desligar o bloco. |
| Tocar no nome do efeito | Trocar o efeito (como **CTRL**). |
| Tocar no botão de linha | A próxima linha (depois da última, a primeira). |
| Tocar em ★ | Salvar o bloco como favorito. |
| Tocar em `Mic` | A tela do microfone. |
| Tocar em `Spectrum` | Mostrar ou esconder o analisador de espectro. |
| Tocar em um cartão da próxima linha | Fazer dessa linha a linha ativa. |
| Arrastar um cartão para o lado | Mudar o knob do cartão: para a direita aumenta. Um cartão da próxima linha faz da linha dele a linha ativa. |
| Deslizar os cartões para cima ou para baixo | Para cima: a próxima linha. Para baixo: a anterior. Para na primeira e na última. |
| Segurar um cartão | O que move esse knob ([acima](#o-que-move-um-knob)). |
| Outros botões, footswitches | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). |

### Como salvar um bloco como favorito

Um favorito guarda o efeito com todos os knobs dele, para você usar de novo em qualquer preset.

1. Ajuste o bloco do jeito que você gosta.
2. Toque em ★. O teclado de nomes abre, com o título `New favorite` e o nome do efeito já escrito (no máximo 16
   letras; o teclado é explicado em [O teclado de nomes](03-saving.md#o-teclado-de-nomes)).
3. Digite um nome e toque em `Done`, ou aperte **SAVE**. A mensagem `Favorite saved: Brit 50JP` (com o nome que você
   deu) diz que deu certo, e a tela do bloco volta. **EXIT** volta sem salvar.

Se outro favorito já tem esse nome, o teclado diz `Name taken · Done replaces it`: toque em `Done` de novo para
substituir esse favorito, ou mude o nome. A pedaleira guarda 128 favoritos; passando disso, ela diz
`128 favorites already: delete one first`.

Os seus favoritos são a primeira categoria da lista de modelos, `Favorites`, onde você também pode renomeá-los,
atualizá-los e apagá-los ([Favoritos](04-chain.md#favoritos)).

## O analisador de espectro

![O analisador de espectro num gabinete, com o corte de graves e o de agudos aumentados](../images/05_spectrum.png)

Toque em `Spectrum` para ver o que o bloco faz com o seu som enquanto você toca e gira os knobs dele. A pílula fica
âmbar, as pílulas sobem, e o analisador toma o lugar dos blocos e da próxima linha; os cartões dos knobs continuam.

O gráfico vai das notas graves, à esquerda, até as agudas, à direita (`100 Hz`, `1 kHz`, `10 kHz` embaixo dele), e
do som mais fraco, embaixo, até o mais forte, em cima (linhas em `-20`, `-40` e `-60` dB). Ele mostra duas curvas:

- `Before`, uma linha cinza: o som que entra no bloco;
- `After`, preenchida na cor do bloco: o som que sai dele.

As curvas sobem na hora e descem devagar; sem som, elas afundam até a parte de baixo. Num bloco desligado as duas são
iguais, porque o som passa por ele sem mudança.

![O preset inteiro, com o cursor](../images/05_spectrum_preset.png)

O analisador continua aberto em todos os blocos que você editar, até você tocar em `Spectrum` de novo. Enquanto ele
está aberto, os blocos não aparecem: para editar outro bloco, volte para a cadeia.

| Controle | O que faz |
|---|---|
| Tocar em `Spectrum` | Esconder o analisador. |
| Tocar em `Before` `After` | Mostrar o preset inteiro no lugar do bloco: `Input` (a sua guitarra, antes do primeiro bloco) e `Output` (o fim da cadeia). Toque em `Input` `Output` para voltar. |
| Tocar no gráfico | Um cursor, uma linha pontilhada, com a frequência dele e os níveis das duas curvas no canto superior direito (436 Hz, -41 / -57 dB na imagem). Toque perto do cursor para removê-lo, em outro lugar para movê-lo. |
| Segurar o gráfico | Congelar o gráfico (`Paused`). Segure de novo para ele voltar a andar. Outro bloco, ou a outra visualização, também o faz voltar a andar. |
| Outros controles | Como na tela do bloco. |

O EQ geral pode mostrar a mesma análise por trás da curva dele: lá, **CTRL** liga a análise
([O EQ geral](12-global.md#o-eq-geral)). Como o analisador funciona: [Analisador de espectro](../../spectrum.md).

## A tela do microfone

![Um gabinete na primeira linha do microfone](../images/05_edit_cab.png)

Os blocos de gabinete e de IR põem um microfone virtual na frente do alto-falante. Eles têm `Mic` entre as pílulas, e
linhas de knobs do microfone depois de `Volume`, `Low Cut` e `High Cut`:

- `Mic Position`, `Mic Distance`, `Mic Angle` e `Mic Type`: o microfone A;
- `Mic B`: um segundo microfone, o B: `Off`, `Same Cab` (no mesmo gabinete), ou em outro gabinete ou IR;
- `A/B Mix`: o equilíbrio entre os dois microfones;
- `Mic B Position`, `Mic B Distance`, `Mic B Angle`, `Mic B Type`, e `Mic B Delay` e `Mic B Phase`, que ajustam como
  o som do B se alinha com o do A.

Na tela do microfone, você posiciona um microfone à mão. Abra-a com `Mic`, ou aperte o **knob MENU** numa das linhas
do microfone (a linha de texto acima da próxima linha diz `Microphone · push MENU`). Ela abre no microfone B quando a
linha ativa tem a posição, o tipo, o delay ou a fase do B; senão, no microfone A.

![A tela do microfone](../images/05_mic.png)

A barra superior diz o nome do microfone, `Microphone A` ou `Microphone B`, com o gabinete abaixo dele, e o botão da
cena. Abaixo dela:

- `Front`: o alto-falante visto de frente, com os microfones sobre ele como discos com letras. O que você está
  posicionando fica âmbar, o outro fica cinza. Só a distância até o centro muda o som, não o ponto em volta do cone
  onde o microfone fica.
- `Side`: o alto-falante e a grade dele vistos de lado, com o microfone desenhado conforme o tipo: a distância até a
  grade, a altura (a posição) e a inclinação (o ângulo).
- `A` | `B`: o microfone que você está posicionando. Enquanto o microfone B está desligado, o botão mostra `B · off`.
- `Microphone`: o tipo do microfone, `Original` (o microfone com que o gabinete foi capturado) ou um de outros cinco,
  e uma curva de como o som muda em relação ao gabinete capturado (reta: nenhuma mudança). Esse cartão tem o anel
  branco: o **knob MENU** muda o tipo.
- `Put it back`.
- Os cartões dos knobs: `Position` (`Center`, `Cap`, `Cone`, `Edge`, e um número de -100 a +100), `Distance`
  (`Touching`, `Close`, `Mid`, `Far`, e um número), `Angle` (0° a 45°).

Em `Cap 0`, `Close 0` e `0°`, com o tipo `Original`, você ouve o gabinete como ele foi capturado.

| Controle | O que faz |
|---|---|
| **knobs 1, 2, 3** | `Position`, `Distance` e `Angle` do microfone que você está posicionando. |
| **knob MENU**: girar | O tipo de microfone. Para no primeiro e no último. |
| **knob MENU**: apertar | O outro microfone. |
| **EFX** | Pôr o microfone de volta onde o gabinete foi capturado; o tipo não muda. |
| **EXIT** ou **‹** | Voltar para a tela do bloco. |
| Tocar em `A` ou `B` | Posicionar esse microfone. |
| Arrastar o microfone em `Front` | `Position`: do centro do alto-falante até a borda dele. O microfone segue o dedo em volta do cone. |
| Arrastar o microfone em `Side` | Para o lado: `Distance`. Para cima ou para baixo, a altura em relação à linha do centro do alto-falante: `Position`. |
| Arrastar a ponta de trás do microfone em `Side` | `Angle`. |
| Tocar no microfone cinza | Posicionar esse microfone no lugar do outro. |
| Tocar no tipo | O próximo tipo (depois do último, `Original` de novo). |
| Segurar o microfone, ou tocar em `Put it back` | Como **EFX**. |
| **CTRL**, arrastar um cartão de knob | Nada. |
| Outros botões, footswitches | Como em todas as telas ([O que os botões fazem em cada tela](01-getting-around.md#o-que-os-botões-fazem-em-cada-tela)). |

Um microfone só se move quando o dedo pousa nele: um toque que não acerta um botão não move nada.

### Como adicionar um segundo microfone

1. Na tela do gabinete, gire o **knob MENU** até a linha com `Mic B`, e gire o knob abaixo dele até `Same Cab`
   (ou até outro gabinete ou IR).
2. Toque em `Mic`, depois em `B` na tela do microfone: ela mostra `Microphone B`. Posicione o microfone.
3. De volta à tela do bloco, ajuste `A/B Mix`.

Ajuste o microfone B enquanto ele está ligado: com `Mic B` em `Off`, os knobs dele voltam aos valores iniciais quando
o preset é carregado de novo.

Com Settings › `Presets` › `Cab / IR engine` em `Original`, os blocos de gabinete e de IR não têm microfones: nem
`Mic`, nem linhas do microfone ([`Presets`](12-global.md#presets)). Como os microfones funcionam:
[Motor Cab / IR e o microfone virtual](../../cab.md).
