#!/usr/bin/env python3
"""src/module/modules.def -> src/module/api.S, api.ld, vars.ld, modules.mk, image.ld and modules.h.

    python tools/mkapi.py            write them
    python tools/mkapi.py --check    fail when they are out of date (make check)
    python tools/mkapi.py --same     an app's source changed, but nothing people need an update for: keep its version

src/module/appver.txt keeps each app's version with a checksum of its source: when the source changes and the version
doesn't, both commands above say so.

The system has one jump per function at a fixed address, so a module built against any system runs on every system
with the same major number and enough functions (docs/PATCH-UPDATE.md).
"""
import os
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIR = os.path.join(ROOT, 'src', 'module')
API_FN, API_FN_END = 0x01E06080, 0x01E06800    # 4 bytes each: room for 480
VARS, VARS_LEN = 0x00014000, 0x200             # the start of the system's .data
MODS, MODS_END = 0x01E39000, 0x01E52000
RUN, RUN_END = 0x01E42000, 0x01E46000          # the run slot (module/shelf.h): between the small ones and the big ones
UNIT = 0x800
RAM, RAM_SHARED, RAM_END = 0x0002A900, 0x600, 0x0002BDC0
FLAGS = {'radio': 0, 'bt': 1, 'hidden': 2, 'mode': 64}   # mode: a radio app that offers a mode for MODULATION (map.h MOD_F_MODE)
NOTE = 'made by tools/mkapi.py from modules.def: do not edit'


def parse(text):
    d = {'major': 0, 'fn': [], 'to': {}, 'var': [], 'module': []}
    for ln in text.splitlines():
        w = ln.split('#')[0].split()
        if not w:
            continue
        if w[0] == 'major':
            d['major'] = int(w[1])
        elif w[0] == 'fn':
            n, _, to = w[1].partition('=')   # fn NAME=TARGET: the modules' NAME is the system's TARGET
            d['fn'].append(n)
            d['to'][n] = to or n
        elif w[0] == 'var':
            d['var'].append((w[1], int(w[2])))
        elif w[0] == 'gap':
            d['module'].append({'gap': True, 'id': None, 'units': int(w[1]), 'ram': int(w[2])})
        elif w[0] == 'module':
            name, mid, sec, ram, df, fl, ver = w[1:8]
            hi, lo = (int(x) for x in ver.split('.'))
            assert 0 < hi < 256 and 0 <= lo < 256, name + ': version'
            d['module'].append({'name': name, 'id': int(mid), 'units': int(sec), 'ram': int(ram), 'def': df,
                                'flags': FLAGS[fl], 'ver': hi << 8 | lo, 'more': [] if w[8] == '-' else w[8:]})
        else:
            raise SystemExit('modules.def: ' + ln)
    real = [m for m in d['module'] if 'gap' not in m]
    assert len(set(d['fn'])) == len(d['fn']) and len({m['id'] for m in real}) == len(real)
    # the small ones (one unit of 2 KB, two to a 4 KB sector) from the start up, the others (whole sectors) from the end
    # down, so a new module at the end of the list moves none of those before it
    at, top, ram = MODS, MODS_END, RAM + RAM_SHARED
    for m in d['module']:
        n = m['units']
        if n <= 1:
            m['at'] = at
            at += n * UNIT
        else:
            assert n % 2 == 0, m['name'] + ': 1 unit or an even number'
            top -= n * UNIT
            m['at'] = top
        if m['ram']:
            m['ram_at'], m['ram_len'] = ram, (m['ram'] + 7) & ~7
            ram += m['ram_len']
        elif 'gap' not in m:
            m['ram_at'], m['ram_len'] = RAM, RAM_SHARED
            m['flags'] |= 4
    d['module'] = real
    if at > RUN or top < RUN_END:
        raise SystemExit('modules.def: too many module units')
    if ram > RAM_END:
        raise SystemExit('modules.def: too much module RAM (%d over)' % (ram - RAM_END))
    if API_FN + 4 * len(d['fn']) > API_FN_END:
        raise SystemExit('modules.def: too many functions')
    va = VARS
    d['vaddr'] = []
    for n, size in d['var']:
        d['vaddr'].append((n, va, size))
        va += (size + 3) & ~3
    if va > VARS + VARS_LEN:
        raise SystemExit('modules.def: too many variables')
    return d

ENUM = {'FM': 'FMRADIO'}   # the module ids' names (MOD_x): FM would be the modulation's MOD_FM (radio.h)


def files(d):
    count = len(d['fn'])
    out = {}
    s = ['/* %s */' % NOTE, '\t.section .api,"ax"']
    for n in d['fn']:
        s += ['\t.balign 4', '\tgoto %s' % d['to'][n]]
    s += ['/* a function this build leaves out: a module calling it gets 0 back */', '\t.section .text.api_none,"ax"']
    for n in d['fn']:
        if n not in ('memcpy', 'memset'):
            s += ['\t.weak %s' % d['to'][n], '%s:' % d['to'][n]]
    s += ['\tr0 = 0', '\trts', '']
    out['api.S'] = '\n'.join(s)
    s = ['/* %s: the system as the modules see it */' % NOTE, 'API_MAJOR = %d;' % d['major'], 'API_COUNT = %d;' % count]
    s += ['%s = 0x%08X;' % (n, API_FN + 4 * i) for i, n in enumerate(d['fn'])]
    s += ['%s = 0x%08X;' % (n, a) for n, a, _ in d['vaddr']]
    out['api.ld'] = '\n'.join(s) + '\n'
    out['sysapi.ld'] = '/* %s */\n__api = 0x%08X;\n' % (NOTE, d['major'] << 16 | count)
    s = ['/* %s: the variables modules use, at the start of .data (src/firmware.ld) */' % NOTE]
    for n, a, size in d['vaddr']:
        s.append('. = __data_start + 0x%X; KEEP(*(.data.%s .bss.%s .sdata.%s .sbss.%s))' % (a - VARS, n, n, n, n))
    s.append('. = __data_start + 0x%X;' % VARS_LEN)
    out['vars.ld'] = '\n'.join(s) + '\n'
    s = ['# %s' % NOTE, '# the modules: where each is linked, its sources and its switch', 'MODULE_LIST :=', 'MODULE_SRC :=']
    for m in d['module']:
        n, swt = m['name'], m['def']
        s += ['', 'MODULE_SRC += src/app/%s.c %s' % (n, ' '.join(m['more'])),
              'ifneq ($(ENABLE_APP_%s),0)' % swt, 'MODULE_LIST += %s' % n, 'endif',
              '$(BUILD)/mod/%s.elf: MOD_ARGS := --defsym=APP_DEF=APP_%s --defsym=APP_AT=0x%08X --defsym=APP_UNITS=%d '
              '--defsym=APP_RAM=0x%08X --defsym=APP_RAM_LEN=%d --defsym=APP_ID=%d --defsym=APP_FLAGS=%d --defsym=APP_VER=0x%04X'
              % (n, swt, m['at'], m['units'], m['ram_at'], m['ram_len'], m['id'], m['flags'], m['ver']),
              ('$(BUILD)/mod/%s.elf: $(BUILD)/src/app/%s.o %s' % (n, n, ' '.join('$(BUILD)/%so' % x[:-1] for x in m['more']))).rstrip()]
    out['modules.mk'] = '\n'.join(s) + '\n'
    s = ['/* %s: the whole app slot: core, system, modules (map.h). The rest of the slot stays 0xFF. */' % NOTE,
         'SECTIONS {', '  .core 0x01E00100 : { *core*.bin(.data) }', '  .system 0x01E06000 : { *system*.bin(.data) }']
    s += ['  .m_%s 0x%08X : { *mod/%s.bin(.data) }' % (m['name'], m['at'], m['name']) for m in sorted(d['module'], key=lambda m: m['at'])]
    s += ['  ASSERT(SIZEOF(.core) <= 0x5F00, "the core is too big")',
          '  ASSERT(SIZEOF(.system) <= 0x33000, "the system is too big: leave something out (features.mk)")', '}']
    out['image.ld'] = '\n'.join(s) + '\n'
    s = ['/* %s */' % NOTE, '#ifndef MODULE_MODULES_H', '#define MODULE_MODULES_H', '',
         '#define API_MAJOR %du' % d['major'], '#define API_COUNT %du' % count, 'enum {']
    s += ['	MOD_%s = %d,' % (ENUM.get(m['def'], m['def']), m['id']) for m in d['module']]
    s += ['};', "#define MOD_RAM        0x%08Xu   /* the modules' RAM: the shared area, then each one's own */" % RAM,
          '#define MOD_RAM_SHARED 0x%Xu' % RAM_SHARED, '#define MOD_RAM_END    0x%08Xu' % RAM_END, '', '#endif']
    out['modules.h'] = '\n'.join(s) + '\n'
    return out


def ver_text(v):
    return '%d.%d' % (v >> 8, v & 255)


def sources(m):
    c = 0
    for p in ['src/app/%s.c' % m['name']] + m['more']:
        with open(os.path.join(ROOT, p), 'rb') as f:
            c = zlib.crc32(f.read().replace(b'\r\n', b'\n'), c)
    return c


def versions(d, check, same):
    """appver.txt against the sources. -> 1 when an app changed under the same version"""
    path, old, bad, lines = os.path.join(DIR, 'appver.txt'), {}, 0, []
    if os.path.exists(path):
        for ln in open(path, encoding='utf-8'):
            w = ln.split()
            if len(w) == 3 and w[0] != '#':
                old[w[0]] = (w[1], w[2])
    for m in d['module']:
        ver, crc = ver_text(m['ver']), '%08X' % sources(m)
        was = old.get(m['name'])
        if was and was[0] == ver and was[1] != crc and not same:
            print("%s: the app's source changed but its version is still %s: raise it in modules.def (and say what is new in "
                  "web/lib/appinfo.js), then run python tools/mkapi.py; or --same if nobody needs an update for it" % (m['name'], ver))
            bad, crc = 1, was[1]
        elif check and was != (ver, crc):
            print('appver.txt is out of date: run python tools/mkapi.py')
            bad = 1
        lines.append('%s %s %s\n' % (m['name'], ver, crc))
    if not check:
        with open(path, 'w', encoding='utf-8', newline='\n') as f:
            f.write("# made by tools/mkapi.py: each app's version and the CRC32 of its source\n" + ''.join(lines))
    return bad


def main():
    d = parse(open(os.path.join(DIR, 'modules.def'), encoding='utf-8').read())
    bad = 0
    for name, text in files(d).items():
        p = os.path.join(DIR, name)
        old = None
        if os.path.exists(p):
            with open(p, encoding='utf-8', newline='') as f:
                old = f.read().replace('\r\n', '\n')
        if old == text:
            continue
        if '--check' in sys.argv:
            print('%s is out of date: run python tools/mkapi.py' % p)
            bad = 1
        else:
            with open(p, 'w', encoding='utf-8', newline='\n') as f:
                f.write(text)
            print('wrote', os.path.relpath(p, ROOT))
    return versions(d, '--check' in sys.argv, '--same' in sys.argv) or bad


if __name__ == '__main__':
    sys.exit(main())
