#!/usr/bin/env python3
"""gen_version.py VER: write another version's split configs from the US ones and build/vermap.VER.txt
(tools/vermap.py), docs/versions.md.

Writes config/<exe>.yaml (main), config/ovl_XX.VER.yaml, config/symbols[.psyq][.ovl_XX].VER.txt,
config/xrefs.VER.txt, config/overlays.VER.txt and config/checksums[.ovl].VER.sha1. Every US symbol keeps its name at
its address in VER (so the shared C links against either), subsegment starts move to where their first item is in VER.
Existing files are overwritten: hand edits to a version's configs belong in this script's FIXUPS, so a rerun keeps
them. Host Python, stdlib only."""
import argparse
import glob
import hashlib
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
C = lambda *p: os.path.join(ROOT, 'config', *p)


# Places the mapping can't find, by version: (binary, US start, US end, VER start) - a table that moved as a whole
# while code no longer refers to it the same way.
FIXUPS = {
    'es': [
        ('main', 0x800703FC, 0x800703FC + 54 * 4, 0x8006EEDC),  # g_winLabelStrings: 54 label pointers
        ('ovl_65', 0x801F5230, 0x801F523C, 0x801F55E8),  # s_rewardsPopupRise (found by its bytes)
        ('ovl_38', 0x801EFC04, 0x801EFC08, 0x801F12F8),  # s_menuStatusPageLabel (menuStatus_drawAbilityPages)
    ],
}
# Overlays a version loads at another address than NTSC-U (the main exe's g_modeOverlayAddrs; tools/vermap.py has
# the same table): Japanese mode overlays sit 0x2800 higher, after its larger main
OVL_VRAM = {'jp': {o: 0x800A9800 for o in ('0a', '0b', '0c', '0d', '14', '15')}}
FIX = []
VER = []
SRC = []
OVERLAY_AREA = 0x800A7000  # main's image from here up is the overlays' load area (zeros in the exe)
MAIN_OVERLAY_NAMES = []
# US symbols the version doesn't have (the shared C leaves them out under #if)
DROPS = {
    'it': {('ovl_39', 's_menuSaveSlotNameRect')},  # menuSave_drawHelp draws no slot name box
    'de': {('ovl_39', 's_menuSaveSlotNameRect')},
    'fr': {('ovl_39', 's_menuSaveSlotNameRect')},
    'es': {('ovl_0b', 's_btluiTranceLabel'),  # one "TRANCE" string, g_btluiHighlightLabel's
           ('ovl_65', 's_rewardsLearnLabel'),  # the title is the main label table's "LEARNED" entry
           ('main', 'g_msgMognetTitle'),  # the label table's "MOGNET"
           ('ovl_0a', 'g_fieldDiscChangeLabel')},  # the disc change window has no title
}
# Linker-only names for VER addresses its data points at that no item of the split starts at (the address is in the
# middle of a rodata blob the C includes whole): {binary: {name: address}}
ALIASES = {
    'es': {'main': {'g_uiLabelAccentXYByChar': 0x8006C3F8 - 2 * 0x22},  # g_uiLabelAccentXY - '"'
           'ovl_39': {'func_801F4C70_es': 0x801F4C70}},  # PAL-only function (between menuSave_drawFile and
                                                         # menuSave_drawFileInfo)
}
# Symbols only VER has (code or data the US build doesn't link): {binary: [(name, address, attributes)]}
NEW = {
    'it': {'main': [('g_winLabelText', 0x8001210C, 'force_not_migration:True [string] label strings of g_winLabelStrings')],
           'ovl_0b': [('s_btlDiscCoverText', 0x800A7004, '[string] the battle pause disc cover message')]},
    'de': {'main': [('g_winLabelText', 0x80012194, 'force_not_migration:True [string] label strings of g_winLabelStrings')]},
    'en': {'ovl_0a': [('g_fieldDiscChangeLabel', 0x800A7170, 'force_not_migration:True [string] "DISC CHANGE" label')]},
    'fr': {'main': [('g_winLabelText', 0x80012128, 'force_not_migration:True [string] label strings of g_winLabelStrings')],
           'ovl_0b': [('s_btlDiscCoverText', 0x800A7004, '[string] the battle pause disc cover message')]},
    'es': {'main': [('file_checkLibCrypt', 0x8001E45C, 'type:func [code] LibCrypt sector check, file_initImg'),
                    ('file_crc16Table', 0x8001E568, 'type:func [code] CRC-16 0x8408 table, file_checkLibCrypt'),
                    ('file_crc16', 0x8001E5D0, 'type:func [code] CRC-16 of a buffer, file_checkLibCrypt'),
                    ('cd_setReadMode', 0x80023618, 'type:func [code] CdlSetmode speed + whole sectors, LibCrypt'),
                    ('g_uiLabelAccentXY', 0x8006C3F8, 'type:s8 size:0x8 [code] accent offsets, ui_buildLabel'),
                    ('g_winLabelText', 0x80012118, 'force_not_migration:True [string] label strings of g_winLabelStrings')],
           'ovl_38': [('s_menuStatusPageSuffix', 0x801EE2A0, 'force_not_migration:True [string] ".0", menuStatus_drawAbilityPages')],
           'ovl_64': [('g_mbgPalVsyncStart', 0x8019DD64, 'type:s32 [code] mbg_update / mbg_stop PAL refresh count'),
                      ('s_mbgPalRefreshesFmt', 0x80199050, 'force_not_migration:True [string] " PAL refreshes", mbg_stop')]},
}
# Subsegment lines replaced in VER's yaml (a boundary the mapping can't see): {binary: [(old line, new line)]}
YAML_EDITS = {
    # Italian: the disc cover message ends the header object, btl_main's rodata starts after it
    'it': {'ovl_0b': [('- [0x4, .rodata, btl_main]', '      - [0x28, .rodata, btl_main]')]},
    # French: the header word is the first item of ovl_39.c's rodata (INCLUDE_RODATA there), so the file's rodata
    # starts 8-aligned as in the original link: a jump table's .align 3 then adds no padding
    # English: fld_disc's rodata starts with the disc change title the other PAL builds dropped
    'en': {'ovl_0a': [('- [0x17C, .rodata, fld_disc]', '      - [0x170, .rodata, fld_disc]')],
           'ovl_39': [('- [0x0, rodata]   # overlay header word (overlay id), an object of its own',
                       '      - [0x0, .rodata, ovl_39]  # (English: the header word in ovl_39.c, as French)'),
                      ('- [0x4, .rodata, ovl_39]', '')]},
    # French: the disc cover message (and two stray bytes) ends the header object, as in Italian
    'fr': {'ovl_0b': [('- [0x4, .rodata, btl_main]', '      - [0x34, .rodata, btl_main]')],
           'ovl_39': [('- [0x0, rodata]   # overlay header word (overlay id), an object of its own',
                       '      - [0x0, .rodata, ovl_39]  # (French: the header word in ovl_39.c, gen_version.py YAML_EDITS)'),
                      ('- [0x4, .rodata, ovl_39]', '')]},
}
# Subsegments only VER has (a module the US build doesn't link): {binary: [(offset, type, name)]}
NEW_SUBSEGMENTS = {
    # LibCrypt (PAL copy protection): hand-written and obfuscated, with data inside and code addresses used as
    # breakpoint targets, so it is kept whole as bytes; its entry points are provide.ld names (func_80022940_es...)
    'es': {'main': [(0x130D0, 'textbin', None)]},
}
# Symbols defined as an offset from another one, in every version: {(binary, name): ((binary, base name), offset)}
DERIVED = {
    ('main', 'g_usableItemTableById'): (('main', 'g_usableItemTable'), -0xA80),  # minus its first usable item
}
FIXED = {
    'es': {('ovl_0b', 'g_btluiHighlightLabel'): 0x800F9108},
    'it': {('ovl_65', 's_rewardsPopupRise'): 0x801F52CC},
    'de': {('ovl_65', 's_rewardsPopupRise'): 0x801F52C8},
    'fr': {('ovl_65', 's_rewardsPopupRise'): 0x801F4F30},
    'jp': {('ovl_14', 'opening_main'): 0x800A9884},  # (changed: the first function of the opening's code)
    'en': {('ovl_65', 's_rewardsPopupRise'): 0x801F5244,
           ('main', 'g_winLabelText'): 0x80012088,  # (the mapping lands on its second string)
           ('ovl_39', 's_menuSaveSlotNameRect'): 0x801FAFB8},  # (English keeps the slot name box)
}


def fixup(b, ua):
    for fb, lo, hi, vlo in FIX:
        if fb == b and lo <= ua < hi:
            return vlo + ua - lo
    return None


def rank(how):
    if how.startswith('func'):
        return (3, float(how[5:]) if '~' in how else 1.0)
    if how == 'code':  # (gen_version's own code search: above any placement by references)
        return (2, 1 << 30)
    if how.startswith('ref:'):
        return (2, int(how[4:]))
    return (1, 0)


# Versions whose functions vermap.py places less surely (another link order, many changed functions): each US function
# is looked for by its code with jump targets and 16-bit immediates masked, and a unique match overrides a placement
# by references or by its neighbours (vermap's own function match stays)
CODE_SEARCH = {'jp'}


def masked_code(data):
    out = bytearray(len(data))
    for i in range(0, len(data) - 3, 4):
        w = int.from_bytes(data[i:i + 4], 'little')
        op = w >> 26
        if op in (2, 3):
            w &= 0xFC000000
        elif op >= 4 and op not in (0x10, 0x12):
            w &= 0xFFFF0000
        out[i:i + 4] = w.to_bytes(4, 'little')
    return bytes(out)


def code_search(ver, rows):
    """{(binary, name): VER address} for US functions found once by their masked code"""
    us_vram = {l.split()[0]: int(l.split()[1], 16) for l in open(C('overlays.us.txt')) if l[:1] not in '#\n'}
    out = {}
    funcs = {}
    for l in open(C('functions.us.txt')):
        f = l.split()
        if l[:1] != '#' and len(f) >= 4:
            funcs.setdefault(f[0], []).append((int(f[3], 16), int(f[2], 16), f[1]))
    for b, fl in funcs.items():
        if b == 'main':
            us = open(os.path.join(ROOT, 'disks/us/SLUS_012.51'), 'rb').read()[0x800:]
            vb = open(exe_of(ver), 'rb').read()[0x800:]
            uv = vv = 0x80010000
        else:
            us = open(os.path.join(ROOT, f'disks/us/ovl/{b[4:]}.bin'), 'rb').read()
            vb = open(os.path.join(ROOT, f'disks/{ver}/ovl/{b[4:]}.bin'), 'rb').read()
            uv, vv = us_vram[b[4:]], OVL_VRAM.get(ver, {}).get(b[4:], us_vram[b[4:]])
        mu, mv = masked_code(us), masked_code(vb)
        for a, size, name in fl:
            chunk = mu[a - uv:a - uv + size]
            if size < 16 or len(chunk) != size:
                continue
            hits = [m.start() for m in re.finditer(re.escape(chunk), mv) if m.start() % 4 == 0]
            if len(hits) != 1 and size >= 48:  # (a changed function: where it starts, by its first 32 bytes)
                hits = [m.start() for m in re.finditer(re.escape(chunk[:32]), mv) if m.start() % 4 == 0]
            if len(hits) == 1:
                out[(b, name)] = vv + hits[0]
    return out


# Versions laid out object by object (another link order, objects composed otherwise, many changed functions): a US
# object stays C only where its whole code (jump targets and 16-bit immediates masked) and rodata (pointer words
# masked) are found in VER; the stretches between those become asm (code) and rodata (data) subsegments
OBJECT_LAYOUT = {'jp'}


_FORCED_SYMS = {}


def forced_syms(ver, b):
    """`sym NAME ADDRESS` lines of config/<ver>_objects.<bin>.txt: a US symbol's address in VER (as FIXED; `none`:
    VER has no such symbol, as DROPS), for the symbols an object forced to C needs. {name: address or None}"""
    if (ver, b) not in _FORCED_SYMS:
        out = {}
        # (a main symbol only an overlay's code uses can be given in that overlay's file: `sym main:NAME ADDRESS`)
        for path in [C(f'{ver}_objects.{b}.txt')] + (sorted(glob.glob(C(f'{ver}_objects.ovl_*.txt'))) if b == 'main' else []):
            for l in open(path) if os.path.exists(path) else ():
                f = l.split('#')[0].split()
                if len(f) == 3 and f[0] == 'sym' and (f[1].startswith('main:') == (b == 'main' and not path.endswith('.main.txt'))):
                    out[f[1].split(':')[-1]] = None if f[2] == 'none' else int(f[2], 16)
        _FORCED_SYMS[(ver, b)] = out
    return _FORCED_SYMS[(ver, b)]


def forced_new(ver, b):
    """`new NAME ADDRESS [ATTRIBUTES]` lines of config/<ver>_objects.<bin>.txt: a symbol only VER has (as NEW), e.g. a
    JP label string in an overlay's .data that the forced object's C names. [(name, address, attributes)]"""
    out = []
    path = C(f'{ver}_objects.{b}.txt')
    if os.path.exists(path):
        for l in open(path):
            f = l.split('#')[0].split(None, 3)
            if len(f) >= 3 and f[0] == 'new':
                attrs = f[3].strip() if len(f) > 3 else ''
                out.append((f[1], int(f[2], 16), attrs[2:].strip() if attrs.startswith('//') else attrs))
    return out


def new_syms(ver, b):
    """NEW's symbols of VER in binary b plus its forced_new ones"""
    return list(NEW.get(ver, {}).get(b, [])) + forced_new(ver, b)


def forced_objects(ver, b):
    """config/<ver>_objects.<bin>.txt: objects built from C for VER at given places although the code search did not
    find them unchanged (their C has `#if VERSION_JP` parts): lines `text|rodata OFFSET OBJECT`, OFFSET as in the yaml
    (file offset; main: of the exe), and `sym NAME ADDRESS` (forced_syms). One file per binary, so agents on different binaries never edit the same file
    (docs/jp-build.md, Phase B). {section: {object: offset}}"""
    path = C(f'{ver}_objects.{b}.txt')
    out = {'text': {}, 'rodata': {}}
    if os.path.exists(path):
        for l in open(path):
            f = l.split('#')[0].split()
            if len(f) == 3 and f[0] in out:
                out[f[0]][f[2] if f[2] != '-' else '-' + f[1]] = int(f[1], 16)  # (`OFFSET -`: a forced object's end)
    return out


def us_objects(b):
    """[(section, US address, size, object name)] of the US link (build/us/*.map)"""
    mp = os.path.join(ROOT, 'build/us', 'slus_012.51.map' if b == 'main' else b + '.map')
    out = []
    for l in open(mp):
        m = re.match(r'\s*\.(rodata|text)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)', l)
        if m and int(m.group(3), 16) and m.group(4).endswith('.c.o'):
            out.append((m.group(1), int(m.group(2), 16), int(m.group(3), 16), os.path.basename(m.group(4))[:-4]))
    return out


def masked_pointers(data):
    out = bytearray(data)
    for i in range(0, len(data) - 3, 4):
        if 0x80000000 <= int.from_bytes(data[i:i + 4], 'little') < 0x80200000:
            out[i:i + 4] = b'\xaa' * 4
    return bytes(out)


def object_layout(ver, b, lines, size, off0):
    """the yaml's c and .rodata lines for VER: found objects stay C, the rest asm (OBJECT_LAYOUT)"""
    us_vram = {l.split()[0]: int(l.split()[1], 16) for l in open(C('overlays.us.txt')) if l[:1] not in '#\n'}
    if b == 'main':
        us = open(os.path.join(ROOT, 'disks/us/SLUS_012.51'), 'rb').read()[0x800:]
        vb = open(exe_of(ver), 'rb').read()[0x800:]
        uv = vv = 0x80010000
    else:
        us = open(os.path.join(ROOT, f'disks/us/ovl/{b[4:]}.bin'), 'rb').read()
        vb = open(os.path.join(ROOT, f'disks/{ver}/ovl/{b[4:]}.bin'), 'rb').read()
        uv, vv = us_vram[b[4:]], OVL_VRAM.get(ver, {}).get(b[4:], us_vram[b[4:]])
    mc = (masked_code(us), masked_code(vb))
    mp = (masked_pointers(us), masked_pointers(vb))
    objs = us_objects(b)
    us_text = {name: (a, n) for sec, a, n, name in objs if sec == 'text'}
    found = {}

    def pointers_agree(name, a, n, h):
        """a rodata hit's pointers into the object's own code point to the same places in it as in US"""
        if name not in us_text or name not in found['text']:
            return True
        ta, tn = us_text[name]
        jt = found['text'][name][0] + vv
        for i in range(0, n - 3, 4):
            u = int.from_bytes(us[a - uv + i:a - uv + i + 4], 'little')
            if ta <= u < ta + tn:
                j = int.from_bytes(vb[h + i:h + i + 4], 'little')
                if j - jt != u - ta:
                    return False
        return True
    for sec in ('text', 'rodata'):
        su, sv = mc if sec == 'text' else mp
        lst = [o for o in objs if o[0] == sec]
        hits = {}
        for _, a, n, name in lst:
            chunk = su[a - uv:a - uv + n]
            hits[name] = [m.start() for m in re.finditer(re.escape(chunk), sv) if m.start() % 4 == 0]
            if sec == 'rodata':
                hits[name] = [h for h in hits[name] if pointers_agree(name, a, n, h)]
        place = {name: h[0] for name, h in hits.items() if len(h) == 1}
        # several hits: the one that butts against a placed neighbour (in US order)
        for k, (_, a, n, name) in enumerate(lst):
            if name in place or not hits[name]:
                continue
            prev = lst[k - 1] if k else None
            nxt = lst[k + 1] if k + 1 < len(lst) else None
            for h in hits[name]:
                if prev and prev[3] in place and (place[prev[3]] + prev[2] + 3) & ~3 == h or \
                        nxt and nxt[3] in place and (h + n + 3) & ~3 == place[nxt[3]]:
                    place[name] = h
                    break
        found[sec] = {name: (place[name], n) for _, a, n, name in lst if name in place}
    rod_names = {o[3] for o in objs if o[0] == 'rodata'}
    keep = {name for name in found['text'] if name not in rod_names or name in found['rodata']}
    keep |= {name for name in found['rodata'] if name not in {o[3] for o in objs if o[0] == 'text'}}
    # the rodata and text areas: from the yaml (the first .rodata and c lines, the data line)
    def off(l):
        return int(re.search(r'\[(0x[0-9A-Fa-f]+)', l).group(1), 16)
    # objects forced to C (forced_objects): each runs to the next item of its section (sizes are JP's, unknown here)
    forced = forced_objects(ver, b)
    if forced['text'] or forced['rodata']:
        sub0 = [l for l in lines if re.match(r'\s*- \[0x[0-9A-Fa-f]+, (c|\.rodata),', l)]
        end0 = next((off(l) for l in lines[lines.index(sub0[-1]) + 1:] if re.match(r'\s*- \[0x', l)), size)
        ends = {sec: [o - off0 for name, o in forced[sec].items() if name.startswith('-')] for sec in forced}
        for sec in ('text', 'rodata'):
            for name, o in forced[sec].items():
                if name.startswith('-'):
                    continue  # (`OFFSET -`: only where the forced object before it ends; the rest stays asm/rodata)
                found[sec][name] = (o - off0, None)
                keep.add(name)
        for sec in ('text', 'rodata'):
            starts = sorted([a for a, n in found[sec].values()] + ends[sec])
            text_starts = sorted(a for a, n in found['text'].values())
            for name, (a, n) in list(found[sec].items()):
                if n is None:
                    nxt = [x for x in starts if x > a] + ([x for x in text_starts if x > a] if sec == 'rodata' else [])
                    found[sec][name] = (a, (min(nxt) if nxt else end0 - off0) - a)
    sub = [k for k, l in enumerate(lines) if re.match(r'\s*- \[0x[0-9A-Fa-f]+, (c|\.rodata),', l)]
    first, last = sub[0], sub[-1]
    indent = re.match(r'(\s*)', lines[first]).group(1)
    after = next((off(l) for l in lines[last + 1:] if re.match(r'\s*- \[0x', l)), size)
    rod = sorted((found['rodata'][n][0], n) for n in keep if n in found['rodata'])
    txt = sorted((found['text'][n][0], n) for n in keep if n in found['text'])
    first_c = next((off(l) - off0 for l in lines[first:last + 1] if ', c,' in l), None)  # (mapped: the text's start)
    text_lo = min([t for t, n in txt] + ([first_c] if first_c is not None else []) + [after - off0])
    text_start = min([t for t, n in txt] + [after])
    rod_start = off(lines[first]) if ', .rodata,' in lines[first] else text_start
    others = [l for l in lines[first:last + 1] if not re.match(r'\s*- \[0x[0-9A-Fa-f]+, (c|\.rodata),', l)]
    out = []
    def fill(items, lo, hi, kind, gapkind):
        cur = lo
        for a, n in items:
            cur = (cur + 3) & ~3  # (an object's end is padded to 4: no gap)
            if a > cur:
                out.append(f'{indent}- [0x{cur + off0:X}, {gapkind}]  # {ver}: changed objects')
            out.append(f'{indent}- [0x{a + off0:X}, {kind}, {n}]')
            cur = a + found['text' if kind == 'c' else 'rodata'][n][1]
        cur = (cur + 3) & ~3
        if cur < hi:
            out.append(f'{indent}- [0x{cur + off0:X}, {gapkind}]  # {ver}: changed objects')
    fill(rod, rod_start - off0, text_lo, '.rodata', 'rodata')
    fill(txt, text_lo, after - off0, 'c', 'asm')
    # the other subsegments in the area (data inside .text: textbin, .data) at their mapped places; an asm gap they fall
    # in goes on after them
    for l in others:
        o = off(l)
        same = [x for x in out if off(x) == o]
        if same and (', asm]' in same[0] or ', rodata]' in same[0]):
            out.remove(same[0])  # (the data starts the gap: it takes the gap's place)
        elif same:
            continue
        prev = max((x for x in out if off(x) < o), key=off, default=None)
        out.append(l)
        if prev is not None and (', asm]' in prev or ', rodata]' in prev):
            nxt = min((off(x) for x in out if off(x) > o), default=None)
            # (the gap after the data: unknown size; the data runs to the next line, as in the base version)
    out.sort(key=off)
    # an object's .data / .bss line when the object isn't C in VER: plain data
    tail = []
    for l in lines[last + 1:]:
        m = re.match(r'(\s*- \[0x[0-9A-Fa-f]+, )\.(data|bss), (\w+)\](.*)$', l)
        if m and m.group(3) not in keep:
            l = f'{m.group(1)}{m.group(2)}]{m.group(4)}  # {ver}: {m.group(3)} is not C'
        tail.append(l)
    return lines[:first] + out + tail


def load_map(ver):
    by_name, by_addr = {}, {}
    rows = [l.split() for l in open(os.path.join(ROOT, f'build/vermap.{ver}.txt')) if not l.startswith('#')]
    if ver in CODE_SEARCH:
        found = code_search(ver, rows)
        rows = [r if (r[5] == 'func' or r[5].startswith('func~0.9')) or (r[0], r[1]) not in found else
                [r[0], r[1], r[2], f'0x{found[(r[0], r[1])]:08x}', r[4], 'code'] for r in rows]
    # two US symbols at one VER address (a translated table that shrank): the better-founded one keeps it
    best = {}
    for b, name, ua, va, size, how in rows:
        if va == 'None' or name.startswith('@') or name in ('gcc2_compiled.', '__gnu_compiled_c'):
            continue
        k = (b, va)
        if k not in best or rank(how) > rank(best[k][1]) or (ua == best[k][2] and name < best[k][0]):
            best[k] = (name, how, ua)
    for b, name, ua, va, size, how in rows:
        if va != 'None' and not name.startswith('@') and (b, va) in best and \
                best[(b, va)][2] != ua:
            va = 'None'
        ua = int(ua, 16)
        va = None if va == 'None' else int(va, 16)
        if (b, name) in DROPS.get(VER[0], ()):
            va = None
        if (b, name) in FIXED.get(VER[0], {}):
            va = FIXED[VER[0]][(b, name)]
        if name in forced_syms(VER[0], b):
            va = forced_syms(VER[0], b)[name]
        if (b, name) in DERIVED and va is None:
            (bb, base_name), off = DERIVED[(b, name)]
            base_row = [r for r in rows if r[0] == bb and r[1] == base_name and r[3] != 'None']
            if base_row:
                va = int(base_row[0][3], 16) + off
        if not name.startswith('@'):
            by_name[(b, name)] = va
        by_addr.setdefault(b, {}).setdefault(ua, []).append((name, va, int(size, 16)))
    return by_name, by_addr


def exe_of(ver):
    return sorted(p for p in glob.glob(os.path.join(ROOT, f'disks/{ver}/S*_0*.*')) if not p.endswith('.CNF'))[0]  # (disc 1's: JP keeps all four names)


def provide(ver):
    """build/VER/provide.ld: PROVIDE(name = address) for every name splat made up for a VER address (the address is
    in the name: func_80022B90_es, .L800C6664_es) that the VER asm uses. The linker takes one only where nothing
    defines the name, e.g. a code address inside a hand-written function, or a jump-table label into a function
    the C compiles (verify proves the address right)."""
    names = set()
    pat = re.compile(r'(?<![\w.])((?:\.L|[A-Za-z_]+_)([0-9A-F]{8})_' + ver + r')\b')
    for root, dirs, files in os.walk(os.path.join(ROOT, 'asm', ver)):
        for f in files:
            if f.endswith('.s'):
                names.update(pat.findall(open(os.path.join(root, f), errors='replace').read()))
    os.makedirs(os.path.join(ROOT, 'build', ver), exist_ok=True)
    with open(os.path.join(ROOT, 'build', ver, 'provide.ld'), 'w') as o:
        for name, addr in sorted(names):
            o.write(f'PROVIDE({name} = 0x{addr});\n')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('ver')
    ap.add_argument('--provide', action='store_true', help='only write build/VER/provide.ld (after a split)')
    ap.add_argument('--base', default='us', help='the version whose configs are the template (vermap.py --base)')
    args = ap.parse_args()
    ver = args.ver
    SRC.append(args.base)
    src = args.base
    if args.provide:
        return provide(ver)
    FIX.extend(FIXUPS.get(ver, []))
    VER.append(ver)
    by_name, by_addr = load_map(ver)
    exe_path = exe_of(ver)
    exe = os.path.basename(exe_path)
    base = exe.lower()
    ovls = []
    for l in open(C('overlays.us.txt')):
        if l[:1] in '#\n':
            continue
        ovls.append(l.split()[0])

    def bin_size(b):
        if b == 'main':
            return os.path.getsize(exe_path)
        return os.path.getsize(os.path.join(ROOT, f'disks/{ver}/ovl/{b[4:]}.bin'))

    def vram_of(b):
        if b == 'main':
            return 0x80010000
        return vram_in(b, ver)

    def vram_in(b, v):
        """b's load address in version v"""
        if b == 'main':
            return 0x80010000
        if b[4:] in OVL_VRAM.get(v, {}):
            return OVL_VRAM[v][b[4:]]
        for l in open(C('overlays.us.txt')):
            if l.startswith(b[4:] + ' '):
                return int(l.split()[1], 16)

    def map_addr(b, ua):
        """VER address of US address ua in binary b: a symbol starting there, else the closest symbol before it"""
        syms = by_addr.get(b, {})
        for name, va, size in syms.get(ua, []):
            if va is not None:
                return va, 'exact'
        best = None
        for a, lst in syms.items():
            if a < ua and (best is None or a > best[0]):
                for name, va, size in lst:
                    if va is not None and ua <= a + max(size, 4):  # (<=: a name for the byte right after it)
                        best = (a, va)
        if best:
            return best[1] + ua - best[0], 'inside'
        # between two symbols that moved by the same amount
        lo = max((a for a, lst in syms.items() if a < ua and any(v is not None for n, v, z in lst)), default=None)
        hi = min((a for a, lst in syms.items() if a > ua and any(v is not None for n, v, z in lst)), default=None)
        if lo is not None and hi is not None:
            dl = [v - lo for n, v, z in syms[lo] if v is not None][0]
            dh = [v - hi for n, v, z in syms[hi] if v is not None][0]
            if dl == dh:
                return ua + dl, 'between'
        return None, 'none'

    # symbol files: every symbol of the binary at its VER address, with the US file's attributes and comments
    def write_symbols(us_file, ver_file, b):
        out, seen, dropped, used = [], set(), [], set()
        lo, hi = vram_of(b), vram_of(b) + bin_size(b) + 0x10000000 * 0  # (ranges checked per symbol below)
        us_size = os.path.getsize(exe_of(src) if src != 'us' else os.path.join(ROOT, 'disks/us/SLUS_012.51')) \
            if b == 'main' else os.path.getsize(os.path.join(ROOT, f'disks/{src}/ovl/{b[4:]}.bin'))
        for l in open(us_file):
            m = re.match(r'\s*(\w+)\s*=\s*(0x[0-9A-Fa-f]+)\s*;(.*)$', l)
            if not m:
                out.append(l.rstrip('\n'))
                continue
            name, addr, rest = m.group(1), int(m.group(2), 16), m.group(3)
            seen.add(name)
            inside = vram_in(b, src) <= addr < vram_in(b, src) + us_size - (0x800 if b == 'main' else 0)
            if not inside:
                # another binary's symbol (an overlay calling another overlay): its address there
                other = [v for (bb, n), v in by_name.items() if n == name and bb != b and v is not None]
                if other:
                    out.append(f'{name} = 0x{other[0]:08X};{rest}')
                else:
                    out.append(l.rstrip('\n'))  # kernel, scratchpad, other RAM: the same in every version
                continue
            va = fixup(b, addr) or by_name.get((b, name))
            if (b, name) not in by_name and name in forced_syms(VER[0], b):
                va = forced_syms(VER[0], b)[name]  # (config/<ver>_objects: also names no symbol of their own)
                if va is None:
                    dropped.append(name)
                    continue
            elif va is None and (b, name) not in by_name:
                # not a symbol of its own in the US build (a field of another one under its own name): the place
                # inside the symbol that holds it
                va, how = map_addr(b, addr)
            elif va is None:
                va = fixup(b, addr)
            if va is None or va in used:
                dropped.append(name)
                continue
            used.add(va)
            if 'size:' in rest:
                rest = re.sub(r'\s*size:0x[0-9A-Fa-f]+', '', rest) if not same_size(b, name) else rest
            out.append(f'{name} = 0x{va:08X};{rest}')
        # names the US build gave by address (func_/D_/jtbl_...) that the shared C uses: same names in VER
        extra = []
        for (bb, name), va in sorted(by_name.items(), key=lambda kv: kv[1] or 0):
            if bb != b or va is None or name in seen or name in ('gcc2_compiled.', '__gnu_compiled_c'):
                continue
            if name in {n for n, a, t in new_syms(VER[0], b)}:
                continue
            if name.startswith('@') or name.endswith('_' + src) or b != 'main' and (('main', name) in by_name):
                continue
            if va in used:
                continue
            if b == 'main' and sizes.get((b, name), (0,))[0] >= OVERLAY_AREA:
                # main's names for overlay entry points it calls (splat labels them in main's zero-filled overlay
                # area): linker-only, since symbols.VER.txt is applied to every overlay's split too
                MAIN_OVERLAY_NAMES.append(f'{name} = 0x{va:08X};')
                continue
            used.add(va)
            extra.append(f'{name} = 0x{va:08X};')
            seen.add(name)
        return keep_unmigrated(out), keep_unmigrated(extra), dropped

    sizes = {}
    for b in ['main'] + ['ovl_' + o for o in ovls]:
        for ua, lst in by_addr.get(b, {}).items():
            for name, va, size in lst:
                sizes[(b, name)] = (ua, va, size)

    def same_size(b, name):
        # a symbol keeps its size when the next symbol is as far from it in VER as in US
        ua, va, size = sizes.get((b, name), (None, None, None))
        if va is None:
            return False
        nxt_u = min((u for (bb, n), (u, v, s) in sizes.items() if bb == b and u > ua and v is not None), default=None)
        if nxt_u is None:
            return True
        nv = [v for (bb, n), (u, v, s) in sizes.items() if bb == b and u == nxt_u and v is not None][0]
        return nv - va == nxt_u - ua

    # rodata the C includes whole (INCLUDE_RODATA): splat must emit it as its own file in VER too, even where VER's
    # code lets it migrate into a function (another function that used it changed)
    included = set()
    for f in glob.glob(os.path.join(ROOT, 'src/*/*.c')):
        included.update(re.findall(r'INCLUDE_RODATA\(\s*"[^"]*",\s*(\w+)\s*\)', open(f).read()))

    def keep_unmigrated(lines):
        out = []
        for l in lines:
            m = re.match(r'\s*(\w+)\s*=\s*0x[0-9A-Fa-f]+\s*;(.*)$', l)
            if m and m.group(1) in included and 'force_not_migration' not in m.group(2):
                c = m.group(2).strip()
                l = l.split(';')[0] + '; // force_not_migration:True' + (' ' + c[2:].strip() if c.startswith('//')
                                                                         else '')
            out.append(l)
        return out

    report = []
    # main: game symbols, psyq symbols, plus the address-named ones (in symbols.VER.txt)
    o1, e1, d1 = write_symbols(C(f'symbols.{src}.txt'), None, 'main')
    o2, e2, d2 = write_symbols(C(f'symbols.psyq.{src}.txt'), None, 'main')
    psyq_names = {re.match(r'\s*(\w+)', l).group(1) for l in o2 if re.match(r'\s*\w+\s*=', l)}
    e1 = [l for l in e1 if l.split()[0] not in psyq_names]
    o1 += [f'{n} = 0x{a:08X}; // {attr}' for n, a, attr in new_syms(ver, 'main')]
    open(C(f'symbols.{ver}.txt'), 'w').write('\n'.join(o1 + [f'// address-named US symbols at their {ver} address '
                                                              f'(tools/gen_version.py)'] + e1) + '\n')
    open(C(f'symbols.psyq.{ver}.txt'), 'w').write('\n'.join(o2) + '\n')
    report.append(('main', d1 + d2))
    for o in ovls:
        b = 'ovl_' + o
        o3, e3, d3 = write_symbols(C(f'symbols.{b}.{src}.txt'), None, b)
        o3 += [f'{n} = 0x{a:08X}; // {attr}' for n, a, attr in NEW.get(ver, {}).get(b, [])]
        o3 += [f'{n} = 0x{a:08X}; // {attr}' for n, a, attr in forced_new(ver, b)]
        open(C(f'symbols.{b}.{ver}.txt'), 'w').write('\n'.join(o3 + [f'// address-named US symbols at their {ver} '
                                                                       f'address (tools/gen_version.py)'] + e3) + '\n')
        report.append((b, d3))
        if os.path.exists(C(f'symbols.psyq.{b}.{src}.txt')):
            o4, e4, d4 = write_symbols(C(f'symbols.psyq.{b}.{src}.txt'), None, b)
            open(C(f'symbols.psyq.{b}.{ver}.txt'), 'w').write('\n'.join(o4) + '\n')
            report.append((b + ' psyq', d4))
    # xrefs: overlay functions main names
    xo = []
    for l in open(C(f'xrefs.{src}.txt')):
        m = re.match(r'(\s*)(\w+)(\s*=\s*)(0x[0-9A-Fa-f]+)(;.*)$', l.rstrip('\n'))
        if m:
            owner = re.search(r'ovl_([0-9a-f]{2})(?:\s+(\w+))?', m.group(5))
            va = by_name.get(('ovl_' + owner.group(1), m.group(2))) if owner else None
            if va is None and owner and owner.group(2):  # (the overlay's own name for it, in the comment)
                va = by_name.get(('ovl_' + owner.group(1), owner.group(2)))
            if va is None:
                for o in ovls:
                    va = va or by_name.get(('ovl_' + o, m.group(2)))
            if va is None:
                report.append(('xrefs', [m.group(2)]))
                continue
            xo.append(f'{m.group(1)}{m.group(2)}{m.group(3)}0x{va:08X}{m.group(5)}')
        else:
            xo.append(l.rstrip('\n'))
    open(C(f'xrefs.{ver}.txt'), 'w').write('\n'.join(xo) + '\n')

    # names the US asm gave to addresses inside other symbols (splat's undefined_syms_auto, e.g. a struct field
    # read by its own address): the same place in VER, for the linker only (config/aliases[.ovl_XX].VER.txt)
    defined = set()
    for f in glob.glob(C(f'symbols*.{ver}.txt')):
        for l in open(f):
            m = re.match(r'\s*(\w+)\s*=', l)
            if m:
                defined.add(m.group(1))
    for b in ['main'] + ['ovl_' + o for o in ovls]:
        srcs = [C(f'undefined_syms_auto.{src}.txt' if b == 'main' else f'undefined_syms_auto.{b}.{src}.txt')]
        if src != 'us':  # the base version's own linker-only names, except splat's for its addresses
            srcs.append(C(f'aliases.{src}.txt' if b == 'main' else f'aliases.{b}.{src}.txt'))
        rows, miss, done = [], [], set()
        for l in (x for f in srcs for x in open(f)):
            m = re.match(r'\s*(\w+)\s*=\s*(0x[0-9A-Fa-f]+)', l)
            if not m or m.group(1) in defined or m.group(1) in done or m.group(1).endswith('_' + src):
                continue
            done.add(m.group(1))
            name, ua = m.group(1), int(m.group(2), 16)
            if forced_syms(ver, b).get(name, 0) is None:
                continue  # (config/<ver>_objects: `sym NAME none`, VER has no such thing)
            if not 0x80010000 <= ua < 0x80200000:
                continue  # (kernel, hardware: unchanged, splat writes them again)
            owner = b if b != 'main' and ua >= vram_in(b, src) else 'main'
            va, how = map_addr(owner, ua)
            if va is None:
                miss.append(name)
                continue
            rows.append(f'{name} = 0x{va:08X};')
        rows += [f'{n} = 0x{a:08X};' for n, a in ALIASES.get(ver, {}).get(b, {}).items()]
        if b == 'main':
            rows += MAIN_OVERLAY_NAMES
        name = f'aliases.{ver}.txt' if b == 'main' else f'aliases.{b}.{ver}.txt'
        open(C(name), 'w').write(''.join(r + '\n' for r in rows))
        report.append((name, miss))

    # yamls
    def yaml_for(b, us_yaml, ver_yaml, target):
        t = open(us_yaml).read()
        sexe = 'SLUS_012.51' if src == 'us' else os.path.basename(exe_of(src))
        t = t.replace(f'disks/{src}/{sexe}', f'disks/{ver}/{exe}').replace(f'disks/{src}/', f'disks/{ver}/')
        t = t.replace(f'asm/{src}/', f'asm/{ver}/').replace(f'build/{src}', f'build/{ver}')
        t = t.replace(f'.{src}.txt', f'.{ver}.txt')
        if b == 'main':
            t = t.replace(f'name: {sexe}', f'name: {exe}').replace(sexe.lower(), base)
        # names splat makes up are VER addresses: keep them apart from the US address names the shared C uses
        if src == 'us':
            t = t.replace('options:\n', f'options:\n  symbol_name_format: $VRAM_{ver}\n', 1)
        else:
            t = t.replace(f'$VRAM_{src}', f'$VRAM_{ver}').replace(f'# {src} only', '# PAL only')
        sha = hashlib.sha1(open(target, 'rb').read()).hexdigest()
        t = re.sub(r'sha1: [0-9a-f]+', f'sha1: {sha}', t)
        t = re.sub(r'#.*byte-identical.*\n', '', t, count=1) if b == 'main' else t
        vram, svram = vram_of(b), vram_in(b, src)
        if vram != svram:
            t = t.replace(f'vram: 0x{svram:08X}', f'vram: 0x{vram:08X}')
        off0 = 0x800 if b == 'main' else 0
        lines, bad = [], []
        for l in t.split('\n'):
            m = re.match(r'(\s*- \[)(0x[0-9A-Fa-f]+)(.*)$', l)
            if m:
                o = int(m.group(2), 16)
                if m.group(3).strip() == ']':  # the end
                    no = bin_size(b)
                elif o < off0:
                    no = o
                else:
                    va, how = map_addr(b, svram + o - off0)
                    if va is None:
                        bad.append(l.strip())
                        no = o
                    else:
                        no = va - vram + off0
                        if how != 'exact':
                            bad.append(f'{l.strip()} ({how})')
                l = f'{m.group(1)}0x{no:X}{m.group(3)}'
            lines.append(l)
        if ver in OBJECT_LAYOUT:
            lines = object_layout(ver, b, lines, bin_size(b), off0)
        for old, new in YAML_EDITS.get(ver, {}).get(b, []):
            lines = [new if l.strip() == old else l for l in lines]
        extra = NEW_SUBSEGMENTS.get(ver, {}).get(b, [])
        if extra:
            out, pending = [], sorted(extra)
            for l in lines:
                m = re.match(r'(\s*)- \[(0x[0-9A-Fa-f]+)', l)
                while m and pending and pending[0][0] < int(m.group(2), 16):
                    o, typ, name = pending.pop(0)
                    out.append(f'{m.group(1)}- [0x{o:X}, {typ}' + (f', {name}]' if name else ']') + f'  # {ver} only')
                out.append(l)
            lines = out
        open(ver_yaml, 'w').write('\n'.join(lines))
        return bad

    main_yaml = C('slus_012.51.yaml') if src == 'us' else C(os.path.basename(exe_of(src)).lower() + '.yaml')
    report.append(('main yaml', yaml_for('main', main_yaml, C(f'{base}.yaml'), exe_path)))
    ov_rows = []
    for o in ovls:
        b = 'ovl_' + o
        target = os.path.join(ROOT, f'disks/{ver}/ovl/{o}.bin')
        report.append((b + ' yaml', yaml_for(b, C(f'{b}.yaml' if src == 'us' else f'{b}.{src}.yaml'),
                                              C(f'{b}.{ver}.yaml'), target)))
    # overlays.VER.txt: the .text and .data starts from the new yamls
    out = []
    for l in open(C('overlays.us.txt')):
        if l[:1] in '#\n':
            out.append(l.rstrip('\n'))
            continue
        t = l.split(None, 4)
        y = open(C(f'ovl_{t[0]}.{ver}.yaml')).read()
        cs = re.findall(r'- \[(0x[0-9A-F]+), c,', y)
        ds = re.findall(r'- \[(0x[0-9A-F]+), (?:data|\.data)', y)
        text = cs[0][2:] if cs else t[2]
        data = ds[0][2:] if ds else t[3]
        out.append(f'{t[0]} {vram_in("ovl_" + t[0], ver):08X} {text:5s} {data:7s} ' + (t[4].rstrip('\n') if len(t) > 4 else ''))
    open(C(f'overlays.{ver}.txt'), 'w').write('\n'.join(out) + '\n')
    # checksums
    open(C(f'checksums.{ver}.sha1'), 'w').write(
        f'{hashlib.sha1(open(exe_path, "rb").read()).hexdigest()}  build/{ver}/{exe}\n')
    open(C(f'checksums.ovl.{ver}.sha1'), 'w').write(''.join(
        f'{hashlib.sha1(open(os.path.join(ROOT, f"disks/{ver}/ovl/{o}.bin"), "rb").read()).hexdigest()}  '
        f'build/{ver}/ovl_{o}.bin\n' for o in ovls))
    for what, items in report:
        if items:
            print(f'{what}: {len(items)}: ' + ', '.join(items[:12]) + (' ...' if len(items) > 12 else ''))


if __name__ == '__main__':
    main()
