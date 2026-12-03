# 11. Bateria eletrônica

A bateria eletrônica toca um ritmo de bateria para você estudar ou fazer uma jam: 100 ritmos embutidos em oito
estilos, e até 20 ritmos seus. Ela pode ter o seu próprio andamento ou seguir o andamento dos seus efeitos.

## A bateria eletrônica

![A bateria eletrônica, tocando](../images/11_drums.png)

Aperte **DRUM** para abri-la (ou toque em `DRUMS` na tela MENU). À esquerda, duas listas: o `STYLE` (`Rock`,
`Blues`, `Funk`, `Jazz`, `Pop`, `Electronic`, `World`, `Metronome` e `MY RHYTHMS`) e os `RHYTHM`s desse estilo.
O escolhido tem uma marca à esquerda, verde enquanto toca. À direita, o botão de iniciar / parar, com `PLAYING` ou
`STOPPED` embaixo, e quatro pontos que acendem com as batidas do compasso.

Embaixo: `RHYTHM` (o número do ritmo, de 1 a 100), `TEMPO` e `VOLUME`. `TEMPO` passa a mostrar `TEMPO · SYNC`
enquanto a bateria segue o andamento dos efeitos.

A bateria continua tocando quando você sai da tela, e sai pelas duas saídas. A pedaleira guarda o ritmo, o andamento,
o volume e o sync quando você sai da tela.

| Controle | O que faz |
|---|---|
| **knob MENU**: girar | O próximo ritmo ou o anterior (no fim de um estilo, passa para o próximo estilo). |
| **knob MENU**: apertar, **DRUM**, **EFX** | Inicia ou para a bateria. |
| **knob 1** | O estilo. |
| **knob 2** | O andamento, de 40 a 300 BPM. Com `TEMPO · SYNC`, muda o andamento dos efeitos em vez disso (abaixo). |
| **knob 3** | O volume, de 0 a 100. |
| **CTRL** | Segue ou deixa de seguir o andamento dos efeitos (`TEMPO · SYNC`). |
| **EXIT** ou **‹** | Volta. A bateria continua tocando. |
| Tocar num estilo ou num ritmo | Escolhe o estilo ou o ritmo. |
| Arrastar uma lista para cima ou para baixo | Rola a lista. |
| Tocar no botão redondo | Inicia ou para a bateria. |
| Tocar em `TEMPO` | Segue ou deixa de seguir o andamento dos efeitos. |
| Arrastar `RHYTHM`, `TEMPO` ou `VOLUME` para os lados | Muda o valor. |
| Outros botões, footswitches | Como em todas as telas (veja [Primeiros passos](01-getting-around.md)). |

### Seguindo o andamento dos efeitos

Com `TEMPO · SYNC` ligado, a bateria toca no mesmo andamento dos seus delays e de outros efeitos com andamento: o
`BPM` do preset, ou o andamento global quando ele está ligado (veja [Configurações globais](12-global.md)), e qualquer
tap tempo ou MIDI clock. Troque de preset e a bateria segue o novo andamento. O **knob 2** passa então a mudar o
andamento do preset (ou o andamento global, quando ele está ligado), para tudo ficar junto.

Com `TEMPO · SYNC` desligado, a bateria mantém o seu próprio andamento, ajustado com o **knob 2**.

O looper pode fechar os loops na batida da bateria: veja [Looper](10-looper.md).

### Meus ritmos

![MY RHYTHMS, ainda sem nada importado](../images/11_drums_my_rhythms.png)

`MY RHYTHMS`, o último estilo, tem 20 posições para os seus próprios ritmos. Você cria esses ritmos a partir de
arquivos MIDI de bateria com o app waveod Studio no computador, que os carrega na pedaleira. Cada posição mostra o
seu número e o nome do ritmo, ou `empty`.

- Escolha um dos seus ritmos e ele toca no lugar do ritmo embutido. A caixa `RHYTHM` passa então a mostrar
  `MY RHYTHM` com a posição (`M3`).
- Se o arquivo MIDI tinha um andamento, a bateria usa esse andamento (a não ser que siga o andamento dos efeitos).
- Um ritmo marcado com `ONCE` toca uma vez e para, em vez de repetir.
- Girar o **knob MENU** pula as posições vazias. Tocar numa posição vazia mostra
  `Empty slot · import a MIDI file with waveod Studio`.
- Sem nenhum ritmo importado ainda, escolher o estilo mostra `No rhythms imported · use waveod Studio`, e o ritmo
  embutido continua tocando.

### A bateria pelos footswitches

Três funções de footswitch funcionam em qualquer tela (veja [Controles](07-controls.md) para ligá-las a um
footswitch):

- `DRUMS`: inicia ou para a bateria (`DRUMS ON` / `DRUMS STOPPED`).
- `RHYTHM +` e `RHYTHM -`: o próximo ritmo ou o anterior; o nome dele aparece na parte de baixo da tela. Em
  `MY RHYTHMS`, elas passam pelos seus próprios ritmos.

### Como tocar junto com a bateria

1. Aperte **DRUM**.
2. Gire o **knob 1** para escolher um estilo, e o **knob MENU** para escolher um ritmo.
3. Aperte o **knob MENU** para começar.
4. Ajuste o andamento com o **knob 2** (ou aperte **CTRL** para seguir o andamento do seu preset) e o volume com o
   **knob 3**.
5. Aperte **EXIT** e toque. Para parar, aperte **DRUM** duas vezes (a primeira abre a bateria eletrônica).
