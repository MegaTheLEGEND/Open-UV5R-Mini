"""Speed for the emulator: pi32v2-isa's simulator works every operand out anew and asks `inspect` for its model's
signature at every instruction. Here both are worked out once, and the common instructions become small Python functions
of their own (compiled once per address). Every other one still goes to the simulator's model.

EMU_CHECK=1 in the environment: each of those functions is checked against the model as it runs (slow; run it after a
change here: EMU_CHECK=1 python emu/boot_chain.py --isa ../pi32v2-isa --ticks 60).
"""
import atexit
import hashlib
import os
import pickle
import re
import struct

M = 0xFFFFFFFF
RETS = 0x07FFFFFE
RAM_END = 0x40000
REL = {'eq': '==', 'ne': '!=', 'ge': '>=', 'lt': '<', 'gt': '>', 'le': '<='}
NZ = 'cpu.flags = cpu.flags & 3 | r >> 28 & 8 | (0 if r else 4)'
SUM = 'cpu.flags = r >> 28 & 8 | (0 if r else 4) | s >> 31 & 2 | ((a ^ r) & (b ^ r)) >> 31'


def speed_up(sim):
    """The simulator's own slow spots, remembered (its files stay as they are)."""
    ck = sim.check
    if getattr(ck, 'remembered', False):
        return
    ck.remembered = True
    takes, ops, texts = {}, {}, {}
    takes0, ops0, text0 = ck.takes_state, ck.operands, sim.codec.format

    def takes_state(fn):
        t = takes.get(fn)
        if t is None:
            t = takes[fn] = takes0(fn)
        return t

    def operands(insn, raw):                     # raw is the decoder's own, kept by it (and here): its id stays its
        e = ops.get(id(raw))
        if e is None or e[0] is not raw or e[1] is not insn:
            e = ops[id(raw)] = (raw, insn, ops0(insn, raw))
        return e[2]

    def text(insn, raw):
        e = texts.get(id(raw))
        if e is None or e[0] is not raw or e[1] is not insn:
            e = texts[id(raw)] = (raw, insn, text0(insn, raw))
        return e[2]
    ck.takes_state, ck.operands, sim.codec.format = takes_state, operands, text


def _saved(name, key):
    p = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'build', 'emu-cache', name)
    try:
        with open(p, 'rb') as f:
            k, v = pickle.load(f)
        return p, v if k == key else None
    except Exception:    # noqa: BLE001  none yet, or of another version
        return p, None


def _save(p, key, v):
    try:
        os.makedirs(os.path.dirname(p), exist_ok=True)
        tmp = '%s.%d' % (p, os.getpid())
        with open(tmp, 'wb') as f:
            pickle.dump((key, v), f)
        os.replace(tmp, p)
    except OSError:                              # another run is writing it
        pass


def quick_table():
    """The decoding of an instruction's bytes, kept in build/emu-cache between runs (a decode takes about a
    millisecond). Made anew when pi32v2-isa's table or decoder changes."""
    from pi32v2isa import codec, table
    if getattr(codec, 'kept', None) is not None:
        return
    d, h = os.path.dirname(os.path.abspath(codec.__file__)), hashlib.sha256()
    files = [os.path.join(d, 'codec.py'), os.path.join(d, 'table.py')]
    for r, _, names in os.walk(os.path.join(os.path.dirname(d), 'isa')):
        files += [os.path.join(r, n) for n in names if n.endswith('.toml')]
    for f in sorted(files):
        with open(f, 'rb') as x:
            h.update(x.read())
    p, got = _saved('decode', h.hexdigest())
    kept = codec.kept = got or {}
    had, decode0 = len(kept), codec.decode

    def decode(tab, data, *more):
        if more:
            return decode0(tab, data, *more)
        data = bytes(data)
        e = kept.get(data)
        if e is not None:
            return tab.by_id(e[0]), dict(e[1]), e[2]
        r = decode0(tab, data)
        if r is not None:
            kept[data] = (r[0].id, dict(r[1]), r[2])
        return r
    codec.decode = decode
    atexit.register(lambda: len(kept) > had and _save(p, h.hexdigest(), kept))


def rlist(k):
    return list(range(k, 4)) if k < 4 else list(range(4, k + 1))


def extend(v, size, signed):
    if not signed:
        return v
    top = 0x80 if size == 1 else 0x8000
    return '((%s ^ %#x) - %#x) & 0xFFFFFFFF' % (v, top, top)


LOGIC = {                                        # the result r; N and Z follow it, C and V stay
    'and.rr': 'R[{d}] & R[{s}]', 'or.rr': 'R[{d}] | R[{s}]', 'xor.rr': 'R[{d}] ^ R[{s}]', 'not.rr': 'R[{s}] ^ 0xFFFFFFFF',
    'and.rrr': 'R[{s}] & R[{t}]', 'or.rrr': 'R[{s}] | R[{t}]', 'xor.rrr': 'R[{s}] ^ R[{t}]',
    'and.invbit': 'R[{r}] & {b}', 'or.bit': 'R[{r}] | {b}', 'xor.bit': 'R[{r}] ^ {b}',
    'and.modimm.rri': 'R[{s}] & {n}', 'and.nmodimm.rri': 'R[{s}] & {n}', 'or.modimm.rri': 'R[{s}] | {n}',
    'xor.modimm.rri': 'R[{s}] ^ {n}', 'mul.rr': 'R[{d}] * R[{s}] & 0xFFFFFFFF', 'mul.rrr': 'R[{s}] * R[{t}] & 0xFFFFFFFF',
    'ext.b0.u': 'R[{s}] & 0xFF', 'ext.b0.s': '((R[{s}] & 0xFF ^ 0x80) - 0x80) & 0xFFFFFFFF',
    'ext.l.u': 'R[{s}] & 0xFFFF', 'ext.l.s': '((R[{s}] & 0xFFFF ^ 0x8000) - 0x8000) & 0xFFFFFFFF',
}
ADD = {'add.rrr': ('d', 'a', 'b'), 'add.rrr.l': ('r', 's', 't'), 'add.rr': ('d', 'd', 's'), 'add.rri': ('d', 's', 'n'),
       'add.modimm.rri': ('r', 's', 'n'), 'add.s14.rri': ('r', 's', 'n'), 'add.ri.neg7': ('r', 'r', 'n'),
       'add.ri.u5': ('r', 'r', 'n'), 'add.ri.u5_hi': ('r', 'r', 'n'), 'add.ri.u6_hi': ('r', 'r', 'n')}
SUB = {'sub.rrr': ('d', 'a', 'b'), 'sub.rrr.l': ('r', 's', 't'), 'sub.modimm.rri': ('r', 's', 'n')}
SIXTEEN = {'ld.bu', 'ld.hu', 'st.b', 'st.h', 'ld.bu.pi', 'ld.hu.pi', 'ld.w.pi', 'st.b.pi', 'st.h.pi', 'st.w.pi',
           'ld.bu.pin', 'ld.hu.pin', 'ld.w.pin', 'st.b.pin', 'st.h.pin', 'st.w.pin'}
MEM = re.compile(r'(ld|st)\.(bu|bs|hu|hs|b|h|w)(?:\.(sp|idx|idxs|pin))?(?:\.l)?$')
CMP = re.compile(r'b(eq|ne|ge|lt|gt|le)(s?)(\.and)?\.(rr|ri|modimm\.ri)(\.l)?(\.modimm)?$')
BLOCK = re.compile(r'if(s?) \(\(?\{r\} (?:(&) \{[sn]\}\) )?(==|!=|>=|<=|<|>) (?:\{[sn]\}|0)\)? \{\{')


def source(insn, o, pc, size, memory):
    """The instruction as Python lines, or None: the model's. `slow()` runs the model instead."""
    i, end = insn.id, pc + size
    nxt = 'cpu.pc = %d' % end
    if i in ('li.u8', 'li.u32', 'li.modimm', 'li.neg5', 'li.s16'):
        return ['R[%d] = %d' % (o['r'], o['n'] & M), nxt]
    if i == 'mov.rr':
        return ['R[%d] = R[%d]' % (o['x'], o['y']), nxt]
    if i == 'mov.pair':
        return ['R[%d], R[%d] = R[%d], R[%d]' % (o['d'], o['d'] + 1, o['s'], o['s'] + 1), nxt]
    if i in LOGIC:
        d = o['d'] if 'd' in o else o['r']
        k = {x: (v & M if isinstance(v, int) else v) for x, v in o.items()}
        return ['R[%d] = r = %s' % (d, LOGIC[i].format(**k)), NZ, nxt]
    if i in ADD or i in SUB:
        d, a, b = (ADD.get(i) or SUB[i])
        val = lambda x: '%d' % (o[x] & M) if x == 'n' else 'R[%d]' % o[x]
        if i in ADD:
            return ['a = ' + val(a), 'b = ' + val(b), 's = a + b', 'R[%d] = r = s & 0xFFFFFFFF' % o[d], SUM, nxt]
        return ['a = ' + val(a), 'b = %s ^ 0xFFFFFFFF' % val(b), 's = a + b + 1', 'R[%d] = r = s & 0xFFFFFFFF' % o[d], SUM, nxt]
    if i in ('lsr.rri', 'lsr.rri.l') and 0 < o['n'] < 32:
        d, n = o['d' if 'd' in o else 'r'], o['n']
        return ['a = R[%d]' % o['s'], 'R[%d] = r = a >> %d' % (d, n),
                'cpu.flags = cpu.flags & 1 | (0 if r else 4) | (a >> %d & 1) << 1' % (n - 1), nxt]
    if i == 'lsl.rri':                           # (the model leaves the flags)
        return ['R[%d] = %s' % (o['d'], 'R[%d] << %d & 0xFFFFFFFF' % (o['s'], o['n']) if o['n'] < 32 else '0'), nxt]
    if i in ('goto.s', 'goto.l'):
        return ['cpu.pc = %d' % (end + o['n'])]
    if i == 'goto.r':
        return ['cpu.pc = R[%d]' % o['x']]
    if i in ('call.s', 'call.l', 'call.xl'):
        return ['cpu.rets = %d' % end, 'cpu.pc = %d' % (end + o['n'])]
    if i == 'call.r':
        return ['cpu.rets = %d' % end, 'cpu.pc = R[%d]' % o['x']]
    if i == 'rts':
        return ['cpu.pc = cpu.rets']
    if i in ('beqz', 'bnez'):
        return ['cpu.pc = %d if R[%d] %s 0 else %d' % (end + o['n'], o['r'], '==' if i == 'beqz' else '!=', end)]
    if i == 'dbnz.r':
        return ['R[%d] = r = R[%d] - 1 & 0xFFFFFFFF' % (o['r'], o['r']), 'cpu.pc = %d if r else %d' % (end + o['n'], end)]
    if insn.block and not i.startswith('iff') and not i.endswith('.p'):
        m = BLOCK.match(insn.syntax)
        if not m:
            return None
        b = 'R[%d]' % o['s'] if 's' in o else '%d' % (o['n'] & M)
        return ['if %s:' % relation(o, b, m.group(3), m.group(1), m.group(2)),
                '    cpu.pc = %d' % end, '    cpu.after_then = [%d, %d]' % (o['t'], o['e']),
                'else:', '    cpu.pc = %d' % end, '    cpu.skip(%d)' % o['t']] + (
                ['cpu.seq = cpu.pc', 'cpu.check_then()'] if not o['t'] else [])
    m = CMP.match(i)
    if m and not insn.block:
        from pi32v2isa import asm
        f = asm.branch_field(insn)
        if 's' in o and insn.fields['s'].kind.startswith('gpr'):
            b = 'R[%d]' % o['s']
        else:
            b = o.get('i', o.get('n'))
            if f == 'n' and 'i' not in o:
                return None
            b = '%d' % (b & M)
        return ['cpu.pc = %d if %s else %d' % (end + o[f], relation(o, b, REL[m.group(1)], m.group(2), m.group(3)), end)]
    if not memory:
        return None
    if i in ('push.rets', 'push.rl', 'push.rets_rl'):
        regs = rlist(o['raw']['l']) if 'rl' in i else []
        vals = ['R[%d]' % r for r in regs] + (['cpu.rets & %d' % RETS] if 'rets' in i else [])
        n = len(vals)
        return ['a = cpu.sp - %d' % (4 * n), 'if a >= 0 and a < %d:' % (RAM_END - 4 * n),
                '    P%d(ram, a, %s)' % (n, ', '.join(vals)), '    cpu.sp = a', '    ' + nxt, 'else:', '    slow()']
    if i in ('pop.pc', 'pop.rl', 'pop.pc_rl', 'pop.rets_rl'):
        regs = rlist(o['raw']['l']) if 'rl' in i else []
        n = len(regs) + (0 if i == 'pop.rl' else 1)
        out = ['R[%d]' % r for r in regs] + ({'pop.pc': ['a'], 'pop.pc_rl': ['a'], 'pop.rets_rl': ['a'], 'pop.rl': []}[i])
        body = ['    %s, = U%d(ram, cpu.sp)' % (', '.join(out), n), '    cpu.sp += %d' % (4 * n)]
        body += ['    cpu.rets = a & %d' % RETS, '    ' + nxt] if 'rets' in i else \
                ['    cpu.pc = a & 0xFFFFFFFE'] if 'pc' in i else ['    ' + nxt]
        return ['if 0 <= cpu.sp < %d:' % (RAM_END - 4 * n)] + body + ['else:', '    slow()']
    if i in ('add.sp_i', 'add.sp_i.l'):
        return ['cpu.sp = cpu.sp + %d & 0xFFFFFFFF' % o['n'], nxt]
    if i in ('add.r_sp_i', 'add.r_sp_i.l'):
        return ['R[%d] = cpu.sp + %d & 0xFFFFFFFF' % (o['r'], o['n']), nxt]
    m = MEM.match(i)
    if not m:
        return None
    load, kind, mode = m.group(1) == 'ld', m.group(2), m.group(3) or 'off'
    if load and kind in ('b', 'h'):
        return None
    sz = {'b': 1, 'h': 2, 'w': 4}[kind[0]]
    sh = sz >> 1
    x = None
    if i in SIXTEEN or i in ('ld.w', 'st.w'):
        d, b = o['d'], o['b']
    elif mode == 'sp':
        d, b = o['r'], None
    elif mode in ('idx', 'idxs'):
        d, b, x = (o['r'], o['s'], o['t']) if load else (o['t'], o['r'], o['s'])
    else:
        d, b = (o['r'], o['s']) if load else (o['s'], o['r'])
    n = o.get('n', 0)
    if mode == 'sp':
        addr = 'cpu.sp + %d' % n
    elif mode == 'idx':
        addr = 'R[%d] + R[%d]' % (b, x)
    elif mode == 'idxs':
        addr = 'R[%d] + (R[%d] << %d)' % (b, x, sh)
    elif mode == 'pin':
        addr = 'R[%d]' % b
    else:
        addr = 'R[%d] + %d' % (b, n)
    lines = ['a = %s & 0xFFFFFFFF' % addr]
    lim = RAM_END - sz + 1
    bump = ['R[%d] = a + %d & 0xFFFFFFFF' % (b, n)] if mode == 'pin' else []
    ext = extend('v', sz, kind.endswith('s'))
    u = {1: 'ram[a]', 2: 'U2(ram, a)[0]', 4: 'U4(ram, a)[0]'}[sz]
    if load:
        lines += ['if a < %d:' % lim, '    v = ' + u, 'else:', '    v = frombytes(read(a, %d), "little")' % sz]
        return lines + bump + ['R[%d] = %s' % (d, ext), nxt]
    put = {1: 'ram[a] = R[%d] & 0xFF', 2: 'P2(ram, a, R[%d] & 0xFFFF)', 4: 'P4(ram, a, R[%d])'}[sz] % d
    return lines + ['if a < %d:' % lim, '    ' + put] + ['    ' + s for s in bump + [nxt]] + ['else:', '    slow()']


def relation(o, b, rel, signed, masked):
    if masked:
        return '(R[%d] & %s) %s 0' % (o['r'], b, rel)
    if signed:
        return '(R[%d] ^ 0x80000000) %s (%s ^ 0x80000000)' % (o['r'], rel, b)
    return 'R[%d] %s %s' % (o['r'], rel, b)


def compile_one(cpu, sim, pc):
    """(function or None, where the next instruction is, in an if-block is it the model's: a call, another if)"""
    insn, raw, size = cpu.decode(pc)
    seq = pc + size
    if insn.id.endswith('.p'):
        seq += cpu.decode(seq)[2]
    call = insn.id.startswith(('call', 'callns')) or bool(insn.block)
    if insn.id in cpu.special or insn.id in ('rep', 'rep.i') or insn.id.endswith('.p') or insn.id not in cpu.models:
        return None, seq, call
    mem = cpu.mem
    memory = hasattr(mem, 'ram') and len(mem.ram) == RAM_END and not {'read', 'write'} & set(vars(mem))
    lines = source(insn, sim.check.operands(insn, raw), pc, size, memory)
    if lines is None:
        return None, seq, call

    def slow():
        cpu.steps -= 1                           # (step counts it)
        cpu.step1(insn, raw, size)
    env = {'cpu': cpu, 'R': cpu.R, 'ram': getattr(mem, 'ram', None), 'read': getattr(mem, 'read', None), 'slow': slow,
           'frombytes': int.from_bytes, 'U2': struct.Struct('<H').unpack_from, 'U4': struct.Struct('<I').unpack_from,
           'P2': struct.Struct('<H').pack_into, 'P4': struct.Struct('<I').pack_into}
    for n in range(1, 18):
        st = struct.Struct('<%dI' % n)
        env['U%d' % n if n != 2 and n != 4 else 'UU%d' % n] = st.unpack_from
        env['P%d' % n if n != 2 and n != 4 else 'PP%d' % n] = st.pack_into
    if insn.id.startswith(('push', 'pop')):
        env['U2'], env['P2'], env['U4'], env['P4'] = env['UU2'], env['PP2'], env['UU4'], env['PP4']
    code = 'def f():\n' + '\n'.join('    ' + s for s in lines)
    cache = compile_one.__dict__.setdefault('code', {})
    c = cache.get(code)
    if c is None:
        c = cache[code] = compile(code, '<%s>' % insn.id, 'exec')
    exec(c, env)
    f = env['f']
    if os.environ.get('EMU_CHECK'):
        f = checked(cpu, sim, f, insn, raw, size, pc, code)
    return f, seq, call


def checked(cpu, sim, f, insn, raw, size, pc, code):
    def g():
        mem = cpu.mem
        ram = getattr(mem, 'ram', None)
        keep = (list(cpu.R), cpu.flags, cpu.sp, cpu.rets, cpu.pc, cpu.steps, cpu.after_then)
        before = bytes(ram) if ram is not None else b''

        def put(k):
            cpu.R[:], cpu.flags, cpu.sp, cpu.rets, cpu.pc, cpu.steps, cpu.after_then = list(k[0]), *k[1:]
        sfr = []                                 # an access outside RAM has side effects: only once
        if ram is not None and hasattr(mem, 'periph'):
            read, write = mem.read, mem.write
            mem.read = lambda a, n: (sfr.append(1), read(a, n))[1] if a & M >= RAM_END and not 0x1E00000 <= a < 0x1F00000 else read(a, n)
            mem.write = lambda a, d: (sfr.append(1), write(a, d))[1] if a & M >= RAM_END else write(a, d)
        try:
            f()
        finally:
            if 'read' in vars(mem):
                del mem.read, mem.write
        if sfr:
            return
        fast = (list(cpu.R), cpu.flags, cpu.sp, cpu.rets, cpu.pc, cpu.after_then)
        after = bytes(ram) if ram is not None else b''
        put(keep)
        if ram is not None:
            ram[:] = before
        if insn.block:
            cpu.seq = pc + size
            type(cpu).__mro__[1].step(cpu)
        else:
            cpu.step1(insn, raw, size)
        slow = (list(cpu.R), cpu.flags, cpu.sp, cpu.rets, cpu.pc, cpu.after_then)
        cpu.steps = keep[5]
        now = bytes(ram) if ram is not None else b''
        if insn.id.startswith(('pop', 'add.sp', 'add.r_sp')):  # the model writes its runner's word at sp - 4 too
            a = (keep[2] - 4) & M
            if a < RAM_END:
                now = now[:a] + after[a:a + 4] + now[a + 4:]
        if fast != slow or after != now:
            raise RuntimeError('%#x: %s: the fast one differs from the model\n%s\n%s\n%s' % (pc, insn.id, code, fast, slow))
        compile_one.__dict__.setdefault('checked', set()).add(insn.id)
    return g
