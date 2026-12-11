# Mapa da interface — o que está pronto, o que está fora do padrão

Levantamento de **todas as 25 telas** do pedal (480 × 272, LVGL) contra o mundo visual aprovado
(face perfurada, cartões-janela, estêncil âmbar, um único desenho de parâmetro). É o documento de
trabalho para a varredura: cada linha diz o estado, o que está fora e o que significa "pronto".

## 1. O sistema (as regras que valem em toda tela)

| Peça | Regra |
|---|---|
| Fundo | `#0A0A09` com a face pontilhada (`#1F1E1C`, 2×2 px a cada 8 px), em **todas** as telas |
| Cartão | janela na face: sem preenchimento, linha de 1 px (`#2E2D2A`), raio 16 |
| Preenchido | só o que está **aceso/ativo**: bloco ligado, aba ativa, cartão do cursor (anel branco), cena tocando (âmbar inteiro) |
| Selo | número da tecla/placa: 30×22, raio 12, 6 px para dentro do canto (nunca colado na borda) |
| Âmbar | `#F2AF48` — **significa "ativo"**: aba, cena, valor de parâmetro, cursor |
| Tipografia | Barlow Semi Condensed: 14 rótulo, 15 selo/nome, 16 corpo, 20 valor, 26 valor grande, 40 título, 44 letra, 30/76 estêncil |
| Parâmetro | **um desenho só**: valor âmbar sobre linha de 2 px com preenchimento, alvo branco embaixo; forma compacta a 16 px onde não há altura |
| Barra de cima | 44 px: medidores em escada nas pontas, ≡, três modos, andamento+volume, mapa dos controles, cena, salvar |
| Toque | alvo ≥ 44 px; toda ação de toque tem equivalente em knob/botão |

## 2. As 25 telas

Estados: **novo** = no mundo aprovado; **misto** = metade nova, metade da versão do Marcos;
**antigo** = ainda no desenho anterior.

### Modos (as três homes)

| Tela | Estado | O que está fora | Pronto quando |
|---|---|---|---|
| **PRESET** (`scr_preset`) | novo | nome do preset em caixa mista (`Gain`), régua com 12 traços que não dizem qual bloco é qual | régua mostra a posição real do bloco (não só acesa/apagada) |
| **STOMP** (`scr_stomp`) | novo | pares A+B/B+C/C+D foram retirados (informação que existia); teclas de banco sem o alvo quando remapeadas | pares de volta numa linha discreta ou decisão explícita de não ter |
| **CENAS** (`scr_scene`) | novo | as vistas Chain/Chain+bank foram removidas com o ajuste; sem as marcas de blocos por cena | decidir: manter só placas (atual) ou trazer as marcas de blocos para dentro da placa |

### Navegação e edição

| Tela | Estado | O que está fora | Pronto quando |
|---|---|---|---|
| **CHAIN** (`scr_chain`) | **antigo** | blocos como chips preenchidos, texto de 26 px, seleção em anel saturado; `1 of 11`, "Edit" e o parâmetro embaixo já novos | blocos-janela com traço na cor da categoria, selecionado em âmbar |
| **EDIT** (`scr_edit`) | misto | 4 bandas com espaçamentos e tipos diferentes; "Next row · push MENU" é mensagem de sistema; pills de bloco no topo | uma grade só, a "next row" sem dica de sistema, tudo no mesmo ritmo |
| **BROWSE** (`scr_browse`) | misto | lista virou janela, mas as pílulas de ação continuam preenchidas e grandes | ações na mesma linguagem (janela + rótulo), sem pílula gorda |
| **PRESETS** (`scr_presets`) | novo | — (células-janela, preset ativo em âmbar) | conferir nome longo/caixa |
| **BANK** (`scr_bank`) | novo | cartões de banco em janela; falta o selo numerado | selo 1–4 igual ao das homes |
| **MENU** (`scr_menu`) | novo | — | conferir com 8 cartões e ícones |
| **SAVE** (`scr_save`) | misto | destino e linhas em janela; botões Cancelar/Trocar preenchidos | decidir se ação secundária é janela ou pílula (uma regra) |
| **NAME** (`scr_name`) | misto | campo em janela; teclado com teclas preenchidas | teclas com a mesma regra dos botões (preenchido = apertável) |

### Ajustes e utilidades

| Tela | Estado | O que está fora | Pronto quando |
|---|---|---|---|
| **GLOBAL** (`scr_settings`) | novo | foot com âmbar em três valores compete com o grupo selecionado; `Page 1/2` e `‹ ›` são dois paginadores | um paginador só; âmbar só no que está ativo |
| **TUNER** (`scr_tuner`) | antigo | tela inteira no desenho do Marcos (agulha/estrobo/poly), sem face | face + tipografia/estêncil da casa |
| **LOOPER** (`scr_looper`) | misto | pads-janela, mas o vazio central é um bloco `C_SUNK` e as pílulas de cima continuam gordas | área vazia na face, pílulas na regra |
| **DRUM** (`scr_drum`) | misto | listas-janela; botão play circular preenchido, sem selo | botão na regra de ação; listas conferidas |
| **EQ** (`scr_eq`) | antigo | gráfico e alças no desenho do Marcos | alças na linguagem (janela/alça âmbar), eixos discretos |
| **MODS** (`scr_mods`) | misto | parâmetros em barra compacta; o gráfico do LFO/envelope é do Marcos | gráfico com a grade da face e cor de categoria |
| **CONTROLS** (`scr_controls`) | novo | listas de teclas em janela | conferir estados (segunda função, "every preset") |
| **CONTROL_MAP** (`scr_control_map`) | novo | tabela global em janela | conferir rolagem e colunas |
| **LINK** (`scr_link`) | novo | cartões do que controla o parâmetro | conferir o "Scene/EXP/MOD" |
| **TARGET** (`scr_target`) | novo | campos de MIDI em cartões | conferir listas longas |
| **ASSIGN** (`scr_assign`) | novo | knobs rápidos em cartões | conferir alvo vazio |
| **LATENCY** (`scr_latency`) | novo | lista-janela | conferir resultado longo |
| **MIC** (`scr_mic`) | misto | cartão de tipo em janela; seletor A/B e curva ainda preenchidos | seletor na regra; curva na face |
| **EXP_CAL** (`scr_exp_cal`) | misto | trilho de calibração preenchido | trilho na regra (linha + alça) |

## 3. Ordem de ataque (um por um, com antes/depois no navegador)

1. **CHAIN** — a última tela inteira no estilo antigo e a mais usada depois dos modos.
2. **Barra de cima** — decidir o número/nome do preset (em todas ou em nenhuma) e um paginador só.
3. **GLOBAL** — âmbar só no grupo ativo; um paginador (setas **ou** Page 1/2).
4. **EDIT** — enxugar as quatro bandas.
5. **TUNER** — trazer para o mundo novo (é a tela mais "de outro app" hoje).
6. **BROWSE / SAVE / NAME / LOOPER / DRUM** — pílulas e botões na regra de ação.
7. **EQ / MODS / MIC / EXP_CAL** — os desenhos (gráficos, curvas, trilhos).
8. **Conferência final** — os 5 idiomas, tema Light e nome longo em cada tela.

## 4. Dívidas conhecidas (não são de desenho)

- A vista Chain/Chain+bank das cenas foi removida do ajuste; o código ficou morto em `scr_scene.c`.
- `Page 1/2` do GLOBAL e `‹ ›` do foot fazem a mesma coisa por caminhos diferentes.
- O modo dos footswitches só se escolhe tocando no modo ativo (sem affordance visível).
