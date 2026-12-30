import os as _os; ROOT = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/'); BUILD = ROOT + '/build'; DATA = ROOT + '/data'; GEN = ROOT + '/gen'; SRC = ROOT + '/src'; GAME = 'C:/Games/Runaway - A Road Adventure'
"""Emulate the six per-chapter functions that fill the inventory item name table (stride 81 at 0x6db4d1)."""
import pefile, json, struct
from unicorn import *
from unicorn.x86_const import *
EXE = GAME + '/Runaway.exe'
pe = pefile.PE(EXE); base = pe.OPTIONAL_HEADER.ImageBase; size = (pe.OPTIONAL_HEADER.SizeOfImage + 0xfff) & ~0xfff
TABLE = 0x6db4d1; REC = 81; N = 130

def run(addr):
    mu = Uc(UC_ARCH_X86, UC_MODE_32)
    mu.mem_map(base, size)
    mu.mem_write(base, pe.header)
    for s in pe.sections: mu.mem_write(base + s.VirtualAddress, s.get_data())
    mu.mem_map(0x10000000, 0x200000); sp = 0x10100000
    mu.mem_map(0xDEAD0000, 0x1000)
    mu.mem_write(sp, struct.pack('<I', 0xDEAD0000)); mu.reg_write(UC_X86_REG_ESP, sp)
    cnt = [0]
    def hook(uc, a, sz, ud):
        cnt[0] += 1
        if a == 0xDEAD0000 or cnt[0] > 30000000: uc.emu_stop(); return
        code = bytes(uc.mem_read(a, sz))
        if code[0] == 0xE8 or (code[0] == 0xFF and (code[1] >> 3) & 7 in (2, 3)):
            uc.reg_write(UC_X86_REG_EAX, 0); uc.reg_write(UC_X86_REG_EIP, a + sz)
    mu.hook_add(UC_HOOK_CODE, hook)
    try: mu.emu_start(addr, 0xDEAD0000, timeout=60000000)
    except UcError as e: return None
    return bytes(mu.mem_read(TABLE, REC * N))

out = {}
for a in ['00582540', '00583b90', '005859b0', '005882c0', '0058bc20', '0058ced0']:
    d = run(int(a, 16)); items = {}
    for i in range(N):
        t = d[i * REC:(i + 1) * REC].split(bytes([0]))[0]
        if t: items[i] = t.decode('latin1')
    out[a] = items
json.dump(out, open(DATA + '/item_names_raw.json', 'w'), ensure_ascii=False, indent=1)
for a, v in out.items(): print(a, len(v), list(v.items())[:7])
