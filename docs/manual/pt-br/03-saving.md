# 3. Salvar e dar nome aos presets

Toda alteração que você faz num preset (um bloco ligado ou desligado, um knob girado, um efeito novo) soa na hora,
mas só fica guardada até você carregar outro preset. Este capítulo mostra como salvá-la, onde e com qual nome.

## Alterações não salvas

![Um preset com alterações não salvas](../images/03_edited.png)

Assim que você muda alguma coisa, a pedaleira marca o preset como alterado:

- `EDITED` aparece ao lado das marcas do banco na tela PRESET.
- O ícone de salvar, à direita da barra superior, acende em âmbar.
- Um `*` aparece depois do nome do preset na lista PRESETS, e depois do número dele nos títulos das outras telas
  (`SAVE · 01A* ...`).

Carregar outro preset descarta as alterações, sem perguntar. Salve antes se quiser guardá-las. Chamar uma cena não é
uma alteração: não precisa ser salvo.

## A tela SAVE

![A tela SAVE](../images/03_save.png)

Aperte **SAVE**, ou toque no ícone de salvar na barra superior (no afinador, que usa o **SAVE** para ele mesmo, toque
no ícone). A tela SAVE abre na posição de onde o preset veio. O número grande é onde ele vai ser salvo; ao lado dele
aparecem o nome do preset que está lá agora, o que salvar vai fazer com ele e o nome com que o preset vai ser salvo
(`Save as: ...`). O que salvar faz é um destes:

- `Same preset: saves the changes`: o preset é salvo por cima dele mesmo.
- `User preset: will be replaced` ou `Factory preset: will be replaced`: o preset que está lá é perdido.
- `Free slot`: ainda não há nada lá.

Enquanto esta tela está aberta, os botões e os footswitches funcionam só para ela.

| Controle | O que faz |
|---|---|
| **knob MENU** ou **knob 1**: girar | Escolhe a posição: um preset para a frente ou para trás. |
| **knob 2** | Escolhe a posição um banco para a frente ou para trás. |
| **A**–**D** | Escolhe essa letra no mesmo banco. |
| **BANK −**, **BANK +** | Escolhe a posição um banco para trás ou para a frente. |
| Tocar em `<` ou `>` | Escolhe a posição: um preset para trás ou para a frente. |
| Deslizar para a esquerda ou para a direita | A próxima posição ou a anterior. |
| Deslizar para cima ou para baixo | O próximo banco ou o anterior. |
| **knob MENU**: apertar, **SAVE** ou `SAVE` | Salva. |
| **CTRL** ou `NAME` | Dá nome ao preset (o teclado de nomes, abaixo). |
| **EFX** ou `SWAP` | Troca os dois presets de lugar (veja abaixo). |
| **EXIT**, **‹** ou `CANCEL` | Sai sem salvar. |

Quando o preset é salvo, o botão mostra `SAVING...`, aparece uma mensagem como `Preset saved to 01A` e você volta
para a tela de onde veio. As marcas de alteração somem. Na próxima vez que você ligar a pedaleira, ela começa no
último preset que você salvou.

### Como salvar suas alterações

1. Aperte **SAVE**.
2. Aperte **SAVE** de novo (ou aperte o **knob MENU**).

### Como salvar em outra posição

![Salvando em outra posição](../images/03_save_other.png)

1. Aperte **SAVE**.
2. Gire o **knob MENU** (ou pise em **BANK −**/**BANK +** e **A**–**D**) até o número grande mostrar a posição que
   você quer. Uma posição livre mostra `(empty)` e `Free slot`.
3. Aperte **SAVE**.

A pedaleira passa a tocar o preset a partir da nova posição. A posição de onde ele veio mantém a versão que você
salvou lá antes, então este também é o jeito de fazer uma cópia de um preset e alterar a cópia.

### Como trocar dois presets de lugar

Trocar de lugar move um preset sem perder o que está na nova posição.

1. Carregue o primeiro preset e aperte **SAVE**.
2. Escolha a posição do segundo preset.
3. Aperte **EFX** (ou toque em `SWAP`). O seu preset, com as alterações, vai para a nova posição, e o preset que
   estava lá vai para a posição de onde o seu veio. Uma mensagem como `Swapped: 01A · 60D` confirma a troca.

Se a posição mostrada for a do próprio preset, a pedaleira diz `Pick another slot to swap` e nada muda.

## O teclado de nomes

![O teclado de nomes](../images/03_name.png)

O teclado de nomes abre pelo `NAME` da tela SAVE. O nome aparece grande no alto, com quantas letras ele tem e
quantas cabem (`15 / 17`). O título diz o que você está nomeando.

| Controle | O que faz |
|---|---|
| Tocar numa tecla | Digita a tecla. |
| `abc` / `ABC` | Alterna entre letras minúsculas e maiúsculas. |
| `SPACE` | Digita um espaço (não como primeira letra). |
| `DELETE` | Apaga a última letra. |
| Segurar `DELETE` | Apaga o nome inteiro. |
| `OK` ou **SAVE** | Fica com o nome e volta. |
| **EXIT** ou **‹** | Volta sem mudar o nome. |
| **knob MENU**: girar | Move a moldura branca de tecla em tecla. |
| **knob 1** | Move a moldura uma linha para cima ou para baixo. |
| **knob MENU**: apertar | Digita a tecla da moldura. |

Os footswitches não fazem nada enquanto você digita.

O mesmo teclado dá nome a outras coisas também. Ele funciona sempre do mesmo jeito; só mudam o título e o tamanho:

| Título | Aberto por | Letras |
|---|---|---|
| `NAME · 01A* ...` | `NAME` na tela SAVE: o nome do preset | 17 |
| `SCENE 2 NAME · 01A* ...` | `RENAME` no menu da cena ([Cenas](06-scenes.md)) | 10 |
| `FOOTSWITCH NAME · 01A* ...` | `CARD NAME` na tela de um footswitch em CONTROLS: o nome que o cartão dele mostra ([Controles](07-controls.md)) | 8 |
| `NEW FAVORITE`, `RENAME FAVORITE` | Salvar um bloco como favorito (a estrela na tela de edição, ou os favoritos na lista de efeitos), ou renomear um favorito ([Editando um bloco](05-editing-blocks.md)) | 16 |

Quando você dá a um favorito um nome que outro favorito já tem, o contador vira `EXISTS · OK REPLACES`: toque em
`OK` de novo para substituir aquele favorito, ou mude o nome.

### Como dar nome a um preset

1. Aperte **SAVE** e depois toque em `NAME` (ou aperte **CTRL**).
2. Segure `DELETE` para apagar o nome antigo e digite o novo.
3. Toque em `OK`. Você volta para a tela SAVE, e `Save as:` mostra o novo nome.
4. Aperte **SAVE**. O nome só fica guardado quando o preset é salvo.
