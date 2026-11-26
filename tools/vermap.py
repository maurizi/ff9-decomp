#!/usr/bin/env python3
"""vermap.py VER [--bin B ...] [--out FILE]: map every symbol of the US build to its address in another version's
binaries (disks/VER/<exe>, disks/VER/ovl/XX.bin), the first step of building that version (docs/versions.md).

Needs a built US tree (build/us/*.elf: every symbol with its size) and the other version's extracted binaries.
Host Python, stdlib only.

1. Functions: each US function's words with relocatable fields masked (j/jal targets, the 16-bit immediates of lui,
   i-type ALU ops and loads/stores) are looked for in the other binary. Unique hits in US order (longest increasing
   subsequence) are anchors; the rest take the hit between their neighbouring anchors, or else are aligned word by
   word inside the gap between them (difflib), and are reported with the share of their words that aligned.
2. Address pairs: over every aligned instruction pair, jal/j targets and lui-based addresses (the lui's register
   followed to its first uses) give US -> VER address pairs.
3. Every US symbol takes the majority shift of the pairs that fall inside it. Symbols no code refers to take the
   shift of the data around them: the US and VER data sections are aligned word by word, pointers masked.

Output (default build/vermap.VER.txt): `binary name us_addr ver_addr size how` with how = func (exact function
match), func~0.93 (aligned function and its score), ref:N (N agreeing code references), data (data alignment),
none (not found)."""
import argparse
import bisect
import collections
import difflib
import glob
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def elf_symbols(path):
    """[(name, value, size, type)] of an ELF32 little-endian symtab (type: 'func' / 'object' / 'notype')"""
    d = open(path, 'rb').read()
    shoff, = struct.unpack_from('<I', d, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from('<HHH', d, 0x2E)
    secs = [struct.unpack_from('<IIIIIIIIII', d, shoff + i * shentsize) for i in range(shnum)]
    out = []
    for s in secs:
        if s[1] != 2:  # SHT_SYMTAB
            continue
        strtab = secs[s[6]]
        for k in range(s[5] // 16):
            name, value, size, info, other, shndx = struct.unpack_from('<IIIBBH', d, s[4] + k * 16)
            if shndx in (0, 0xFFF1) or not name:  # (absolute: names from the -T files, not this binary)
                continue
            n = d[strtab[4] + name:d.index(b'\0', strtab[4] + name)].decode()
            if n.startswith('.') or n.endswith('.NON_MATCHING') or n.startswith('$') or '_ROM_' in n or \
                    n.endswith(('_VRAM', '_VRAM_END', '_END', '_START')):
                continue
            t = info & 0xF
            out.append((n, value, size, {1: 'object', 2: 'func'}.get(t, 'notype')))
    return out


def words(b):
    return list(struct.unpack('<%dI' % (len(b) // 4), b[:len(b) // 4 * 4]))


def mask(w):
    op = w >> 26
    if op in (2, 3):
        return op << 26
    if op in (8, 9, 10, 11, 12, 13, 14, 15) or 0x20 <= op <= 0x3E:
        return w & 0xFFFF0000
    return w


def lis(seq):
    """indices of a longest strictly increasing subsequence of seq (by value)"""
    tails, prev, idx = [], [-1] * len(seq), []
    for i, v in enumerate(seq):
        k = bisect.bisect_left(tails, v)
        if k == len(tails):
            tails.append(v); idx.append(i)
        else:
            tails[k] = v; idx[k] = i
        prev[i] = idx[k - 1] if k else -1
    out, i = [], idx[-1] if idx else -1
    while i >= 0:
        out.append(i); i = prev[i]
    return out[::-1]


class Binary:
    def __init__(self, ver, name, ovl_vram):
        self.name = name
        if name == 'main':
            if ver == 'us':
                p = os.path.join(ROOT, 'disks/us/SLUS_012.51')
            else:
                p = [q for q in glob.glob(os.path.join(ROOT, f'disks/{ver}/S*_0*.*')) if not q.endswith('.CNF')][0]
            self.data, self.vram = open(p, 'rb').read()[0x800:], 0x80010000
        else:
            self.data, self.vram = open(os.path.join(ROOT, f'disks/{ver}/ovl/{name[4:]}.bin'), 'rb').read(), \
                ovl_vram[name[4:]]
        self.w = words(self.data)
        self.m = [mask(x) for x in self.w]
        self.mb = struct.pack('<%dI' % len(self.m), *self.m)

    def addr(self, i):
        return self.vram + i * 4

    def index(self, a):
        return (a - self.vram) // 4


def lui_refs(w, lo, hi):
    """{instruction index: address} for the lui-based addresses in w[lo:hi] (each use of a lui's register, until the
    register is written again), and {index: target} of j/jal"""
    refs = {}
    for i in range(lo, hi):
        x = w[i]
        op = x >> 26
        if op in (2, 3):
            refs[i] = 0x80000000 | ((x & 0x3FFFFFF) << 2)
            continue
        if op != 0x0F:
            continue
        rt, high = (x >> 16) & 31, (x & 0xFFFF) << 16
        for j in range(i + 1, min(hi, i + 24)):
            y = w[j]
            yop, rs, yt = y >> 26, (y >> 21) & 31, (y >> 16) & 31
            imm = y & 0xFFFF
            if rs == rt and (yop in (8, 9, 10, 11, 12, 13, 14) or 0x20 <= yop <= 0x3E):
                lo16 = imm if yop in (12, 13, 14) else (imm - 0x10000 if imm & 0x8000 else imm)
                refs[j] = (high + lo16) & 0xFFFFFFFF
            # the register is written: by an i-type ALU op or load (rt field), or an r-type op (rd field)
            writes = None
            if yop in (8, 9, 10, 11, 12, 13, 14, 15) or 0x20 <= yop <= 0x27:
                writes = yt
            elif yop == 0 and (y & 0x3F) in (0x20, 0x21) and (y >> 11) & 31 == rt and rt in (rs, yt):
                writes = None  # lui at,hi; addu at,at,index; lw x,lo(at): still hi + lo
            elif yop == 0 and (y & 0x3F) not in (8, 9, 0x18, 0x19, 0x1A, 0x1B):
                writes = (y >> 11) & 31
            elif yop == 0 and (y & 0x3F) == 9:
                writes = (y >> 11) & 31
            if writes == rt:
                break
    return refs


def map_functions(us, vb, funcs):
    """[(name, us_addr, size, ver_addr or None, score)] and the aligned instruction index pairs [(us_i, ver_i)]"""
    hits = []
    for addr, size, name in funcs:
        i, n = us.index(addr), size // 4
        # tiny functions (BIOS call stubs: li t2,0xB0; jr t2; li t1,N) differ only in a masked immediate: match
        # those raw
        raw = size <= 0x10
        m = us.data[i * 4:(i + n) * 4] if raw else struct.pack('<%dI' % n, *us.m[i:i + n])
        hay = vb.data if raw else vb.mb
        found, k = [], hay.find(m)
        while k >= 0 and len(found) < 64:
            if k % 4 == 0:
                found.append(k // 4)
            k = hay.find(m, k + 1)
        hits.append(found)
    uniq = [(fi, h[0]) for fi, h in enumerate(hits) if len(h) == 1 and funcs[fi][1] >= 16]
    keep = lis([v for _, v in uniq])
    anchors = {uniq[k][0]: uniq[k][1] for k in keep}
    place = {}
    for fi, (addr, size, name) in enumerate(funcs):
        if fi in anchors:
            place[fi] = (anchors[fi], 1.0)
    # the others: a hit between the neighbouring placed functions
    order = sorted(place)

    def bounds(fi):
        lo = max([k for k in place if k < fi], default=None)
        hi = min([k for k in place if k > fi], default=None)
        lo_i = place[lo][0] + funcs[lo][1] // 4 if lo is not None else 0
        hi_i = place[hi][0] if hi is not None else len(vb.w)
        return lo_i, hi_i

    for fi in range(len(funcs)):
        if fi in place:
            continue
        lo_i, hi_i = bounds(fi)
        cand = [h for h in hits[fi] if lo_i <= h and h + funcs[fi][1] // 4 <= hi_i]
        if cand:
            place[fi] = (cand[0], 1.0)
    pairs = []
    for fi, (vi, score) in place.items():
        ui = us.index(funcs[fi][0])
        pairs += [(ui + k, vi + k) for k in range(funcs[fi][1] // 4)]
    # unplaced runs: align the US run of functions with the gap between the placed neighbours
    fi = 0
    out_score = {}
    while fi < len(funcs):
        if fi in place:
            fi += 1
            continue
        run = fi
        while run < len(funcs) and run not in place:
            run += 1
        lo_i, hi_i = bounds(fi)
        u0, u1 = us.index(funcs[fi][0]), us.index(funcs[run - 1][0]) + funcs[run - 1][1] // 4
        sm = difflib.SequenceMatcher(None, us.m[u0:u1], vb.m[lo_i:hi_i], autojunk=False)
        umap = {}
        for a, b, n in sm.get_matching_blocks():
            for k in range(n):
                umap[u0 + a + k] = lo_i + b + k
        pairs += list(umap.items())
        for k in range(fi, run):
            s = us.index(funcs[k][0]); n = funcs[k][1] // 4
            got = [umap[s + j] - j for j in range(n) if s + j in umap]
            if got:
                start = collections.Counter(got).most_common(1)[0][0]
                place[k] = (start, sum(1 for j in range(n) if s + j in umap) / n)
        fi = run
    res = []
    for fi, (addr, size, name) in enumerate(funcs):
        p = place.get(fi)
        res.append((name, addr, size, vb.addr(p[0]) if p else None, p[1] if p else 0.0))
    return res, pairs


def align_data(us, vb, u0, u1, v0, v1):
    """{us word index: ver word index} for a data span, aligned word by word with pointer-looking words masked"""
    def dm(x):
        return 0x80000000 if 0x80010000 <= x < 0x80200000 else x
    a = [dm(x) for x in us.w[u0:u1]]
    b = [dm(x) for x in vb.w[v0:v1]]
    sm = difflib.SequenceMatcher(None, a, b, autojunk=False)
    out = {}
    for x, y, n in sm.get_matching_blocks():
        for k in range(n):
            out[u0 + x + k] = v0 + y + k
    return out


# Overlays a version loads at another address than NTSC-U (its g_modeOverlayAddrs): the same table as gen_version.py's
OVL_VRAM = {'jp': {o: 0x800A9800 for o in ('0a', '0b', '0c', '0d', '14', '15')}}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('ver')
    ap.add_argument('--bin', nargs='*')
    ap.add_argument('--out')
    ap.add_argument('--base', default='us', help='the version mapped from (its build/BASE/*.elf), default us; a PAL '
                    'language maps best from another PAL one (es)')
    args = ap.parse_args()
    base = args.base
    ovl_vram = {}
    for l in open(os.path.join(ROOT, 'config/overlays.us.txt')):
        if l[:1] in '#\n':
            continue
        t = l.split()
        ovl_vram[t[0]] = int(t[1], 16)
    bins = args.bin or ['main'] + ['ovl_' + k for k in sorted(ovl_vram)]
    # (a version whose overlays load elsewhere: gen_version.py OVL_VRAM, the main exe's g_modeOverlayAddrs)
    ver_vram = dict(ovl_vram, **OVL_VRAM.get(args.ver, {}))
    base_vram = dict(ovl_vram, **OVL_VRAM.get(base, {}))

    def elf_of(b):
        if b != 'main':
            return os.path.join(ROOT, f'build/{base}', b + '.elf')
        if base == 'us':
            return os.path.join(ROOT, 'build/us/slus_012.51.elf')
        exe = [q for q in glob.glob(os.path.join(ROOT, f'disks/{base}/S*_0*.*')) if not q.endswith('.CNF')][0]
        return os.path.join(ROOT, f'build/{base}', os.path.basename(exe).lower() + '.elf')
    funcs = collections.defaultdict(list)
    if base == 'us':
        for l in open(os.path.join(ROOT, 'config/functions.us.txt')):
            if l[:1] == '#':
                continue
            b, name, size, addr = l.split()
            funcs[b].append((int(addr, 16), int(size, 16), name))
    else:
        # the base build's own functions (its ELF knows their sizes)
        for b in bins:
            seen = set()
            for name, value, size, typ in elf_symbols(elf_of(b)):
                if typ == 'func' and size >= 8 and value not in seen:
                    seen.add(value)
                    funcs[b].append((value, size, name))
    out = open(args.out or os.path.join(ROOT, f'build/vermap.{args.ver}.txt'), 'w')
    out.write(f'# binary name {base}_addr {args.ver}_addr size how  (tools/vermap.py --base {base})\n')
    for b in bins:
        us, vb = Binary(base, b, base_vram), Binary(args.ver, b, ver_vram)
        fl = sorted(funcs[b])
        fres, ipairs = map_functions(us, vb, fl)
        elf = elf_of(b)
        syms = [s for s in elf_symbols(elf) if us.vram <= s[1] < us.vram + len(us.data)]
        # address pairs from aligned instructions
        u_refs, v_refs = {}, {}
        for (addr, size, name), r in zip(fl, fres):
            i = us.index(addr)
            u_refs.update(lui_refs(us.w, i, i + size // 4))
            if r[3] is not None:
                j = vb.index(r[3])
                v_refs.update(lui_refs(vb.w, j, j + size // 4 + 64))
        apairs = collections.Counter()
        for ui, vi in ipairs:
            if ui in u_refs and vi in v_refs:
                apairs[(u_refs[ui], v_refs[vi])] += 1
        # shift votes per US address
        by_addr = collections.defaultdict(collections.Counter)
        for (ua, va), n in apairs.items():
            by_addr[ua][va - ua] += n
        ref_addrs = sorted(by_addr)
        fmap = {name: (va, sc) for name, ua, size, va, sc in fres}
        stats = collections.Counter()
        res = []
        for name, ua, size, typ in sorted(syms, key=lambda s: s[1]):
            how, va = 'none', None
            if name in fmap and fmap[name][0] is not None:
                va, sc = fmap[name]
                how = 'func' if sc == 1.0 else f'func~{sc:.2f}'
                if sc < 1.0 and ua in by_addr:
                    # a changed function: where its callers' jal lands beats the alignment's majority start
                    d, n = by_addr[ua].most_common(1)[0]
                    if ua + d != va:
                        va, how = ua + d, f'func~{sc:.2f}'
                elif sc < 1.0:
                    # reached only through pointers: snap to a nearby start with the US first word right after a
                    # jr ra (the previous function's end)
                    i0, first = vb.index(va), us.w[us.index(ua)]
                    if not (vb.w[i0] == first and vb.w[i0 - 2] == 0x03E00008):
                        for k in sorted(range(-0x40, 0x40), key=abs):
                            i = i0 + k
                            if 2 <= i < len(vb.w) and vb.w[i] == first and vb.w[i - 2] == 0x03E00008:
                                va = vb.addr(i)
                                break
            else:
                lo = bisect.bisect_left(ref_addrs, ua)
                hi = bisect.bisect_left(ref_addrs, ua + max(size, 1))
                votes = collections.Counter()
                if ua in by_addr:
                    votes.update(by_addr[ua])  # references to the symbol itself beat those to its inside
                else:
                    for a in ref_addrs[lo:hi]:
                        votes.update(by_addr[a])
                if votes:
                    d, n = votes.most_common(1)[0]
                    va, how = ua + d, f'ref:{n}'
            res.append([name, ua, size, va, how])
        # two US symbols placed at one VER address: only the better-founded keeps it (a function match beats code
        # references, more references beat fewer); the other is placed by the passes below
        def rank(how):
            if how.startswith('func'):
                return (3, 1.0 if how == 'func' else float(how[5:]))
            return (2, int(how[4:])) if how.startswith('ref:') else (1, 0)
        owner = {}
        for k, r in enumerate(res):
            if r[3] is None:
                continue
            o = owner.get(r[3])
            if o is None or res[o][1] == r[1]:
                owner.setdefault(r[3], k)
            elif rank(r[4]) > rank(res[o][4]):
                res[o][3], res[o][4] = None, 'none'
                owner[r[3]] = k
            else:
                r[3], r[4] = None, 'none'
        # symbols no code refers to: the shift of a mapped neighbour, when their bytes (pointers masked) agree
        def same(ua, va, size):
            n = max(size, 4)
            x, y = us.data[ua - us.vram:ua - us.vram + n], vb.data[va - vb.vram:va - vb.vram + n]
            if len(x) != len(y) or va < vb.vram:
                return False
            if ua % 4 == 0 and va % 4 == 0 and n % 4 == 0:
                dm = lambda w: 0 if 0x80010000 <= w < 0x80200000 else w
                return [dm(w) for w in words(x)] == [dm(w) for w in words(y)]
            return x == y
        for k, r in enumerate(res):
            if r[3] is not None:
                continue
            # the bytes from the mapped neighbour through this symbol must agree, not just the symbol's own (a
            # lone pointer word or zero word matches anywhere)
            for step in (-1, 1):
                j = k + step
                while 0 <= j < len(res) and res[j][3] is None:
                    j += step
                if not 0 <= j < len(res):
                    continue
                d = res[j][3] - res[j][1]
                lo, hi = (res[j][1], r[1] + max(r[2], 4)) if step < 0 else (r[1], res[j][1])
                lo -= lo % 4 if (lo + d) % 4 == 0 else 0
                if hi > lo and same(lo, lo + d, hi - lo):
                    r[3], r[4] = r[1] + d, 'data'
                    break
        # still unplaced between two neighbours that moved by the same amount: that amount (contents that differ in
        # this version, a translated sprite or label, at an unchanged place)
        for k, r in enumerate(res):
            if r[3] is not None:
                continue
            j0, j1 = k - 1, k + 1
            while j0 >= 0 and res[j0][3] is None:
                j0 -= 1
            while j1 < len(res) and res[j1][3] is None:
                j1 += 1
            if j0 >= 0 and j1 < len(res) and res[j0][3] - res[j0][1] == res[j1][3] - res[j1][1]:
                r[3], r[4] = r[1] + res[j0][3] - res[j0][1], 'between'
        # still unplaced: the symbol's own bytes, if they occur once in VER (a small table that moved)
        for r in res:
            if r[3] is not None or r[2] < 8:
                continue
            blob = us.data[r[1] - us.vram:r[1] - us.vram + r[2]]
            k = vb.data.find(blob)
            if k >= 0 and k % 4 == r[1] % 4 and vb.data.find(blob, k + 1) < 0:
                r[3], r[4] = vb.vram + k, 'bytes'
        for name, ua, size, va, how in res:
            stats[how.split(':')[0].split('~')[0]] += 1
            out.write(f'{b} {name} {ua:#010x} {va if va is None else hex(va)} {size:#x} {how}\n')
        # every code-referenced address (anonymous rodata too: string literals, jump tables), its majority VER address
        for a in ref_addrs:
            d, n = by_addr[a].most_common(1)[0]
            if us.vram <= a < us.vram + len(us.data):
                out.write(f'{b} @{a:08x} {a:#010x} {a + d:#x} 0x0 ref:{n}\n')
        print(f'{b:7s} {len(syms):5d} symbols:', dict(stats), file=sys.stderr)
    out.close()


if __name__ == '__main__':
    main()
