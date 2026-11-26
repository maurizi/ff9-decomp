"""drift.py VER BIN: the first functions whose built address differs from VER's symbol files (where code grows or
shrinks), each rebasing the rest"""
import re, sys
v, b = sys.argv[1], sys.argv[2]
sf = f'config/symbols.{v}.txt' if b == 'main' else f'config/symbols.{b}.{v}.txt'
mp = f'build/{v}/' + ({'us': 'SLUS_012.51', 'es': 'SLES_029.69', 'it': 'SLES_029.68', 'de': 'SLES_029.67', 'fr': 'SLES_029.66', 'en': 'SLES_029.65', 'jp': 'SLPS_020.00'}[v].lower() if b == 'main' else b) + '.map'
syms = {m.group(1): int(m.group(2),16) for m in re.finditer(r'^(\w+) = (0x[0-9A-F]+); // type:func', open(sf).read(), re.M)}
built = []
for l in open(mp):
    m = re.match(r'\s+0x([0-9a-f]{8})\s+([A-Za-z_]\w*)\s*$', l)
    if m and m.group(2) in syms: built.append((int(m.group(1),16), m.group(2)))
built.sort(); prev = None; n = 0
for a, name in built:
    if a != syms[name]:
        print('drift at', name, hex(a), 'disc', hex(syms[name]), 'after', prev, 'delta', hex(syms[name]-a)); n += 1
        if n > 3: break
        syms = {k: x - (syms[name]-a) for k, x in syms.items()}  # rebase to find the next
    prev = name
