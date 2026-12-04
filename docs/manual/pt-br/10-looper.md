# 10. Looper

O looper grava o que você toca e repete a gravação enquanto você toca por cima. Você pode acrescentar camadas
(overdubs), desfazer a última, tocar o loop na metade da velocidade ou de trás para a frente, e fazer o loop fechar na
batida.

## O looper

![O looper, vazio](../images/10_looper.png)

Abra o looper pisando em **C** e **D** juntos (nos presets de fábrica), ou com `LOOPER` na tela MENU. Enquanto ele
está aberto, os footswitches controlam o looper. Sair da tela não para o loop: ele continua tocando.

A tela mostra, de cima para baixo:

- **O estado**: `EMPTY`, `RECORDING` (vermelho), `PLAYING` (verde), `OVERDUBBING` (vermelho), `STOPPED`,
  `WAITING FOR SIGNAL` ou `WAITING FOR THE BEAT` (âmbar). À direita, o tempo: quanto um loop pode durar enquanto o
  looper está vazio (`up to 90.0 s`), depois em que ponto o loop está e quanto ele dura (`1.1 s / 2.6 s`).
- **A forma de onda** do loop. A parte já tocada nesta passada fica mais clara, e uma linha branca mostra onde você
  está. A moldura fica vermelha enquanto você grava. Os botões `SYNC`, `1/2` e `REV` ficam no canto superior direito
  dela; eles acendem quando estão ligados.
- **Três ajustes**: `RECORD` (o nível de gravação), `POSITION` (`PRE` ou `POST`, abaixo) e `PLAYBACK` (o nível do
  loop). Em 100 / 100 o loop toca tão alto quanto você tocou.
- **Um cartão por footswitch**, com o que ele faz agora. O cartão **A** fica aceso enquanto você grava ou faz overdub.

![O looper, tocando um loop com um overdub](../images/10_looper_playing.png)

| Controle | O que faz |
|---|---|
| **A** | `RECORD` quando vazio, `PLAY` durante a gravação (o loop fecha e começa a tocar), `OVERDUB` durante a reprodução, `PLAY` durante o overdub ou quando parado. |
| **B** | `STOP`. |
| Segurar **B** | Apaga o loop. |
| **C** | `UNDO` do último overdub, quando você solta o footswitch; pise de novo para `REDO`. Não funciona durante o overdub. |
| **D** | Liga ou desliga a gravação automática (`AUTO REC ON` / `AUTO REC OFF`), quando você solta o footswitch. |
| Segurar **D** | Liga ou desliga o `SYNC`. |
| **C** e **D** juntos | Sai do looper; o loop continua tocando. Nada é desfeito, mesmo que **C** desça um instante antes. |
| **BANK −** | Liga ou desliga o reverso. |
| **BANK +** | Liga ou desliga a meia velocidade. |
| **knob 1** | Nível de `RECORD`, de 0 a 100. |
| **knob 2** | `POSITION`: `PRE` ou `POST`. Só enquanto o looper está vazio. |
| **knob 3** | Nível de `PLAYBACK`, de 0 a 100. |
| **knob MENU**: apertar | Apaga o loop, quando ele está parado. |
| **EXIT** ou **‹** | Sai do looper; o loop continua tocando. |
| Tocar no cartão de um footswitch | O mesmo que pisar nesse footswitch. |
| Segurar o cartão **B** | Apaga o loop. |
| Tocar em `SYNC`, `1/2` ou `REV` | Liga ou desliga o sync, a meia velocidade ou o reverso. |
| Tocar em `POSITION` | Alterna entre `PRE` e `POST` (só enquanto vazio). |
| Arrastar `RECORD` ou `PLAYBACK` para os lados | Muda o nível. |
| **knob MENU**: girar, **EFX**, **CTRL**, **SAVE**, **DRUM**, **GLOBAL**, **EXP** | Nada, enquanto o looper está aberto. |

As luzes dos footswitches também mostram o looper: **A** e **B** ficam vermelhos durante a gravação, verdes durante
a reprodução (piscando quando parado), azuis durante o overdub, e piscam em vermelho enquanto um looper vazio espera
para começar a gravar. **D** fica ciano enquanto a gravação automática está ligada, **BANK −** magenta enquanto o
loop toca de trás para a frente e **BANK +** amarelo na meia velocidade.

### PRE ou POST

- `PRE` grava a sua guitarra antes dos efeitos e a reproduz no início da cadeia. O loop passa pelos efeitos, então
  mudar o preset ou um bloco muda o som do loop.
- `POST` grava a saída da pedaleira, com todos os efeitos, em estéreo. Os loops dele podem ter metade da duração dos
  loops em `PRE`.

O título da tela diz qual dos dois está em uso (`LOOPER · PRE`). Você só pode mudar isso enquanto o looper está
vazio; senão aparece `PRE / POST: erase the loop first`.

### Gravação automática

Com a gravação automática ligada (**D**), pisar em **A** não começa a gravar na hora: o looper mostra
`WAITING FOR SIGNAL` e começa quando você começa a tocar. Isso também funciona nos overdubs. A gravação automática
fica desligada toda vez que a pedaleira liga.

### Meia velocidade e reverso

- **Meia velocidade** (`1/2`, **BANK +**) toca o loop uma oitava abaixo e com o dobro da duração.
- **Reverso** (`REV`, **BANK −**) toca o loop de trás para a frente, a partir de onde ele está.

Os dois funcionam durante o overdub, e os dois desligam quando você apaga o loop.

### Sync

Com o `SYNC` ligado, um loop sempre dura um número inteiro de batidas: feche o loop um pouco antes e a gravação
continua até a batida; feche um pouco depois e o pedaço a mais é cortado. A indicação de tempo então mostra
também a duração em batidas (`2.0 s / 2.0 s · 4 beats`).

A batida vem da bateria eletrônica enquanto ela toca (veja [Bateria eletrônica](11-drums.md)); senão, do andamento
dos efeitos (o `BPM` do preset, o andamento global, o tap tempo ou o MIDI clock). Enquanto a bateria toca, gravar um
loop vazio e tocar um loop parado começam na próxima batida da bateria (a tela mostra `WAITING FOR THE BEAT`). Se
você pisar um pouco depois de uma batida (até um quarto de batida), o loop começa a partir dessa batida e guarda o
que você tocou desde então.

Num loop fechado com `SYNC`, a meia velocidade e o reverso mudam na próxima batida do loop, para ele continuar no
tempo.

O `SYNC` continua ligado ou desligado depois que a pedaleira reinicia.

### Como gravar um loop

1. Pise em **C** e **D** juntos para abrir o looper.
2. Pise em **A** e toque.
3. Pise em **A** no fim da frase: o loop fecha e começa a tocar.
4. Pise em **A** para acrescentar um overdub, e em **A** de novo quando terminar.
5. Não gostou? Pise em **C** para desfazer o último overdub (e em **C** de novo para trazê-lo de volta).
6. Pise em **B** para parar. Segure **B** para apagar o loop.

### Como fazer loops no tempo da bateria

1. Aperte **DRUM**, escolha um ritmo e aperte o **knob MENU** para começar. (O botão **DRUM** não faz nada enquanto o
   looper está aberto, então ligue a bateria antes.)
2. Abra o looper e ligue o `SYNC` (toque nele, ou segure **D**).
3. Pise em **A**. O looper espera a próxima batida e começa a gravar.
4. Pise em **A** perto do fim do último compasso. O loop fecha na batida mais próxima e toca no tempo da bateria.
