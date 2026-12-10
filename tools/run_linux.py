#!/usr/bin/env python3
"""
Script de execução do waveod no Linux

Este script automatiza todo o processo de build e teste do waveod no Linux:
- Compila o firmware (ATFE)
- Compila o host (simulador e testes)
- Executa os testes
- Gera o arquivo de update
- Testa o emulador

Uso:
    python3 tools/run_linux.py all
    python3 tools/run_linux.py fw
    python3 tools/run_linux.py host
    python3 tools/run_linux.py test
    python3 tools/run_linux.py package
    python3 tools/run_linux.py emu
    python3 tools/run_linux.py studio
    python3 tools/run_linux.py ports
    python3 tools/run_linux.py flash [--jump|--force] [--yes]
"""

import os
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(ROOT, 'build')
OUT = os.path.join(ROOT, 'out')
BLOBS = os.path.join(ROOT, 'blobs')

def log(msg):
    print(f"\n{'='*60}\n{msg}\n{'='*60}", flush=True)

def run(cmd, **kwargs):
    """Executa um comando e mostra a saída"""
    print(f"\n$ {cmd if isinstance(cmd, str) else ' '.join(cmd)}", flush=True)
    result = subprocess.run(cmd, cwd=ROOT, **kwargs)
    if result.returncode != 0:
        print(f"\n❌ Comando falhou com código {result.returncode}", flush=True)
        sys.exit(1)
    return result

def build_firmware():
    """Compila o firmware com ATFE"""
    log("📦 Compilando o firmware (ATFE - Arm Toolchain for Embedded)")
    
    # Verificar se ATFE está disponível
    atfe_root = os.environ.get('ATFE_ROOT') or os.path.expanduser('~/tools/ATfE-23.1.0-Linux-x86_64')
    if not os.path.exists(atfe_root):
        print(f"⚠️  ATFE_ROOT não encontrado em {atfe_root}")
        print("Defina a variável ATFE_ROOT ou instale o ATFE")
        return False
    
    # Configurar e compilar
    run(['cmake', '--preset', 'fw'])
    run(['cmake', '--build', '--preset', 'fw'])
    
    elf = os.path.join(BUILD, 'fw', 'waveod.elf')
    if not os.path.exists(elf):
        print(f"❌ Firmware não gerado: {elf}")
        return False
    
    print(f"✅ Firmware compilado: {elf}")
    return True

def build_host():
    """Compila o simulador e testes"""
    log("📦 Compilando o host (simulador e testes - clang)")
    
    # Verificar se clang está disponível
    result = subprocess.run(['which', 'clang'], capture_output=True, text=True)
    if result.returncode != 0:
        print("⚠️  clang não encontrado no PATH")
        print("Instale com: sudo dnf install -y clang")
        return False
    
    # Configurar e compilar
    run(['cmake', '--preset', 'host'])
    run(['cmake', '--build', '--preset', 'host'])
    
    sim = os.path.join(BUILD, 'host', 'waveod-sim')
    tests = os.path.join(BUILD, 'host', 'waveod-tests')
    
    if not os.path.exists(sim) or not os.path.exists(tests):
        print(f"❌ Binários do host não encontrados")
        return False
    
    print(f"✅ Host compilado: {sim}, {tests}")
    return True

def run_tests(timeout=900):
    """Executa os testes unitários (suíte DSP completa; demora alguns minutos em CPU host).

    Sem argumento de firmware a suíte roda apenas os testes puros (store/tuner/editor/midi/DSP);
    com o firmware da blobs/ os testes de biblioteca, presets, loader e spills também rodam.
    """
    log("🧪 Executando os testes unitários")

    tests = os.path.join(BUILD, 'host', 'waveod-tests')
    if not os.path.exists(tests):
        print("❌ Testes não compilados. Execute: python3 tools/run_linux.py host")
        return False

    fw = os.path.join(BLOBS, 'QME-200_FW_USB_V1.2.2.bin')
    if not os.path.exists(fw):
        print(f"❌ Firmware não encontrado: {fw}")
        return False

    # Executar testes com timeout generoso (a suíte DSP é pesada e só imprime no final)
    start = time.time()
    print(f"\nExecutando: {tests} {fw}", flush=True)
    try:
        result = subprocess.run([tests, fw], cwd=ROOT, timeout=timeout)
    except subprocess.TimeoutExpired as e:
        print(f"❌ Testes excederam {timeout}s (processo interrompido)")
        return False

    elapsed = time.time() - start
    print(f"\n⏱️  Testes concluídos em {elapsed:.1f} segundos")
    print(f"Resultado: código {result.returncode}")

    return result.returncode == 0

def package_firmware():
    """Gera o arquivo de update .bin"""
    log("📦 Gerando o arquivo de update (FRMW)")
    
    base = os.path.join(BLOBS, 'QME-200_FW_USB_V1.2.2.bin')
    elf = os.path.join(BUILD, 'fw', 'waveod.elf')
    out = os.path.join(OUT, 'QME-200_waveod.bin')
    
    if not os.path.exists(base) or not os.path.exists(elf):
        print(f"❌ Arquivos necessários não encontrados")
        print(f"   Base: {base}")
        print(f"   ELF:  {elf}")
        return False
    # a stale ELF packed once already shipped the old firmware: the sources must not be newer than it
    newest = max(os.path.getmtime(os.path.join(dp, f))
                 for dp, _, fs in os.walk(os.path.join(ROOT, 'src')) for f in fs
                 if os.path.splitext(f)[1] in ('.c', '.h', '.S'))
    if os.path.getmtime(elf) < newest:
        print(f"❌ O firmware está mais velho que as fontes: python3 tools/run_linux.py fw")
        return False
    
    run(['python3', 'tools/mkfw.py', base, out])
    print(f"✅ Update gerado: {out}")
    return True

def test_emulator():
    """Testa o emulador ARM"""
    log("🎮 Testando o emulador ARM")
    
    update_bin = os.path.join(OUT, 'QME-200_waveod.bin')
    if not os.path.exists(update_bin):
        print("❌ Update não gerado. Execute: python3 tools/run_linux.py package")
        return False
    
    os.makedirs(os.path.join(OUT, 'emu'), exist_ok=True)
    
    # Testar boot
    print(f"\nExecutando emulador com: {update_bin}", flush=True)
    run(['python3', 'tools/emu.py', update_bin, 'shot:boot'], timeout=120)
    
    # Testar com áudio
    print(f"\nExecutando emulador com áudio...", flush=True)
    run(['python3', 'tools/emu.py', update_bin, 'audio:50', 'shot:test_audio'], timeout=120)
    
    print(f"✅ Emulador testado com sucesso")
    return True

def test_studio(timeout=400):
    """Testa o waveod Studio de ponta-a-ponta, sem GUI: o transporte do Studio (EmuTransport)
    + o protocolo (Pedal.info) contra o pedal emulado no emulador ARM.

    A interface web (pywebview) é verificada apenas como dependência instalada e UI gerada;
    abrir a janela exige um display e não faz sentido num teste headless.
    """
    log("🖥️  Testando o waveod Studio (headless: EmuTransport + Pedal no emulador ARM)")

    update_bin = os.path.join(OUT, 'QME-200_waveod.bin')
    if not os.path.exists(update_bin):
        print("❌ Update não gerado. Execute: python3 tools/run_linux.py package")
        return False

    # Dependências de runtime
    for pkg, hint in (('webview', 'pip install pywebview'),):
        r = subprocess.run([sys.executable, '-c', f'import {pkg}'], capture_output=True, text=True)
        print(f"   {pkg}: {'instalado' if r.returncode == 0 else f'AUSENTE ({hint})'}")
    r = subprocess.run([sys.executable, '-c', "import ctypes; ctypes.CDLL('libasound.so.2')"],
                       capture_output=True, text=True)
    print(f"   ALSA rawmidi (libasound): {'ok' if r.returncode == 0 else 'AUSENTE (sudo dnf install alsa-lib)'}")
    print('   (python-rtmidi agora é opcional: só o plano B do transporte MIDI)')

    # UI pré-compilada (waveod_studio/web/index.html) — gerada por: cd studio/ui && npm install && npm run build
    import waveod_studio
    web_index = os.path.join(os.path.dirname(waveod_studio.__file__), 'web', 'index.html')
    print(f"   UI web em {web_index}: {'ok' if os.path.exists(web_index) else 'AUSENTE (rode o build do ui)'}")

    # Transporte MIDI: o rawmidi é o que grava o firmware; não precisa de pedal para estes testes
    print("\nTestando o transporte rawmidi (sem pedal)...", flush=True)
    r = subprocess.run([sys.executable, 'studio/tests/test_rawmidi.py'], cwd=ROOT)
    if r.returncode != 0:
        print("❌ Testes do transporte rawmidi falharam")
        return False
    print("✅ Transporte rawmidi ok")

    # End-to-end: o próprio transporte do Studio fala com o pedal emulado
    code = (
        "import sys; sys.path.insert(0, 'tools')\n"
        "from waveod_studio.emulated import EmuTransport\n"
        "from waveod_studio.protocol import Pedal, NotWaveod\n"
        f"t = EmuTransport({os.path.relpath(update_bin, ROOT)!r})\n"
        "p = Pedal(None, transport=t, timeout=30)\n"
        "info = p.info()\n"
        "assert info.get('version'), info\n"
        "print('INFO do pedal emulado: protocol=%s presets=%s version=%s' % "
        "(info['protocol'], info['presets'], info['version']))\n"
        "print('STUDIO-EMU-OK')\n"
    )
    print(f"\nExecutando o teste end-to-end (boot do emulador ~2 min; tempo total < {timeout}s)...", flush=True)
    r = subprocess.run([sys.executable, '-u', '-c', code], cwd=ROOT, timeout=timeout)
    ok = r.returncode == 0
    if ok:
        print("✅ Teste de fumaça do Studio passou (EmuTransport + Pedal.info no emulador)")
    else:
        print(f"❌ Falhou com código {r.returncode}")
    return ok

def list_ports():
    """Lista as portas MIDI disponíveis"""
    log("🔌 Listando portas MIDI disponíveis")
    
    result = subprocess.run(['python3', 'tools/flash.py', 'ports'], cwd=ROOT, capture_output=True, text=True)
    if result.returncode == 0:
        print(result.stdout)
    else:
        print(f"⚠️  {result.stderr}")
    return result.returncode == 0

def main():
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(0)
    
    cmd = sys.argv[1]
    
    if cmd == 'all':
        print("🚀 Executando o pipeline completo do waveod no Linux")
        
        if not build_firmware():
            sys.exit(1)
        if not build_host():
            sys.exit(1)
        if not run_tests():
            sys.exit(1)
        if not package_firmware():
            sys.exit(1)
        if not test_emulator():
            sys.exit(1)
        
        print(f"\n{'='*60}")
        print(f"✅ Pipeline completo concluído com sucesso!")
        print(f"{'='*60}")
        print(f"\nArquivos gerados:")
        print(f"  Firmware:  build/fw/waveod.elf")
        print(f"  Simulador: build/host/waveod-sim")
        print(f"  Testes:    build/host/waveod-tests")
        print(f"  Update:    out/QME-200_waveod.bin")
        print(f"  Emulador:  out/emu/boot.png, out/emu/test_audio.png")
        
        print(f"\nPróximos passos:")
        print(f"  1. Instalar dependências: sudo dnf install -y alsa-lib")
        print(f"  2. Instalar estúdio: pip3 install -e studio")
        print(f"  3. Rodar estúdio: python3 -m waveod_studio --web")
        print(f"  4. Gravar no pedal: python3 tools/flash.py flash --jump --yes")
    
    elif cmd == 'fw':
        build_firmware()
    
    elif cmd == 'host':
        build_host()
    
    elif cmd == 'test':
        run_tests()
    
    elif cmd == 'package':
        if not build_firmware():
            sys.exit(1)
        if not package_firmware():
            sys.exit(1)
    
    elif cmd == 'emu':
        test_emulator()
    
    elif cmd == 'studio':
        test_studio()
    
    elif cmd == 'ports':
        list_ports()

    elif cmd == 'flash':
        result = subprocess.run([sys.executable, 'tools/flash.py', 'flash'] + sys.argv[2:], cwd=ROOT)
        sys.exit(result.returncode)

    else:
        print(f"❌ Comando desconhecido: {cmd}")
        print(__doc__)
        sys.exit(1)

if __name__ == '__main__':
    main()
