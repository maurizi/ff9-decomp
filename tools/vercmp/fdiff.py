"""fdiff.py VER BIN FUNC [FUNC...]: the disc's and our build's disassembly of a function side by side (diff -y),
run in the decomp docker (rabbitizer). Function bounds from build/VER/<bin>.map; the disc's address from VER's
symbol files (DSHIFT=hex to move it, EXTRA=bytes to show more)."""
import sys, os, re, subprocess, struct, difflib
import rabbitizer
ver, b, names = sys.argv[1], sys.argv[2], sys.argv[3:]
ovl = {l.split()[0]: int(l.split()[1], 16) for l in open(f'config/overlays.{ver}.txt') if l[:1] not in '#\n'}
exe = {'us': 'SLUS_012.51', 'es': 'SLES_029.69', 'it': 'SLES_029.68', 'de': 'SLES_029.67', 'fr': 'SLES_029.66', 'en': 'SLES_029.65', 'jp': 'SLPS_020.00'}[ver]
if b == 'main':
    t, o, v, m = f'disks/{ver}/{exe}', f'build/{ver}/{exe}', 0x80010000 - 0x800, f'build/{ver}/{exe.lower()}.map'
else:
    t, o, v, m = f'disks/{ver}/ovl/{b[4:]}.bin', f'build/{ver}/{b}.bin', ovl[b[4:]], f'build/{ver}/{b}.map'
syms = []
for l in open(m):
    mm = re.match(r'\s+0x([0-9a-f]{8,16})\s+([A-Za-z_]\w*)\s*$', l)
    if mm:
        syms.append((int(mm.group(1), 16) & 0xFFFFFFFF, mm.group(2)))
syms.sort()
td, od = open(t, 'rb').read(), open(o, 'rb').read()
for name in names:
    k = [i for i, s in enumerate(syms) if s[1] == name][0]
    a0 = syms[k][0]
    a1 = next(s[0] for s in syms[k + 1:] if s[0] > a0)
    extra = int(os.environ.get('EXTRA', '0'))
    da = a0
    # the disc's address: the version's symbol files (as generated, with their fixes), else the build's
    sf = f'config/symbols.{ver}.txt' if b == 'main' else f'config/symbols.{b}.{ver}.txt'
    if ver != 'us' and os.path.exists(sf):
        for l in open(sf):
            q = re.match(rf'{name} = (0x[0-9A-Fa-f]+);', l)
            if q:
                da = int(q.group(1), 16)
    da += int(os.environ.get('DSHIFT', '0'), 16)
    def dis(d, s0):
        out = []
        for a in range(s0, s0 + a1 - a0 + extra, 4):
            w = struct.unpack_from('<I', d, a - v)[0]
            out.append(f'{a:08x} {w:08x} ' + rabbitizer.Instruction(w, vram=a).disassemble())
        return out
    x, y = dis(td, da), dis(od, a0)
    print(f'disc at {da:#x}, built at {a0:#x}')
    print(f'== {name} {a0:#x}..{a1:#x}')
    def key(line):
        w = int(line[9:17], 16)
        op = w >> 26
        if os.environ.get('MASK'):
            if op in (2, 3):
                return 'J'
            if op in (8, 9, 10, 11, 12, 13, 14, 15) or 0x20 <= op <= 0x3E:
                return '%08x' % (w & 0xFFFF0000)
        return line[9:]
    kx, ky = [key(l) for l in x], [key(l) for l in y]
    sm = difflib.SequenceMatcher(None, kx, ky, autojunk=False)
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == 'equal':
            continue
        print(f'@@ disc {i1 * 4:#x} built {j1 * 4:#x}')
        for l in x[max(0, i1 - 2):i1]:
            print('  ' + l[9:])
        for l in x[i1:i2]:
            print('- ' + l[9:])
        for l in y[j1:j2]:
            print('+ ' + l[9:])
    continue
    for l in difflib.unified_diff([s[9:] for s in x], [s[9:] for s in y], 'disc', 'built', n=int(os.environ.get("CTX","2")), lineterm=''):
        print(l)
