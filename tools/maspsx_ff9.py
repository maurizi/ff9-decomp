#!/usr/bin/env python3
"""maspsx with one fix, used by the Makefile in place of tools/maspsx/maspsx.py (same arguments).

ASPSX puts a nop between mflo/mfhi and a mult/div two instructions later when the instruction between them is a
plain load (lw $4,156($18)); maspsx leaves that case to its $at handling, which adds nothing for a load that doesn't
go through $at. The PAL build's btl_setUnitFade (ovl_0b) has the case; every NTSC-U binary still matches with the
fix. The upstream submodule is untouched: the fix is applied to its source as it is loaded."""
import importlib.util
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
MASPSX = os.path.join(HERE, 'maspsx')

OLD = '''                if inst == next_instruction:
                    op, *_ = inst.strip().split()
                    if op in load_mnemonics:
                        # allow for $at handling later in the script
                        skip = 0
                        break
'''
NEW = '''                if inst == next_instruction:
                    op, *_ = inst.strip().split()
                    if op in load_mnemonics and not uses_at(inst):
                        res.append(inst)
                        res.append("nop  # DEBUG: mflo/mfhi with mult/div/rem and a load (maspsx_ff9.py)")
                        break
                    if op in load_mnemonics:
                        # allow for $at handling later in the script
                        skip = 0
                        break
'''


def load_patched():
    path = os.path.join(MASPSX, 'maspsx', '__init__.py')
    src = open(path).read()
    if src.count(OLD) != 1:
        sys.exit('maspsx_ff9.py: tools/maspsx changed, the fix no longer applies')
    spec = importlib.util.spec_from_loader('maspsx', loader=None, origin=path)
    mod = importlib.util.module_from_spec(spec)
    mod.__file__ = path
    mod.__path__ = [os.path.dirname(path)]
    sys.modules['maspsx'] = mod
    exec(compile(src.replace(OLD, NEW), path, 'exec'), mod.__dict__)


load_patched()
sys.argv[0] = os.path.join(MASPSX, 'maspsx.py')
exec(compile(open(sys.argv[0]).read(), sys.argv[0], 'exec'), {'__name__': '__main__', '__file__': sys.argv[0]})
