#!/usr/bin/env python3
"""Captura o bootloader do Matribox 2 Pro (QME-200) e faz o flash completo.

Por que existe: em update mode o bootloader re-enumeriza o USB e só escuta o
protocolo de update por uma janela. Se o pedal é ligado *depois* de abrir a
porta, a janela pode fechar antes do flash começar. Este driver inverte a ordem:
ele fica *aguardando* o bootloader (aguentando o pedal estar desligado) e, no
momento em que o bootloader responde, dispara a transferência.

Reaproveita a implementação de referência (a mesma do editor Windows):
  studio/waveod_studio/usb/qmeupdate.py  -> wait_bootloader + flash

Uso:
  python3 tools/boot_flash.py out/QME-200_waveod.bin --port Matribox --timeout 120 --yes

Sequência física (faça *durante* a espera):
  1. Desligue o pedal (tire o USB).
  2. Segure a combinação de footswitches que entra em update/recovery.
  3. Ligue o pedal (conecte o USB) *mantendo* a combinação por uns 3 s.
  4. O bootloader sobe e escuta; quando responder, este script transfere o .bin.
"""
import argparse
import sys
import time

# O pacote waveod_studio (htmidI + qmeupdate) precisa estar importável.
sys.path.insert(0, 'studio')
from waveod_studio.usb import qmeupdate as qu          # noqa: E402
from waveod_studio.usb import htmidi                    # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('fw', help='arquivo .bin (ex.: out/QME-200_waveod.bin)')
    ap.add_argument('--port', default='Matribox',
                    help='nome do pedal, hw:C,D,S ou número do cartão (padrão: Matribox)')
    ap.add_argument('--timeout', type=float, default=120.0,
                    help='janela total para capturar o bootloader, em segundos (padrão: 120)')
    ap.add_argument('--trace', help='escreve cada mensagem neste arquivo')
    ap.add_argument('--yes', action='store_true', help='não pedir confirmação')
    a = ap.parse_args()

    try:
        img = qu.Image.load(a.fw)
    except qu.FirmwareError as ex:
        raise SystemExit('%s: %s' % (a.fw, ex))
    print(img.describe())
    print('A atualização regrava as quatro seções, inclusive o Bank: os presets do pedal serão substituídos.')
    if not a.yes:
        if input('Continuar? [s/N] ').strip().lower() not in ('s', 'sim', 'y', 'yes'):
            return

    trace = open(a.trace, 'w', encoding='utf-8') if a.trace else None
    t0 = time.time()

    def log(text):
        if trace:
            trace.write('%9.3f %s\n' % (time.time() - t0, text))
            trace.flush()
        if not text.startswith('->'):
            print(text, flush=True)

    print('\nAguardando o bootloader por até %.0f s…' % a.timeout)
    print('  > agora: desligue o pedal, segure a combinação de footswitches e ligue-o.')
    try:
        port = qu.wait_bootloader(a.port, timeout=a.timeout, log=log)
    except qu.UpdateError as ex:
        if trace:
            trace.close()
        print('\n' + str(ex))
        return 1
    if port is None:
        if trace:
            trace.close()
        print('o pedal não voltou em modo de atualização na janela de %.0f s' % a.timeout)
        return 1

    print('\nbootloader detectado: iniciando a transferência…')
    t1 = time.time()
    last = [0]

    def progress(done, total):
        now = time.time()
        if now - last[0] > 0.25 or done == total:
            last[0] = now
            rate = done / max(now - t1, 1e-3)
            print('\r%5.1f%%  %d/%d pacotes  %4.0f s restantes' % (
                100 * done / max(total, 1), done, total, (total - done) / max(rate, 1e-3)), end='', flush=True)

    try:
        qu.flash(port, img, progress, log)
    finally:
        if trace:
            trace.close()
    print('\nconcluído em %.0f s: o pedal reinicia no firmware novo' % (time.time() - t1))
    return 0


if __name__ == '__main__':
    sys.exit(main())
