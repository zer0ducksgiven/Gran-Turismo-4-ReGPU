"""Adhoc compiled script (.adc, magic ADCHnnn) parser, disassembler and census collector.

Format, derived from the game's own reader code (third_party/gt4-decomp src/adhoc: func_002F4A10 'code object read',
the mXxx__read functions, the opcode switch at 0x2FB218 / table 0x69D930 in build/core/ram.bin) and checked against
the discs' files (every file parses to its last byte):
  file   = 'ADCH' + 3 digit version + NUL, then one code object
  code   = str name | u32 nsym, nsym * str | u32 m24 | u32 m28 | u32 ninst | ninst * inst
  inst   = s32 line, u8 op, operands(op)
  str    = u16 length + bytes (no NUL);  path = u32 count + count * str
  FunctionDefine / MethodDefine = str name, nested code object; ClassDefine = str name, path (bases) ... see OPS.
Operand kinds: u=u32, s=string, p=path, c=nested code, b=u8.
Ops 0..36 are the version 5 set (the game's switch); higher ops are discovered per file (see EXTRA below).

usage:
  py -3 -I tools/adc_dump.py dump FILE.adc            disassembly
  py -3 -I tools/adc_dump.py hist FILE.adc ...        opcode histogram of the files (recursive into nested code)
  py -3 -I tools/adc_dump.py names FILE.adc ...       one line per referenced name: kind<TAB>name
"""
import sys, struct, collections

OPS = [  # (name, operand kinds)
    ('ArrayPush', 'u'), ('Assign', ''), ('AttributeDefine', 's'), ('AttributePush', 's'), ('BinaryAssignOperator', 's'),
    ('BinaryOperator', 's'), ('Call', 'u'), ('ClassDefine', 'sp'), ('Eval', ''), ('FloatConst', 'u'),
    ('FunctionDefine', 'sc'), ('Import', 'ps'), ('IntConst', 'u'), ('Jump', 'u'), ('JumpNotZero', 'u'), ('JumpZero', 'u'),
    ('ListAssign', 'u'), ('LocalDefine', 's'), ('LogicalAnd', 'u'), ('LogicalOr', 'u'), ('MethodDefine', 'sc'),
    ('ModuleDefine', 'p'), ('NilConst', ''), ('Nop', ''), ('Pop', ''), ('Print', 'u'), ('Require', ''), ('SetState', 'b'),
    ('StaticDefine', 's'), ('StringConst', 's'), ('StringPush', 'u'), ('Throw', ''), ('TryCatch', 'u'),
    ('UnaryAssignOperator', 's'), ('UnaryOperator', 's'), ('Undef', 'p'), ('VariablePush', 'pu'),
]
EXTRA = {37: ('MemberLoad', 'p'), 38: ('VariableLoad', 'pu'), 39: ('SourceFile', 's')}  # version 7 ops (see census.md)


class Reader:
    def __init__(self, d):
        self.d, self.p = d, 0

    def u8(self):
        v = self.d[self.p]; self.p += 1; return v

    def u16(self):
        v = struct.unpack_from('<H', self.d, self.p)[0]; self.p += 2; return v

    def u32(self):
        v = struct.unpack_from('<I', self.d, self.p)[0]; self.p += 4; return v

    def s32(self):
        v = struct.unpack_from('<i', self.d, self.p)[0]; self.p += 4; return v

    def str(self):
        n = self.u16(); v = self.d[self.p:self.p + n]; self.p += n
        return v.decode('latin-1')

    def path(self):
        return [self.str() for _ in range(self.u32())]


class Code:
    def __init__(self):
        self.name = ''; self.syms = []; self.m24 = self.m28 = 0; self.insts = []


class Bad(Exception):
    pass


V7 = {3: ('AttributePush', 'us')}  # v7 layout changes of v5 ops
VER = [5]


def op_info(op):
    if VER[0] >= 7 and op in V7: return V7[op]
    if op < len(OPS): return OPS[op]
    if op in EXTRA: return EXTRA[op]
    raise Bad('unknown opcode %d' % op)


def read_code(r):
    c = Code()
    c.name = r.str()
    c.syms = [r.str() for _ in range(r.u32())]
    c.m24 = r.u32(); c.m28 = r.u32()
    n = r.u32()
    for _ in range(n):
        at = r.p
        line = r.s32(); op = r.u8()
        nm, kinds = op_info(op)
        args = []
        for k in kinds:
            args.append(r.u32() if k == 'u' else r.str() if k == 's' else r.path() if k == 'p' else r.u8() if k == 'b' else read_code(r))
        c.insts.append((line, op, nm, args, at))
    return c


def parse(d):
    if d[:4] != b'ADCH': raise Bad('not ADCH')
    ver = int(d[4:7]); VER[0] = ver; r = Reader(d); r.p = 8
    c = read_code(r)
    return ver, c, r.p


def walk(c):
    yield c
    for ins in c.insts:
        for a in ins[3]:
            if isinstance(a, Code): yield from walk(a)


def fmt(c, ind=0, out=None):
    out = out if out is not None else []
    pad = '  ' * ind
    out.append('%scode %r syms=%r m24=%d m28=%d n=%d' % (pad, c.name, c.syms, c.m24, c.m28, len(c.insts)))
    for i, (line, op, nm, args, at) in enumerate(c.insts):
        a = ' '.join(repr(x) if not isinstance(x, Code) else '<code %s>' % x.name for x in args)
        out.append('%s%4d L%-4d %-22s %s' % (pad, i, line, nm, a))
        for x in args:
            if isinstance(x, Code): fmt(x, ind + 1, out)
    return out


def main():
    cmd, files = sys.argv[1], sys.argv[2:]
    if cmd == 'dump':
        ver, c, end = parse(open(files[0], 'rb').read())
        print('\n'.join(fmt(c))); print('# version', ver, 'end', end)
    elif cmd == 'hist':
        h = collections.Counter()
        for f in files:
            ver, c, end = parse(open(f, 'rb').read())
            for k in walk(c):
                for ins in k.insts: h[ins[2]] += 1
        for k, v in h.most_common(): print(v, k)
    elif cmd == 'names':
        for f in files:
            ver, c, end = parse(open(f, 'rb').read())
            for k in walk(c):
                for line, op, nm, args, at in k.insts:
                    for a in args:
                        if isinstance(a, str): print(nm, a, sep='\t')
                        elif isinstance(a, list): print(nm, '.'.join(a), sep='\t')


if __name__ == '__main__':
    main()
