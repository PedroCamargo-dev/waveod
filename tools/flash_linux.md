# Gravar o firmware waveod no Matribox 2 Pro (QME-200) — Linux nativo 🇧🇷

## ✅ Ferramenta: `tools/flash.py`

Grava o firmware **real** (`out/QME-200_waveod.bin`) via USB-MIDI, sem Windows, sem Wine e sem
`python-rtmidi`. O transporte é o **ALSA rawmidi direto** (`hw:3,0,0`), o mesmo que gravou os 25.264
pacotes do firmware completo; o `python-rtmidi` (sequenciador) ficou só como plano B.

```bash
# Requisito: ALSA (libasound)
sudo dnf install -y alsa-lib          # Fedora
# ou: sudo apt install -y libasound2  # Debian/Ubuntu

# Gravar o firmware real (sem argumento, usa out/QME-200_waveod.bin)
python3 tools/flash.py flash --yes
```

---

## 🎯 Como gravar

### 1. Verifique o firmware

```bash
python3 tools/flash.py check
```

Saída esperada:
```
QME-200_waveod.bin  V122, 4.3 MB
  MCU (app)       1.8 MB
  IR (cabinets)   252 KB
  Bank (presets)  256 KB
  DSP (efeitos)   2.0 MB
```

### 2. Conecte o Matribox 2 Pro

1. Ligue o pedal na **fonte DC 9 V/1000 mA** (o USB sozinho não alimenta a parte de potência).
2. Conecte o cabo USB.
3. Verifique a porta e o modo:

```bash
python3 tools/flash.py ports
python3 tools/flash.py probe
```

- App rodando: `...: app (modo normal)`
- Bootloader: `...: modo de atualização (bootloader)`

### 3. Grave

```bash
# Pedal no app: reinicia no bootloader e grava
python3 tools/flash.py flash --jump --yes

# Pedal já no bootloader
python3 tools/flash.py flash --yes

# Já no bootloader, mas o probe não o reconhece
python3 tools/flash.py flash --force --yes
```

> ⚠️ **Atenção:** o `--yes` pula a confirmação. A gravação leva ~6 minutos (25 mil pacotes a ~73
> pacotes/s) e regrava as quatro seções, inclusive o **Bank** — os presets do pedal são substituídos.
> Não desconecte o cabo até o pedal reiniciar.

---

## 📋 Comandos úteis

| Comando | Descrição |
|---------|-----------|
| `check [arquivo]` | Verifica a validade do firmware |
| `ports` | Lista as portas rawmidi (com o `hw:` escolhido) |
| `probe` | Diz se o pedal está no app ou no bootloader |
| `jump` | Pede ao app que reinicie no bootloader |
| `flash [arquivo] --jump` | Reinicia no bootloader e grava |
| `flash [arquivo] --force` | Grava mesmo sem o probe reconhecer o bootloader |
| `flash [arquivo] --trace LOG` | Guarda cada mensagem enviada/recebida |

---

## 🔧 Entrar no bootloader manualmente (se necessário)

Se o pedal não estiver com o app respondendo:

1. **Desligue o pedal**
2. **Mantenha pressionados DRUM + EFX**
3. **Ligue o pedal mantendo os botões por 3 segundos**
4. **Solte** — o pedal estará no bootloader

Se o bootloader não aparecer nem assim, o caminho de recuperação comprovado é o software oficial no
Windows/macOS; depois volte para o `tools/flash.py`.

---

## 🧪 Testar sem pedal

O firmware completo também roda no emulador ARM:

```bash
python3 tools/run_linux.py emu
python3 tools/emu.py out/QME-200_waveod.bin "press:EFX" "audio:100" "shot:real"
```

O Studio pode rodar com o emulador:

```bash
python3 -m waveod_studio --web --emu out/QME-200_waveod.bin
```

---

## ❌ Problemas comuns

| Problema | Solução |
|----------|---------|
| "porta do pedal não encontrada" | Confira `python3 tools/flash.py ports`; veja se o cartão do pedal está em `/proc/asound/cards` |
| "sem permissão" no `hw:` | Entre no grupo `audio` (`sudo usermod -aG audio $USER`) e faça login de novo |
| O probe não vê o bootloader | Use `--force` se tiver certeza de que o pedal está em update/recovery |
| A gravação reinicia no meio | Use USB 2.0 direto na placa (sem hub), outro cabo, e mantenha a fonte DC ligada |
| Presets perdidos | Normal — o Bank é regravado |

---

## 📝 Notas técnicas

- **Protocolo**: SysEx MIDI (`F0 ... F7`), o mesmo do editor oficial.
- **Transporte**: ALSA rawmidi direto (`hw:C,0,0`), sem sequenciador e sem `python-rtmidi`.
- **Firmware**: `out/QME-200_waveod.bin` (FRMW, QME-200, V122).
- **Tamanho**: ~4,3 MB, 25.264 pacotes.
- **Tempo**: ~6 minutos.
- **Porta**: autodetectada pelo nome `Matribox`/`QME`/`Sonicake`.
