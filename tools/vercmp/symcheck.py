"""symcheck.py VER BIN: once BIN matches (bdiff: 0 words differ), its link map is the truth: every symbol of VER's
symbol files for BIN whose address differs from the map, as `sym NAME ADDRESS` lines for config/<VER>_objects.<BIN>.txt
(forced_syms). The port takes its addresses from these files, so they must agree."""
import os, re, sys
os.chdir(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
EXE = {'us': 'SLUS_012.51', 'es': 'SLES_029.69', 'it': 'SLES_029.68', 'de': 'SLES_029.67', 'fr': 'SLES_029.66',
       'en': 'SLES_029.65', 'jp': 'SLPS_020.00'}
ver, b = sys.argv[1], sys.argv[2]
mp = f'build/{ver}/' + (EXE[ver].lower() if b == 'main' else b) + '.map'
built = {}
for l in open(mp):
    m = re.match(r'\s+0x([0-9a-f]{8})\s+([A-Za-z_]\w*)\s*$', l)
    if m and not m.group(2).endswith('NON_MATCHING') and not m.group(2).startswith(('ovl_', 'sles', 'slus', 'slps')):
        built.setdefault(m.group(2), int(m.group(1), 16))
sf = f'config/symbols.{ver}.txt' if b == 'main' else f'config/symbols.{b}.{ver}.txt'
for l in open(sf):
    m = re.match(r'(\w+) = (0x[0-9A-Fa-f]+);', l)
    if m and m.group(1) in built and built[m.group(1)] != int(m.group(2), 16):
        print(f'sym {m.group(1)} 0x{built[m.group(1)]:08X}  # (was {m.group(2)})')
