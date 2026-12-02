"""Build fwports' adapter (adapter.c, adapter_tab.c) once into fwports/fwports/adapter_blob.py: the code bytes, the
offsets of its absolute words (each an address inside the blob, relocated against the code region) and where its
entry points and its table are. Only the maintainers run this (it needs the Arm Toolchain for Embedded, like
tools/wvfx.py); fwports itself needs no compiler.

    python fwports/adapter/gen.py
"""
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import wvbuild                                                      # noqa: E402
import wvfx                                                         # noqa: E402

OUT = os.path.join(ROOT, 'fwports', 'fwports', 'adapter_blob.py')
ABS32 = {2, 38}


def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        sys.exit('failed: %s\n%s%s' % (' '.join(cmd), r.stdout, r.stderr))


def main():
    tmp = os.path.join(ROOT, 'out', 'fwports', 'adapter')
    os.makedirs(tmp, exist_ok=True)
    objs = []
    for src in ('adapter.c', 'adapter_tab.c'):
        o = os.path.join(tmp, src[:-2] + '.o')
        run([wvbuild.atfe('clang'), '-c', os.path.join(HERE, src), '-o', o] + wvfx.CFLAGS)
        objs.append(o)
    linked = os.path.join(tmp, 'adapter.elf')
    run([wvbuild.atfe('ld.lld'), '-T', os.path.join(HERE, 'adapter.ld'), '--emit-relocs', '--gc-sections', '-static',
         '-o', linked] + objs)
    b = open(linked, 'rb').read()
    shoff, = struct.unpack_from('<I', b, 32)
    shnum, shstrndx = struct.unpack_from('<HH', b, 48)
    secs = [struct.unpack_from('<10I', b, shoff + 40 * i) for i in range(shnum)]
    so = secs[shstrndx][4]
    names = [b[so + s[0]:b.index(b'\0', so + s[0])].decode() for s in secs]
    text = secs[names.index('ER_IROM')]
    code = b[text[4]:text[4] + text[5]]
    st, strt = secs[names.index('.symtab')], secs[names.index('.strtab')]
    syms = {}
    for j in range(st[5] // 16):
        no, value, size, info, other, shndx = struct.unpack_from('<IIIBBH', b, st[4] + 16 * j)
        n = b[strt[4] + no:b.index(b'\0', strt[4] + no)].decode()
        if n:
            syms[n] = value
    relocs = []
    for i, s in enumerate(secs):
        if s[1] != 9 or secs[s[7]][0] != text[0]:
            continue
        for j in range(s[5] // 8):
            P, info = struct.unpack_from('<II', b, s[4] + 8 * j)
            t = info & 0xff
            if t in ABS32:
                relocs.append(P)
            elif t not in wvfx.PC_REL:
                sys.exit('adapter: relocation type %d at %#x' % (t, P))
    for need in ('fwp_init', 'fwp_process', 'fwp_tab'):
        if need not in syms:
            sys.exit('adapter: no %s' % need)
    with open(OUT, 'w', encoding='utf-8', newline='\n') as f:
        f.write('"""fwports\' adapter, built by fwports/adapter/gen.py from adapter.c (do not edit): the code, the offsets '
                'of its\nabsolute words (addresses inside the code, relocated against the code region), its entry points '
                'and its table."""\n')
        f.write('CODE = bytes.fromhex(\n')
        h = code.hex()
        for i in range(0, len(h), 96):
            f.write('    %r\n' % h[i:i + 96])
        f.write(')\n')
        f.write('RELOCS = %r\n' % sorted(relocs))
        f.write('INIT = %#x\nPROCESS = %#x\nTABLE = %#x\n' % (syms['fwp_init'], syms['fwp_process'], syms['fwp_tab']))
        f.write('STATE_SIZE = 20                 # struct fwp_state\n')
    print('%s: %d bytes, %d absolute words, init %#x process %#x table %#x' % (
        OUT, len(code), len(relocs), syms['fwp_init'], syms['fwp_process'], syms['fwp_tab']))


if __name__ == '__main__':
    main()
