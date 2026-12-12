#!/usr/bin/env python3.12
"""
Spike: GUI interativa para o emulador ARM do waveod (Abordagem A).
pygame requer Python 3.12 (não compila no 3.15 ainda).

Roda o .bin do firmware dentro de uma janela Pygame com mouse/teclado
simulando os controles da pedaleira. Testa o binário exato que vai
para o hardware.

Uso:
    python3 tools/emu_gui.py [out/QME-200_waveod.bin] [--elf build/fw/waveod.elf] [--scale 2]

Controles:
    Mouse           toque na tela do pedal (click, drag, hold)
    Enter           MENU (push)
    Esc             EXIT
    E / S / R / G   EFX / SAVE / DRUM / GLOBAL
    T / X           CTRL / EXP (toe switch)
    A B C D         footswitches
    Up / Down       BANK+ / BANK-
    Left / Right    encoder MENU
    1-2 / 3-4 / 5-6 knob 1 / 2 / 3 (down/up)
    F1 / F2         external footswitches
    PgUp / PgDn     expression pedal 1
    F9              toggle scale (1x/2x/3x)
    F12             screenshot
    Q               quit
"""
import argparse
import os
import sys
import time

# Ensure tools/ is on the path so we can import emu
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import pygame
from emu import Board

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DISPLAY_W, DISPLAY_H = 480, 272

# Button bitmask mapping (matches emu.py BUTTONS)
BUTTON_MAP = {
    pygame.K_RETURN: 'MENU', pygame.K_ESCAPE: 'EXIT',
    pygame.K_e: 'EFX', pygame.K_s: 'SAVE', pygame.K_r: 'DRUM',
    pygame.K_g: 'GLOBAL', pygame.K_t: 'CTRL', pygame.K_x: 'EXP',
    pygame.K_a: 'A', pygame.K_b: 'B', pygame.K_c: 'C', pygame.K_d: 'D',
    pygame.K_UP: 'UP', pygame.K_DOWN: 'DOWN',
    pygame.K_F1: 'FS1', pygame.K_F2: 'FS2',
}

ENCODER_KEYS = {
    pygame.K_LEFT: ('MENU', -1), pygame.K_RIGHT: ('MENU', 1),
    pygame.K_1: ('K1', -1), pygame.K_2: ('K1', 1),
    pygame.K_3: ('K2', -1), pygame.K_4: ('K2', 1),
    pygame.K_5: ('K3', -1), pygame.K_6: ('K3', 1),
}

BUTTON_BITS = {
    'MENU': 31, 'EXIT': 24, 'EFX': 25, 'SAVE': 26, 'DRUM': 27,
    'GLOBAL': 28, 'CTRL': 29, 'EXP': 30, 'A': 21, 'B': 20,
    'C': 23, 'D': 22, 'UP': 17, 'DOWN': 16, 'FS1': 16, 'FS2': 22,
}

# Encoder indices matching emu.py ENCODERS
ENC_IDX = {'MENU': 0, 'K1': 1, 'K2': 2, 'K3': 3}


class EmuGUI:
    def __init__(self, fw_path, elf_path, scale=2):
        self.scale = scale
        self.board = Board(fw_path, elf_path)
        self.audio_phase = 0
        self.running = True
        self.touching = False
        self.pot_value = 2048  # mid travel for EXP1

        pygame.init()
        self._resize_window()
        pygame.display.set_caption('waveod emu-gui — testing .bin interactively')
        self.clock = pygame.time.Clock()

    def _resize_window(self):
        w = DISPLAY_W * self.scale
        h = DISPLAY_H * self.scale
        self.surface = pygame.display.set_mode((w, h))

    def handle_events(self):
        for event in pygame.event.get():
            if event.type == pygame.QUIT:
                self.running = False
                return

            if event.type == pygame.KEYDOWN:
                if event.key == pygame.K_q:
                    self.running = False
                    return
                if event.key == pygame.K_F9:
                    self.scale = (self.scale % 3) + 1
                    self._resize_window()
                    continue
                if event.key == pygame.K_F12:
                    path = os.path.join(ROOT, 'out', 'emu', f'shot_{int(time.time())}.png')
                    os.makedirs(os.path.dirname(path), exist_ok=True)
                    from emu import png
                    png(path, self.board.screen())
                    print(f'Screenshot: {path}')
                    continue
                if event.key == pygame.K_PAGEUP:
                    self.pot_value = min(4095, self.pot_value + 256)
                    self.board.pots['EXP1'] = self.pot_value
                    continue
                if event.key == pygame.K_PAGEDOWN:
                    self.pot_value = max(0, self.pot_value - 256)
                    self.board.pots['EXP1'] = self.pot_value
                    continue
                if event.key in BUTTON_MAP:
                    name = BUTTON_MAP[event.key]
                    bit = BUTTON_BITS[name]
                    self.board.buttons &= ~(1 << bit)  # active low
                if event.key in ENCODER_KEYS:
                    enc_name, delta = ENCODER_KEYS[event.key]
                    self.board.enc[ENC_IDX[enc_name]] += delta

            if event.type == pygame.KEYUP:
                if event.key in BUTTON_MAP:
                    name = BUTTON_MAP[event.key]
                    bit = BUTTON_BITS[name]
                    self.board.buttons |= (1 << bit)  # release

            if event.type == pygame.MOUSEBUTTONDOWN and event.button == 1:
                mx, my = event.pos
                x = mx // self.scale
                y = my // self.scale
                x = max(0, min(DISPLAY_W - 1, x))
                y = max(0, min(DISPLAY_H - 1, y))
                self.touching = True
                self.board.touch.report(True, x, y)

            if event.type == pygame.MOUSEBUTTONUP and event.button == 1:
                self.touching = False
                self.board.touch.report(False, 0, 0)

            if event.type == pygame.MOUSEMOTION and self.touching:
                mx, my = event.pos
                x = mx // self.scale
                y = my // self.scale
                x = max(0, min(DISPLAY_W - 1, x))
                y = max(0, min(DISPLAY_H - 1, y))
                self.board.touch.report(True, x, y)

    def update_screen(self):
        rgb = self.board.screen()
        # Convert RGB bytes to a pygame surface
        img = pygame.image.frombytes(rgb, (DISPLAY_W, DISPLAY_H), 'RGB')
        if self.scale != 1:
            img = pygame.transform.scale(img, (DISPLAY_W * self.scale, DISPLAY_H * self.scale))
        self.surface.blit(img, (0, 0))
        pygame.display.flip()

    def run(self):
        print('Booting firmware... (this takes ~30-60s in emulation)')
        # Boot: run enough ms for the firmware to initialize
        self.board.run_ms(3000)
        # Run a few audio blocks to get DMA going
        for _ in range(10):
            self.board.audio_block(self.audio_phase)
            self.audio_phase += 1

        print('Ready! Use mouse to touch, keyboard for buttons/knobs.')
        print('Q=quit F9=scale F12=screenshot')

        target_fps = 30
        ms_per_frame = 1000 // target_fps

        while self.running:
            self.handle_events()

            # Run emulated time proportional to real time
            self.board.run_ms(ms_per_frame)

            # Run an audio block every ~1.45ms of emulated time (64 frames at 44100 Hz)
            self.board.audio_block(self.audio_phase)
            self.audio_phase += 1

            self.update_screen()
            self.clock.tick(target_fps)

        pygame.quit()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('fw', nargs='?', default=os.path.join(ROOT, 'out', 'QME-200_waveod.bin'),
                    help='firmware .bin file')
    ap.add_argument('--elf', default=os.path.join(ROOT, 'build', 'fw', 'waveod.elf'),
                    help='ELF with symbols')
    ap.add_argument('--scale', type=int, default=2, choices=[1, 2, 3],
                    help='display scale factor')
    args = ap.parse_args()

    if not os.path.exists(args.fw):
        print(f'Firmware not found: {args.fw}')
        print('Build it first: python3 tools/run_linux.py package')
        sys.exit(1)
    if not os.path.exists(args.elf):
        print(f'ELF not found: {args.elf}')
        print('Build it first: python3 tools/run_linux.py fw')
        sys.exit(1)

    gui = EmuGUI(args.fw, args.elf, args.scale)
    gui.run()


if __name__ == '__main__':
    main()