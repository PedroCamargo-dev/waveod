# 6. Cenas

Uma cena é uma versão do mesmo preset: os mesmos efeitos na mesma cadeia, com outros blocos ligados e alguns knobs em
outros valores. Cada preset tem quatro cenas. Chamar uma muda o som na hora, sem nenhum corte, então você pode ir de
uma base limpa para um solo com delay no meio da música.

## O que uma cena guarda

- **Quais blocos estão ligados.** Cada cena tem o seu próprio liga/desliga para cada bloco.
- **Os valores dos seus knobs de cena.** Um knob que você transforma em knob de cena pode ter um valor diferente em
  cada cena. Um preset pode ter até 32 deles.

Todo o resto é compartilhado pelas quatro cenas: quais efeitos estão na cadeia e onde, todos os outros knobs, o
andamento e o volume do preset. Um bloco que você acrescenta à cadeia começa ligado em todas as cenas. Se você trocar
um bloco por outro efeito, os knobs dele deixam de ser knobs de cena.

Até você mudá-las, as quatro cenas são iguais ao preset. Chamar uma cena não é uma alteração: o preset não precisa
ser salvo por isso. Quando você salva, a pedaleira também guarda qual cena estava tocando, e o preset começa nessa
cena da próxima vez que você o carregar.

## Tocando cenas

O jeito mais fácil é o modo `SCENES`: **A** a **D** chamam as cenas 1 a 4, e a tela SCENES mostra as cenas. Veja
[Tocando ao vivo](02-playing-live.md#a-tela-scenes). Nos outros modos você ainda pode ligar um footswitch a uma cena,
ou à cena seguinte ou anterior ([Controles](07-controls.md)).

Quando você chama uma cena de qualquer tela que não seja a tela SCENES, o nome dela aparece por um instante embaixo.

## Onde as cenas são editadas

Você cria as cenas onde as ouve: na tela CHAIN e na tela de edição de um bloco. O **botão de cena** na barra superior
(`C1` a `C4`) mostra qual cena está tocando. Ele está sempre nas telas CHAIN e de edição, e nas telas PRESET e STOMP
enquanto você está trabalhando nas cenas.

O botão de cena é a chave de como as suas alterações são guardadas:

- **Cinza:** você não está trabalhando nas cenas. Ligar ou desligar um bloco muda ele nas quatro cenas, e os knobs
  são só knobs.
- **Âmbar:** você está trabalhando nas cenas. Ligar ou desligar um bloco muda ele só na cena que está tocando, e
  (como a pedaleira vem de fábrica) os knobs que você gira viram knobs de cena (veja
  [Knobs de cena](#knobs-de-cena-auto-e-manual)). O botão `ON` / `OFF` do bloco na tela CHAIN também mostra a cena
  (`ON C2`).

O botão fica âmbar quando você está no modo `SCENES`, quando o preset já tem cenas próprias (elas são diferentes, ou
têm nomes ou knobs de cena), ou quando você escolhe uma
cena no menu de cenas (abaixo). Escolher uma no menu vale até você carregar outro preset.

## O menu de cenas

![O menu de cenas](../images/06_scene_menu.png)

Toque no botão de cena para abrir o menu de cenas. Ele mostra as quatro cenas, cada uma com o seu número, o seu nome e
uma marca para cada bloco da cadeia (na cor do bloco quando ele está ligado naquela cena). Abaixo delas ficam três
ações e, no fim, uma linha que diz o que vai acontecer com as suas alterações.

Antes de você escolher uma cena, o título é `SCENES` e a linha diz
`CHOOSE A SCENE TO EDIT: BLOCKS AND KNOBS STAY IN IT`.

![O menu de cenas editando a cena 2](../images/06_scene_menu_editing.png)

Depois que você escolhe uma, o título diz qual cena você está editando (`SCENES · EDITING SCENE 2`) e essa cena fica
com moldura âmbar.

| Controle | O que faz |
|---|---|
| Tocar em uma cena | Chama a cena e fecha o menu. A partir daí, as suas alterações vão para ela. |
| `COPY TO...` | Copia a cena que está tocando para outra (veja abaixo). |
| `RENAME` | Dá nome à cena que está tocando (o teclado de nomes, veja [Salvar e dar nome aos presets](03-saving.md#o-teclado-de-nomes)). Até 10 letras; um nome vazio volta a ser `SCENE 2`. |
| `REVERT` | Deixa a cena que está tocando como ela está no preset salvo. |
| **knob MENU**: girar | Move a moldura branca. |
| **knob MENU**: apertar | Escolhe a cena ou a ação da moldura. |
| **EXIT**, ou tocar fora | Fecha o menu. |
| Deslizar o botão de cena para a esquerda ou para a direita (menu fechado) | Chama a cena seguinte ou a anterior, e edita essa cena. |
| Footswitches | Continuam funcionando como sempre (no modo `SCENES` eles chamam cenas). |

`COPY TO...`, `RENAME` e `REVERT` sempre agem na cena que está tocando, não na que está com a moldura branca.

### Como montar as cenas de um preset

1. No modo `PRESET`, abra a tela CHAIN (aperte o **knob MENU**). Monte o som que todas as cenas compartilham enquanto
   o botão de cena está cinza: o que você muda agora vai para as quatro cenas.
2. Toque no botão de cena e toque na cena `2`. Mude só o que é diferente nesta cena: por exemplo, ligue o delay e
   aumente o mix dele.
3. Faça o mesmo nas outras cenas de que você precisa. A cena 1 fica com o som compartilhado, a menos que você mude
   ela também.
4. Para dar nome a uma cena, chame a cena, toque no botão de cena, toque em `RENAME`, digite o nome e toque em `OK`.
5. Aperte **SAVE** duas vezes para salvar o preset com as suas cenas ([Salvar e dar nome aos presets](03-saving.md)).

No modo `SCENES` você também pode segurar uma cena na tela SCENES: essa cena toca e a tela CHAIN abre nela.

### Como copiar uma cena

![Escolhendo para onde copiar a cena 2](../images/06_copy.png)

Copiar é um começo rápido para uma cena que é quase igual a outra.

1. Chame a cena que você quer copiar (toque nela no menu de cenas).
2. Toque no botão de cena e depois em `COPY TO...`. O título passa a ser `COPY SCENE 2 TO...`.
3. Toque na cena para onde quer copiar. Os blocos e os knobs de cena dela ficam iguais aos da cena que você copiou, e
   uma mensagem diz `SCENE 2 COPIED TO SCENE 3`. O nome dela continua o mesmo.

Para parar sem copiar, toque em `CANCEL`, toque na cena que você está copiando ou aperte **EXIT**.

### Como desfazer as suas alterações em uma cena

1. Chame a cena.
2. Toque no botão de cena e depois em `REVERT`. A cena volta a ser como está no preset salvo, inclusive o nome, e
   uma mensagem diz `SCENE 2 AS SAVED`. As outras cenas mantêm as suas alterações.

Os blocos que você acrescentou desde o último salvamento ficam como estão. Um preset que nunca foi salvo mostra
`PRESET NOT SAVED`.

## Knobs de cena: AUTO e MANUAL

![A cena 2 na tela CHAIN, com um knob de cena](../images/06_chain.png)

Um knob de cena tem o seu próprio valor em cada cena. As telas CHAIN e de edição marcam esse knob com `SCENE` no canto
do seu valor.

Como os knobs viram knobs de cena depende de `KNOBS IN SCENE`, no cartão `PRESETS` das configurações globais
([Configurações globais](12-global.md)):

- `AUTO` (como a pedaleira vem de fábrica): enquanto o botão de cena está âmbar, qualquer knob que você gira vira
  knob de cena. A cena que está tocando recebe o novo valor, e as outras cenas mantêm o valor que o knob tinha antes.
  A linha no menu de cenas diz `BLOCKS AND KNOBS YOU MOVE STAY IN THE ACTIVE SCENE`.
- `MANUAL`: só os blocos seguem as cenas sozinhos. Um knob só é knob de cena quando você o transforma em um (abaixo).
  A linha no menu de cenas diz `BLOCKS STAY IN THE ACTIVE SCENE · KNOBS IN SCENE: MANUAL`.

Para transformar um knob de cena de volta em knob normal, ou (em `MANUAL`) para transformar um knob em knob de cena:

1. Na tela de edição do bloco, segure o valor do knob. A tela `FROM WHERE` abre para ele
   ([Controles](07-controls.md)).
2. Toque em `VALUE PER SCENE: NO` para transformá-lo em knob de cena, ou em `VALUE PER SCENE: YES` para ele voltar a
   ser um knob normal (ou aperte **EFX**). Um knob que deixa de ser knob de cena fica com o valor que tem agora, em
   todas as cenas.
3. Aperte **EXIT**.

Cuidado: enquanto a tela `FROM WHERE` está aberta, o próximo footswitch em que você pisar, ou o próximo pedal que você
mexer, fica ligado a esse knob.

Um knob movido pelo pedal de expressão, por um footswitch, por um modulador ou por MIDI nunca vira knob de cena, e
nem os knobs definidos ao escolher um favorito. Quando um preset já tem 32 knobs de cena, aparece a mensagem
`Limit of 32 scene parameters` e os novos knobs continuam sendo knobs normais.
