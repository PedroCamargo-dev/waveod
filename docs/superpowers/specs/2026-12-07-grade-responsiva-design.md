# GRADE responsiva — desenho

## Intenção e porquê

Na tablet (407 dp de largura) a grade sempre reserva **6 colunas**: cada tile fica com 47 dp, os nomes são
truncados e o fio de retorno da Série passa rente aos nomes. O objetivo é a grade **quebrar conforme a
largura**: tiles maiores, nomes legíveis e o fio sempre num vão próprio, longe dos nomes. Os três modos —
**Série, Paralelo e Dual L/R** — precisam continuar corretos e ser testados no pedal.

## O que a cadeia é (restrição)

- 12 posições (células), 2 pistas × 6 colunas; cada célula tem um `cell` 0–11.
- `lanes.cells` (protocolo 18) diz a pista de cada célula: **Pré, Linha A, Linha B, Pós**.
- O roteamento usa **posições dentro das pistas**: `split` e `merge` são 0–6, não “quantidade de blocos”.
- Célula vazia é alvo de inserção (o “+” tracejado); precisa continuar existindo.

## Abordagens consideradas

| # | Abordagem | Prós | Contras |
|---|---|---|---|
| **A** | **Fluxo por trecho**: cada trecho (Série = tudo; Paralelo = Pré/A/B/Pós; Dual = L/R) corre em linhas de N colunas, com rótulo e marcadores de split/merge | tiles grandes, nomes inteiros, fio em vão próprio, “até chegar” | deixa de ser a grade 2×6 do Studio (a topologia é a mesma) |
| B | Duas pistas que quebram (4+2 cada), mantendo a grade | fiel ao Studio | 4+ linhas, fios de split/merge atravessam linhas e nomes |
| C | 6 colunas fixas com rolagem horizontal | simples, fiel | não quebra; parte da cadeia escondida |

**Escolhida: A.** É a única que atende as duas dores (tile maior e fio fora dos nomes) sem esconder blocos.

## Desenho

### Grade e medidas

- Largura útil = largura da tela − 20 dp (margens) − 2 × pílula lateral (IN/OUT, 30 dp).
- `cols` = maior N entre 3 e 6 cujo tile resultante seja **≥ 64 dp**:
  `tile = (útil − (N−1) × 8 dp) / N`; tile limitado a **92 dp** (não vira um bloco gigante).
- Cada linha reserva `tile + nome (22 dp)`; entre o nome e a próxima fileira há um **vão de 16 dp** onde
  correm os fios horizontais. O fio **nunca** cruza o nome.
- 12 posições sempre visíveis (as vazias tracejadas), então inserir num vão continua possível.
- Na tablet de 407 dp: **4 colunas de ~76 dp** (Série em 3 fileiras). Em paisagem/mais largura: 5–6 colunas,
  tile até 92 dp, grade centralizada.

### Trechos por modo

- **Série**: um trecho com as 12 células em ordem. Fio único: fileira da esquerda para a direita, desce no
  vão da direita, volta pela esquerda no vão e desce para a fileira seguinte (o “Z” atual, agora com 3+
  fileiras). IN na primeira fileira, OUT na última.
- **Paralelo**: trechos **Pré**, **Caminho A**, **Caminho B**, **Pós** (vazios são omitidos). Cada trecho
  quebra em linhas de N. Rótulo do trecho acima da primeira fileira de cada um. Diamante de **split** no
  início de A e de B (mesmo ponto lógico), diamante de **merge** no fim de A e de B; o fio de A e o de B
  entram/saem pelos vãos das margens. “Caminho B” leva a marca **em paralelo**.
- **Dual L/R**: trechos **Caminho L** e **Caminho R**, cada um quebra em linhas; pílulas **L** e **R** no
  início/fim; o split marca onde a entrada se divide entre L e R.

### Interação (sem mudar o backend)

- Toque seleciona o bloco (abre knobs); toque numa célula vazia abre “adicionar”.
- Long-press + arrastar move/insere: a posição visual (fileira, coluna) mapeia para a posição do trecho e
  daí para o `cell`; as regras atuais de `moveBlock`/`insertBlock` continuam.
- Diamantes de split/merge continuam clicáveis (abre o painel Roteamento).
- Cores, ícones, ON/OFF e nomes não mudam.

### Fora do escopo

- Codec, protocolo, dados do preset, modos em si e o backend de roteamento.
- Gesto de arrastar split/merge (continua pelo painel).

## Testes

- No pedal real, preset 44A (10 blocos): **Série**, **Paralelo** e **Dual L/R** — screenshot de cada um.
- Conferir: tile ≥ 64 dp, nome do preset e dos blocos legíveis, fio fora dos nomes, diamantes alinhados,
  IN/OUT (Série), L/R (Dual), rótulos de trecho (Paralelo).
- Inserir um bloco arrastando num vão e mover um bloco entre fileiras; desfazer (voltar preset).
- `:core:test`, `:app:testDebugUnitTest` e `:app:assembleDebug` verdes; 126 testes.

## Decisões que ficam com o construtor

- Roteamento exato dos fios de split/merge nas margens quando o trecho quebra em várias linhas (verificar
  visualmente nos 3 modos).
- Se um trecho vazio (ex.: Pré sem blocos) some ou deixa uma linha vazia.
