"""fwports (experimental): effects of a sibling pedal's firmware as blocks of waveod's (docs/fwports.md).

    python -m fwports                                   the window
    python -m fwports --dev                             the window, the page from Vite's dev server (cd ui; npm run dev)
    python -m fwports list FIRMWARE.bin                 the firmware's effects: which are new to the QME-200
    python -m fwports convert FIRMWARE.bin -o DIR [--only NAME ...] [--no-check]
                                                        the new ones (or the named) as DIR/<Name>.elf, checked bit
                                                        for bit against the original in the emulator; install them
                                                        from waveod Studio's Efeitos tab
    python -m fwports ids FIRMWARE.bin ...              maintainers: give the new effects numbers in data/ids.json
    python -m fwports selftest                          exit 0 when Capstone and Unicorn work (the packaged app's
                                                        check, .github/workflows/release.yml)

Firmware files it knows (the exact update files: the modules are linked to addresses of that version):
GP-200 V1.8.2, Matribox II (QME-100) V1.3.0. Needs capstone and unicorn (pip install capstone unicorn).
"""
import argparse
import sys


def selftest():
    """Capstone reads, and Unicorn runs, one Thumb instruction: movs r0, #42; 0 when both did their part"""
    from capstone import Cs, CS_ARCH_ARM, CS_MODE_THUMB, CS_MODE_MCLASS
    from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB
    from unicorn.arm_const import UC_ARM_REG_R0
    code = bytes((42, 0x20))
    ins = [(i.mnemonic, i.op_str) for i in Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS).disasm(code, 0x1000)]
    uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
    uc.mem_map(0x1000, 0x1000)
    uc.mem_write(0x1000, code)
    uc.emu_start(0x1000 | 1, 0x1000 + len(code))
    r0 = uc.reg_read(UC_ARM_REG_R0)
    print('capstone: %s; unicorn: r0 = %d' % (ins, r0))
    return 0 if ins == [('movs', 'r0, #0x2a')] and r0 == 42 else 1


def main(argv=None):
    a = list(sys.argv[1:] if argv is None else argv)
    if not a or a[0].startswith('--'):
        from fwports import app
        return app.main(a)
    ap = argparse.ArgumentParser(prog='python -m fwports', description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    p = sub.add_parser('list')
    p.add_argument('firmware')
    p = sub.add_parser('convert')
    p.add_argument('firmware')
    p.add_argument('-o', '--out', required=True)
    p.add_argument('--only', nargs='+', metavar='NAME')
    p.add_argument('--no-check', action='store_true')
    p = sub.add_parser('ids')
    p.add_argument('firmware', nargs='+')
    sub.add_parser('selftest')
    o = ap.parse_args(a)
    if o.cmd == 'selftest':
        return selftest()
    from fwports import firmware as F
    from fwports import job
    try:
        if o.cmd == 'list':
            s = job.scan(o.firmware)
            print('%s %s: %d effects' % (s['recipe'], s['version'], len(s['effects'])))
            for e in s['effects']:
                print('  %-9s %-4s %-18s %-14s %s  %s' % (e['status'], e['menu'] or '-', e['name'], e['category'], e['id'],
                                                         e['why']))
            return 0
        if o.cmd == 'ids':
            from fwports import convert as C
            ids = set()
            for fn in o.firmware:
                r, ef = F.effects(open(fn, 'rb').read())
                ids |= {x['id'] for x in ef if x['status'] == 'new'}
            print('%d added to data/ids.json' % C.update_ids(ids))
            return 0
        s = job.scan(o.firmware)
        ids = None
        if o.only:
            want = {n.lower() for n in o.only}
            ids = {int(e['id'], 16) for e in s['effects'] if e['name'].lower() in want}
            missing = want - {e['name'].lower() for e in s['effects'] if int(e['id'], 16) in ids}
            if missing:
                print('not in the firmware: %s' % ', '.join(sorted(missing)), file=sys.stderr)
        recs = job.convert(o.firmware, o.out, ids, check=not o.no_check, log=lambda t: print(t, flush=True))
        bad = [r for r in recs if r['status'] != 'ok']
        print('%d made, %d failed: %s' % (len(recs) - len(bad), len(bad), o.out))
        return 1 if bad else 0
    except F.FirmwareError as ex:
        print(ex, file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
