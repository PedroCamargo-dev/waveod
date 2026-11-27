# Mapa: criar seu próprio efeito no waveod

> Guia prático, em português. A referência técnica completa (ABI, biblioteca, formato do módulo) está em
> [`docs/blocks.md`](blocks.md); a medição de CPU no pedal está em [`docs/bench.md`](bench.md).

Este é o caminho mais curto para sair de “quero um efeito novo” para “o efeito está tocando no pedal”:

```
ideia → tools/wvfx.py new → editar o .c → tools/wvfx.py build → testar/medir → instalar pelo Studio
```

---

## 1. O modelo mental

Um efeito do waveod é um **bloco** descrito por `struct wvfx_desc` (`src/sdk/wvfx.h`):

```c
struct wvfx_desc {
    uint32_t magic, abi;              /* WVFX_MAGIC, WVFX_ABI */
    uint32_t id;                      /* WVFX_ID(menu, n) = 0x57MMnnnn */
    uint8_t menu, nparams, flags;
    const char *name, *category;
    const struct wvfx_param *params;
    uint32_t state_size, buffer_size;
    int  (*init)(void *state, void *buffer, const struct wvfx_env *env, const float *knobs);
    void (*process)(void *state, const struct wvfx_io *io);
    int  (*poll)(void *state, const float *knobs);
};
```

O áudio é sempre:

- **44,1 kHz**, estéreo, `float` intercalado (`L, R, L, R, ...`), processado **no lugar**;
- blocos de até **64 frames** (`WVFX_MAX_FRAMES`), mas use sempre `io->frames`;
- escala cheia = `1.0`;
- `process` roda na interrupção de áudio: nada de alocar, bloquear, ler arquivo ou chamar `printf`.

Há duas formas de entregar o mesmo código:

| | módulo `.elf` | built-in |
|---|---|---|
| Onde fica | biblioteca do waveod na flash | dentro da imagem do firmware |
| Como instala | aba **Efeitos** do Studio, sem atualizar firmware | atualização de firmware |
| Indicado para | drives, delays, reverbs, quase tudo | o que precisa do firmware (Cab/IR, NAM) e utilitários |
| Build | `tools/wvfx.py build` | CMake + `src/engine/blocks.c` |

**Comece como módulo.** É mais rápido, não exige regravar o pedal e o Studio instala/remove na hora.

---

## 2. Pré-requisitos

- **Arm Toolchain for Embedded (ATfE)** com `clang` e `ld.lld`.
  - Linux: `~/tools/ATfE-*-Linux-*` (o `tools/wvbuild.py` acha sozinho) ou `ATFE_ROOT=/caminho`.
  - Windows: `D:/DevTools/ATfE-23.1.0-Windows-x86_64` ou `ATFE_ROOT`.
- Python 3 (o `tools/wvfx.py` usa só a biblioteca padrão).
- Para medir no pedal: pedal ligado na USB, com o firmware waveod, e o Studio (aba **Desempenho**) ou
  `tools/bench.py`.
- Para testar sem pedal: o emulador ARM (`tools/emu.py`) ou o simulador de PC (`build/host/waveod-sim`).

Teste rápido do toolchain:

```bash
python3 tools/wvfx.py --help
```

---

## 3. Criar o esqueleto

```bash
python3 tools/wvfx.py new "Meu Drive" --menu DRV --category User -o src/blocks/meu_drive.c
```

Saída parecida com:

```text
src/blocks/meu_drive.c: "Meu Drive", DRV, id 0x5703a872 (meu_drive_block)
```

O arquivo já vem com:

- dois parâmetros de exemplo (`Level`, `Tone`);
- um `struct state` com o estado por instância;
- `init`, `process` e o descritor `meu_drive_block`;
- um filtro one-pole e rampas de parâmetro para não estalar.

Regras do nome:

- o nome do arquivo vira o nome do descritor (`meu_drive.c` → `meu_drive_block`);
- use letras, números e `_`;
- o nome no pedal tem no máximo **23 caracteres**;
- o `id` sai de `0x8000..0xFFFF` (faixa do usuário); `--id` escolhe outro.

Menus disponíveis (`--menu`):

```text
DYN FX WAH DRV AMP CAB IR EQ MOD DLY RVB CLONE LOOP SND RTN VOL
```

---

## 4. Editar o descritor

### 4.1 Identidade

```c
const struct wvfx_desc meu_drive_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_DRV, 0xA872),   /* menu + número; precisa ser único */
    .menu = WVFX_DRV,
    .nparams = 2,
    .flags = 0,                        /* 0 = bloco normal */
    .name = "Meu Drive",
    .category = "User",                /* a aba na tela de modelos */
    .params = params,
    .state_size = sizeof(struct state),
    .buffer_size = 0,                  /* delay/reverb: tamanho do buffer em SDRAM */
    .init = init,
    .process = process,
    .poll = 0,
};
```

- `id`: `0x57MMnnnn`. Não repita um id; o módulo é resolvido por ele nos presets.
- `category`: texto da coluna/tipo; “User” é o padrão para efeitos seus.
- `flags`: deixe `0`. `WVFX_ENGINE` e `WVFX_REPLACE` são para built-ins especiais (Cab/IR, NAM, FX Loop).

### 4.2 Parâmetros

```c
static const struct wvfx_param params[] = {
    /* name, min, max, step, default, knob, format, sync, pad, options, unit */
    { "Drive", 0.0f, 100.0f, 1.0f, 40.0f, 0, 0, 0, 0, 0, "%.0f%%" },
    { "Level", -24.0f, 12.0f, 0.5f, 0.0f, 1, 0, 0, 0, 0, "%.1f dB" },
};
```

| Campo | O que faz |
|---|---|
| `name` | nome mostrado no pedal/Studio |
| `min`, `max`, `step`, `def` | faixa, passo e valor inicial |
| `knob` | índice em `io->knobs[15]` (0..14); não compartilhe knobs entre parâmetros |
| `format` | `0` = número; `0xF0` = com sinal; `0xF1` = graus; códigos da tabela original |
| `sync` | flag de sincronismo com o tempo (0x1N / 0x2N), quando fizer sentido |
| `options` | valores nomeados, ex.: `"Off\0On\0"` |
| `unit` | template de unidade, ex.: `"%.1f dB"`, `"%.0f%%"` |

Limites: **até 15 parâmetros** (`WVFX_MAX_PARAMS`) e **15 knob words** (`WVFX_KNOBS`).

### 4.3 Estado

```c
struct state {
    float rate;
    float gain, coef;      /* onde o último bloco terminou */
    float lp[2];           /* filtro por canal */
};
```

- Tudo o que a instância guarda vive em `state` (OCRAM, rápido) ou em `buffer` (SDRAM, para delay/reverb).
- **Nada de `static` mutável**: o mesmo código roda em dois slots e no tail do spillover.
- Tabelas `const` são permitidas.
- O host **não zera** `state`/`buffer`: inicialize tudo em `init`.
- Para delay/reverb, peça `buffer_size` e use `buffer`; não declare arrays gigantes em `state`.

---

## 5. Escrever `init` e `process`

### `init`

```c
static int init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    (void)buffer;
    struct state *s = state;
    s->rate = env->rate;
    s->gain = wvfx_db(knobs[0]);
    s->coef = 0.5f;
    s->lp[0] = s->lp[1] = 0.0f;
    return 0;                         /* 0 = pronto; WVFX_ERR_NO_MEMORY = pools cheios */
}
```

`env` traz `rate`, `max_frames`, `slot`, `data`/`data_size` (IR, captura NAM etc.).

### `process`

```c
static void process(void *state, const struct wvfx_io *io)
{
    struct state *s = state;
    float target = io->enabled ? wvfx_db(io->knobs[0]) : 1.0f;
    float step = wvfx_ramp_step(s->gain, target, io->frames);
    float g = s->gain;
    float *x = io->io;

    for (int f = 0; f < io->frames; f++, x += 2) {
        g += step;
        x[0] *= g;
        x[1] *= g;
    }
    s->gain = target;
}
```

O que você recebe em `io`:

| Campo | Uso |
|---|---|
| `io->io` | estéreo intercalado, no lugar |
| `io->frames` | quantos frames neste bloco (não assuma 64) |
| `io->knobs` | os 15 knob words |
| `io->enabled` | 0 = bypass; o bloco deve passar o sinal (ou deixar o tail) |
| `io->aux` | entrada da cadeia (guitarra + FX return), para sidechain |
| `io->send`, `io->ret` | FX loop |
| `io->beat_ms` | milissegundos por batida (tempo) |

Regras de tempo real:

- **sem libm**: use `wvfx_exp2`, `wvfx_db`, `wvfx_log2`, `wvfx_coef`, `wvfx_clamp` ou approximations próprias;
- **sem alocação**, **sem bloqueio**, **sem I/O** dentro de `process`;
- **bypass sem clique**: rampas com `wvfx_ramp_step`;
- **sempre `io->frames`**, nunca `WVFX_MAX_FRAMES`;
- cuidado com denormais e com divisão por zero.

### `poll` (opcional)

Roda no loop principal, fora da interrupção de áudio. Use para trabalho caro (recalcular coeficientes,
pré-computar tabelas) quando um knob muda. Retorne `1` se fez algo.

```c
static int poll(void *state, const float *knobs)
{
    (void)state; (void)knobs;
    return 0;                         /* nada a fazer */
}
```

---

## 6. Compilar o módulo

```bash
python3 tools/wvfx.py build src/blocks/meu_drive.c
```

Saída esperada:

```text
out/fx/meu_drive.elf: 2068 bytes, ER_IROM 1308, ER_SROM 160, 10 relocations;
Meu Drive (0x5703a872, menu 3, 2 parameters, state 20, buffer 0)
```

- O `.elf` vai para `out/fx/`.
- `--desc NOME` muda o nome do descritor (`--desc meu_drive_block`).
- `-D NOME=VALOR` define macros no build.
- O build **recusa seções graváveis** (statics mutáveis): mova o estado para `state`/`buffer`.

Para inspecionar um conjunto de módulos como biblioteca:

```bash
python3 tools/wvfx.py lib out/wvlib.bin out/fx/meu_drive.elf
python3 tools/wvfx.py show out/wvlib.bin
```

---

## 7. Testar e medir

### 7.1 No emulador (sem pedal)

```bash
# firmware real já empacotado
python3 tools/emu.py out/QME-200_waveod.bin shot:boot

# com uma biblioteca waveod no flash emulado (pelo emulador do Studio)
WAVEOD_EMU_WVLIB=out/wvlib.bin python3 -m waveod_studio --web --emu out/QME-200_waveod.bin
```

> O `tools/emu.py` roda a imagem do firmware; quem injeta a biblioteca no flash emulado é o emulador do
> Studio (`studio/waveod_studio/emulated.py`), com `WAVEOD_EMU_WVLIB`.

### 7.2 No pedal (ciclos de verdade)

Com o pedal na USB e o firmware waveod rodando:

```bash
python3 tools/bench.py src/blocks/meu_drive.c --watch
```

- `--watch` mede de novo a cada salvamento.
- `--blocks 1000`, `--cold`, `--bypass` ajustam a medição.
- No Studio: aba **Desempenho** → escolha o `.c` → **Vigiar**.

A referência é o **CRC da saída**: mesmo CRC = mesma saída bit a bit (uma otimização que não muda o som).
O `docs/bench.md` explica os detalhes e os limites.

### 7.3 Blocos de 32 frames (opcional)

O modo de baixa latência pode chamar `process` com 32 frames. Se o seu bloco depende de 64, ele precisa
funcionar nos dois tamanhos. A garantia principal é usar sempre `io->frames`. A ferramenta
`tools/check_block.py FW.bin` verifica os módulos **da biblioteca de um firmware** (não um `.elf` isolado);
para o seu efeito, teste no emulador/Studio e, se quiser, empacote uma biblioteca e rode a ferramenta contra
a imagem correspondente.

---

## 8. Instalar no pedal

1. Abra o **waveod Studio** com o pedal conectado:
   ```bash
   python3 -m waveod_studio --web
   ```
2. Vá em **Efeitos** → **Instalar módulos…**
3. Escolha `out/fx/meu_drive.elf`.
4. O efeito aparece na categoria escolhida (ex.: **Drive**), depois dos efeitos originais.
5. Para remover, use a mesma aba → selecionar → remover.

Não é preciso atualizar o firmware: a biblioteca fica numa área própria da flash. Um preset guarda o `id`;
se o módulo for removido, o slot mostra **AUSENTE** e passa o sinal, e volta quando o módulo é reinstalado.

### Se quiser um built-in (dentro do firmware)

1. Coloque o `.c` em `src/blocks/` (ou subpasta).
2. Declare no `src/engine/blocks.c`:
   ```c
   extern const struct wvfx_desc meu_drive_block;
   ```
   e adicione `&meu_drive_block` ao array `builtins[]`.
3. Adicione o arquivo em `cmake/sources.cmake`.
4. Recompile e empacote:
   ```bash
   python3 tools/wvbuild.py fw
   python3 tools/run_linux.py package
   ```
5. Grave com `python3 tools/flash.py flash --jump --yes`.

Built-ins aparecem antes dos módulos no catálogo e não precisam da aba Efeitos.

---

## 9. Checklist antes de gravar

| Regra | Por quê |
|---|---|
| Estado só em `state`/`buffer` | o mesmo código roda em vários slots e no spillover |
| Sem `static` mutável | duas instâncias compartilhariam o estado |
| Sem libm / chamadas de biblioteca | o módulo é freestanding |
| Sem alocar/bloquear em `process` | roda na interrupção de áudio |
| Usar `io->frames` | o bloco pode ter 32 ou 64 frames |
| Bypass passa o sinal | `io->enabled == 0` |
| Rampas nos parâmetros | evita estalos |
| `id` único | presets resolvem o efeito pelo id |
| `nparams <= 15`, `knob <= 14` | limites do formato de preset |
| Nome <= 23 caracteres | limite da biblioteca |
| `init` inicializa tudo | o host não zera o estado |

---

## 10. Mapa dos arquivos

| Arquivo | Para quê |
|---|---|
| `src/sdk/wvfx.h` | ABI, `wvfx_desc`, `wvfx_param`, `wvfx_io`, helpers (`wvfx_db`, `wvfx_exp2`...) |
| `src/blocks/stereo_util.c` | exemplo simples e completo (matriz 2x2, rampas, bypass) |
| `src/blocks/gate_sc.c` | exemplo com sidechain (`io->aux`) |
| `src/blocks/drives/` | drives reais, incluindo circuitos |
| `src/blocks/modfx/` | delays/modulações/reverbs com buffers grandes |
| `tools/wvfx.py` | `new`, `build`, `lib`, `show` |
| `tools/wvbuild.py` | encontra o ATfE (Linux/Windows) e compila |
| `tools/bench.py` | mede ciclos/CRC no pedal |
| `docs/blocks.md` | referência técnica da interface e da biblioteca |
| `docs/bench.md` | como a medição funciona |
| `src/engine/blocks.c` | registro dos built-ins |
| `cmake/sources.cmake` | lista de fontes do firmware |
| `studio/waveod_studio/wvlib.py` | leitura/escrita da biblioteca (usada pelo Studio) |
| `studio/ui/src/components/EffectsScreen.svelte` | aba Efeitos do Studio |
