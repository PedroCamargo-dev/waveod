# 3. Salvar e dar nome aos presets

Toda alteração que você faz num preset (um bloco ligado ou desligado, um knob girado, um efeito novo) já toca na
hora, mas só fica guardada até você carregar outro preset. Este capítulo mostra como salvá-la, onde e com qual nome.

## Alterações não salvas

![Um preset com alterações não salvas: o botão de salvar em âmbar, com um ponto](../images/03_edited.png)

Assim que você muda alguma coisa, a pedaleira marca o preset como alterado:

- O botão de salvar, na ponta direita da barra superior, fica âmbar, com um ponto
  ([A barra superior](01-getting-around.md#a-barra-superior)).
- Na lista de presets e na seleção de banco, um `*` aparece depois do nome do preset que está tocando
  ([A lista de presets](02-playing-live.md#a-lista-de-presets),
  [A seleção de banco](02-playing-live.md#a-seleção-de-banco)).
- Na tela de salvar, a linha abaixo do título diz que o preset `has changes`.

Conta como alteração um bloco ligado ou desligado, também por um footswitch no modo Stomp; e também um knob girado, um
bloco adicionado, movido ou removido, o andamento ou o volume, uma cena editada, uma ação deste preset, o nome. Chamar
uma cena, ou mexer num pedal de expressão, não conta.

Carregar outro preset descarta as alterações, sem perguntar. Salve antes se quiser ficar com elas.

## A tela de salvar

![A tela de salvar, na posição do próprio preset](../images/03_save.png)

Aperte **SAVE**, ou toque no botão de salvar na barra superior (nas telas iniciais, na cadeia e no afinador). No
afinador o **SAVE** não faz nada: toque no botão. No looper nenhum dos dois funciona: saia dele antes. A tela de
salvar abre na posição de onde o preset veio. De cima para baixo:

- O título, `Save`, e abaixo dele o preset que está sendo salvo: o número e o nome dele, `has changes` quando ele tem
  alterações, e `A to D pick the letter`.
- O cartão da posição, com o anel branco: a posição onde o preset vai ser salvo (o número dela em âmbar), o nome do
  preset que está lá agora e o que salvar faz com ele. As setas à direita do cartão passam de uma posição para outra.
  - `Same preset: keeps your changes`: a posição do próprio preset. Ele é salvo por cima de si mesmo.
  - `Saving here replaces Love of God` (em âmbar): um preset que você salvou lá antes é perdido.
  - `Saving here replaces a factory preset` (em âmbar): o preset de fábrica que está lá é perdido.
  - `(empty)` e `Free place: nothing is replaced`: ainda não há nada lá.
- `Name`: o nome com que o preset é salvo. Toque nele para mudá-lo ([abaixo](#o-teclado-de-nomes)).
- `Bank`: o banco da posição; `Knob 2` diz qual knob muda o banco.
- Três botões: `Cancel`; `Swap`, que vira `Swap the two` quando há um preset na posição e fica apagado na posição do
  próprio preset; `Save`, que vira `Replace` quando salvar substitui um preset.

Salvar por cima de outro preset não faz pergunta nenhuma: a linha âmbar e `Replace` são o único aviso.

Enquanto esta tela está aberta, os botões e os footswitches só funcionam para ela.

| Controle | O que faz |
|---|---|
| **knob MENU** ou **knob 1**: girar | A posição: um preset para a frente ou para trás. |
| **knob 2** | A posição: um banco para a frente ou para trás. |
| **A**–**D** | Essa letra no banco da posição. |
| **BANK −**, **BANK +** | A posição: um banco para trás ou para a frente. |
| Tocar em uma seta do cartão da posição | Uma posição para trás ou para a frente (segurar a seta também move uma posição). |
| Deslizar o cartão da posição para a esquerda ou para a direita | A próxima posição ou a anterior. |
| Deslizar o cartão da posição para cima ou para baixo | O próximo banco ou o anterior. |
| **knob MENU**: apertar, **SAVE** ou tocar em `Save` (`Replace`) | Salvar. |
| **CTRL** ou tocar em `Name` | O teclado de nomes ([abaixo](#o-teclado-de-nomes)). |
| **EFX** ou tocar em `Swap` (`Swap the two`) | Trocar os dois presets de lugar ([abaixo](#como-trocar-dois-presets-de-lugar)). |
| **EXIT**, **‹** ou tocar em `Cancel` | Sair sem salvar. |
| Segurar **EXIT** | A tela inicial, sem salvar. |
| Pedais de expressão | Funcionar normalmente. |
| **DRUM**, **GLOBAL**, **EXP**, **knob 3**, os footswitches externos | Nada. |

Quando o preset é salvo, o botão mostra `Saving...` por um instante, aparece uma mensagem como `Preset saved to 01A`,
e você volta para a tela de onde veio. O ponto do botão de salvar some.

Da próxima vez que você ligar a pedaleira, ela começa no preset que estava tocando quando você a desligou, salvo ou
não: a pedaleira guarda um preset depois que ele toca por 3 segundos, seja como for que você o escolheu. Mudanças não
salvas não ficam; o preset começa como foi salvo pela última vez.

Se a pedaleira não conseguir gravar o preset, uma mensagem avisa e a tela de salvar continua aberta. A mensagem indica
`About` para ver os detalhes (Settings › `About` › `Diagnostics`, veja [`About`](12-global.md#about)): saia da tela
de salvar antes, porque o **GLOBAL** não faz nada nela.

### Como salvar suas alterações

1. Aperte **SAVE**.
2. Aperte **SAVE** de novo (ou aperte o **knob MENU**, ou toque em `Save`).

### Como salvar em outra posição

![Salvando em outra posição: aqui a 01B, um preset de fábrica que salvar substitui](../images/03_save_other.png)

1. Aperte **SAVE**.
2. Gire o **knob MENU** (ou o **knob 2** para o banco, ou pise em **BANK −** / **BANK +** e depois em **A**–**D**)
   até o cartão da posição mostrar a posição que você quer. Uma posição livre mostra `(empty)` e
   `Free place: nothing is replaced`.
3. Aperte **SAVE** (ou toque em `Save` ou `Replace`).

Agora a pedaleira toca o preset a partir da nova posição dele. A posição de onde ele veio fica com a versão que você
salvou lá antes; por isso este também é o jeito de fazer uma cópia de um preset e mudar a cópia.

### Como trocar dois presets de lugar

Trocar de lugar move um preset sem perder o que está na nova posição.

1. Carregue o primeiro preset e aperte **SAVE**.
2. Escolha a posição do segundo preset.
3. Aperte **EFX** (ou toque em `Swap the two`). O seu preset, com as alterações dele, vai para a nova posição, e o
   preset que estava lá passa para a posição de onde o seu veio. Uma mensagem como `Swapped: 01A · 01B` confirma a
   troca, e a pedaleira toca o seu preset a partir da nova posição dele.

Se a posição mostrada é a do próprio preset, `Swap` fica apagado: a pedaleira diz `Pick another place to swap` e nada
muda. Trocar com uma posição livre leva o seu preset para lá e deixa livre a posição antiga dele, mostrada como
`(empty)`.

## Apagar um preset

![Apagando um preset: a pergunta sobre a lista de presets](../images/03_delete.png)

Apagar um preset deixa a posição dele livre, mostrada como `(empty)`. Os outros presets continuam onde estão. Você
apaga pela lista de presets ([A lista de presets](02-playing-live.md#a-lista-de-presets)).

### Como apagar um preset

1. Abra a lista de presets (toque no preset na barra superior).
2. Segure o preset até a barra embaixo dele se encher, ou leve o anel branco até ele e aperte **CTRL**.
3. A pergunta cobre a lista: o número do preset (em vermelho), o nome dele e o que vai junto. Isso é
   `Its place becomes empty`, ou `Its unsaved changes go too` (em âmbar) para o preset que está tocando quando ele tem
   alterações não salvas.
4. Aperte o **knob MENU** ou toque em `Delete`. O botão mostra `Deleting...` por um instante, e uma mensagem como
   `01B deleted` confirma. **EXIT**, **CTRL** ou `Cancel` mantêm o preset.

Enquanto a pergunta está aberta, os footswitches não carregam nada e a linha abaixo do título deixa de dizer
`A to D load from the selected bank`. Numa posição livre nada é perguntado: a pedaleira diz `01B is empty already`.

Apagar o preset que está tocando deixa a pedaleira tocando um preset vazio nessa posição (`(empty)` na barra
superior) até você carregar outro. A pedaleira não tem desfazer. O waveod Studio também apaga (`Delete`, na lista de
presets dele): ele faz a mesma pergunta e oferece `Undo` logo depois. O `Undo` devolve o preset como estava salvo,
sem as mudanças não salvas, e, se era o preset que tocava, a pedaleira volta a tocá-lo.

Um preset que veio com a pedaleira (um preset de fábrica, ou um salvo com o firmware original) é apagado só do waveod.
O firmware original guarda a própria cópia e a encontra de novo se você voltar para ele.

Se a pedaleira não conseguir gravar a mudança, uma mensagem avisa, indicando `About` para ver os detalhes, como ao
salvar.

## O teclado de nomes

![O teclado de nomes: um nome novo digitado](../images/03_name.png)

O teclado de nomes abre quando você toca em `Name` na tela de salvar (ou aperta **CTRL** nela). O título diz o que
você está nomeando (`Name`: o preset), e a linha abaixo dele, o número do preset. O nome aparece num campo no alto,
com quantas letras ele tem e quantas cabem (`6 of 17`); a linha âmbar no fim do nome fica cinza quando o nome chega
ao limite. O anel branco começa em `Done` e vai para cada tecla em que você toca.

| Controle | O que faz |
|---|---|
| Tocar em uma tecla | Digitar a tecla. |
| Tocar em `abc` (`ABC`) | Digitar letras minúsculas (maiúsculas) daí em diante. |
| Tocar em `Space` | Digitar um espaço (não como primeira letra). |
| Tocar em `Delete` | Apagar a última letra. |
| Segurar `Delete` | Apagar o nome inteiro. |
| Tocar em `Done`, ou **SAVE** | Ficar com o nome e voltar. |
| **EXIT** ou **‹** | Voltar sem mudar o nome. |
| Segurar **EXIT** | Voltar sem mudar o nome: para a tela de salvar no nome de um preset, para a tela inicial nos outros. |
| **knob MENU**: girar | Mover o anel branco de tecla em tecla. |
| **knob 1** | Mover o anel branco uma linha para cima ou para baixo. |
| **knob MENU**: apertar | Digitar a tecla em que está o anel (em `Done`: ficar com o nome). |
| **EFX**, **CTRL**, **DRUM**, **GLOBAL**, **EXP**, **knobs 2, 3**, footswitches | Nada. |

Os espaços no fim de um nome são descartados.

`Done` não salva o preset. O nome novo vale na hora, como qualquer outra alteração: ele aparece na barra superior e
nos footswitches, e o preset fica marcado como alterado. Ele só fica guardado quando você salva o preset; `Cancel` na
tela de salvar o deixa como uma alteração não salva, e carregar outro preset faz você perdê-lo.

### Outros nomes

O mesmo teclado dá nome a outras coisas também. Ele funciona do mesmo jeito; mudam o título, a linha abaixo dele e o
tamanho:

| Título | O que nomeia | Letras | Veja |
|---|---|---|---|
| `Name` | O preset, a partir da tela de salvar | 17 | Este capítulo |
| `Scene 2 name` | Uma cena (`Rename` no menu de cenas) | 10 | [Como dar nome a uma cena](06-scenes.md#como-dar-nome-a-uma-cena) |
| `Footswitch name` | O nome que o cartão de um footswitch mostra (`Name on the card`) | 8 | [Nome e cor](07-controls.md#nome-e-cor) |
| `New favorite`, `Rename favorite` | Um favorito: um bloco guardado com os ajustes dele (a estrela na tela de um bloco, ou `Favorites` na lista de modelos) | 16 | [Favoritos](04-chain.md#favoritos), [Como salvar um bloco como favorito](05-editing-blocks.md#como-salvar-um-bloco-como-favorito) |
| `Type TURBO` | Não é um nome: confirma um clock mais rápido do processador | 5 | [O processador mais rápido](12-global.md#o-processador-mais-rápido) |

O nome de uma cena, e o nome de um footswitch neste preset, ficam guardados com o preset quando você o salva. O nome
de um footswitch para todos os presets (a linha abaixo do título diz `Every preset`) e o nome de um favorito não
precisam da tela de salvar. Um favorito é guardado assim que você toca em `Done` (`Favorite saved: Lead`); um nome que
outro favorito já tem transforma o contador em `Name taken · Done replaces it`: toque em `Done` de novo para
substituir aquele favorito, ou mude o nome.

### Como dar nome a um preset

1. Aperte **SAVE** e toque em `Name` (ou aperte **CTRL**).
2. Segure `Delete` para apagar o nome antigo, e digite o novo.
3. Toque em `Done`. Você volta para a tela de salvar, e `Name` mostra o nome novo.
4. Aperte **SAVE**. O nome só fica guardado quando o preset é salvo.
