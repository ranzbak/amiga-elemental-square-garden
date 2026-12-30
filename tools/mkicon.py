#!/usr/bin/env python3
"""mkicon.py DIR: DIR/Garden.info, a Workbench tool icon in the four standard colours, with a second image for selected, and DIR/Drawer.info. From Masagin; the squares are our own."""
import struct, sys
W, H = 64, 54
GREY, BLACK, WHITE, BLUE = range(4)
# x, y, side: squares on the ground
SQUARES = [(8, 26, 14), (24, 12, 28), (12, 16, 7), (55, 35, 5)]

def picture(selected):
    im = [[BLACK]*W for _ in range(H)]
    for x, y, side in SQUARES + [(38, 26, 6)]*selected:
        for j in range(side):
            for i in range(side): im[y+j][x+i] = BLUE if (x, y) == (38, 26) else WHITE
    for y in range(42, H-4): im[y][3:W-3] = [WHITE]*(W-6)
    return im

def image(im):
    o = struct.pack('>5hLBBL', 0, 0, W, H, 2, 1, 3, 0, 0)
    for p in range(2):
        for row in im: o += int(''.join(str(v >> p & 1) for v in row), 2).to_bytes(W//8, 'big')
    return o

NOWHERE = 0x80000000                                            # Workbench picks the place
gadget = struct.pack('>L4h3H5LHL', 0, 0, 0, W, H+1, 6, 3, 1, 1, 1, 0, 0, 0, 0, 1)
def icon(name, kind, drawer=0, window=b'', end=b''):
    obj = struct.pack('>HH', 0xE310, 1)+gadget+struct.pack('>BB7L', kind, 0, 0, 0, NOWHERE, NOWHERE, drawer, 0, 16384)
    assert len(obj) == 78
    open(sys.argv[1]+'/'+name, 'wb').write(obj+window+image(picture(False))+image(picture(True))+end)
icon('Garden.info', 3)                                          # the tool
window = struct.pack('>4hBB7L4hH2L', 60, 40, 260, 130, 255, 255, 0, 0x0240027F, 0, 0, 0, 0, 0, 90, 40, -1, -1, 1, 0, 0)
assert len(window) == 56
icon('Drawer.info', 2, 1, window, bytes(6))                     # its drawer in the archive
