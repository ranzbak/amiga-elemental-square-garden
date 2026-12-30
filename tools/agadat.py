"""agadat.py squares.dat aga.dat : the film's bitmaps for AGA, 320x180 with 256 colours; the format is in docs/data.md.
Grey ones have their greys as pixels. Those with colours that are seen in one another's time share the 256 colours that suit all of them best. One that fades over another one has colours for both: each pixel's
number stands for a pair, so that the player only mixes the two palettes. The first colour is black, the last one white."""
import struct
import sys

import numpy as np

UPRIGHT, BLUR, FADES, TURNS, BITMAP, BENT = 1, 4, 8, 16, 64, 128
SCALE, W, H = 2, 640, 360                       # the bitmaps are for 640x360
SEEN = 3/256                                    # the player leaves out what is fainter

d = open(sys.argv[1], 'rb').read()
u2 = lambda o: int.from_bytes(d[o:o+2], 'big')
u4 = lambda o: int.from_bytes(d[o:o+4], 'big')


def use(i):
    """shape, first picture, end, highest opacity, x, y, pixels in colour"""
    o = u4(28) + 20*i
    shape, flags, node = u2(o), u2(o+2), u4(o+12)
    if not flags & BITMAP:
        return None
    assert flags & UPRIGHT and not flags & (BLUR | TURNS | BENT), 'a bitmap that moves'
    x, y, w, h = (v/65536/2 for v in struct.unpack('>4i', d[node+4:node+20]))
    s = u4(20) + 8*shape
    at, width, height = u4(s), u2(s+4), u2(s+6)
    assert (w, h) == (width, height) and x == int(x) and y == int(y), 'a bitmap that is not in its own size'
    fade, more = 0 if flags & FADES else 1, flags & FADES
    while more:
        fade = max(fade, u4(node+20)/65536)
        more = u2(node+2)
        node += 24
    colours = np.frombuffer(d[at:at+1024], np.uint8).reshape(256, 4)[:, 1:]
    return shape, u2(o+8), u2(o+8) + u2(o+10), fade, int(x), int(y), colours[np.frombuffer(d[at+1024:at+1024+width*height], np.uint8).reshape(height, width)].astype(float), bool(flags & FADES)


def smaller(p):
    return p.reshape(H//SCALE, SCALE, W//SCALE, SCALE, 3).mean((1, 3))


def best(points, k=254):
    """k-means: k points that are near to all of these"""
    points, weight = np.unique(np.round(points), axis=0, return_counts=True)
    random = np.random.default_rng(1)
    centre = points[[weight.argmax()]]
    far = ((points - centre[0])**2).sum(1)
    while len(centre) < k:                      # to begin with, ones that are far from the others
        centre = np.vstack([centre, points[random.choice(len(points), p=far*weight/(far*weight).sum())]])
        far = np.minimum(far, ((points - centre[-1])**2).sum(1))
    for _ in range(25):
        nearest = numbers(points, centre)
        for i in range(k):
            if (mine := nearest == i).any():
                centre[i] = np.average(points[mine], axis=0, weights=weight[mine])
    white = np.full((1, points.shape[1]), 255.)
    return np.round(np.vstack([0*white, centre[np.argsort(centre.sum(1))], white]))


def numbers(points, centre):
    flat, square = points.reshape(-1, centre.shape[1]), (centre**2).sum(1)
    return np.concatenate([(square - 2*p @ centre.T).argmin(1) for p in np.array_split(flat, len(flat)//4096 + 1)]).astype(np.uint8)


uses = [u for i in range(u4(24)) if (u := use(i)) and u[3] >= SEEN]
blob, entries, where = b'', [], {}


def put(b):
    global blob
    if b not in where:
        where[b] = len(blob)
        blob += b
    return where[b]


def colours(c):
    return put(b''.join(struct.pack('>I', int(r) << 16 | int(g) << 8 | int(b)) for r, g, b in c))


def add(shape, under, x, y, pixels, own, others=None):
    entries.append((shape, under, x, y, pixels.shape[1], pixels.shape[0], put(pixels.tobytes()), own, own if others is None else others))


grey = [np.ptp(u[6], axis=2).max() < 8 for u in uses]
opaque = [u for u, g in zip(uses, grey) if not g and not u[7]]
for u, g in zip(uses, grey):
    shape, first, end, _, x, y, pixels, fades = u
    if g or fades:
        assert pixels.shape[:2] == (H, W), 'what fades is all over the picture'
    if g:
        add(shape, 0, 0, 0, np.round(smaller(pixels).mean(2)).astype(np.uint8), colours(np.arange(256)[:, None].repeat(3, 1)))
    elif fades:
        under = max((v for v in uses if v[0] != shape and v[1] <= first and v[2] >= end), key=lambda v: v[1])
        pair = np.concatenate([smaller(under[6]), smaller(pixels)], 2)
        c = best(pair.reshape(-1, 6))
        add(shape, under[0], 0, 0, numbers(pair, c).reshape(H//SCALE, -1), colours(c[:, 3:]), colours(c[:, :3]))
groups = []                                     # opaque ones that are there together
for u in opaque:
    if groups and any(u[1] < v[2] and v[1] < u[2] for v in groups[-1]):
        groups[-1].append(u)
    else:
        groups.append([u])
for group in groups:
    pictures = []
    for shape, first, _, _, x, y, pixels, _ in group:           # as it is with what lies under it, for its edge may be in the middle of a pixel
        whole = np.zeros((H, W, 3))
        for v in group:
            if v[1] <= first < v[2]:
                whole[v[5]:v[5]+v[6].shape[0], v[4]:v[4]+v[6].shape[1]] = v[6]
            if v[0] == shape:
                break
        x0, y0, x1, y1 = x//SCALE, y//SCALE, -(-(x + pixels.shape[1])//SCALE), -(-(y + pixels.shape[0])//SCALE)
        pictures.append((shape, x0, y0, smaller(whole)[y0:y1, x0:x1]))
    c = best(np.concatenate([p.reshape(-1, 3) for *_, p in pictures]))
    own = colours(c)
    for shape, x0, y0, p in pictures:
        add(shape, 0, x0, y0, numbers(p, c).reshape(p.shape[:2]), own)

start = 12 + 24*len(entries)
with open(sys.argv[2], 'wb') as f:
    f.write(b'ESGA' + struct.pack('>II', len(d), len(entries)))
    for e in entries:
        f.write(struct.pack('>6H3I', *e[:6], *(start + o for o in e[6:])))
    f.write(blob)
print('%d bitmaps, %d of them grey, %d with the colours of another one, %d palettes for the others; %d bytes' % (len(entries), sum(grey), sum(bool(e[1]) for e in entries), len(groups), start + len(blob)))
