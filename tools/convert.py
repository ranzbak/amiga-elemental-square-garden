"""convert.py project.aep bitmaps/ film.avi squares.dat : the film's shapes and movement as one data file (docs/data.md)"""
import struct
import sys

import numpy as np

import aep
import flatten
from flatten import FIRST, RATE, SHUTTER, UNIT, box
from motion import mul

W, H = 1280, 720
BEND = 1.0              # a way that bends less than this, in the same pixels, counts as straight
PLACE = 1 / 16          # a track may be this far off, in pixels of 1280x720
FADE = 1 / 512
UPRIGHT, OPAQUE, BLUR, FADES, TURNS, ADDS, BITMAP, BENT = 1, 2, 4, 8, 16, 32, 64, 128
MIDDLE = 1.0                                    # keys are on whole pictures: a way may bend there while the shutter is open
WEIGHT = (MIDDLE - SHUTTER[0]) / (SHUTTER[1] - SHUTTER[0])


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


def place(chain, ts, s):
    """The matrix of each level s pictures after the picture's own time, for the levels that blur"""
    ms, blur, wait = [], False, s / RATE
    for lv, t in zip(chain, ts):
        if lv.blur is not None:
            blur = lv.blur
        ms.append(lv.matrix(t + wait if blur else t))
        wait = abs(lv.inner(t + wait) - lv.inner(t))
    return ms


def turns(chain, ts):
    """When the way bends while the shutter is open: at the keys"""
    found, speed = {MIDDLE}, 1.0
    for lv, t in zip(chain, ts):
        for l in lv.parents if lv.blur else []:
            for name, p in flatten.group(l.props, 'ADBE Transform Group'):
                for k in getattr(p, 'keys', []):
                    s = (k.t / p.rate * l.stretch + l.start - t) * RATE / speed
                    if SHUTTER[0] < s < SHUTTER[1]:
                        found.add(round(s, 4))
        speed *= abs(lv.inner(t + 1) - lv.inner(t))
    return found


def way(chain, ts, base, whole, clips, name):
    """Places at shutter open, at the worst bend, and at close, with the share of the time before the bend; and does it
    bend at all? None if the shape is outside its composition."""
    if not any(lv.blur for lv in chain):
        m = crop(place(chain, ts, 0), base, whole, clips, name)
        return m and ([m] * 3, WEIGHT, False)
    at = lambda s: crop(place(chain, ts, s), base, whole, clips, name)
    ends = [at(s) for s in SHUTTER]
    if None in ends:
        return None
    a, b = (np.array(corners(m)) for m in ends)
    best = None
    for s in turns(chain, ts):
        m, w = at(s), (s - SHUTTER[0]) / (SHUTTER[1] - SHUTTER[0])
        if m is None:
            return None
        off = np.abs(a + (b-a)*w - corners(m)).max()
        if s == MIDDLE:
            middle = m, off
        if off > BEND and (best is None or off > best[2]):
            best = m, w, off
    return ([ends[0], best[0], ends[1]], best[1], True) if best else ([ends[0], middle[0], ends[1]], WEIGHT, False)


def product(ms):
    m = UNIT
    for x in ms:
        m = mul(m, x)
    return m


def crop(ms, base, whole, clips, name):
    """The shape's matrix after its compositions have cut it off at their edges, or None if nothing is left.
    A full square stays one if it stands upright in the composition; other shapes are kept or dropped as a whole."""
    m = base
    done = len(ms)
    for n, comp, mask in sorted(clips, key=lambda c: -c[0]):
        m, done = mul(product(ms[n:done]), m), n
        x0, y0, x1, y1 = box(corners(m))
        w = [0, 0, comp.w, comp.h]
        inverted = False
        if mask:
            q = box(flatten.scaled(mask['ADBE Mask Shape'].outlines[0], comp.w, comp.h))
            if mask['mkif'][0]:
                inverted = True
            else:
                w = [max(w[0], q[0]), max(w[1], q[1]), min(w[2], q[2]), min(w[3], q[3])]
        if inverted:
            if x0 >= q[0] and x1 <= q[2] and y0 >= q[1] and y1 <= q[3]:
                return None
            if x1 > q[0] and x0 < q[2] and y1 > q[1] and y0 < q[3]:
                cut[name + ' (inverted mask)'] = cut.get(name + ' (inverted mask)', 0) + 1
        if x0 >= w[0] and y0 >= w[1] and x1 <= w[2] and y1 <= w[3]:
            continue
        screen = box(corners(mul(product(ms[:n]), flatten.rect(*w))))
        if screen[0] <= 0 and screen[1] <= 0 and screen[2] >= W and screen[3] >= H:
            continue
        if whole and is_upright(m):     # outside it is left with no width at the edge
            m = flatten.rect(*[min(max(v, w[i]), w[i+2]) for v, i in ((x0, 0), (y0, 1), (x1, 0), (y1, 1))])
        elif x0 >= w[2] or y0 >= w[3] or x1 <= w[0] or y1 <= w[1]:
            return None
        else:
            cut[name] = cut.get(name, 0) + 1
    return mul(product(ms[:done]), m)


cut = {}
DBG = open('build/names.txt', 'w')


def is_upright(m):
    a, b, c, d, _, _ = m
    return min(abs(a) + abs(d), abs(b) + abs(c)) < 1e-6 * (abs(a) + abs(b) + abs(c) + abs(d))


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


def upright(m):
    """The same square with a positive width and height and no turn"""
    x0, y0, x1, y1 = box(corners(m))
    return x1-x0, 0, 0, y1-y0, x0, y0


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
    for chain, outline, colour, layers, clips in flatten.leaves(p, p[2], [], []):
        clips = clips or []
        if colour is None:
            continue
        rows, first, look, bent = [], None, None, False

        def close():
            nonlocal rows, bent
            if rows:
                uses.append((number, look, first, rows, bent))
                print(len(uses)-1, [l.id for l in layers], file=DBG)
            rows, bent = [], False
        number, base, last_scale = 0, UNIT, None
        if outline:
            big = 0
            for f in pictures(chain, end):
                ts = times(chain, f)
                if ts:
                    a, b, c, d, _, _ = product(place(chain, ts, 0))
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
                g = flatten.tint(l, lv.inner(ts[chain.index(lv)]))
                if g:
                    col = tuple(g(x) for x in col)
            w = way(chain, ts, base, number == 0, clips,
                    chain[-1].layer.name if hasattr(chain[-1], 'layer') else str(layers[-1].id))
            if not w:
                close()
                continue
            m, weight, bends = w
            stands = number == 0 and all(map(is_upright, m))
            if stands:
                m = [upright(q) for q in m]
            pts = sum(map(corners, m), [])
            x0, y0, x1, y1 = box(pts)
            if o <= 0 or x1 <= 0 or y1 <= 0 or x0 >= W or y0 >= H or x1-x0 < 1e-3 or y1-y0 < 1e-3:
                close()
                continue
            k = tuple(round(min(max(x, 0), 1) * 255) for x in col), any(l.mode == 4 for l in layers), stands
            if rows and k != look:
                close()
            if not rows:
                first, look = f, k
            bent |= bends
            rows.append(m[0] + m[1] + m[2] + (o, weight))
        close()
    print(len(uses), 'uses', len(shapes.all), 'shapes')
    write(out, shapes, uses, end)
    for u in sorted(flatten.unsupported):
        print('NOT SUPPORTED:', u)
    for n, c in cut.items():
        print('NOT CUT at the edge of its composition:', n, c, 'pictures')


def write(out, shapes, uses, end):
    table, tracks, total = [], bytearray(), 0
    fix = lambda x: round(x * 65536)
    for number, (colour, adds, stands), first, rows, bent in uses:
        v = np.array(rows)
        # the corners decide how far a track may be off
        c = np.concatenate([x for q in (v[:, 0:6], v[:, 6:12], v[:, 12:18])
                            for x in (q[:, 4:], q[:, 4:] + q[:, :2], q[:, 4:] + q[:, 2:4])] + [v[:, 18:] * (PLACE/FADE)], 1)
        at = nodes(c, PLACE)
        flags = 0
        if stands:
            flags |= UPRIGHT
        elif (np.abs(v[:, [1, 2, 7, 8, 13, 14]]) > 1e-3).any():
            flags |= TURNS
        if (v[:, 18] > 1 - 1e-6).all():
            flags |= OPAQUE if not adds else 0
        if len(at) > 1 and (v[:, 18] != v[0, 18]).any() or v[0, 18] < 1:
            flags |= FADES
        if (np.abs(c[:, :6] - c[:, 12:18]) > 1/256).any():
            flags |= BLUR | (BENT if bent else 0)
        if adds:
            flags |= ADDS
        off = len(tracks)
        for i, j in zip(at, at[1:] + [None]):
            tracks += struct.pack('>2H', first + i, j - i if j else 0)
            for q in (0, 6, 12) if flags & BENT else (0, 12) if flags & BLUR else (0,):
                m = v[i, q:q+6]
                m = [fix(x) for x in m]
                assert max(map(abs, m)) < 1 << 31, (number, first, m)
                tracks += struct.pack('>4i', m[4], m[5], m[0], m[3])
                if flags & TURNS:
                    tracks += struct.pack('>2i', m[1], m[2])
            if flags & BENT:
                tracks += struct.pack('>i', fix(v[i, 19]))
            if flags & FADES:
                tracks += struct.pack('>i', fix(v[i, 18]))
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
                            o_starts, *(round(s * 65536) for s in SHUTTER), size))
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
