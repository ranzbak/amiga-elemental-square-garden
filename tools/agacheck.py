"""agacheck.py renderaga68k.elf playaga film.dat aga.dat first step : the 68k code of the pictures for AGA, in the Unicorn emulator, against the PC's: the same pixels in the same colours, with three buffers in turn as in
the program. Every step-th picture; step need not be whole. Needs the python module unicorn. After tools/enginecheck.py."""
import struct
import subprocess
import sys

import numpy as np
from unicorn import Uc, UcError, UC_ARCH_M68K, UC_MODE_BIG_ENDIAN
from unicorn.m68k_const import UC_CPU_M68K_M68040, UC_M68K_REG_A7, UC_M68K_REG_D0, UC_M68K_REG_PC

W, H = 320, 180
STACK, END = 0xf00000, 0xf02000                                 # below them the program
DAT, DAT2, CANVAS, BUFFERS, PLANES = 0x1000000, 0x1a00000, 0x1c00000, 0x1c80000, 0x1d00000
PITCH = 12                                                      # longs from row to row: more than a row has, as on some screens
WAS, DEPTH, COLOUR, LONGS = 9, 1809, 1811, 2067                 # the longs of src/aga.h's Buffer
elf, dat, dat2 = (open(sys.argv[i], 'rb').read() for i in (1, 3, 4))
word = lambda b, o, n=4: int.from_bytes(b[o:o + n], 'big')
first, step = float(sys.argv[5]), float(sys.argv[6])
count = int((4744 - first) / step) + 1

uc = Uc(UC_ARCH_M68K, UC_MODE_BIG_ENDIAN)
uc.ctl_set_cpu_model(UC_CPU_M68K_M68040)
uc.mem_map(0, 0x1000000)
uc.mem_map(DAT, 0x1000000)
for i in range(word(elf, 44, 2)):                               # the ELF's segments
    t, off, va, _, size = (word(elf, word(elf, 28) + 32 * i + 4 * k) for k in range(5))
    if t == 1:
        uc.mem_write(va, elf[off:off + size])
sections = [[word(elf, word(elf, 32) + 40 * i + 4 * k) for k in range(10)] for i in range(word(elf, 48, 2))]
sym = {}
for s in sections:
    if s[1] == 2:
        names = elf[sections[s[6]][4]:]
        for o in range(s[4], s[4] + s[5], 16):
            n = word(elf, o)
            sym[names[n:names.index(b'\0', n)].decode()] = word(elf, o + 4)


def call(name, *a):
    sp = STACK - 4 * len(a) - 4
    uc.mem_write(sp, struct.pack('>%dI' % (len(a) + 1), END, *a))
    uc.reg_write(UC_M68K_REG_A7, sp)
    try:
        uc.emu_start(sym[name], END)
    except UcError as e:
        sys.exit('%s: %s at %x' % (name, e, uc.reg_read(UC_M68K_REG_PC)))
    return uc.reg_read(UC_M68K_REG_D0)


uc.mem_write(DAT, dat)
uc.mem_write(DAT2, dat2)
assert call('aga_open', DAT, len(dat)) and call('aga_bitmaps', DAT2, len(dat2), CANVAS)
for b in range(3):
    uc.mem_write(BUFFERS + 0x4000 * b, struct.pack('>9I', *(PLANES + (8 * b + k) * PITCH * 4 * H for k in range(8)), PITCH))
    call('aga_buffer', BUFFERS + 0x4000 * b)

pc = subprocess.Popen([sys.argv[2], *sys.argv[3:5], str(first), str(count), str(step)], stdout=subprocess.PIPE)
fail = False
for p in range(count):
    t, b = first + p * step, p % 3
    at = BUFFERS + 0x4000 * b
    call('aga_picture', word(struct.pack('>f', t), 0), at)
    longs = np.frombuffer(uc.mem_read(at, 4 * (LONGS + 1)), '>u4')
    planes = np.frombuffer(uc.mem_read(PLANES + 8 * b * PITCH * 4 * H, 8 * PITCH * 4 * H), np.uint8).reshape(8, H, -1)
    bits = np.unpackbits(planes, axis=2)[:longs[DEPTH], :, :W]
    colour = longs[COLOUR:COLOUR + 256][(bits.astype(np.uint16) << np.arange(longs[DEPTH])[:, None, None]).sum(0)]
    ours = np.stack([colour >> 16, colour >> 8 & 255, colour & 255], 2).astype(np.uint8)
    off = (ours != np.frombuffer(pc.stdout.read(3 * W * H), np.uint8).reshape(H, W, 3)).any(2).sum()
    if off:
        fail = True
        print('%.2f: %d pixels off: WRONG' % (t, off))
print('%d pictures of the 68k for AGA%s' % (count, '' if fail else ', all the same to the pixel'))
sys.exit(fail)
