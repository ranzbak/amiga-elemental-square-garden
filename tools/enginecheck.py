"""enginecheck.py render68k.elf engine.so squares.dat [pictures from step]: the 68k code of the 3D engine's pictures, in the Unicorn emulator, against the PC's.
Both make the textures, which must be the same, and draw the same pictures, by the model of the engine (tools/honig/model.c) with what the 68k writes to its registers. The pictures must be the same
to the pixel, and while the engine works nothing but its registers may be written: each store goes to the memory then, and the next job waits for it. Needs the python module unicorn.
After Masagin's tools/honigcheck.py."""
import ctypes as C
import struct
import sys

from unicorn import Uc, UcError, UC_ARCH_M68K, UC_MODE_BIG_ENDIAN, UC_PROT_ALL, UC_HOOK_MEM_WRITE, UC_HOOK_CODE
from unicorn.m68k_const import UC_CPU_M68K_M68040, UC_M68K_REG_A7, UC_M68K_REG_D0, UC_M68K_REG_PC

W, H = 640, 360
RAM, SIZE = 0x40000000, 64 << 20                                # what the engine sees; the card is where it begins
STACK, STUBS, END = 0xf00000, 0xf01000, 0xf02000                # below them the program
DAT, LISTS, TEXTURES = 0x1000000, 0x1800000, 0x1900000          # memory that it does not see
elf = open(sys.argv[1], 'rb').read()
dat = open(sys.argv[3], 'rb').read()
word = lambda b, o, n=4: int.from_bytes(b[o:o + n], 'big')


class Mag(C.Structure):                                         # tools/honig/model.h
    _fields_ = [('reg', C.c_uint32 * 12), ('half', C.c_uint16 * 6), ('run', C.c_uint32 * 5), ('light', C.c_uint16), ('size', C.c_int),
                ('mem', C.c_void_p), ('base', C.c_uint32), ('bytes', C.c_uint32), ('pixel', C.c_void_p), ('arg', C.c_void_p)]


so = C.CDLL(sys.argv[2])
so.mag_write.argtypes = [C.c_void_p, C.c_uint32, C.c_uint32, C.c_int]
raw = [C.create_string_buffer(SIZE + 4096) for _ in 'ab']
pc, m68 = [(C.addressof(b) + 4095) & ~4095 for b in raw]
used = [1 << 20, 1 << 20]


def room(k, n):                                                 # big() for both: an offset
    at = used[k]
    used[k] = at + n + 63 & ~63
    return at if used[k] <= SIZE else 0


# ---- the PC
BIG = C.CFUNCTYPE(C.c_void_p, C.c_uint32)
big = BIG(lambda n: pc + room(0, n))
C.c_void_p.in_dll(so, 'seen_mem').value = pc
so.engine_picture.argtypes = [C.c_float, C.c_uint32, C.c_int]
so.engine_open.argtypes = [C.c_void_p, C.c_void_p, BIG]
keep = [C.create_string_buffer(1 << 20) for _ in 'ab']
assert so.shapes_open(dat, len(dat)) and so.engine_open(keep[0], keep[1], big)

# ---- the 68k
uc = Uc(UC_ARCH_M68K, UC_MODE_BIG_ENDIAN)
uc.ctl_set_cpu_model(UC_CPU_M68K_M68040)
uc.mem_map(0, 0x1000000)
uc.mem_map(DAT, 0x1000000)
uc.mem_map_ptr(RAM, SIZE, UC_PROT_ALL, m68)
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
mag = Mag(mem=m68, base=RAM, bytes=SIZE)
writes, stores, crooked = [0], [0], []


def register(uc, access, a, size, v, _):
    if not 0xdff250 <= a < 0xdff290 or size not in (2, 4) or a % size:
        crooked.append((hex(a), size))
        return
    writes[0] += 1
    so.mag_write(C.byref(mag), a, v & (1 << 8 * size) - 1, size)


def store(uc, access, a, size, v, _):
    if writes[0] and not (0xdff000 <= a < 0xe00000 or STACK - 4096 <= a < STACK):
        stores[0] += 1


def stub(uc, a, size, _):
    n = word(uc.mem_read(uc.reg_read(UC_M68K_REG_A7) + 4, 4), 0)
    uc.reg_write(UC_M68K_REG_D0, RAM + room(1, n))


def call(name, *a):
    sp = STACK - 4 * len(a) - 4
    uc.mem_write(sp, struct.pack('>%dI' % (len(a) + 1), END, *(x & 0xffffffff for x in a)))
    uc.reg_write(UC_M68K_REG_A7, sp)
    try:
        uc.emu_start(sym[name], END)
    except UcError as e:
        sys.exit('%s: %s at %x' % (name, e, uc.reg_read(UC_M68K_REG_PC)))
    return uc.reg_read(UC_M68K_REG_D0)


uc.mem_write(STUBS, bytes.fromhex('4e754e71'))                  # RTS
uc.hook_add(UC_HOOK_MEM_WRITE, register, begin=0xdff000, end=0xdfffff)
uc.hook_add(UC_HOOK_CODE, stub, begin=STUBS, end=STUBS + 1)
uc.mem_write(DAT, dat)
assert call('shapes_open', DAT, len(dat)) and call('engine_open', LISTS, TEXTURES, STUBS)
same = used[0] == used[1] and C.string_at(pc + (1 << 20), used[0] - (1 << 20)) == C.string_at(m68 + (1 << 20), used[0] - (1 << 20))
print('textures: %d bytes, %s' % (used[0] - (1 << 20), 'the same' if same else 'NOT THE SAME'))

# ---- the pictures
fail = not same
first, step = (int(x) for x in sys.argv[4:6]) if len(sys.argv) > 5 else (0, 37)
count = most = 0
uc.hook_add(UC_HOOK_MEM_WRITE, store)
for p in range(first, 4745, step):
    t = p + (p % 3) / 3                                         # not only whole pictures
    so.engine_picture(t, RAM, W * 2)
    so.engine_run()
    writes[0] = 0
    call('engine_picture', word(struct.pack('>f', t), 0), RAM, W * 2)
    assert not writes[0]
    stores[0] = 0
    ended = call('engine_run')
    a, b = C.string_at(pc, W * H * 2), C.string_at(m68, W * H * 2)
    off = 0 if a == b else sum(a[i:i + 2] != b[i:i + 2] for i in range(0, len(a), 2))
    count += 1
    most = max(most, writes[0])
    if off or stores[0] or not ended:
        fail = True
        print('%.2f: %d pixels off, %d stores beside the registers%s: WRONG' % (t, off, stores[0], '' if ended else ', not ended'))
if crooked:
    print('writes that are none to a register:', crooked[:5])
print('%d pictures of the 68k%s; at most %d register writes in one' % (count, '' if fail else ', all the same to the pixel, and nothing stored while the engine works', most))
sys.exit(bool(fail or crooked))
