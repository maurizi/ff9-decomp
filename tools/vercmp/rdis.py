"""rdis.py BIN_FILE VRAM START END: the instructions of a raw binary between two addresses (hex), one a line (rabbitizer:
in the decomp docker)"""
import sys, struct, rabbitizer
p, vram, start, end = sys.argv[1], int(sys.argv[2], 16), int(sys.argv[3], 16), int(sys.argv[4], 16)
d = open(p, 'rb').read()
for a in range(start, end, 4):
    w = struct.unpack_from('<I', d, a - vram)[0]
    print(hex(a), rabbitizer.Instruction(w, vram=a).disassemble())
