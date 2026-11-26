"""opdiff.py VER BIN FUNC: the disc's and the build's instructions of FUNC aligned with registers and addresses masked
(difflib), only the blocks that differ in shape: inserted/deleted/changed instructions"""
import sys, re, struct, difflib, subprocess, rabbitizer
ver, b, fn = sys.argv[1:4]
ovl = {l.split()[0]: int(l.split()[1], 16) for l in open(f'config/overlays.{ver}.txt') if l[:1] not in '#\n'}
import os
exe = {'us': 'SLUS_012.51', 'es': 'SLES_029.69', 'it': 'SLES_029.68', 'de': 'SLES_029.67', 'fr': 'SLES_029.66', 'en': 'SLES_029.65', 'jp': 'SLPS_020.00'}[ver]
if b == 'main': t, o, v, m = f'disks/{ver}/{exe}', f'build/{ver}/{exe}', 0x80010000 - 0x800, f'build/{ver}/{exe.lower()}.map'
else: t, o, v, m = f'disks/{ver}/ovl/{b[4:]}.bin', f'build/{ver}/{b}.bin', ovl[b[4:]], f'build/{ver}/{b}.map'
syms = sorted((int(x.group(1), 16), x.group(2)) for x in re.finditer(r'^\s+0x([0-9a-f]{8})\s+([A-Za-z_]\w*)\s*$', open(m).read(), re.M))
a0 = next(a for a, n in syms if n == fn); a1 = next(a for a, n in syms if a > a0)
def dis(path, lo, hi):
    d = open(path, 'rb').read(); out = []
    for a in range(lo, hi, 4):
        w = struct.unpack_from('<I', d, a - v)[0]
        s = rabbitizer.Instruction(w, vram=a).disassemble()
        k = re.sub(r'\$\w+', 'R', s); k = re.sub(r'func_\w+|\. \+ 4 \+ \(.*\)|-?0x[0-9A-Fa-f]{4,}', 'X', k)
        out.append((k, f'{a:08x} {s}'))
    return out
# the disc function's end: the build's size may differ; take the disc span to the next symbol's disc address (given) or same size
dhi = int(sys.argv[4], 16) if len(sys.argv) > 4 else a1
D, B = dis(t, a0, dhi), dis(o, a0, a1)
sm = difflib.SequenceMatcher(None, [k for k, _ in D], [k for k, _ in B], autojunk=False)
for tag, i1, i2, j1, j2 in sm.get_opcodes():
    if tag == 'equal': continue
    print(f'--- {tag} disc {i1*4:#x} built {j1*4:#x}')
    for k in range(max(i2 - i1, j2 - j1)):
        l = D[i1 + k][1] if i1 + k < i2 else ''; r = B[j1 + k][1] if j1 + k < j2 else ''
        print(f'  {l:<48} | {r}')
