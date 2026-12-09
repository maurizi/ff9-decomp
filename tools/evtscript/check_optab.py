"""Check optab.json's argument widths against evt_execInstr (src/main/event.c), and optionally disassemble every
battle encounter's script with evtdis.

Widths come from the order of the argument reads in each case of evt_execInstr's top-level switch:
evt_getArg8/evt_getObjectArg = b, evt_getArg16 = w, evt_getArg24 = t, a raw `*g_evtCurObj->ip++` = r (a case that
falls through gets the next case's reads too). Cases whose reads sit in exclusive branches are counted by hand in
BRANCHED (keep it up to date when a case changes); the check fails when another case reads inside a branch.

Usage: check_optab.py [--battles]     (--battles needs the discs' FF9.IMG, see encounter_catalog.find_image)"""
import os, re, sys, json, argparse

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))

# ops whose reads depend on a branch, counted by hand from evt_execInstr
BRANCHED = {
    0x38: 'b',      # BTL_ENEMY_CMD: one read in each level's case (level 2 reads none: the flags byte is given back)
    0x4B: 'bbb',    # SET_RADIUS: three reads whether or not the object is an actor
    0xDE: 'bw',     # SET_CHR_NAME: the text id is read in both branches
    0xFE: 'bbbbb',  # PARTY_JOIN: class and row are read in both branches
    # the second argument is only read for a valid character (scripts always pass one)
    0x62: 'bb', 0xDB: 'bb', 0xF1: 'bw', 0xF2: 'bw',
    0x91: 'b', 0x1B: 'b', 0x57: 'b', 0xCE: 't', 0xCF: 't', 0x23: 'ww', 0xA5: 'ww',  # read in the condition itself
    0x43: 'b', 0x29: 'bww',  # 0x29: count, then count x (x, z); evtdis decodes it as 'N'
    0x77: 'ww', 0x8F: 'bbbb', 0xB2: 'bw',  # straight-line reads before or inside a condition
    0x18: 'br', 0x1A: 'br',  # the function byte is read only when the call goes ahead (else the op retries)
}
SKIP = {0x07, 0x08, 0x09, 0xFF}  # NEW_*: decoded by evtdis itself; 0xFF: the 0xFFxx ops (checked one by one)

READ = re.compile(r'evt_getArg(8|16|24)(?:_inline)?\(|evt_getObjectArg\(|\*g_evtCurObj->ip\+\+')
COND = re.compile(r'\b(if|else|switch|while|for)\b|\?')
WIDTH = {'8': 'b', '16': 'w', '24': 't'}


def op_values():
    vals = {}
    for m in re.finditer(r'^#define (EVT_OP_\w+) (0x[0-9A-Fa-f]+)\b', open(os.path.join(ROOT, 'include/ff9.h')).read(), re.M):
        vals[m.group(1)] = int(m.group(2), 16)
    return vals


def reads(text):
    return ''.join('b' if m.group(1) is None and 'Object' in m.group(0) else
                   'r' if m.group(1) is None else WIDTH[m.group(1)] for m in READ.finditer(text))


def cases(indent):
    """{op: (reads, branched)} for the switch whose `case` lines start with `indent` inside evt_execInstr."""
    vals = op_values()
    src = open(os.path.join(ROOT, 'src/main/event.c')).read().split('\n')
    start = next(i for i, l in enumerate(src) if l.startswith('s32 evt_execInstr(void)'))
    end = next(i for i in range(start, len(src)) if src[i] == '}')
    blocks = []  # [labels, body lines]
    for l in src[start:end]:
        m = re.match(indent + r'(?:case (\w+)|default):', l)
        if m:
            if not blocks or blocks[-1][1]:
                blocks.append([[], []])
            if m.group(1):
                v = m.group(1)
                if v in vals or v[0].isdigit():
                    blocks[-1][0].append(vals[v] if v in vals else int(v, 0))
            continue
        if blocks:
            blocks[-1][1].append(l)
    out = {}
    for k, (labels, body) in enumerate(blocks):
        text = '\n'.join(body)
        r = reads(text)
        branched = False
        seen_cond = False
        for l in body:
            if COND.search(l):
                seen_cond = True
                if READ.search(l):
                    branched = True
            elif seen_cond and READ.search(l):
                branched = True
        j = k
        while not re.search(r'\breturn\b[^;]*;\s*}?\s*$', '\n'.join(blocks[j][1]).rstrip()) and j + 1 < len(blocks):
            j += 1  # falls through
            r += reads('\n'.join(blocks[j][1]))
        for op in labels:
            out[op] = (r, branched)
    return out


def check_table():
    tab = json.load(open(os.path.join(HERE, 'optab.json')))
    found = {**cases('    '), **{0xFF00 | (op & 0xFF): v for op, v in cases('        ').items() if op >= 0xFF00}}
    bad = 0
    for op, (r, branched) in sorted(found.items()):
        if op in SKIP or op < 0x07:
            continue
        want = BRANCHED.get(op)
        if branched and want is None:
            print(f'{op:#x}: reads inside a branch ({r!r} counted in order); add it to BRANCHED by hand'); bad += 1
            continue
        want = want if want is not None else r
        have = tab.get(f'{op:x}', {}).get('args')
        if have != want:
            print(f'{op:#x}: optab.json {have!r}, evt_execInstr {want!r}'); bad += 1
    print(f'{len(found)} ops compared, {bad} problems')
    return bad


def check_battles():
    sys.path.insert(0, os.path.dirname(HERE)); sys.path.insert(0, HERE)
    from encounter_catalog import Img, db_items, script_functions, find_image
    import evtdis
    seen, bad = {}, {}
    for disc in (1, 2, 3, 4):
        path = find_image(disc)
        if not path:
            continue
        img = Img(path)
        for fid, sec, n in img.files(5):
            if fid in seen:
                continue
            data = img.read(sec * 2048, n * 2048)
            ev = [o for k, o in db_items(data) if data[o:o + 2] == b'EV']
            seen[fid] = 1
            for e, tag, code in script_functions(data, ev[0]):
                try:
                    lines = list(evtdis.listing(code))
                    msg = next((l.strip() for l in lines if ' ?? ' in l or l.endswith('??') or 'not an instruction' in l), None)
                except Exception as ex:
                    msg = f'{type(ex).__name__}: {ex}'
                if msg:
                    bad.setdefault(fid, []).append(f'entry {e} tag {tag}: {msg}')
    for fid, v in sorted(bad.items()):
        print(f'battle {fid}: ' + '; '.join(v))
    print(f'{len(seen)} battle encounters, {len(bad)} with functions that fail to disassemble')
    return len(bad)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('--battles', action='store_true', help='also disassemble every battle encounter script')
    a = p.parse_args()
    n = check_table()
    if a.battles:
        n += check_battles()
    sys.exit(1 if n else 0)
