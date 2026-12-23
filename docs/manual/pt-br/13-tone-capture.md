# 13. Captura de timbre (Tone Capture)

A captura de timbre mede um equipamento de verdade e guarda o que ela mediu na pedaleira. São quatro modos: o seu
instrumento (guitarra ou violão), um pedal de distorção, um amplificador e um gabinete com o microfone na frente. O
resultado tem dois usos: um **clone de gabinete** (uma resposta ao impulso, o mesmo tipo que a pedaleira já toca nos
blocos `Cab` e `IR`) ou uma **correção** de timbre, que é um bloco do menu `Clone`. Tudo é feito na pedaleira,
sem computador; o waveod Studio serve para guardar e trocar os arquivos depois ([O Studio e os
pacotes](#o-studio-e-os-pacotes)).

A pedaleira guarda **50 capturas** de correção (chamadas aqui de TCAP), além dos 20 IRs do usuário. Os 20 lugares
`Clone` do menu são os 10 clones do firmware original e mais 10 que a waveod acrescenta na mesma área; os seus NAM e
IR2K podem ocupar qualquer um deles.

## Como abrir

**GLOBAL** › o grupo `Latency` › `Tone Capture`. O grupo abre a página dele com duas linhas: `Last test` (o teste
de latência) e `Tone Capture`, cujo valor mostra o modo usado da última vez (`Guitar / Acoustic`, `Stomp`, `Amp` ou
`Cabinet / IR`). Aperte o **knob MENU** na linha.

![A primeira página da captura: os quatro modos](../images/13_tone_capture.png)

## Os quatro cartões

A primeira página mostra os quatro modos, um cartão cada, e o cartão escolhido fica com o fundo azul. Aperte o
**knob MENU** (ou toque no botão à direita, `Continue`) para começar o modo escolhido; `Calibrate` abre a
calibração do cabo ([A calibração](#a-calibração)). Para trocar de modo, volte a esta página e toque em outro cartão.

| Cartão | O que ele copia | O que precisa estar ligado |
|---|---|---|
| `Guitar / Acoustic` | o seu instrumento: duas tomadas, a do instrumento de referência e a do seu | o instrumento na entrada `INPUT` |
| `Stomp` | um pedal de distorção de verdade, comparado com um modelo interno | `SEND` → a entrada do pedal de verdade; a saída dele → `RETURN` |
| `Amp` | um amplificador de verdade, comparado com um modelo interno | `SEND` → a entrada do amplificador; de volta ao `RETURN`: o envio de efeitos dele, uma loadbox/DI na saída de falante ou um microfone com o pré-amp |
| `Cabinet / IR` | um gabinete com o microfone na frente | `SEND` → a entrada da potência; a saída de falante → só o gabinete; o microfone → o pré-amp → `RETURN` |

> ⚠️ **Nunca ligue uma saída de falante direto na pedaleira.** A saída de falante do amplificador carrega a tensão
> inteira da potência e queima a entrada. No modo `Amp`, o que chega ao `RETURN` é o envio de efeitos, uma
> loadbox/DI ou o microfone, nunca a saída de falante. A tela de fiação do modo `Amp` diz isso na linha de aviso:
> `Never connect a speaker output directly to the pedal.`

Os modos `Stomp` e `Amp` montam, enquanto você mede, uma cadeia temporária no início do preset: o `SEND` primeiro e
o modelo interno logo depois, para o pedal (ou o amplificador) de verdade ouvir exatamente o que o modelo ouve. Se
o preset não tiver dois lugares livres para esses dois blocos, a pedaleira recusa e não mexe no preset
(`No room: the chain needs two free blocks (SEND and the source).`). Montar e devolver a cadeia recarrega o preset:
se ele tiver mudanças não salvas, a pedaleira avisa antes (`Unsaved changes` e `This preset has edits that were not saved…`) e você escolhe `Continue anyway` (as mudanças se perdem) ou `Cancel` e salva antes com **SAVE**. O modo
`Guitar / Acoustic` não monta cadeia nenhuma: ele mede a entrada. Ao aplicar, ele põe a captura no **começo da
cadeia**, e precisa de um lugar livre.

## Níveis e tomadas

![A primeira tomada do modo guitarra, com o medidor da entrada](../images/13_tone_capture_takes.png)

Cada modo tem a sua página de nível antes da tomada:

- **`Guitar / Acoustic`** (`Level`, `Set the instrument level`): toque o instrumento no volume em que você vai
  capturá-lo. O medidor mostra a entrada (`INPUT -29.3 dBFS`) e a linha diz `Keep the input peak below 0 dBFS.`
  Mantenha o pico abaixo disso; se ele passar, a tomada é recusada e você abaixa o volume do instrumento.
- **`Stomp` e `Amp`** (`Level`, `Set the levels`): dois medidores, `RETURN` e `SOURCE` (a saída do modelo interno).
  Comece com o pedal ou a potência e o pré-amp baixos, toque e suba devagar; os dois têm que ficar abaixo de
  0 dBFS.
- **`Cabinet / IR`** (`Level`, `Set the RETURN level`): um medidor só, o `RETURN`. `Measure` manda uma varredura de
  0,5 s pelo `SEND`; comece com a potência e o pré-amp baixos e suba até o pico chegar perto de 0 dBFS sem passar.

Aperte o **knob MENU** (`Measure`) para começar a tomada. Durante ela as saídas principais ficam mudas (você não se
ouve pelo pedal), e o progresso aparece na página `Capture`.

- **`Cabinet / IR`**: a varredura leva 0,5 s e a resposta mais 0,6 s; a tomada acaba sozinha.
- **`Stomp` e `Amp`**: você toca por cerca de dez segundos, as mesmas frases e os mesmos acordes, e aperta
  `Stop` quando terminar.
- **`Guitar / Acoustic`**: duas tomadas de dez segundos, cada uma acaba sozinha. Na primeira (`Take 1: the target`)
  você toca o **instrumento de referência**; depois a pedaleira para e mostra `Target measured`, com `Start take 2`
  no botão. Troque o instrumento, toque a **mesma frase misturada** (acordes abertos e notas soltas pelo braço,
  misturados por igual) e aperte `Start take 2`; a segunda tomada (`Take 2: your instrument`) é a sua. As duas
  tomadas têm que soar parecidas: se uma metade da tomada ficar mais de **3 dB** fora da outra, numa faixa de
  1/3 de oitava, a pedaleira recusa (`The take was not steady (…)`) e as duas se repetem.
- **Na firmware com looper, o looper tem que estar vazio.** A análise usa a memória do looper; se houver um loop
  gravado ou o looper estiver tocando, a tomada é recusada (`The looper has a recorded loop or is active…`) e você
  apaga o loop na tela do looper antes. Na firmware sem looper, a análise usa uma área de memória própria e esta
  condição não existe.

## O monitor (Stomp e Amp)

`Compare` mostra o modelo interno e o de verdade lado a lado: `Target: the FX return` (o que o pedal de verdade
devolve) contra `Source: the internal model` (o modelo, ouvido pelas saídas). Aperte `A/B` (o **knob MENU** com a
página aberta toca em `Next: level`; o botão da esquerda alterna) para passar de um para o outro enquanto toca, e
escolha o modelo na página `Source` (`Choose the source`, com os modelos do menu `Drive` para o modo `Stomp` e do
menu `Amp` para o modo `Amp`; gire o **knob MENU** para andar entre eles) — no modo `Amp` ela fica duas páginas
antes do monitor, depois da fiação. O A/B está também na página `Result`.

## O resultado

![O resultado de um IR de 2048 taps: a curva e as medidas](../images/13_tone_capture_result.png)

A página `Result` mostra a curva do que foi medido e, embaixo, as medidas:

- **`Cabinet / IR`**: `Impulse response · 1024 taps · 23.2 ms` (ou `2048 taps · 46.4 ms`, se você escolher o IR de
  2048 na página de salvar), o pico (`Peak -8.2 dBFS`), o sample e o tempo onde está o som direto.
- **`Stomp`, `Amp` e `Guitar / Acoustic`**: `Correction · 512 taps · 11.6 ms`, o ajuste de nível, o maior reforço e
  o maior corte da curva e, nos modos com modelo, a semelhança entre a tomada e o modelo (`match 100%`); no modo
  guitarra, a diferença entre as duas metades (`steady 0.0 dB`).

A curva é a correção em dB, de 30 Hz a 18 kHz. No modo `Guitar / Acoustic` o botão da esquerda é `New capture`, que
recomeça a tomada sem salvar; nos modos `Stomp` e `Amp` ele é `A/B`, que alterna o modelo e o pedal de verdade.

## Salvar

![A página de salvar: 1024 num lugar de User IR ou 2048 num lugar Clone](../images/13_tone_capture_save.png)

`Save capture` (ou `Save IR`) leva à página `Save`:

- **`Guitar / Acoustic`, `Stomp` e `Amp`** vão para um dos **50 lugares de captura** (`Capture slot 1 of 50`). O
  **knob MENU** gira entre os lugares; os ocupados mostram o nome do que está lá (`Replaces: PLEXI CLEAN`). O nome
  é o mesmo teclado de sempre (**A** abre; até 17 letras). Salvar num lugar ocupado pede uma segunda confirmação: a
  linha diz `This slot is occupied. Save once more to confirm that its capture will be replaced.`, o botão diz
  `Replace` e a primeira pressão só o troca por `Confirm replace`, que grava.
- **`Cabinet / IR`** oferece os dois formatos, nos dois cartões do topo: `User IR · 1024` grava um IR de 1024 taps
  (23 ms) num dos 20 lugares de User IR da pedaleira; `Clone · 2048` grava um IR de 2048 taps (46 ms, o dobro) num
  dos 20 lugares `Clone`. O formato escolhido fica no azul; a linha do lugar muda junto (`User IR slot 1 of 20` ou
  `Clone slot 1 of 20`). O nome tem até 16 letras.

> ⚠️ **`Clone · 2048` ocupa um lugar que não é só de IRs.** Um lugar `Clone` pode guardar um clone NAM ou uma
> captura do firmware original; gravar um IR de 2048 ali **substitui** o que estiver lá (a página avisa,
> `The slot loses its NAM / Clone capture`, e pede uma segunda confirmação). Além disso, o **firmware original não
> toca** esse IR de 2048: só a waveod o toca, pelo bloco `IR 2k` ([O bloco IR 2k](#o-bloco-ir-2k)). Se o lugar
> estiver ocupado, use outro ou exporte o que está lá pelo Studio antes.

**Apagar uma captura.** Nos modos `Guitar / Acoustic`, `Stomp` e `Amp`, se o lugar escolhido tiver uma captura, o
botão da esquerda é `Delete`. A primeira pressão não apaga nada: a linha avisa o que se perde (`Delete this capture? The slot becomes empty. A preset that has a block of it keeps the block, which then passes the signal.`) e o botão
passa a `Confirm delete`; a segunda pressão apaga o registro, o lugar fica vazio e a página continua nele, pronta
para salvar a tomada que você tem na mão. Sair da página (**EXIT** ou **GLOBAL**) deixa a captura como estava;
`Save` grava a tomada no lugar e a captura antiga é substituída. O `Cabinet / IR` não tem apagar: um IR se troca
colocando outro no lugar.

## Aplicar

Depois de salvar, a página `Apply` (`Capture saved`) oferece as duas saídas nos modos `Guitar / Acoustic`, `Stomp` e
`Amp`. O `Cabinet / IR` termina ao salvar, sem página de aplicar: o IR se usa num bloco `Cab`/`IR` (ou num `Clone`
com `IR 2k`).

- **`Apply to the current preset`** aplica a captura ao preset em que você estava. No modo `Stomp`/`Amp`, o bloco
  `SEND` sai, o modelo interno fica onde estava — com os 15 knobs que ele tinha na tomada, guardados na captura — e
  a captura entra logo depois dele, no lugar do pedal de verdade. No modo `Guitar / Acoustic`, a captura entra no
  **começo da cadeia**, na entrada ([O bloco TCAP](#o-bloco-tcap)).
  O bloco novo entra com `Gain` = 100 (100 % de captura, sem sinal seco) e o `Volume` já com o ajuste de nível que a
  tomada mediu; os três knobs de tom começam no meio (50 = sem correção, que é o que a captura já traz). O preset
  fica com as mudanças para você salvar com **SAVE** como sempre (`Applied to the preset: save it to keep`).
- **`Create preset`** faz o mesmo num preset novo, no primeiro lugar vazio, com o nome da captura; a mensagem diz
  qual é (`New preset 31A with the capture`).

As duas usam a captura do banco: aplicar não apaga nada nele.

## O bloco TCAP

Uma captura de correção é um bloco do menu `Clone`, listado depois dos 20 lugares dele (o Studio o chama de
`Tone capture`). Ele toca a curva de 512 taps da captura e tem cinco knobs, os mesmos do clone do firmware
original:

| Knob | O que faz | Faixa |
|---|---|---|
| `Gain` | a mistura: 0 é o sinal seco, 100 é a captura sozinha (o padrão do clone é 50: numa captura, ponha 100) | 0 a 100 |
| `Volume` | o nível: −24 dB em 0, 0 dB em 50, +12 dB em 100. `Apply` põe aqui o nível medido | 0 a 100 |
| `Bass` | prateleira de graves em 100 Hz, ±12 dB | 0 a 100 |
| `Middle` | campana em 800 Hz, ±12 dB | 0 a 100 |
| `Treble` | prateleira de agudos em 4 kHz, ±12 dB | 0 a 100 |

O nome do bloco na cadeia é o nome que você deu à captura.

## O bloco IR 2k

Um IR de 2048 taps num lugar `Clone` roda pelo bloco **`IR 2k`**. No `Models`, a categoria `Clone` mostra na
coluna do meio os grupos dos 20 lugares — `Captures` (as capturas do firmware original), `NAM` e `IR 2k` (os IRs de
2048) — e, depois deles, `Tone Cap`, as 50 capturas da pedaleira. O bloco tem o `Volume` do clone mais dois knobs
dele:

| Knob | O que faz | Faixa |
|---|---|---|
| `Volume` | o nível, como no clone do firmware original | 0 a 100 |
| `Low Cut` | corte de graves (passa-alta) | 19 a 2000 Hz |
| `High Cut` | corte de agudos (passa-baixa) | 2000 a 20001 Hz |

O som é o de um IR igual num lugar de User IR, porque o filtro é o do motor `Cab`/`IR` da pedaleira. Um IR
danificado (cabeçalho ou CRC errado) não toca: o lugar deixa passar o sinal, nunca um gabinete errado.

## A calibração

`Calibrate` é o botão da esquerda na página dos modos e na fiação do `Cabinet / IR` (na fiação do `Amp` o botão da
esquerda é `Back`). Ele mede o cabo e os conversores da própria pedaleira, para descontá-los das capturas seguintes:
ligue o `SEND` direto no `RETURN`, sem amplificador, gabinete nem microfone, e aperte `Measure loopback`; depois
`Save calibration`. A calibração fica guardada no banco e vale para as capturas que passam pelo `RETURN` — o
gabinete, o `Stomp` e o `Amp`; a guitarra não, porque as duas tomadas passam pela mesma entrada e não há um
`RETURN` para descontar. Nos modos `Stomp` e `Amp`, a correção continua saindo da comparação entre as duas
tomadas.

## O que sobrevive ao firmware original

> ⚠️ **As capturas e a biblioteca de efeitos da waveod não sobrevivem a voltar para o firmware original.** O banco
> das 50 capturas e a calibração ficam em `0x38B000`–`0x3A3000`, e a biblioteca de efeitos da waveod (0,92 MB
> para os efeitos instalados) em `0x2A0000`–`0x38B000`. A atualização do firmware original grava até `0x3A0004`,
> ou seja, passa por cima de tudo isso. Os **presets** ficam a partir de `0x3A3000` e sobrevivem. Antes de voltar
> para o firmware original, tire uma cópia da flash pelo Studio (`Pedal` › `Flash copy`, a cópia inteira de 8 MB)
> se as capturas importarem para você.

Um preset que tenha um bloco de captura e seja tocado numa firmware **anterior**, sem o banco (protocolo 26 ou anterior), não
toca essa captura: a pedaleira antiga não conhece o número dela e cai na **primeira captura `Clone`** do menu, que
pode ser outra coisa — o som sai errado. Atualize a pedaleira antes de usar um preset desses; o Studio recusa
importar um pacote que traga uma captura num pedal assim (`This pedal's firmware has no tone capture bank: update the pedal's firmware before importing (the block would play the first Clone capture)`). Na waveod atual, se a captura do
bloco não estiver mais no banco (o lugar foi apagado), o bloco aparece como **`Missing`** na cadeia e **deixa passar
o sinal** — nunca outra captura. (Um IR2K danificado, de cabeçalho ou CRC errado, também deixa passar o sinal; um
lugar `Clone` vazio toca como o clone do firmware original, seco.) O preset guarda o número da captura e os knobs;
quando a captura volta, o bloco toca de novo.

## O Studio e os pacotes

O **waveod Studio** tem a aba **`Captures`** (`Tone Capture`), com os mesmos 50 lugares da pedaleira: a lista de
quem está lá (modo, nome, ocupado ou vazio), a curva e as medidas do escolhido, e três botões:

- `Import a .tcap…` grava um arquivo de captura (`.tcap`) num dos 50 lugares da pedaleira, dizendo antes o que o
  lugar perde;
- `Export .tcap…` guarda o que está no lugar num arquivo para o seu computador;
- `Export the FIR .wav…` exporta a curva de 512 taps como um `.wav` mono, 44,1 kHz, 16 bits, para usar num
  programa de áudio.

Um lugar que tem captura pode ser apagado ali também: `Delete` pede uma confirmação (`Delete the capture in slot 1?`) e avisa que o registro não volta — exporte o `.tcap` antes, se for uma captura sua — e que um preset cujo bloco
`Clone` usa aquele lugar fica com o bloco, que passa o sinal. Num pedal cuja firmware não tem o banco (protocolo 26 ou anterior)
o pacote que traga capturas é recusado antes de qualquer escrita.

A aba precisa da firmware **protocolo 27** na pedaleira (a waveod com o banco); uma firmware anterior mostra
`The pedal's waveod (protocol …) does not keep tone captures…`. Os **pacotes de presets** do Studio levam junto as
capturas de que os presets dependem: ao importar um pacote, ele diz em qual lugar cada captura vai, se ela já está
no banco e o que substitui.

## Um roteiro de teste com equipamento

1. **O cabo.** `Calibrate`: `SEND` direto no `RETURN`, `Measure loopback`, `Save calibration`. O medidor deve ficar
   abaixo de 0 dBFS.
2. **O gabinete.** `SEND` → a entrada da potência, a saída de falante → só o gabinete, o microfone → o pré-amp →
   `RETURN`. `Cabinet / IR` › `Continue` › `Next: level` › `Measure`; comece baixo e suba a potência e o pré-amp.
   Salve num `User IR · 1024` e compare um bloco `Cab`/`IR` com esse IR e o microfone de verdade, com os fones na
   pedaleira.
3. **O instrumento.** `Guitar / Acoustic` › `Continue` › o nível da entrada › `Measure`: a referência, a pausa, o
   seu instrumento, a mesma frase. Se a pedaleira recusar por instabilidade, toque mais parelho (mesma mistura de
   acordes e notas nas duas metades).
4. **O pedal de distorção.** `Stomp` › `Continue` › o modelo (`Choose the source`) › o monitor (toque e alterne
   `A/B`) › `Next: level` › `Measure`, toque por dez segundos e `Stop`. No resultado, veja a semelhança (`match`):
   se ela for baixa, o pedal de verdade e o modelo não são o mesmo. Salve, `Apply to the current preset` e compare.
5. **O amplificador.** `Amp` › `Continue` › o modelo › `Next: monitor` (a fiação do amplificador já apareceu) › o
   A/B › `Next: level` › `Measure` › `Stop` › salve e aplique.

## Se algo der errado

| O que você vê | O que fazer |
|---|---|
| `No sound at the input: check the cable and the instrument's volume.` | O cabo ou o volume do instrumento. |
| `The input clipped: lower the instrument's volume and try again.` | Abaixe o volume do instrumento (a tomada é recusada). |
| `The take was not steady (… dB in 1/3 octave): play it evenly again.` | Toque a frase mais parelha nas duas metades; as duas tomadas repetem. |
| `One half of the take had no sound: play the whole ten seconds and try again.` | Deixe o som nos dez segundos inteiros. |
| `Clipping: lower the power amp or mic preamp.` / `Clipping: lower the pedal or the model.` | Abaixe o que está alto (a potência, o pré-amp, o pedal ou o modelo) e repita. |
| `No usable response came back. Check the wiring and levels, then try again.` | Confira a fiação (`SEND`/`RETURN`) e os níveis. |
| `The take did not match: play the same thing through the model and the pedal…` | Toque a mesma coisa nos dois; confira se o pedal de verdade está ligado. |
| `No room: the chain needs two free blocks (SEND and the source).` | Tire dois blocos do preset (modos `Stomp` e `Amp`); o modo guitarra precisa de um. |
| `The looper has a recorded loop or is active…` | Apague o loop na tela do looper. |
| `No free preset place: erase one in the presets screen first.` | `Create preset` precisa de um lugar vazio na lista de presets. |
| `The effect library has no model for this mode.` | A biblioteca da pedaleira não tem modelos do menu `Drive`/`Amp`; instale a biblioteca pelo Studio. |
| O bloco aparece como `Missing` na cadeia | A captura não está nesta firmware ou foi apagada; o sinal passa. Reinstale a captura pelo Studio. |
