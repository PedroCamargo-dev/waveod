# Executar o waveod no Linux - Guia Completo 🇧🇷

## 🎯 Opções Disponíveis

O waveod é um firmware para o Matribox 2 Pro, mas pode ser executado de **três formas no Linux**:

| Opção | O que faz | Requer pedal? | Interface |
|-------|-----------|---------------|-----------|
| **1. Emulador** | Firmware completo roda em software | Não | Simulador de console |
| **2. Studio + Emulador** | Editor com firmware emulado | Não | Janela web |
| **3. Studio + Pedal** | Editor com Matribox real | Sim | Janela web |

---

## 📦 O que já funciona no Linux

| Componente | Status | Notas |
|------------|--------|-------|
| **Firmware (ARM)** | ✅ Funciona | Compila com ATfE-23.1.0-Linux |
| **Host (sim/testes)** | ✅ Funciona | CMake preset `host` |
| **Emulador** | ✅ Funciona | 120s para boot completo |
| **Studio (Python)** | ✅ Funciona | `waveod-studio` editável |
| **Studio Web UI** | ✅ Funciona | Svelte + Vite → `waveod_studio/web/` |
| **PyWebview** | ✅ Funciona | Interface gráfica |
| **Rawmidi (ALSA)** | ✅ Funciona | Transporte padrão do pedal (`hw:` direto, sem sequenciador) |
| **Flash (rawmidi)** | ✅ Funciona | Firmware real completo — 25.264 pacotes em ~6 min |
| **Run Linux** | ✅ Funciona | Orquestrador completo |

**Dependências instaladas:**
- Python 3.15 (com tkinter)
- ATfE-23.1.0-Linux em `/home/pedrocamargo/tools/`
- Node.js + npm (para UI)
- `waveod-studio` (editável)
- `alsa-lib` (rawmidi; o `python-rtmidi` é opcional, só plano B)
- `pywebview`

---

## 🚀 Orquestrador Rápido

Para executar **tudo** de uma vez:

```bash
cd /home/pedrocamargo/projects/waveod
python3 tools/run_linux.py all
```

Isso executa: `fw` → `host` → `test` → `package` → `emu` → `studio`

### Subcomandos Individuais

```bash
# Somente firmware
python3 tools/run_linux.py fw

# Somente host (simulador + testes)
python3 tools/run_linux.py host

# Executar testes
python3 tools/run_linux.py test

# Gerar pacote de update
python3 tools/run_linux.py package

# Testar emulador
python3 tools/run_linux.py emu

# Testar Studio (headless)
python3 tools/run_linux.py studio
```

---

## ✅ Opção 1: Emulador de Firmware

O emulador roda o firmware completo no Linux, incluindo efeitos:

```bash
cd /home/pedrocamargo/projects/waveod

# Boot básico + screenshot
python3 tools/emu.py out/QME-200_waveod.bin shot:boot

# Testar com efeitos de áudio
python3 tools/emu.py out/QME-200_waveod.bin \
    "press:EFX" "wait:200" \
    "turn:MENU:3" "wait:200" \
    "audio:100" "shot:firmware_emu.png"
```

**O que o emulador mostra:**
- Tela de boot do firmware (~120s)
- Todos os efeitos (DSP) funcionando
- Áudio em tempo real
- Menus e navegação
- Screenshots das telas

---

## ✅ Opção 2: Waveod Studio + Emulador (Interface Gráfica)

Executa o editor web com o firmware emulado, **sem precisar do pedal físico!**

### Passo 1: Verificar dependências

```bash
cd /home/pedrocamargo/projects/waveod

# Python 3.15 (padrão) já tem tkinter
python3 --version  # deve ser 3.15.x

# waveod-studio editável instalado
python3 -c "import waveod_studio; print(waveod_studio.__file__)"

# UI web compilada
ls -la waveod_studio/web/index.html
```

### Passo 2: Compilar interface web (se necessário)

```bash
cd studio/ui
npm install
npm run build
cd ../..
```

### Passo 3: Executar com emulador

```bash
cd /home/pedrocamargo/projects/waveod

# Modo 1: Janela web (precisa pywebview) - RECOMENDADO
python3 -m waveod_studio --web --emu out/QME-200_waveod.bin

# Modo 2: Navegador (desenvolvimento)
# Em outro terminal:
cd studio/ui
npm run dev
# No navegador: http://localhost:5173

# Modo 3: Tkinter (se disponível)
python3 -m waveod_studio --emu out/QME-200_waveod.bin
```

### O que aparece na interface:
- **GRID**: Tela de edição de preset (2x6 blocks)
- **PRESETS**: Lista dos 240 presets
- **EFEITOS**: Efeitos instalados no pedal
- **NAM**: Slots de Clone
- **PEDAL**: Informações do firmware
- **IRs**: Impulse Responses

---

## ✅ Opção 3: Waveod Studio + Matribox Real

Usa o pedal físico conectado via USB-MIDI.

### Preparação

```bash
# 1. Instalar a dependência MIDI (ALSA rawmidi)
sudo dnf install -y alsa-lib          # Fedora
# ou: sudo apt install -y libasound2  # Debian/Ubuntu

# 2. Verificar se o pedal é detectado
python3 tools/flash.py ports

# 3. Conectar o Matribox 2 Pro via USB
#    Pressione EFX no pedal

# 4. Testar conexão
python3 tools/flash.py probe
```

### Executar o Studio

```bash
cd /home/pedrocamargo/projects/waveod

# Com o pedal conectado:
python3 -m waveod_studio

# Ou modo web:
python3 -m waveod_studio --web
```

### O que o Studio permite:

| Aba | O que faz |
|-----|-----------|
| **Grid** | Editar a cadeia de efeitos (série, paralelo, dual L/R) |
| **Presets** | Gerenciar os 240 slots de presets |
| **Efeitos** | Instalar/remover módulos `.elf` |
| **NAM** | Gerenciar os 10 slots Clone |
| **Controles** | Editar tabela de footswitches e MIDI |
| **IRs** | Carregar IRs de cabines |
| **Bateria** | Gerenciar ritmos (20 slots) |
| **Global** | Equalizador, calibração de pedais |
| **Pedal** | Atualizar firmware, testar latência |

---

## 🔧 Atualizando o Matribox (via Linux)

Para gravar o **firmware real** (`out/QME-200_waveod.bin`) no pedal:

```bash
cd /home/pedrocamargo/projects/waveod

# Verificar firmware
python3 tools/flash.py check

# Conectar pedal
python3 tools/flash.py probe

# Pedal no app: reinicia no bootloader e grava
python3 tools/flash.py flash --jump --yes

# Pedal já no bootloader
python3 tools/flash.py flash --yes
```

> ⚠️ **Atenção:** O `--yes` pula a confirmação. O processo leva ~6 minutos e regrava as quatro seções,
> inclusive o Bank (os presets do pedal são substituídos). Mantenha a fonte DC 9 V ligada.

---

## 🐛 Correção Aplicada: htmidi.py

**Problema:** O editor protocol estava usando `F0 7E 48` (Universal SysEx) em vez de `F0 21 25 4D 50` (Midi Protocol).

**Correção:** 
- `packets()` agora gera: `F0 21 25 4D 50 00 00 <cs> <flag> <len_lo> <len_hi> <off_lo> <off_hi> <nibbles> F7`
- `Reassembler.feed()` lê nos offsets corretos (`p[3:5] == b'MP'`, `flag=p[8]`, `total=p[9]|p[10]<<7`, etc.)

**Validado:** 
- Round-trip test: ✅ Passa
- Emulador INFO: ✅ Responde `WVOD` protocolo=14 presets=240
- `qmeupdate.py` (flashing) continua usando `F0 7E 48` Universal SysEx (correto para bootloader)

---

## 📦 Arquivos do firmware

| Arquivo | Descrição |
|---------|-----------|
| `out/QME-200_waveod.bin` | Firmware completo waveod (4,3 MB) |
| `build/fw/waveod.elf` | Aplicação ARM compilada |
| `build/host/library.bin` | Biblioteca de efeitos do host |
| `out/fx/` | Módulos `.elf` opcionais (instaláveis pela aba Efeitos) |

---

## ❓ Problemas Comuns

| Problema | Causa | Solução |
|----------|-------|---------|
| `No module named waveod_studio` | Python errado | Use `python3 -m waveod_studio` (3.15) |
| `tkinter not found` | Tk não instalado | Use `--web` ou instale `python3-tkinter` |
| `No MIDI ports` | Pedal não conectado | Verifique USB, pressione EFX |
| `Port in use` | Outro programa usa MIDI | Feche editor original |
| `web page not found` | UI não compilada | Execute `npm install && npm run build` |
| `NotWaveod` no emulador | Bug no htmidi.py | Já corrigido; veja "Correção Aplicada" |

---

## 🚀 Resumo Rápido

Para **testar o firmware real agora no Linux** (sem pedal):

```bash
# Emulador rápido:
python3 tools/emu.py out/QME-200_waveod.bin \
    "press:EFX" "wait:200" \
    "turn:MENU:3" "wait:200" \
    "audio:50" \
    "shot:firmware_test.png"

# Studio web com emulador:
python3 -m waveod_studio --web --emu out/QME-200_waveod.bin
```

Para **gravar no Matribox real**:
```bash
python3 tools/flash.py flash --jump --yes
```

Para **executar tudo de uma vez**:
```bash
python3 tools/run_linux.py all
```
