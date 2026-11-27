---
name: waveod-effects
description: Use when creating, porting, debugging or measuring a waveod effect block for the Matribox II PRO / QME-200: DSP, .elf module, built-in, electrical schematic, circuit model, parameters, naming, bench. (criar efeito, esquema elétrico, DSP, overdrive, delay, reverb)
---

# waveod effects

## O que esta skill faz

Leva um pedido de efeito de “quero um overdrive” até um bloco que compila, mede e instala no pedal — com
pesquisa, modelo correto e evidência. Cobre dois caminhos:

| Caminho | Quando | Entrega |
|---|---|---|
| **Módulo `.elf`** | quase sempre; instala pelo Studio sem atualizar firmware | `out/fx/<nome>.elf` |
| **Built-in** | precisa do firmware, do engine Cab/IR/NAM, ou é utilitário | firmware novo |

O mesmo `src/blocks/*.c` serve para os dois. Comece como módulo.

## Quando usar

- criar um efeito novo (drive, fuzz, delay, reverb, modulação, compressor, EQ...);
- portar/inspirar-se em um pedal, amp ou circuito;
- corrigir som, aliasing, DC, clique, CPU ou bypass de um bloco;
- medir ciclos/CRC no pedal;
- definir parâmetros, nomes, faixa, defaults e id de um efeito.

Não use para: UI (use `waveod-ui-design`), protocolo USB, presets, ou “só mexer no firmware”.

---

## 1. Leitura obrigatória

Antes de propor código, leia:

| Arquivo | Para quê |
|---|---|
| `docs/criando_efeitos.md` | passo a passo prático (novo guia) |
| `docs/blocks.md` | ABI, biblioteca, módulo, built-in |
| `docs/bench.md` | como medir ciclos/CRC no pedal |
| `src/sdk/wvfx.h` | contrato real: `wvfx_desc`, params, `wvfx_io`, helpers |
| `src/blocks/stereo_util.c` | exemplo simples e completo |
| `src/blocks/drives/blues_od.c` | exemplo de drive mono portado do firmware original, bit a bit |
| `src/blocks/green_drive.c` + `src/blocks/circuits/green.h` | exemplo de circuito (TS) via DK |
| `src/engine/blocks.c` / `cmake/sources.cmake` | só para built-in |

Se o efeito for circuito: leia também `docs/drives.md`, `src/sdk/wvdk.h`, `src/sdk/wvos.h`,
`tools/circuits/drives.py`, `tools/check_drives.py`, `tests/test_drives.c`.

> **Textos e i18n** (`docs/i18n.md`): nome do efeito, nomes/valores de parâmetro e unidades **não** entram no
> catálogo — eles vêm do descritor do bloco, como o usuário os escreveu. Só texto de **tela** (um built-in que
> desenha UI, um toast, um alerta) usa `T(MSG_...)` e chave `fw.*`/`shared.*` nos 5 idiomas. Módulo `.elf` não
> mexe em tela.

---

## 2. Regras que não se negociam

1. **Nada de código antes do gate de descoberta** (seção 3). Um modelo errado é mais caro que uma pergunta.
2. **Nunca invente um esquema elétrico.** Se não tiver o esquema, peça; se não houver, diga que o modelo é
   comportamental/aproximado e não venda como clone exato.
3. **Pesquise antes de modelar.** Use fontes independentes e cite o que usou.
4. **Não copie código proprietário.** Derive o comportamento; não redistribua firmware, esquema ou código
   de terceiros.
5. **Não use marca de produto no nome do efeito, arquivo, id ou commit.** Diga “inspirado em...” na doc.
6. **Sem `static` mutável.** Estado só em `state`/`buffer`; o mesmo código roda em vários slots e no spillover.
7. **Sem libm, malloc, bloqueio ou I/O em `process`.** Use `wvfx_*`/approximações existentes.
8. **Sempre `io->frames`**, nunca assuma 64.
9. **Bypass passa o sinal** e não estala (rampas/crossfade).
10. **Meça.** “Compilou” não é “funciona”; “tocou” não é “cabe no orçamento”.

---

## 3. Gate de descoberta — pergunte antes de codar

Pergunte em rodadas curtas. Não despeje um questionário de 30 itens.

### 3.1 Identidade e som

1. **Nome** do efeito (≤ 23 caracteres) e **menu/categoria** (`DYN FX WAH DRV AMP CAB IR EQ MOD DLY RVB CLONE
   LOOP SND RTN VOL`).
2. Em uma frase: **o que ele faz** e como deve soar? (ex.: “overdrive médio, compressor, resposta de amp”.)
3. É **design original**, **inspirado em** um produto, ou **porte** de um circuito?
4. Qual o **diferencial** em relação ao que já existe no waveod? (Antes de tudo, procure no repo: pode já
   haver um `green_drive`, `skreamer`, `rodent_dist`, etc.)

### 3.2 Esquema elétrico (obrigatório se for circuito/porte)

5. Você tem o **esquema elétrico** (PDF, imagem ou link), o **service manual**, a **lista de componentes**,
   os **valores dos potenciômetros** (A/B/C, taper), a **tensão de alimentação** e a **revisão** do pedal?
6. Se não tiver: posso **pesquisar** o circuito? Quais fontes você autoriza? (Datasheets, service manual,
   análises públicas, fóruns.)
7. Você tem **áudio de referência** (dry DI + pedal) ou medições (osciloscópio, SPICE, tensões) para A/B?

> Sem esquema e sem autorização de pesquisa, o modelo é **behavioral** e aproximado. Diga isso no início,
> não no fim.

### 3.3 Controles

8. **Parâmetros**: nomes, mín/máx/passo/default, unidade (`dB`, `%`, `ms`, `Hz`), opções nomeadas
   (`Off/On`, `Si/LED/Ge`), sincronismo com tempo.
9. Quais **knobs físicos** cada parâmetro ocupa (0..14, sem repetir)? Cabe em 3? Precisa de `poll`?
10. **Bypass**: passa seco, deixa tail, ou tem buffer always-on?

### 3.4 Restrições

11. **CPU/latência**: orçamento em ciclos/bloco ou “cabe no preset X”? (1 bloco de 64 frames ≈ 1,45 ms ≈
    870.748 ciclos a 600 MHz.)
12. **Mono/estéreo**: o circuito é mono? Pode somar L+R e repetir?
13. **Estado/buffer**: precisa de delay line? Quanto de OCRAM/SDRAM?
14. **Entrega**: módulo `.elf` (recomendado) ou built-in?
15. **Critério de aceite**: A/B de ouvido, SPICE, CRC, limite de ciclos, 32/64 frames?

### 3.5 Nome e marca

16. O nome pode ser original? Evite o nome do produto fonte. Ex.: “Screamer Fat”, “Green Drive”, “Big Muff” só se o usuário assumir a marca; prefira um nome descritivo.
17. **ID**: `0x57MMxxxx`; na faixa do usuário `0x8000..0xFFFF`; não repita um id existente.

**Só depois de responder isso** (ou de o usuário dizer explicitamente “pode assumir e seguir”) comece a
implementar.

---

## 4. Pesquisa e prior art

### 4.1 No repositório

Antes de criar:

```bash
grep -R "nome\|topologia\|menu" src/blocks --include="*.c" | head
python3 tools/wvfx.py show out/wvlib.bin 2>/dev/null || true
```

Procure:

- efeito igual ou parecido em `src/blocks/` (ex.: `green_drive.c`, `skreamer*.c`, `rodent_dist.c`);
- id/menu já usados;
- docs (`docs/drives.md`, `docs/blocks.md`) e testes.

Se já existe, proponha **variante com diferencial** (mais graves, mix, modo LED, menor CPU, 4 knobs), não
um clone redundante.

### 4.2 Fora do repositório (quando autorizado)

Boas fontes, em ordem:

1. **Service manual / esquema oficial** do fabricante (PDF), lista de peças, revisões.
2. **Datasheets** dos componentes (op-amp, diodo, transistor, VCA, BBD).
3. **Análises técnicas**: Electrosmash, circuitology, artigos de SPICE, patentes.
4. **Fóruns de DIY** (freestompboxes, diystompboxes, Tagboard) — use como pista, nunca como verdade única.
5. **Vídeos de teardown/medição** — para validar valores e versões.

Consultas típicas:

```text
<pedal> schematic pdf
<pedal> service manual
<pedal> circuit analysis
<pedal> clone schematic
<opamp> datasheet
<pedal> voltage measurements
```

Regras de pesquisa:

- **Cruze pelo menos duas fontes independentes**; anote divergências de revisão.
- Extraia **topologia + valores**, não “receita de clone”.
- Se só houver relato de fórum, marque como incerto.
- Não copie texto/código; escreva o modelo com suas palavras.
- Não redistribua esquema proprietário no repo; guarde só as conclusões e referências.

---

## 5. Do circuito ao DSP

| Parte do circuito | O que vira no DSP | Cuidados |
|---|---|---|
| Buffer de entrada / impedância | ganho e HPF de entrada | o carregamento muda o timbre; não ignore |
| Estágio de ganho (op-amp, `1 + Rf/Rg`) | ganho variável + filtros | potenciômetro é resistência, não “0..100” |
| Clipping (diodos no feedback/terra) | waveshaper `tanh`/diodo, assimétrico | oversample 4×/8×; DC blocker depois |
| Tone stack (TMB, BMP, TS) | biquads/one-poles interativos | os controles interagem; não são EQ independentes |
| Acoplamentos (caps) | HPF/DC blocker | constante de tempo e fase |
| Alimentação (9 V, charge pump 18 V) | headroom/limite | não deixe clipping digital antes do estágio |
| Buffer de saída / volume | ganho de saída | nível e impedância |
| Ruído/tolerância | ruído opcional, offset | não exagere; meça com o pedal |

Decisões:

- **Circuito real (DK)**: `src/sdk/wvdk.h`, netlist em `tools/circuits/drives.py`, header gerado em
  `src/blocks/circuits/`. Mais fiel, mais caro (≈117–130 k ciclos/bloco em drives).
- **Behavioral**: mais leve (≈30–60 k), mais fácil de ajustar; declare que é aproximado.
- **Oversampling**: use o padrão de `src/sdk/wvos.h` ou de um drive existente; não invente um novo sem medir.
- **Tone stack**: derive a resposta ou use biquads; valide com varredura de frequência.
- **Aliasing**: não linearidades geram harmônicos; 4× é o mínimo típico para drive.

---

## 6. Contrato do SDK

Leia `src/sdk/wvfx.h` inteiro. Resumo:

```c
struct wvfx_desc {
    uint32_t magic, abi;
    uint32_t id;                    /* WVFX_ID(menu, n) = 0x57MMnnnn */
    uint8_t menu, nparams, flags;
    const char *name, *category;
    const struct wvfx_param *params;
    uint32_t state_size, buffer_size;
    int  (*init)(void *, void *, const struct wvfx_env *, const float *);
    void (*process)(void *, const struct wvfx_io *);
    int  (*poll)(void *, const float *);
};
```

- `params`: até 15; `knob` 0..14; `def` dentro de `min..max`; `options` `"Off\0On\0"`; `unit` `"%.1f dB"`.
- `state_size` em OCRAM (rápido), `buffer_size` em SDRAM (delay/reverb).
- `init` recebe `env->rate`, `env->max_frames`, `env->slot`, `env->data` (IR/captura).
- `process` recebe `io->io` (estéreo intercalado), `io->frames`, `io->knobs`, `io->enabled`, `io->aux`,
  `io->send`, `io->ret`, `io->beat_ms`.
- `poll` roda no loop principal; use para recalcular coeficientes caros.
- `flags`: `0` normal; `WVFX_ENGINE`/`WVFX_REPLACE` são para built-ins especiais.

Regras de tempo real:

- sem `static` mutável; tabelas `const` ok;
- sem libm (`sinf`, `powf`, `tanhf`, `expf`); use `wvfx_exp2`, `wvfx_db`, `wvfx_log2`, `wvfx_coef`,
  `wvfx_clamp` ou approximations existentes (`st_expf` etc.);
- sem alocação, bloqueio, `printf`, flash ou USB em `process`;
- `state` não é zerado: inicialize tudo em `init`;
- cuidado com denormais e divisão por zero.

---

## 7. Implementação — receita

```bash
# 1. esqueleto
python3 tools/wvfx.py new "Meu Efeito" --menu DRV --category User --id 0xA001 \
    -o src/blocks/meu_efeito.c

# 2. editar params/state/init/process
# 3. compilar
python3 tools/wvfx.py build src/blocks/meu_efeito.c
```

Padrões:

- **Rampas**: `wvfx_ramp_step` por bloco para ganho/tom/volume; evita clique.
- **Bypass**: se `!io->enabled`, passe o sinal (ou deixe tail) com crossfade de 1 bloco.
- **DC blocker** depois de clipping assimétrico: `y = x - x1 + 0.995 y1` (ajuste a fc).
- **Soft clip**: rational/tanh approximation; meça THD e aliasing.
- **Tone stack**: coeffs em `poll` quando o knob muda; process só aplica.
- **Delay/reverb**: `buffer_size` e `buffer`; não coloque arrays grandes em `state`.
- **Circuito**: `drive_init/drive_process/drive_stale/drive_log/drive_rot` e `os4_*`; siga
  `src/blocks/green_drive.c`.

Antes de inventar, copie o **padrão** de um bloco existente e adapte. Exemplos:

- simples: `stereo_util.c`;
- sidechain: `gate_sc.c`;
- drive behavioral: `drives/blues_od.c`;
- drive por circuito: `green_drive.c` + `circuits/green.h`;
- delay/reverb: `delay.c`, `reverb.c`.

---

## 8. Verificação

### 8.1 Build

```bash
python3 tools/wvfx.py build src/blocks/meu_efeito.c
```

Confira: sem seções graváveis, id/menu/params/state corretos, tamanho razoável.

### 8.2 Testes e emulador

```bash
python3 tools/wvbuild.py host
build/host/waveod-tests blobs/QME-200_FW_USB_V1.2.2.bin
python3 tools/wvfx_emu.py out/fx/meu_efeito.elf <in.f32> <out.f32> --count 200
```

No Linux, o caminho completo (firmware + host + testes + update) é `python3 tools/run_linux.py all`; o
emulador ARM roda com `python3 tools/run_linux.py emu` e o Studio headless com `run_linux.py studio`.

- Saída do emulador **bit-exata** ao build PC (quando o teste existir).
- Bypass bit-exato; 32 e 64 frames; silêncio; ganho máximo; NaN/Inf; denormais.
- Circuito: `python3 tools/check_drives.py <nome> --quick` quando aplicável.

### 8.3 Medição no pedal

```bash
python3 tools/bench.py src/blocks/meu_efeito.c --watch
```

- `--blocks 1000`, `--cold`, `--bypass`; compare CRC (mesmo CRC = mesma saída).
- Estúdio: aba **Desempenho** → arquivo `.c`/`.elf` → **Vigiar**.
- Orçamento: 1 bloco = 1,45 ms = 870.748 ciclos; mantenha folga para o resto da cadeia. Drives de circuito
  ficam em ~117–130 k; DSP enxuto, ~30–60 k.
- Teste no preset real: `--profile` no Studio/bench para ver o pior bloco.

### 8.4 Instalação

```bash
python3 tools/wvfx.py lib out/wvlib.bin out/fx/meu_efeito.elf
python3 -m waveod_studio --web
# Efeitos → Instalar módulos… → out/fx/meu_efeito.elf
```

Built-in: firmware novo, gravado com `python3 tools/flash.py flash --jump --yes` (feche o Studio antes: a
porta USB é exclusiva e o `flash.py` responde "porta em uso" se outro programa a segura).

- Instala/remove sem atualizar firmware.
- Preset guarda o id; removido = **AUSENTE** e passa o sinal; reinstalar volta.
- Built-in: `src/engine/blocks.c` + `cmake/sources.cmake` + firmware + flash.

---

## 9. Falhas comuns

| Sintoma | Causa provável | Correção |
|---|---|---|
| Clique ao girar knob | parâmetro sem rampa | `wvfx_ramp_step` / crossfade |
| Aliasing/harshness | clipping sem oversampling | 4×/8× + filtro de decimação |
| DC offset | clipping assimétrico | DC blocker |
| “Não é o pedal” | modelo sem esquema/valores | pedir esquema, medir, ajustar |
| CPU estoura | processo caro por sample | `poll` para coeffs, circuito/DSP mais leve |
| Bypass muda o som | bypass não é identidade | passe seco ou tail correto |
| Estala no preset | `static` mutável | estado em `state` |
| Some no spillover | estado compartilhado | estado por instância |
| ID duplicado | id repetido | `--id` único |
| Nome não aparece | nome > 23 / categoria errada | corrigir descritor |
| Build recusa | seção gravável | remover `static` mutável |
| Texto de tela fixo no C do bloco | fora do catálogo | `T(MSG_...)` + `i18n.py gen`; nome/params continuam no descritor |
| CI falha em `i18n.py check --strict` | chave só em um idioma / gerado defasado | os 5 arquivos + `gen` |

### Racionalizações a evitar

| Pensamento | Realidade |
|---|---|
| “O nome já diz o circuito” | nome não é esquema; peça/valide |
| “Achei um clone no fórum” | uma fonte não é verdade; cruze |
| “Depois eu peço o esquema” | o modelo errado contamina params e som |
| “É só um TS, todo mundo sabe” | já existe Green Drive/Skreamer; defina o diferencial |
| “O usuário quer rápido” | retrabalho por modelo errado é mais lento |
| “Vou chamar pelo nome do pedal” | marca; use nome original e “inspirado em” |
| “Compilou, está pronto” | falta bench, bypass, 32/64, preset, pedal |

---

## 10. Definição de pronto

- [ ] Gate de descoberta respondido; esquema/pesquisa registrados (ou ausência declarada).
- [ ] Diferencial vs efeitos existentes claro.
- [ ] Nome ≤23, categoria, id único, params sem knob repetido.
- [ ] `wvfx.py build` limpo.
- [ ] i18n respeitado: nome/params fora do catálogo; se desenha tela, texto via `T(MSG_...)` e
      `python3 tools/i18n.py check --strict` (CI).
- [ ] Sem `static` mutável/libm/alocação em `process`.
- [ ] Bypass, rampas, DC, NaN/denormais, 32/64 frames.
- [ ] Bench com CRC e ciclos; orçamento aceito.
- [ ] Emulador/pedal; preset salva/carrega; instala/remove.
- [ ] Doc/comentário diz o que é modelado e o que é aproximado.
- [ ] Nenhuma marca de terceiro no nome/arquivo/commit.

## 11. Handoff

Entregue:

1. **O que é** e o que foi modelado (circuito × behavioral; fontes).
2. **Diferencial** e decisões de som.
3. **Arquivos** e comandos.
4. **Medições**: CRC, ciclos, orçamento, preset.
5. **O que ficou aproximado** e o que precisa de orelha/medição.
6. **Como instalar/remover**.
