# DESIGN — app Android

A identidade é a do **waveod Studio** e a da tela do pedal (mesmos tokens de `studio/ui/src/app.css` e
`ui/Theme.kt`). O app não inventa um mundo visual novo: ele organiza o mesmo mundo para uma tela de toque.

## Tese

**A cadeia é a tela.** Abrir o app é ver o preset como o pedal toca, com as nove áreas sempre à mão na barra de
abas. Nada de navegação escondida em gaveta: o que existe está à vista, separado por uma hierarquia clara.

## Estrutura (de cima para baixo)

1. **Barra da marca** (uma linha): monograma, `waveod Studio`, pílula de conexão, menu de atualização.
2. **Abas** (uma linha rolável): GRADE · PRESETS · EFEITOS · NAM · IRS · CAPTURAS · BATERIA · GLOBAL · DESEMP. · PEDAL.
   Aba atual em `--text` com sublinhado âmbar de 2 px; as outras em `--label`.
3. **Cabeçalho da tela** (`ScreenHeader`): título, subtítulo curto e ações **à direita**; quando há muitas
   ações de filtro, elas descem para uma segunda linha do mesmo cabeçalho. Sempre fechado por um divisor.
4. **Conteúdo**: grupos com `SectionTitle` (barra âmbar de 3 px + nome em maiúsculas) e cartões
   (`Card2`, superfície `--surface`, raio 10). Uma ideia por grupo.
5. **Barra de estado** (rodapé): **só** conexão, versão/protocolo e erro. Ferramentas (Reamp/Level) moram na
   tela Pedal, não no rodapé.

## Tokens

- Cores: `--bg #0A0A09`, `--surface #121210`, `--raised #1A1917`, `--line #1F1E1C`, `--label #8A8780`,
  `--text #EDEBE6`, `--accent #F2AF48`, `--ok #75DF8F`, `--error #FB5855`; uma cor por menu de efeito.
- Tipografia: **Barlow Semi Condensed** (títulos e rótulos, 600), **IBM Plex Sans** (texto, 400/500),
  **IBM Plex Mono** (valores). Escala: 24/20/16/14/13,5/12/11 sp.
- Espaço: 4 · 8 · 12 · 16 · 20 (padding de tela 20; entre grupos 18; dentro de cartão 10–12).
- Raio: 6 (chips/botões), 10 (cartões/superfícies), 14 (folhas), 999 (pílulas).
- Alvos de toque: ≥ 44 dp; ícones sozinhos ≥ 40 dp.

## Padrões

- **Abas, não gaveta.** A navegação é a barra de abas; a gaveta foi removida.
- **Um cabeçalho por tela.** Título à esquerda, ações à direita, divisor embaixo; nenhuma tela desenha o próprio
  cabeçalho fora desse componente.
- **Chips** (`WvChip`) para filtros/escolhas curtas; **OutlinedButton** para ações secundárias; **Button** âmbar
  só para a ação principal da tela/folha.
- **Seções** (`SectionTitle`) para separar: “Pedal”, “Ferramentas”, “Flash”, “Firmware”, “Latência”, “EQ global”.
- **Listas** com divisor de 40% de opacidade, linha de 44–56 dp, nome em `titleMedium`, detalhe em `bodySmall`.
- **Folhas** (`ModalBottomSheet`) para tarefas longas (roteamento, wvlib, firmware, reamp, level); **AlertDialog**
  para confirmação curta.
- **Estados**: carregando = spinner âmbar centrado; vazio = uma frase em `--off`; erro = `--error` no rodapé/
  folha, nunca um alerta modal por erro passageiro.

## Movimento e toque

- Nada de animação decorativa: transições de estado (aba, chip, folha) e drag-and-drop da cadeia.
- Arrastar bloco: pressão longa + arraste; soltar em célula ocupada troca os blocos; “Mover ou inserir…” num
  menu para inserir numa posição de linha.
- O app nunca bloqueia a tela com um modal para uma resposta que pode chegar sozinha.

## Voz

Direta, em português do Brasil, com os termos do pedal (cadeia, bloco, cena, preset, linha, retorno, send).
Sem “Ops!”, sem emoji, sem exclamação. Botão = verbo + objeto (“Instalar .elf”, “Medir latência”).

## Não fazer

- Esconder as dez telas atrás de um botão de menu.
- Misturar ferramentas (Reamp/Level) com o estado da conexão.
- Título de tela duplicado (aba + cabeçalho + conteúdo).
- Cores fora da paleta, sombras coloridas, gradientes, vidro, emoji em rótulo.
- Ação principal em cada canto: uma por tela/folha.
