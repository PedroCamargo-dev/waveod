# MOD port on top of the fork

Este branch parte do `main` do fork (waveod 0.3.0 + trabalho próprio) e adiciona o que o
pacote MOD v1.0 traz de **novo e autocontido**, sem sobrescrever a base do fork.

## O que entrou

| Caminho | O que é |
|---|---|
| `tools/elfgen/` | Gerador de ELFs do MOD: 34 presets em C, 39 presets FAUST/Guitarix (`.dsp`), suporte a Airwindows (`airwindows.py` + `aw_shim`), UI e verificador ARM M7 |
| `tools/elfgen.py` | Entrada de linha de comando do gerador |
| `tools/fwemu/`, `tools/eq_file_helper.py`, `tools/gen_mrn.py`, `tools/gen_mrv.py` | Ferramentas auxiliares do MOD |
| `src/sdk/wvfx_math.h` | Header de matemática do SDK usado pelos presets |
| `src/host/live_host.c` | Host de edição ao vivo do MOD |
| `android/waveod-mirror/` | Fonte completo do APK **WaveOD Mirror** (Java, `AndroidManifest.xml`, `res/`, `build.sh`, keystore) |

> O cliente Android fala o **protocolo 17 do fork** e o stream delta foi portado:
> espelha por `CMD_WV_SCREEN_DELTA 0x1F000030` (tiles RGB565+RLE) e cai em
> `CMD_WV_SCREEN 0x1F000021` se o firmware não responder.

> O `waveod-main` do MOD também altera ~112 arquivos existentes (UI do pedal, Studio
> "Obsidian", temas, dual L/R, copy/paste). Esses arquivos são baseados no 0.2.2 e
> conflitam com o 0.3.0 + o seu fork; por isso **não** foram aplicados em massa aqui.
> Eles estão preservados inteiros no branch `mod-source`.

## O que falta portar (feature por feature)

- Sistema de temas do pedal (`theme.c/h`: BLUE-DARK, VIVO, CONTRASTE, SNOW, COLORFULL).
- Tela de configurações com o tema e o `home_page` juntos.
- UI "Obsidian / Realistic Pedalboard" do Studio (GearFaceplate, GearKnob, PresetSidebar,
  cena exportada, paleta).
- Dual L/R (IN / FX Return / AUX IN por canal), copy/paste de bloco e multi-select.
- Alterações de engine/model (route, chain, preset format) do MOD.

## Delta de tela (portado)

- `CMD_WV_SCREEN_DELTA 0x1F000030` em `src/editor/server.h` e `wv_msgs.c`.
- Tiles de 16×16 (grade 30×17 = 510), RGB565 + RLE, com hash por tile.
- `link_set_fast()` em `link.c/h`: libera o burst USB durante o stream.
- O app Android usa o delta por padrão e cai em `CMD_WV_SCREEN 0x1F000021`
  se o firmware não responder.

## Lab Effects

Os 15 `lab_*.elf` não têm fonte neste pacote (nem no `waveod-main`). Continuam
disponíveis apenas como binário no release anterior.

## Validação feita neste branch

```text
cmake --preset host && cmake --build --preset host         ok
build/host/waveod-tests blobs/QME-200_FW_USB_V1.2.2.bin    2115 checks, 0 failed
cmake --preset fw && cmake --build --preset fw            ok
cd studio/ui && npm ci && npm run build                    ok
cd studio/ui && npm run check                              0 errors
```

## Como gerar os ELFs

```bash
python tools/elfgen.py --help
```

Os presets ficam em `tools/elfgen/presets_c/` (C) e `tools/elfgen/presets_dsp/`
(FAUST/Guitarix). O gerador também aceita plugins Airwindows (MIT).

## Como compilar o APK

O `build.sh` foi escrito para macOS (Homebrew). No Linux, ajuste `JAVA_HOME` e `SDK`
para o seu JDK 17+ e Android SDK/build-tools (34+), depois:

```bash
cd android/waveod-mirror && ./build.sh
```

O APK sai em `android/WaveOD_Mirror.apk`.
