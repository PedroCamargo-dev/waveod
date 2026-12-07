# 4. A cadeia

A cadeia é a sequência de efeitos por onde a sua guitarra passa em um preset. Este capítulo mostra como lê-la, como
adicionar, mover e remover blocos, como escolher o efeito de um bloco, como dividir o sinal em dois caminhos e
como dar a uma fileira uma entrada e uma saída próprias.

## A tela CHAIN

![A tela CHAIN do preset 01A](../images/04_chain.png)

Abra-a com o cartão `CHAIN` na tela MENU, ou apertando o **knob MENU** na tela inicial.

A cadeia tem 12 posições em duas fileiras. O sinal entra em `IN`, percorre a fileira de cima da esquerda para a
direita, continua na fileira de baixo e sai em `OUT`. Cada bloco mostra o ícone e o nome curto do seu tipo de efeito
(`DRV` para um drive, `AMP` para um amp e assim por diante): colorido quando está ligado, cinza quando está
desligado. Uma posição vazia mostra `+`.

O bloco selecionado aparece preenchido. A barra abaixo da cadeia é dele:

- `ON` / `OFF` liga ou desliga o bloco.
- O tipo e o efeito dele (por exemplo `DYN Gate 1 ›`): toque para escolher outro efeito.
- A posição dele na cadeia, por exemplo `SERIES · 1`.
- `EDIT` abre todos os ajustes dele (veja [Editando um bloco](05-editing-blocks.md)).

A fileira de baixo mostra três ajustes do bloco, que seguem os **knobs 1, 2, 3**. Quando o bloco tem mais, ‹ e ›
mostram os outros, e um número de página como `1/2` aparece abaixo de ›.

Enquanto você edita uma cena, o botão `ON` / `OFF` também mostra essa cena (por exemplo `C2`): ligar ou desligar o
bloco muda isso só nessa cena. Um ajuste marcado com `SCENE` no canto tem um valor próprio em cada cena. Veja
[Cenas](06-scenes.md).

| Controle | O que faz |
|---|---|
| Tocar em um bloco | Seleciona o bloco. Toque de novo para editá-lo. |
| Tocar em uma posição vazia (`+`) | Escolhe um efeito para ela (SELECT EFFECT, abaixo). |
| Segurar um bloco, ou arrastá-lo | Pega o bloco para movê-lo (veja [Como mover um bloco](#como-mover-um-bloco)). |
| Tocar em `ON` / `OFF` | Liga ou desliga o bloco selecionado. |
| Tocar no nome do efeito | Escolhe outro efeito para o bloco selecionado. |
| Tocar em `EDIT` | Edita o bloco selecionado. |
| Tocar em `IN`, `OUT` ou em um ◆ | Mostra o roteamento (veja [Dois caminhos](#dois-caminhos-paralelo-e-dual-lr) e [Fileiras com entrada e saída próprias](#fileiras-com-entrada-e-saída-próprias)). |
| Tocar em `BPM` `VOL` na barra superior | Mostra o andamento e o volume do preset (veja [Andamento e volume](#andamento-e-volume)). Toque de novo para voltar ao bloco. |
| Arrastar um valor | Muda o valor: para cima ou para a direita, aumenta. |
| Tocar em ‹ ou › | Os três ajustes anteriores ou seguintes. |
| **knob MENU**: girar | Move a seleção ao longo do sinal, fileira por fileira: a entrada da fileira, cada posição em sequência com os ◆ de divisão e de junção onde eles estiverem, depois a saída dela. |
| **knob MENU**: apertar | Em um bloco: edita o bloco (quando você solta). Em uma posição vazia: escolhe o efeito dela. Em `IN` ou em um ◆: o próximo modo de roteamento. Em outra ponta de uma fileira: a próxima origem ou o próximo destino dela. Em andamento e volume: marca o andamento. |
| Segurar o **knob MENU** em um bloco | Remove o bloco (`Block removed`). |
| **knobs 1, 2, 3** | Mudam os três valores da fileira de baixo. |
| **EFX** | Liga ou desliga o bloco selecionado. |
| **CTRL** | Escolhe o efeito da posição selecionada: troca o efeito do bloco ou preenche uma posição vazia. |
| **EXIT** | Volta. |

Quando uma posição vazia está selecionada, a barra mostra, por exemplo,
`EMPTY SLOT · SERIES · 12 · MENU = CHOOSE THE EFFECT`.

### Como adicionar um bloco

1. Toque em uma posição vazia (`+`) onde você quer o bloco. Ou gire o **knob MENU** até ela e aperte.
2. A tela SELECT EFFECT abre. Toque em uma categoria e depois em um efeito. Você ouve o efeito na hora.
3. Aperte **EXIT** para voltar à cadeia. O novo bloco fica.

### Como mover um bloco

![Arrastando o drive para entre os dois blocos de dinâmica](../images/04_insert.png)

Segure um bloco por um instante, ou simplesmente comece a arrastá-lo. Ele sobe acima do seu dedo, e a barra abaixo
da cadeia diz o que vai acontecer quando você soltar:

| Onde você solta | O que acontece | A barra diz |
|---|---|---|
| Em uma posição vazia | O bloco vai para lá. | `DROP AT SERIES · 12` |
| Em outro bloco | Os dois trocam de lugar. | `SWAP PLACES WITH AC-BOOST` |
| No espaço entre duas posições | O bloco entra no meio; os blocos depois dele andam uma posição. A cadeia mostra o resultado enquanto o seu dedo está ali. | `SERIES · 2: BETWEEN GATE 1 AND AC-BOOST` |
| Na barra abaixo da cadeia | O bloco é apagado. | `DROP TO DELETE BLUES OD` |
| Em qualquer outro lugar | Nada muda. | `DRAG HERE TO DELETE · OUTSIDE CANCELS` |

Com dois caminhos (veja abaixo), um bloco solto em um espaço entra no caminho desse espaço; os blocos que andam para
abrir lugar ficam no próprio caminho. Se esse caminho não tem mais nenhuma posição vazia, aparece uma linha vermelha
no espaço e a barra diz `NO EMPTY SLOT IN THIS LANE · DROP ON A BLOCK TO SWAP`.

### Como remover um bloco

1. Segure o bloco e arraste-o para baixo, até a barra abaixo da cadeia. A barra fica vermelha: `DROP TO DELETE` e o
   nome do efeito.
2. Solte. Aparece `Block removed` e a posição fica vazia de novo.

Ou selecione o bloco com o **knob MENU** e segure o knob apertado até aparecer `Block removed`.

## Dois caminhos: paralelo e dual L/R

![Uma cadeia em paralelo com a divisão selecionada](../images/04_parallel.png)

Toque em `IN`, `OUT` ou em um ◆ para ver o roteamento. A barra mostra três modos (e `ROW 3`, veja
[A terceira fileira](#a-terceira-fileira)):

- `SERIES`: uma linha só, como acima.
- `PARALLEL`: o sinal se divide em dois no primeiro ◆ (a divisão) e volta a se juntar no segundo ◆ (a junção). O
  caminho A é a fileira de cima entre os dois ◆. O caminho B é a fileira de baixo inteira. Os blocos antes da
  divisão (`PRE`) e depois da junção (`POST`) são ouvidos nos dois.
- `DUAL L/R`: o sinal se divide no ◆ e nunca mais se junta. O caminho A (o resto da fileira de cima) vai para a
  saída esquerda, a fileira de baixo para a direita.

![Dual L/R](../images/04_dual.png)

A posição de um bloco passa então a dizer a parte da cadeia em que ele está: `PRE · 1`, `PATH A · 2`, `PATH B · 6`,
`POST · 1`, ou em `DUAL L/R` `OUT L · 1` e `OUT R · 3`. Para levar um bloco para o outro caminho, arraste-o para um
espaço desse caminho ou para uma posição vazia nele.

| Controle | O que faz |
|---|---|
| Tocar em `SERIES`, `PARALLEL` ou `DUAL L/R` | Escolhe o modo. |
| **knob MENU**: apertar (em `IN` ou em um ◆) | O próximo modo. |
| Tocar em um ◆ | Seleciona a divisão ou a junção: os três valores dela aparecem na fileira de baixo. |
| Arrastar um ◆ para o lado | Move a divisão ou a junção para outro espaço. A barra diz, por exemplo, `SPLIT BEFORE SLOT 3`. |
| Arrastar o ◆ da junção até `OUT` | Muda para `DUAL L/R` (a barra diz `DROP TO SPLIT THE L / R OUTPUTS`). |
| **knobs 1, 2, 3** | Com a divisão selecionada: `BALANCE A/B`, `LEVEL A`, `LEVEL B`. Com a junção selecionada: `MIX A/B`, `PAN A`, `PAN B`. |

O que os valores fazem:

- `BALANCE A/B`: quanto da guitarra vai para cada caminho. Em 50, os dois recebem tudo; em 0, só o caminho A; em
  100, só o caminho B.
- `LEVEL A`, `LEVEL B`: o nível enviado para cada caminho.
- `MIX A/B`: em 0 você ouve só o caminho A, em 100 só o caminho B, em 50 os dois.
- `PAN A`, `PAN B`: onde cada caminho fica entre a esquerda e a direita. 50 é o centro.

## Fileiras com entrada e saída próprias

*Experimental.*

![Quatro cabos: a fileira 1 termina no envio do FX LOOP, a fileira 2 começa no retorno](../images/04_lanes.png)

Cada fileira da cadeia pode começar e terminar em um lugar próprio. As marcas nas duas pontas de uma fileira mostram
onde: um rótulo (`IN`, `RTN`, `AUX`, `OUT`, `SND`) é um conector do pedal, um anel pequeno é uma ligação com outra
fileira (ela continua a de cima, começa em uma divisão ou termina em uma junção).

Toque em uma marca para selecioná-la. A barra diz qual é (`Input · row 2`, `Output · row 1`) e a fileira de baixo
mostra os valores dela:

- `SOURCE` (a ponta esquerda): de onde a fileira tira o sinal. `IN` é a entrada da guitarra, `RTN` o conector de
  retorno do FX LOOP, `AUX` o conector AUX IN. A fileira 2 também pode seguir o modo: `ROW 1` (continua a fileira 1,
  em `SERIES`) ou `SPLIT`.
- `DESTINATION` (a ponta direita): `OUT` são as saídas L / R, `SND` o conector de envio do FX LOOP. A fileira 2 em
  `PARALLEL` também pode terminar em `MERGE`.
- `LEVEL`: o nível da fileira nessa ponta.
- `PAN` (só em `OUT`): onde a fileira fica entre a esquerda e a direita. 50 é o centro.

Para que isso serve, por exemplo:

- **Um amplificador entre duas metades da cadeia (quatro cabos).** Selecione a ponta esquerda da fileira 2 e ponha
  `SOURCE` em `RTN`. A fileira 1 passa a ter uma ponta própria: selecione-a e ponha `DESTINATION` em `SND`. A
  guitarra passa pela fileira 1 até o conector de envio, e o que volta pelo conector de retorno passa pela fileira 2
  até as saídas.
- **Um segundo instrumento ou uma base com efeitos próprios.** Dê a uma fileira o `SOURCE` `AUX`. Enquanto uma
  fileira toca o AUX IN, esse conector deixa de ser misturado direto nas saídas, e quem define o volume dele é o
  `LEVEL` da própria fileira: o `AUX IN LEVEL` do GLOBAL vale só para o caminho direto, então a fileira toca o
  conector mesmo com ele em 0.
- **Uma saída separada**, para um segundo amplificador ou um gravador: dê a uma fileira o `DESTINATION` `SND`. O
  MASTER muda só as saídas L / R, não o envio.

A posição de um bloco passa a dizer a fileira dele: `ROW 2 · 3`. Tocar em `SERIES`, `PARALLEL` ou `DUAL L/R` liga
de novo as fileiras 1 e 2 como o modo manda; nenhum modo fica aceso enquanto elas têm pontas próprias.

### A terceira fileira

![A terceira fileira ao lado das outras duas](../images/04_row3.png)

Toque em `ROW 3` na barra do roteamento para ter uma terceira fileira de seis posições. Ela começa como um caminho
ao lado de todo o resto: uma cópia do sinal tirada no começo da fileira 1 e misturada de volta no fim da cadeia (em
`DUAL L/R`, nas duas saídas). Os dois ◆ dela funcionam como os de `PARALLEL`:

| Controle | O que faz |
|---|---|
| Tocar em `ROW 3` | Adiciona a terceira fileira. Toque de novo para tirá-la; antes ela precisa estar vazia (`Row 3 still has blocks`). |
| Arrastar um dos ◆ dela | Muda de onde a fileira é tirada, ou onde ela é misturada de volta: para os lados ao longo de uma fileira, para cima ou para baixo entre a fileira 1 e a fileira 2. |
| Tocar em um dos ◆ dela | Seleciona. Divisão: `BALANCE A/B`, `LEVEL A`, `LEVEL B`. Junção: `MIX A/B`, `PAN A`, `PAN B`. A é a fileira em que ela está pendurada, B é a fileira 3. Na página seguinte, `POSITION` e `ROW` também movem o ◆. |
| Tocar em uma das pontas dela | Dá a ela um `SOURCE` (`SPLIT`, `IN`, `RTN`, `AUX`) ou um `DESTINATION` (`MERGE`, `OUT`, `SND`), como nas outras fileiras. |

O pedal diz `Not possible here` quando um lugar mandaria o sinal da fileira de volta para ela mesma.

Um waveod mais antigo, e o firmware original, não conhecem fileiras com pontas próprias: neles um preset assim toca
só como o modo dele.

## Andamento e volume
![Andamento e volume](../images/04_tempo.png)

Toque em `BPM` `VOL` na barra superior (em qualquer uma das telas principais) para ajustar o andamento e o volume do
preset. O botão fica aceso enquanto eles estão à mostra. Toque de novo para voltar ao bloco selecionado.

| Controle | O que faz |
|---|---|
| **knob 1** | `BPM`: o andamento do preset. |
| **knob 2** | `VOLUME`: o volume do preset. |
| Tocar em `TAP TEMPO`, ou apertar o **knob MENU** | Marca o andamento: toque no ritmo, pelo menos duas vezes. |
| Arrastar um valor | Muda o valor. |
| Tocar em `BPM` `VOL` na barra superior | Volta ao bloco selecionado. |

No waveod Studio, os campos `BPM` e `VOL` à direita da barra do preset também mudam esses valores: arraste para
cima ou para baixo (Shift para passos menores), use a roda do mouse, as setas do teclado, ou clique duas vezes para
digitar um valor. Com o tempo global ligado, `BPM` aparece marcado `GLOBAL` e apagado: os efeitos seguem o tempo
global, e o valor é o do próprio preset, guardado para quando o tempo global estiver desligado (como no pedal).

## SELECT EFFECT

![SELECT EFFECT, aberta em uma posição vazia](../images/04_select_effect.png)

Esta tela escolhe o efeito de um bloco, ou de uma posição vazia. O título diz qual é a posição, por exemplo
`SELECT EFFECT · SERIES · 12`. Ela tem três colunas: as categorias (`Dynamics`, `Drive`, `Amp`...), os tipos da
categoria escolhida e os efeitos deles.

Tocar em um efeito carrega o efeito direto na cadeia, então você o ouve na hora e pode experimentar um atrás do
outro. Os três valores embaixo passam a ser dele. Antes de qualquer efeito ser carregado, a parte de baixo diz, por
exemplo, `TAP A MODEL TO ADD IT TO SERIES · 12`. Escolher outro efeito substitui o efeito do bloco e os ajustes
dele. **EXIT** mantém o último que você carregou.

Uma ★ no fim da linha de um efeito quer dizer que ele tem um favorito padrão: escolher o efeito começa pelos ajustes
desse favorito (veja abaixo). Na categoria `Clone`, as capturas NAM mostram a taxa (`44.1k` ou `48k`) no fim da
linha (veja [NAM](../../nam.md)).

| Controle | O que faz |
|---|---|
| Tocar em uma categoria | Mostra os tipos e os efeitos dela. |
| Tocar em um tipo | Pula para os efeitos desse tipo. |
| Tocar em um efeito | Carrega o efeito no bloco. |
| Arrastar uma coluna para cima ou para baixo | Rola a coluna. |
| Arrastar um valor (embaixo) | Muda o valor. |
| Tocar em ‹ ou › (embaixo) | Os três ajustes anteriores ou seguintes. |
| **knob MENU**: girar | Percorre os efeitos da categoria, sem carregá-los. |
| **knob MENU**: apertar | Carrega o efeito sob o cursor. |
| **knobs 1, 2, 3** | Com um efeito carregado: os três valores dele. Em uma posição vazia: **knob 1** = categoria, **knob 2** = tipo, **knob 3** = efeito (aperte o **knob MENU** para carregá-lo). |
| **EXIT** ou **‹** | Volta. O efeito que você carregou fica. |

## FAVORITES

![FAVORITES, com as ações de um favorito](../images/04_favorites.png)

Um favorito é um bloco salvo com todos os ajustes sob um nome escolhido por você, pronto para usar em qualquer
preset. A pedaleira guarda até 128.

★ `FAVORITES` é o primeiro item da coluna de categorias na SELECT EFFECT (role a coluna para cima se não o vir).
A lista começa pelos favoritos do mesmo tipo do bloco. Cada linha mostra o nome do favorito e, à direita, o efeito
dele, ou `MISSING` se esse efeito não estiver na pedaleira. Você também pode salvar um bloco como favorito na tela
EDIT dele, com ★ (veja [Editando um bloco](05-editing-blocks.md)).

| Controle | O que faz |
|---|---|
| Tocar em ★ `FAVORITES` | Mostra os favoritos. |
| Tocar em `+ SAVE THIS BLOCK` | Salva o bloco como um novo favorito: digite um nome e aperte **SAVE** ou toque em `OK`. Só aparece quando o bloco já tem um efeito. |
| Tocar em um favorito | Carrega o favorito no bloco, com todos os ajustes. |
| Segurar um favorito | Mostra as ações dele embaixo: `RENAME`, `UPDATE`, `DEFAULT`, `DELETE`. |
| Tocar em `RENAME` | Dá outro nome ao favorito. |
| Tocar em `UPDATE` | Guarda neste favorito o bloco como ele está agora. |
| Tocar em `DEFAULT` | Torna o favorito o padrão do efeito dele: escolher esse efeito em qualquer lugar começa por este favorito. Toque de novo para desfazer. Cada efeito tem no máximo um padrão. |
| Tocar em `DELETE` | Ele vira `DELETE?`. Toque de novo para apagar o favorito. |
| **knob MENU**: girar | Percorre a lista. Com as ações à mostra: escolhe uma ação. |
| **knob MENU**: apertar | Carrega o favorito, ou executa a ação escolhida. |
| Segurar o **knob MENU** | Mostra as ações do favorito sob o cursor. |
| **EXIT** | Fecha as ações. Sem as ações: volta. |
| **knobs 1, 2, 3** | Com um efeito carregado: os três valores dele. Em uma posição vazia: **knob 1** = categoria, **knob 2** = o tipo de efeito seguinte ou anterior da lista, **knob 3** = a lista. |

## Efeitos ausentes

Um efeito que você adiciona à pedaleira pelo computador pode ser removido depois. Um preset que o usava mantém o
bloco, mas o nome dele mostra `MISSING`. O bloco deixa o som passar sem mudança, então o resto do preset funciona
como antes.

Você pode deixá-lo, removê-lo (arraste-o para a barra abaixo da cadeia) ou dar outro efeito a ele: toque no nome, ou
aperte **CTRL**, e escolha um. Se o efeito voltar para a pedaleira, o bloco volta a funcionar.
