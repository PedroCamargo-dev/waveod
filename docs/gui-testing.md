# Teste interativo do firmware antes de gravar na pedaleira

Dois spikes para testar o `.bin` com interface gráfica no Linux, sem precisar
da pedaleira física. Ambos são experimentais — teste os dois e escolha qual
evoluir.

## Abordagem A: `emu_gui.py` (Pygame + emulação ARM)

Roda o **.bin exato** que vai para a pedaleira dentro de uma janela Pygame,
usando o emulador Unicorn Cortex-M7 (`tools/emu.py`). Fidelidade binária
completa: mesmo código, mesmos periféricos, mesma memória.

### Pré-requisitos

```bash
pip3.12 install pygame      # pygame não compila no Python 3.15 ainda
```

### Uso

```bash
python3.12 tools/emu_gui.py [out/QME-200_waveod.bin] [--elf build/fw/waveod.elf] [--scale 2]
```

O boot leva ~30–60 s (emulação ARM é lenta). Depois disso a janela abre com
a tela do pedal renderizada em tempo real.

### Controles

| Entrada | Ação |
|---------|------|
| Mouse click/drag/hold | Toque na tela do pedal |
| Enter / Esc | MENU / EXIT |
| E / S / R / G | EFX / SAVE / DRUM / GLOBAL |
| T / X | CTRL / EXP (toe switch) |
| A B C D | Footswitches |
| Up / Down | BANK+ / BANK- |
| Left / Right | Encoder MENU |
| 1-2 / 3-4 / 5-6 | Knob 1 / 2 / 3 (down/up) |
| F1 / F2 | External footswitches |
| PgUp / PgDn | Expression pedal 1 |
| F9 | Alternar escala (1x/2x/3x) |
| F12 | Screenshot em `out/emu/` |
| Q | Sair |

### Limitações conhecidas

- **Performance:** ~30 FPS, limitado pela emulação ARM instruction-by-instruction.
- **Áudio:** Sem saída de áudio real (ALSA/JACK). O DSP roda internamente mas
  o som não sai pelos alto-falantes. Pode ser adicionado como fase 2.
- **Python 3.12:** pygame não compila no 3.15; use `python3.12` explicitamente.

---

## Abordagem B: `waveod-sim` com SDL2 (host C nativo)

Porta da janela Win32 (`host_window.c`) para SDL2, permitindo o comando
`window` no Linux. Roda o **código-fonte compilado nativamente** (não o .bin),
mas com LVGL real, DSP completo e resposta instantânea.

### Pré-requisitos

```bash
sudo dnf install SDL2-devel    # Fedora/RHEL
# ou: sudo apt install libsdl2-dev   # Debian/Ubuntu
```

### Build

```bash
cmake --preset host && cmake --build --preset host
```

O CMake detecta SDL2 via `pkg_check_modules` e inclui `host_window_sdl.c`
automaticamente no Linux. No Windows, usa `host_window.c` (Win32/GDI) como antes.

### Uso

```bash
./build/host/waveod-sim --fw out/QME-200_waveod.bin window
```

A janela abre imediatamente (boot nativo é instantâneo). Use o comando `window`
dentro de um script de comandos também:

```bash
./build/host/waveod-sim --fw out/QME-200_waveod.bin press:A wait:500 window
```

### Controles

Os mesmos bindings da versão Win32 original:

| Entrada | Ação |
|---------|------|
| Mouse click/drag/hold | Toque na tela |
| Scroll wheel | Encoder MENU (ou knob 1/2/3 se sobre os cards inferiores) |
| Enter / Esc | MENU / EXIT |
| E / S / R / G | EFX / SAVE / DRUM / GLOBAL |
| T / X | CTRL / EXP |
| A B C D | Footswitches |
| Up / Down | BANK+ / BANK- |
| Left / Right | Encoder MENU |
| 1-2 / 3-4 / 5-6 | Knob 1 / 2 / 3 |
| F1 / F2 | External footswitches |
| PgUp / PgDn | Expression pedal 1 |
| F5–F8 | Tema: Dark / Midnight / Carbon / Light |
| N | Tone 220 Hz on/off |
| F9 | Alternar escala (1x–4x) |
| F12 | Screenshot em `--out` |

### Limitações conhecidas

- **Não testa o .bin:** compila o código-fonte para x86. Bugs específicos do
  toolchain ARM, layout de memória ou linker não são capturados.
- **Linux apenas:** macOS precisa de ajustes menores (o guard é `__linux__`).

---

## Comparação

| Critério | A: emu_gui.py | B: waveod-sim SDL2 |
|----------|---------------|---------------------|
| Testa o .bin? | ✅ Sim, exatamente | ❌ Código-fonte nativo |
| Velocidade | ~30 FPS | 60 FPS |
| Boot time | 30–60 s | Instantâneo |
| Áudio real | ❌ | ✅ |
| Setup | `pip install pygame` | `dnf install SDL2-devel` |
| Linguagem | Python | C |

## Arquivos

| Arquivo | Descrição |
|---------|-----------|
| `tools/emu_gui.py` | Spike A: GUI Pygame sobre `emu.py` |
| `src/host/host_window_sdl.c` | Spike B: porta SDL2 do `host_window.c` |
| `src/host/host_window.c` | Original Win32 (stub removido no Linux) |
| `CMakeLists.txt` | Link condicional SDL2 no Unix |
| `cmake/sources.cmake` | Lista de fontes do host |