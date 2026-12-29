"""convert.py project.aep bitmaps/ film.avi squares.dat : the film's shapes and movement as one data file (docs/data.md)"""
import struct
import sys

import numpy as np

import aep
import flatten
from flatten import FIRST, RATE, SHUTTER, UNIT, box
from motion import mul

W, H = 1280, 720
PLACE = 1 / 16          # a track may be this far off, in pixels of 1280x720
FADE = 1 / 512
UPRIGHT, OPAQUE, BLUR, FADES, TURNS, ADDS, BITMAP = 1, 2, 4, 8, 16, 32, 64


def times(chain, picture):
    """Each level's own time at the start of a picture, or None if one is off"""
    t = (picture + FIRST) / RATE
    r = []
    for lv in chain:
        if not lv.shown(t):
            return None
        r.append(t)
        t = lv.inner(t)
    return r


def places(chain, ts):
    """Where the unit of the last level is, at shutter open and close"""
    out = []
    blurred = any(lv.blur for lv in chain)
    for s in SHUTTER if blurred else (0,):
        m, blur = UNIT, False
        for lv, t in zip(chain, ts):
            if lv.blur is not None:
                blur = lv.blur
            m = mul(m, lv.matrix(t + s/RATE if blur else t))
        out.append(m)
    return out * (2 if len(out) == 1 else 1)


def corners(m):
    a, b, c, d, x, y = m
    return [(x, y), (x+a, y+b), (x+c, y+d), (x+a+c, y+b+d)]


class Shapes:
    """Outlines, each once, in a square of 0..1; number 0 is the full square"""
    def __init__(self):
        self.all, self.known = [[]], {(): 0}

    def add(self, polygons):
        """polygons -> number, and the matrix that brings the square back to them"""
        x0, y0, x1, y1 = box([p for c in polygons for p in c])
        unit = [[(round((x-x0)/(x1-x0)*16384), round((y-y0)/(y1-y0)*16384)) for x, y in c] for c in polygons]
        unit = [oriented(c, unit) for c in unit]
        key = tuple(map(tuple, unit))
        if key not in self.known:
            self.known[key] = len(self.all)
            self.all.append(unit)
        return self.known[key], flatten.rect(x0, y0, x1, y1)


def oriented(c, all_):
    """Outer edges run one way and holes the other, so that areas add up"""
    area = sum(a[0]*b[1] - b[0]*a[1] for a, b in zip(c, c[1:] + c[:1]))
    x, y = c[0]
    depth = 0
    for o in all_:
        if o is not c:
            depth += sum((a[1] > y) != (b[1] > y) and x < (b[0]-a[0])*(y-a[1])/(b[1]-a[1]) + a[0]
                         for a, b in zip(o, o[1:] + o[:1])) & 1
    return c if (area > 0) == (depth % 2 == 0) else c[::-1]


def upright(m, whole):
    """a..d as positive width and height if the shape is the full square and stands upright"""
    a, b, c, d, x, y = m
    if whole:
        if abs(a) + abs(d) < 1e-6 * (abs(b) + abs(c)):      # a quarter turn
            a, b, c, d = c, d, a, b
        if a < 0:
            x, y, a, b = x+a, y+b, -a, -b
        if d < 0:
            x, y, c, d = x+c, y+d, -c, -d
    return a, b, c, d, x, y


def nodes(v, tol):
    """The fewest rows of v between which straight lines stay within tol"""
    r, i, n = [0], 0, len(v)
    while i < n - 1:
        ok, step = i + 1, 1
        bad = n
        while ok < n - 1 and bad - ok > 1:
            j = min(ok + step, bad - 1) if bad == n else (ok + bad) // 2
            f = np.arange(j - i + 1)[:, None] / (j - i)
            if (np.abs(v[i] + (v[j] - v[i]) * f - v[i:j+1]) <= tol).all():
                ok, step = j, step * 2
            else:
                bad = j
        r.append(ok)
        i = ok
    return r


def pictures(chain, last):
    """The film pictures in which all levels are on"""
    lo, hi = 0, last
    k, s = 1.0, 0.0             # own time = film time * k + s
    for lv in chain:
        l = getattr(lv, 'layer', None)
        if l and hasattr(lv, 'comp'):
            a, b = sorted((l.start + l.ip*l.stretch, l.start + l.op*l.stretch))
            e = sorted(((a - s) / k, (b - s) / k))
            lo, hi = max(lo, int(e[0]*RATE) - FIRST - 1), min(hi, int(e[1]*RATE) - FIRST + 2)
            k, s = k / l.stretch, (s - l.start) / l.stretch
    return range(lo, max(lo, hi))


def main(project, bitmaps, film, out):
    p = aep.project(project)
    for c in p.values():
        for l in c.layers if c.kind == 'comp' else []:
            src = p.get(l.src)
            l.size = (src.w, src.h) if src else (0, 0)
    shapes, uses = Shapes(), []
    end = 4745
    stats = dict(clipped=set())
    for chain, outline, colour, layers, clips in flatten.leaves(p, p[2], [], []):
        if colour is None:
            continue
        rows, first, look = [], None, None

        def close():
            nonlocal rows
            if rows:
                uses.append((number, look, first, rows, layers))
            rows = []
        number, base, last_scale = 0, UNIT, None
        if outline:
            big = 0
            for f in pictures(chain, end):
                ts = times(chain, f)
                if ts:
                    a, b, c, d, _, _ = places(chain, ts)[0]
                    big = max(big, abs(a), abs(b), abs(c), abs(d))
            if not big:
                continue
            number, base = shapes.add([flatten.flatten_curves(c, False, 0.1 / min(big, 40)) for c in outline])
        for f in pictures(chain, end):
            ts = times(chain, f)
            if not ts:
                close()
                continue
            o = 1.0
            for lv, t in zip(chain, ts):
                o *= lv.opacity(t)
            col = colour
            for lv, l in list(zip([c for c in chain if c.blur is not None], layers))[::-1]:
                g = flatten.tint(l, ts[chain.index(lv)])
                if g:
                    col = tuple(g(x) for x in col)
            m = [upright(mul(q, base), number == 0) for q in places(chain, ts)]
            pts = corners(m[0]) + corners(m[1])
            x0, y0, x1, y1 = box(pts)
            if o <= 0 or x1 <= 0 or y1 <= 0 or x0 >= W or y0 >= H or x1-x0 < 1e-3 or y1-y0 < 1e-3:
                close()
                continue
            k = tuple(round(min(max(x, 0), 1) * 255) for x in col), any(l.mode == 4 for l in layers)
            if rows and k != look:
                close()
            if not rows:
                first, look = f, k
            rows.append(m[0] + m[1] + (o,))
        close()
    print(len(uses), 'uses', len(shapes.all), 'shapes')
    write(out, shapes, uses, end)
    for u in sorted(flatten.unsupported):
        print('NOT SUPPORTED:', u)


def write(out, shapes, uses, end):
    table, tracks, total = [], bytearray(), 0
    fix = lambda x: round(x * 65536)
    for number, (colour, adds), first, rows, layers in uses:
        v = np.array(rows)
        # the corners decide how far a track may be off
        c = np.concatenate([v[:, 4:6], v[:, 4:6] + v[:, 0:2], v[:, 4:6] + v[:, 2:4],
                            v[:, 10:12], v[:, 10:12] + v[:, 6:8], v[:, 10:12] + v[:, 8:10], v[:, 12:] * (PLACE/FADE)], 1)
        at = nodes(c, PLACE)
        flags = 0
        if (np.abs(v[:, [1, 2, 7, 8]]) < 1e-3).all():
            flags |= UPRIGHT if number == 0 else 0
        else:
            flags |= TURNS
        if (v[:, 12] > 1 - 1e-6).all():
            flags |= OPAQUE if not adds else 0
        if len(at) > 1 and (v[:, 12] != v[0, 12]).any() or v[0, 12] < 1:
            flags |= FADES
        if (np.abs(c[:, :6] - c[:, 6:12]) > 1/256).any():
            flags |= BLUR
        if adds:
            flags |= ADDS
        off = len(tracks)
        for i, j in zip(at, at[1:] + [None]):
            tracks += struct.pack('>2H', first + i, j - i if j else 0)
            for m in (v[i, 0:6], v[i, 6:12]) if flags & BLUR else (v[i, 0:6],):
                m = [fix(x) for x in m]
                assert max(map(abs, m)) < 1 << 31, (number, first, m)
                tracks += struct.pack('>4i', m[4], m[5], m[0], m[3])
                if flags & TURNS:
                    tracks += struct.pack('>2i', m[1], m[2])
            if flags & FADES:
                tracks += struct.pack('>i', fix(v[i, 12]))
        total += len(at)
        table.append((number, flags, colour, first, len(rows), off))
    head = 48
    points, stable = bytearray(), b''
    for s in shapes.all:
        stable += struct.pack('>I2H', len(points), len(s), sum(map(len, s)))
        points += b''.join(struct.pack('>H', len(c)) for c in s) + b'\0\0' * (len(s) & 1)
        points += b''.join(struct.pack('>2h', *q) for c in s for q in c)
    o_shapes = head
    o_uses = o_shapes + len(stable)
    o_starts = o_uses + 20 * len(uses)
    o_points = o_starts + 2 * len(uses) + (2 * len(uses) & 2)
    o_tracks = o_points + len(points)
    size = o_tracks + len(tracks)
    with open(out, 'wb') as f:
        f.write(struct.pack('>4s4H9I', b'ESGS', 1, RATE, W, H, end, len(shapes.all), o_shapes, len(uses), o_uses,
                            o_starts, 0, 0, size))
        for i in range(len(shapes.all)):
            o, a, b = struct.unpack_from('>I2H', stable, 8*i)
            f.write(struct.pack('>I2H', o + o_points, a, b))
        for n, flags, colour, first, count, off in table:
            f.write(struct.pack('>2HI2HIi', n, flags, colour[0] << 16 | colour[1] << 8 | colour[2], first, count,
                                off + o_tracks, 0))
        f.write(np.argsort([t[3] for t in table], kind='stable').astype('>u2').tobytes())
        f.write(b'\0\0' * (len(uses) & 1) + points + tracks)
    print(size, 'bytes;', total, 'nodes,', len(tracks), 'bytes of tracks;', len(points), 'of points')


main(*sys.argv[1:])
