"""refpair.py US_BIN US_VRAM US_LO US_HI JP_BIN JP_VRAM JP_LO JP_HI: the lui/addiu|lw|sw|... addresses each code range
uses, paired in order of appearance (same code shape assumed): US address -> JP address"""
import sys, struct
def refs(path, vram, lo, hi):
    d = open(path, 'rb').read(); hi_reg = {}; out = []
    for a in range(lo, hi, 4):
        w = struct.unpack_from('<I', d, a - vram)[0]
        op, rs, rt, imm = w >> 26, (w >> 21) & 31, (w >> 16) & 31, w & 0xFFFF
        simm = imm - 0x10000 if imm & 0x8000 else imm
        if op == 0xF: hi_reg[rt] = imm << 16; continue
        if op in (0x9, 0x20, 0x21, 0x23, 0x24, 0x25, 0x28, 0x29, 0x2B, 0x22, 0x26, 0x2A, 0x2E) and rs in hi_reg:
            out.append((hi_reg[rs] + simm) & 0xFFFFFFFF)
    return out
a = sys.argv
u = refs(a[1], int(a[2], 16), int(a[3], 16), int(a[4], 16)); j = refs(a[5], int(a[6], 16), int(a[7], 16), int(a[8], 16))
seen = {}
for x, y in zip(u, j):
    if x not in seen: seen[x] = y; print(hex(x), hex(y), '' if len(u) == len(j) else '?')
print(len(u), len(j))
