"""bdiff.py VER [bin...]: built vs disc per binary: size, differing word count, the first differing addresses with
the symbol (from build/VER/*.map) they fall in"""
import sys, os, re, bisect, struct
os.chdir(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))  # (the repo, or a worktree of it)
ver = sys.argv[1]
ovl = {l.split()[0]: int(l.split()[1], 16) for l in open(f'config/overlays.{ver}.txt') if l[:1] not in '#\n'}
exe = {'us': 'SLUS_012.51', 'es': 'SLES_029.69', 'it': 'SLES_029.68', 'de': 'SLES_029.67', 'fr': 'SLES_029.66', 'en': 'SLES_029.65', 'jp': 'SLPS_020.00'}[ver]
bins = sys.argv[2:] or ['main'] + ['ovl_' + k for k in ovl]
for b in bins:
    if b == 'main':
        t, o, v, m = f'disks/{ver}/{exe}', f'build/{ver}/{exe}', 0x80010000 - 0x800, f'build/{ver}/{exe.lower()}.map'
    else:
        t, o, v, m = f'disks/{ver}/ovl/{b[4:]}.bin', f'build/{ver}/{b}.bin', ovl[b[4:]], f'build/{ver}/{b}.map'
    a, c = open(t, 'rb').read(), open(o, 'rb').read()
    syms = []
    for l in open(m):
        mm = re.match(r'\s+0x([0-9a-f]{8,16})\s+([A-Za-z_]\w*)\s*$', l)
        if mm:
            syms.append((int(mm.group(1), 16) & 0xFFFFFFFF, mm.group(2)))
    syms.sort()
    keys = [s[0] for s in syms]
    n = min(len(a), len(c)) // 4
    diffs = [i for i in range(n) if a[i*4:i*4+4] != c[i*4:i*4+4]]
    print(f'{b}: size {len(c):#x} vs {len(a):#x}, {len(diffs)} words differ')
    shown = set()
    for i in diffs:
        addr = v + i * 4
        k = bisect.bisect_right(keys, addr) - 1
        s = syms[k][1] if k >= 0 else '?'
        if s in shown:
            continue
        shown.add(s)
        print(f'   {addr:#x} in {s}+{addr - syms[k][0]:#x}')
        if len(shown) >= int(os.environ.get('N', 6)):
            break
