"""Rasterize the UI fonts (Barlow Semi Condensed, SIL OFL 1.1) into LVGL C fonts.

Needs Node.js (runs lv_font_conv through npx). Output: src/ui/fonts/*.c, then commit them, so that a
normal build does not need Node.

    python tools/mkfonts.py [font_name ...]
"""
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SRC = os.path.join(ROOT, 'assets', 'fonts', 'src')
OUT = os.path.join(ROOT, 'src', 'ui', 'fonts')
CONV = 'lv_font_conv@1.5.3'

TEXT = '0x20-0x7E,0xA0-0xFF,0x2013,0x2212'
HERO = '0x20,0x2D,0x30-0x39,0x41-0x5A'
NOTE = '0x23,0x2D,0x41-0x47'                         # tuner: note letters, sharp, dash
BACK = TEXT + ',0x2039'                              # + the back chevron (top bar, hints)
STENCIL = '0x30-0x39,0x41-0x44'                     # the preset's number: bank digits and the key letter
LETTERS = '0x41-0x44'                                # the homes' big key letters

# name, weight, size, ranges, file (default: BarlowSemiCondensed-<weight>.ttf)
FONTS = [
    ('font_label_14', 'SemiBold', 14, BACK),
    ('font_tag_15', 'Bold', 15, TEXT),
    ('font_body_16', 'Medium', 16, TEXT),
    ('font_value_20', 'SemiBold', 20, BACK),
    ('font_value_26', 'SemiBold', 26, TEXT),
    ('font_letter_26', 'Bold', 26, TEXT),
    ('font_title_40', 'SemiBold', 40, TEXT),
    ('font_hero_76', 'Bold', 76, HERO),
    ('font_note_140', 'Bold', 140, NOTE),
    ('font_letter_44', 'SemiBold', 44, LETTERS),
    ('font_stencil_30', 'Regular', 30, STENCIL, 'SairaStencilOne-Regular.ttf'),
    ('font_stencil_76', 'Regular', 76, STENCIL, 'SairaStencilOne-Regular.ttf'),
]


def main():
    only = sys.argv[1:]
    npx = shutil.which('npx') or shutil.which('npx.cmd')
    if not npx:
        sys.exit('npx (Node.js) not found')
    os.makedirs(OUT, exist_ok=True)
    for spec in FONTS:
        name, weight, size, ranges = spec[:4]
        if only and name not in only:
            continue
        ttf = os.path.join(SRC, spec[4] if len(spec) > 4 else 'BarlowSemiCondensed-%s.ttf' % weight)
        out = os.path.join(OUT, name + '.c')
        cmd = [npx, '--yes', CONV, '--font', ttf, '-r', ranges, '--size', str(size), '--bpp', '4',
               '--format', 'lvgl', '--no-compress', '--lv-include', 'lvgl.h', '--lv-font-name', name, '-o', out]
        subprocess.run(cmd, check=True)
        to_sdram(out)
        print('%s: %s %dpx' % (name, weight, size))


SDRAM = '#include "platform/sdram_code.h"'


def to_sdram(path):
    """the font's tables to SDRAM, not ITCM: only the main loop draws text (platform/sdram_code.h); the pragma
    goes after the lvgl.h include block"""
    s = open(path, encoding='utf-8', newline='').read()
    if SDRAM in s:
        return
    i = s.index('lvgl.h')
    k = s.index('\n', s.index('#endif', i)) + 1
    nl = '\r\n' if '\r\n' in s[:k] else '\n'
    open(path, 'w', encoding='utf-8', newline='').write(s[:k] + SDRAM + nl + s[k:])


if __name__ == '__main__':
    main()
