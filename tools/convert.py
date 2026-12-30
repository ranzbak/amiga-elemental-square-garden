"""convert.py project.aep bitmaps/ film.avi squares.dat : the film's shapes and movement as one data file (docs/data.md)"""
import math
import os
import struct
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))     # python3 -I leaves it out
import aep
import bitmap
import flatten
import motion
from flatten import FIRST, RATE, SHUTTER, UNIT, box
from motion import mul

W, H = 1280, 720
END = 4745
CHEESE = 4531           # the project ends here with black; the film goes on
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


def way(chain, ts, base, whole, clips):
    """Places at shutter open, at the bend, and at close, with the share of the time before the bend; and does it bend at
    all? None if the shape is outside its composition. The bend is where the two straight pieces are nearest to the way."""
    if not any(lv.blur for lv in chain):
        m = crop(place(chain, ts, 0), base, whole, clips)
        return m and ([m] * 3, WEIGHT, False)
    keys = sorted(turns(chain, ts))
    ms = {s: crop(place(chain, ts, s), base, whole, clips) for s in keys + list(SHUTTER)}
    if None in ms.values():
        return None
    if np.ptp([corners(m) for m in ms.values()], axis=0).max() > 8:     # a curved way can turn between keys too
        more = [round(SHUTTER[0] + (SHUTTER[1] - SHUTTER[0]) * i/10, 4) for i in range(1, 10)]
        ms.update({s: crop(place(chain, ts, s), base, whole, clips) for s in more})
        if None in ms.values():
            return None
        keys += more
    at = {(s - SHUTTER[0]) / (SHUTTER[1] - SHUTTER[0]): np.array(corners(m)) for s, m in ms.items()}

    def worst(w):
        """how far the way is from the two pieces that meet at w"""
        return max(np.abs((at[0] + (at[w]-at[0])*v/w if v < w else at[w] + (at[1]-at[w])*(v-w)/(1-w)) - c).max()
                   for v, c in at.items())
    best = min(keys, key=lambda s: worst((s - SHUTTER[0]) / (SHUTTER[1] - SHUTTER[0])))
    w = (best - SHUTTER[0]) / (SHUTTER[1] - SHUTTER[0])
    bends = np.abs(at[0] + (at[1]-at[0])*w - at[w]).max() > BEND
    if not bends:
        best, w = MIDDLE, WEIGHT
    return [ms[SHUTTER[0]], ms[best], ms[SHUTTER[1]]], w, bool(bends)


def product(ms):
    m = UNIT
    for x in ms:
        m = mul(m, x)
    return m


def window(comp, mask):
    """What a composition shows: rectangles in its own pixels; four around the hole for an inverted mask"""
    w, h = comp.w, comp.h
    if not mask:
        return [(0, 0, w, h)]
    x0, y0, x1, y1 = box(flatten.scaled(mask['ADBE Mask Shape'].outlines[0], w, h))
    x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, w), min(y1, h)
    if not mask['mkif'][0]:
        return [(x0, y0, x1, y1)]
    return [(0, 0, x0, h), (x1, 0, w, h), (x0, 0, x1, y0), (x0, y1, x1, h)]


def crop(ms, base, whole, clips):
    """The shape's matrix after its compositions have cut it off at their edges, or None if nothing is left.
    Only a full square that stands upright is cut here, trim() does the others."""
    m = base
    done = len(ms)
    for n, comp, mask in sorted(clips, key=lambda c: -c[0]):
        m, done = mul(product(ms[n:done]), m), n
        x0, y0, x1, y1 = box(corners(m))
        w = window(comp, mask)
        if len(w) > 1 or x0 >= w[0][0] and y0 >= w[0][1] and x1 <= w[0][2] and y1 <= w[0][3] or covers(ms[:n], w[0]):
            continue
        w = w[0]
        if whole and is_upright(m):     # outside it is left with no width at the edge
            m = flatten.rect(*[min(max(v, w[i]), w[i+2]) for v, i in ((x0, 0), (y0, 1), (x1, 0), (y1, 1))])
        elif x0 >= w[2] or y0 >= w[3] or x1 <= w[0] or y1 <= w[1]:
            return None
    return mul(product(ms[:done]), m)


def covers(ms, w):
    x0, y0, x1, y1 = box(corners(mul(product(ms), flatten.rect(*w))))
    return x0 <= 0 and y0 <= 0 and x1 >= W and y1 >= H


def cut(polygon, axis, limit, sign):
    """The part of a polygon on one side of an upright or level line"""
    r = []
    for p, q in zip(polygon, polygon[1:] + polygon[:1]):
        a, b = (p[axis] - limit) * sign, (q[axis] - limit) * sign
        if a >= 0:
            r.append(p)
        if a * b < 0:
            r.append(tuple(u + (v-u) * a/(a-b) for u, v in zip(p, q)))
    return r


def inside(polygons, w):
    r = []
    for p in polygons:
        for axis, limit, sign in ((0, w[0], 1), (1, w[1], 1), (0, w[2], -1), (1, w[3], -1)):
            p = cut(p, axis, limit, sign) if p else p
        if p:
            r.append(p)
    return r


def moved(m, polygons):
    a, b, c, d, x, y = m
    return [[(a*u + c*v + x, b*u + d*v + y) for u, v in p] for p in polygons]


def inverse(m):
    a, b, c, d, x, y = m
    e = a*d - b*c
    return d/e, -b/e, -c/e, a/e, (c*y - d*x)/e, (b*x - a*y)/e


def area(polygons):
    return sum(a[0]*b[1] - b[0]*a[1] for p in polygons for a, b in zip(p, p[1:] + p[:1])) / 2


def trim(ms, base, polygons, clips):
    """The outline without what its compositions cut off, or None if that does not change the picture"""
    result = None
    for n, comp, mask in sorted(clips, key=lambda c: -c[0]):
        m, out = mul(product(ms[n:]), base), product(ms[:n])
        ws = window(comp, mask)
        p = moved(m, polygons)
        x0, y0, x1, y1 = box(sum(p, []))
        if len(ws) == 1 and (x0 >= ws[0][0] and y0 >= ws[0][1] and x1 <= ws[0][2] and y1 <= ws[0][3] or covers(ms[:n], ws[0])):
            continue
        q = [c for w in ws for c in inside(p, w)]
        seen = lambda c: area(inside(moved(out, c), (0, 0, W, H)))
        if abs(seen(p) - seen(q)) < 0.5:
            continue
        polygons = result = moved(inverse(m), q)
        if not result:
            return []
    return result


def is_upright(m):
    a, b, c, d, _, _ = m
    return min(abs(a) + abs(d), abs(b) + abs(c)) < 1e-6 * (abs(a) + abs(b) + abs(c) + abs(d))


def corners(m):
    a, b, c, d, x, y = m
    return [(x, y), (x+a, y+b), (x+c, y+d), (x+a+c, y+b+d)]


class Shapes:
    """Outlines and pictures, each once, in a square of 0..1; number 0 is the full square"""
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

    def picture(self, key, make):
        if key not in self.known:
            self.known[key] = len(self.all)
            self.all.append(make())
        return self.known[key]

    def whole(self, number):
        """a full square, of one colour or a picture?"""
        return not isinstance(self.all[number], list) or not self.all[number]

    def polygons(self, number):
        return not self.whole(number) and [[(x/16384, y/16384) for x, y in c] for c in self.all[number]] or [[(0, 0), (1, 0), (1, 1), (0, 1)]]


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


def ripple(ms, chain, ts, base, polygons):
    """The outline after a Ripple effect on one of its compositions, or None. The effect has no published formula; this one
    is fitted to the film's ground line, which it meets within 0.2 pixel."""
    for n, (lv, t) in enumerate(zip(chain, ts), 1):
        for name, g in flatten.effects(lv.layer) if hasattr(lv, 'layer') else []:
            if name != 'ADBE Ripple':
                continue
            own = lv.inner(t)
            radius, speed, width, height, phase = (motion.value(g[name + '-000' + i], own)[0] for i in '14567')
            w, h = lv.layer.size
            reach = math.hypot(w, h) * radius / 100
            if not height or not reach:
                return None
            out, m = product(ms[:n]), mul(product(ms[n:]), base)
            back = inverse(out)
            x0, y0, x1, y1 = box(moved(back, [[(-100, -100), (W+100, H+100)]])[0])
            r = []
            for p in inside(moved(m, polygons), (x0, y0, x1, y1)):
                q = []
                for a, b in zip(p, p[1:] + p[:1]):
                    steps = math.ceil(math.dist(a, b) / 8)
                    for i in range(steps):
                        x, y = (u + (v-u)*i/steps for u, v in zip(a, b))
                        d = math.hypot(x - w/2, y - h/2)
                        way = 0.35 * height * max(1 - d/reach, 0)**1.5 * math.cos(
                            math.pi * d/width + math.radians(phase - 360*speed*own))
                        k = 1 - way/d
                        q.append((w/2 + (x-w/2)*k, h/2 + (y-h/2)*k))
                r.append([q[i] for i in nodes(np.array(q), 0.1)])
            return moved(inverse(m), r)
    return None


def main(project, bitmaps, film, out):
    p = aep.project(project)
    for c in p.values():
        for l in c.layers if c.kind == 'comp' else []:
            src = p.get(l.src)
            l.size = (src.w, src.h) if src else (0, 0)
    shapes, uses = Shapes(), []
    for chain, outline, colour, layers, clips in flatten.leaves(p, p[2], [], []):
        name = getattr(outline, 'file', None)
        if not name:
            uses += run(shapes, chain, outline, colour, layers, clips or [])
            continue
        key = name, tuple(l.id for l in layers if l.fx)
        uses += run(shapes, chain, None, (0, 0, 0), [], clips or [],
                    shapes.picture(key, lambda: bitmap.graded(bitmaps + '/' + name, layers)),
                    flatten.rect(0, 0, outline.w, outline.h))
    ends = []
    k = W / bitmap.SIZE[0]
    for f, x, y, im in bitmap.tail(film, CHEESE):
        for u in ends:          # a later picture over all of it ends an earlier one
            if u[2] is None and (not im or x <= u[1][0] and y <= u[1][1] and x + im.width >= u[1][2] and y + im.height >= u[1][3]):
                u[2] = f
        if im:
            ends.append([f, (x, y, x + im.width, y + im.height), None, shapes.picture(f, lambda: im)])
    for f, (x0, y0, x1, y1), last, number in ends:
        m = flatten.rect(x0*k, y0*k, x1*k, y1*k)
        uses.append((((0, 0, 0), False, True, number), f, [m*3 + (1.0, WEIGHT)] * (last - f), False))
    used = sorted({0} | {look[3] for look, *_ in uses})
    shapes.all = [shapes.all[i] for i in used]
    uses = [(look[:3] + (used.index(look[3]),), *u) for look, *u in uses]
    write(out, shapes, uses)
    for u in sorted(flatten.unsupported):
        print('NOT SUPPORTED:', u)


def run(shapes, chain, outline, colour, layers, clips, number=0, base=UNIT):
    """The uses of one solid, outline or picture: a new one starts where it was away or looks different"""
    uses, rows, look, first, bent = [], [], None, 0, False

    def close():
        nonlocal rows, bent
        if rows:
            uses.append((look, first, rows, bent))
        rows, bent = [], False

    if outline:
        big = 0
        for f in pictures(chain, END):
            ts = times(chain, f)
            if ts:
                big = max([big] + [abs(x) for x in product(place(chain, ts, 0))[:4]])
        if not big:
            return []
        number, base = shapes.add([flatten.flatten_curves(c, 0.1 / min(big, 40)) for c in outline])
    whole = shapes.whole(number)
    for f in pictures(chain, END):
        ts = times(chain, f)
        w = ts and way(chain, ts, base, whole, clips)
        if not w:
            close()
            continue
        m, weight, bends = w
        n = number
        ms = place(chain, ts, MIDDLE)
        left = ripple(ms, chain, ts, base, shapes.polygons(number))
        if left is None and clips and not (whole and all(map(is_upright, m))):
            left = trim(ms, base, shapes.polygons(number), clips)
        if left:
            n, part = shapes.add(left)
            m = [mul(q, part) for q in m]
        stands = shapes.whole(n) and all(map(is_upright, m))
        if stands and not n:
            m = [upright(q) for q in m]
        x0, y0, x1, y1 = box(sum(map(corners, m), []))
        o, col = 1.0, colour
        for lv, t in zip(chain, ts):
            o *= lv.opacity(t)
        for lv, l in list(zip([c for c in chain if c.blur is not None], layers))[::-1]:
            g = flatten.tint(l, lv.inner(ts[chain.index(lv)]))
            if g:
                col = tuple(g(x) for x in col)
        if left == [] or o <= 0 or x1 <= 0 or y1 <= 0 or x0 >= W or y0 >= H or x1-x0 < 1e-3 or y1-y0 < 1e-3:
            close()
            continue
        k = tuple(round(min(max(x, 0), 1) * 255) for x in col), any(l.mode == 4 for l in layers), stands, n
        if k != look:
            close()
        if not rows:
            first, look = f, k
        bent |= bends
        rows.append(m[0] + m[1] + m[2] + (o, weight))
    close()
    return uses


def write(out, shapes, uses):
    table, tracks, total = [], bytearray(), 0
    fix = lambda x: round(x * 65536)
    for (colour, adds, stands, number), first, rows, bent in uses:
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
        if number and shapes.whole(number):
            flags |= BITMAP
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
        if not isinstance(s, list):
            stable += struct.pack('>I2H', len(points), *s.size)
            q = s.quantize(256, kmeans=1, dither=Image.Dither.NONE)     # without kmeans the few browns of a piece of cheese share one grey
            colours = (q.getpalette() + [0] * 768)[:768]
            points += b''.join(b'\0' + bytes(colours[i:i+3]) for i in range(0, 768, 3)) + q.tobytes()
            points += b'\0' * (-len(points) % 4)
            continue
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
        f.write(struct.pack('>4s4H9I', b'ESGS', 1, RATE, W, H, END, len(shapes.all), o_shapes, len(uses), o_uses,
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


if __name__ == '__main__':
    main(*sys.argv[1:])
