#!/usr/bin/env python3
import sys, struct, re

def find_str(buf, s):
    pat = s.encode() + b'\x00'
    return [m.start() for m in re.finditer(re.escape(pat), buf)]

def find_xrefs(buf, str_off):
    out = []
    for i in range(0, len(buf) - 8, 4):
        ins1 = struct.unpack_from('<I', buf, i)[0]
        ins2 = struct.unpack_from('<I', buf, i + 4)[0]
        if (ins1 & 0x9F000000) == 0x90000000 and (ins2 & 0xFFC00000) == 0x91000000:
            imm = ((ins1 >> 5) & 0x7FFFF) << 2 | ((ins1 >> 29) & 3)
            if imm & 0x100000:
                imm -= 0x200000
            page = (i & ~0xFFF) + imm * 4096
            add_imm = (ins2 >> 10) & 0xFFF
            if page + add_imm == str_off:
                out.append(i)
    return out

if __name__ == '__main__':
    buf = open(sys.argv[1], 'rb').read()
    for name in sys.argv[2:]:
        hits = find_str(buf, name)
        print(f'[+] {name}: str={[hex(h) for h in hits]}')
        for h in hits:
            print('    xrefs:', [hex(x) for x in find_xrefs(buf, h)][:8])
