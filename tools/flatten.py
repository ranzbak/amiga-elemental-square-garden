"""Turns the project's compositions into one list of uses: a shape, a colour, and where it is in each picture.
See docs/data.md."""
import math
import struct

import motion
from motion import mul

RATE = 60
UNIT = (1, 0, 0, 1, 0, 0)
FIRST = 0               # film picture 0 is the project's frame 0 (found in the film)
SHUTTER = 200 / 360, 400 / 360      # open and close, in frames after the picture's own: phase 200, angle 200 degrees


def group(g, name):
    return dict(g).get(name, [])


def own_time(l, t):
    return (t - l.start) / l.stretch - (2/60 if l.stretch < 0 else 0)


class Level:
    """One layer in the chain from the film down to a solid or an outline."""
    def __init__(self, comp, layer):
        self.layer, self.comp, self.blur = layer, comp, layer.blur
        self.covered = False    # it fades by black over it, see leaves()
        self.parents = []
        ids = {l.id: l for l in comp.layers}
        l = layer
        while l:
            self.parents.append(l)
            l = ids.get(l.parent)
        self.cache = {}

    def inner(self, t):
        """The layer's own time, which is also the time in its source"""
        return own_time(self.layer, t)

    def matrix(self, t):
        t = round(t, 9)
        m = self.cache.get(t)
        if m is None:
            m = UNIT
            for l in self.parents:
                m = mul(self.own(l, own_time(l, t)), m)
            self.cache[t] = m
        return m

    def own(self, l, t):
        g = dict(group(l.props, 'ADBE Transform Group'))
        w, h = l.size
        def v(name, default):
            p = g.get('ADBE ' + name)
            return motion.value(p, t) if p else default
        a = v('Anchor Point', None)
        anchor = (a[0]*w, a[1]*h) if a else (0 if l.null or l.type == 4 else w/2, 0 if l.null or l.type == 4 else h/2)
        return motion.place(anchor, v('Position', (self.comp.w/2, self.comp.h/2)), v('Scale', (1, 1)),
                            v('Rotate Z', (0,))[0])

    def fade(self, own):
        p = dict(group(self.layer.props, 'ADBE Transform Group')).get('ADBE Opacity')
        return motion.value(p, own)[0] if p else 1.0

    def opacity(self, t):
        return 1.0 if self.covered else self.fade(self.inner(t))

    @property
    def fades(self):
        p = dict(group(self.layer.props, 'ADBE Transform Group')).get('ADBE Opacity')
        return bool(p and p.keys)

    def meets(self, other):
        """is the other layer visible at the same time?"""
        a, b = (sorted((l.start + l.ip*l.stretch, l.start + l.op*l.stretch)) for l in (self.layer, other))
        return other.visible and not other.null and min(a[1], b[1]) - max(a[0], b[0]) > 1e-3

    def shown(self, t):
        """on at this time of its composition? A layer starts at the first frame at or after its in point."""
        a, b = sorted((self.layer.ip * self.layer.stretch, self.layer.op * self.layer.stretch))
        return a - 1e-4 <= t - self.layer.start < b - 1e-4


class Moving:
    """A matrix inside a layer that moves by itself: a mask with keys, or a group of an outline."""
    blur = None         # as the layer it is in

    def __init__(self, f, fade=lambda t: 1.0):
        self.matrix, self.opacity = f, fade

    def inner(self, t):
        return t

    def shown(self, t):
        return True


def flatten_curves(pts, tol):
    """v0 out0 in1 v1 out1 .. -> polygon"""
    n = len(pts) // 3
    out = []
    for i in range(n):
        a, b, c, d = pts[3*i], pts[3*i+1], pts[(3*i+2) % len(pts)], pts[(3*i+3) % len(pts)]
        bend = max(math.hypot(a[0]-2*b[0]+c[0], a[1]-2*b[1]+c[1]), math.hypot(b[0]-2*c[0]+d[0], b[1]-2*c[1]+d[1]))
        steps = 1 if a == b and c == d else max(1, math.ceil(math.sqrt(0.75 * bend / tol)))
        out += [(motion.bezier(a[0], b[0], c[0], d[0], u/steps), motion.bezier(a[1], b[1], c[1], d[1], u/steps))
                for u in range(steps)]
    return out


def box(pts):
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    return min(xs), min(ys), max(xs), max(ys)


def is_rect(o):
    p = o.pts
    v = p[::3]
    x0, y0, x1, y1 = box(v)
    e = 1e-3 * max(x1-x0, y1-y0)
    return len(v) == 4 and all(min(abs(x-x0), abs(x-x1)) < e and min(abs(y-y0), abs(y-y1)) < e for x, y in p)


def rect(x0, y0, x1, y1):
    return (x1-x0, 0, 0, y1-y0, x0, y0)


def effects(layer):
    """(name, its settings) for each effect that is on"""
    for name, e in group(layer.props, 'ADBE Effect Parade') if layer.fx else []:
        if name != 'visible':
            g = {}
            for k, v in e:
                g.update(v if isinstance(v, list) else {k: v})
            yield name, g


def tint(layer, t):
    """The layer's effects as a function grey 0..1 -> grey 0..1, or None; unknown ones are named in `unsupported`."""
    fs = []
    for name, g in effects(layer):
        if name == 'ADBE Easy Levels2':
            black, white, gamma, lo, hi = levels(g[name + '-0002'])
            fs.append(lambda c, b=black, w=white, y=gamma, l=lo, h=hi:
                      l + (h-l) * min(max((c-b)/(w-b), 0), 1) ** (1/y))
        elif name == 'ADBE HUE SATURATION' and name + '-0007' in g:     # colourise with lightness
            light = g[name + '-0010'].value[0] / 100
            fs.append(lambda c, l=light: c + (1-c)*l if l >= 0 else c*(1+l))
        elif name == 'ADBE Invert':
            keep = motion.value(g[name + '-0002'], t)[0] / 100
            fs.append(lambda c, k=keep: c*k + (1-c)*(1-k))
        elif name != 'ADBE Ripple':     # convert.ripple()
            unsupported.add('%s on layer %d %s' % (name, layer.id, layer.name))
    def f(c):
        for g in fs:
            c = g(c)
        return c
    return f if fs else None


unsupported = set()


def levels(v):
    """Levels keeps its settings as floats in a private chunk: input black, white, gamma, output black, white."""
    return struct.unpack_from('>5f', dict(v.data)['aRbp'], 8)


READ = {'ADBE ' + x for x in (
    'Anchor Point', 'Position', 'Scale', 'Rotate Z', 'Opacity', 'Mask Shape', 'Mask Offset', 'Vector Shape', 'Vector Fill Color',
    'Vector Stroke Color', 'Vector Stroke Width', 'Vector Anchor', 'Vector Anchor Point', 'Vector Position', 'Vector Scale',
    'Vector Rotation')}


def name_the_rest(layer, g):
    """Every setting that is in use and that nothing here reads"""
    for name, v in g:
        if name == 'ADBE Effect Parade':        # tint(), bitmap.graded() and convert.ripple() do these
            continue
        if isinstance(v, list):
            if name.endswith('/enabled') and dict(v).get('visible'):
                unsupported.add('layer style %s on layer %d %s' % (name, layer.id, layer.name))
            name_the_rest(layer, v)
        elif hasattr(v, 'expr') and (v.expr or name not in READ and (v.keys or any(v.value or []))):
            unsupported.add('%s on layer %d %s' % (name, layer.id, layer.name))


def leaves(project, comp, chain, tints):
    """Solids and outlines from the back to the front: (chain of levels, local matrix, outlines, colour, tints)"""
    for l in reversed(comp.layers):
        if l.guide or not l.visible or l.null or l.name.startswith('Music'):
            continue
        if l.adjust or l.three or l.matte or l.auto or l.mode not in (2, 4):
            unsupported.add('layer switches of %d %s' % (l.id, l.name))
        name_the_rest(l, l.props)
        src = project[l.src] if l.src else None
        lv = Level(comp, l)
        ch, ti = chain + [lv], tints + [l]
        masks = [dict(m) for a, m in group(l.props, 'ADBE Mask Parade') if a == 'ADBE Mask Atom']
        if src is None:
            for sub, pts, colour in outlines(l):
                yield ch + sub, pts, colour, ti, None
        elif src.kind == 'comp':
            window = None
            if masks:
                window = masks[0]
                if len(masks) > 1:
                    unsupported.add('second mask on layer %d %s' % (l.id, l.name))
            # Shapes that lie over each other cannot fade one by one: with nothing behind them black over them does it
            lv.covered = lv.fades and not any(lv.meets(b) for b in comp.layers[comp.layers.index(l)+1:])
            for x in leaves(project, src, ch, ti):
                yield x[:4] + ([(len(ch), src, window)] + (x[4] or []),)
            if lv.covered:
                yield (ch + [Moving(lambda t: rect(0, 0, src.w, src.h), lambda t: 1 - lv.fade(t))], None, (0, 0, 0), tints,
                       [(len(ch), src, window)])
        elif src.colour:
            for sub, pts in solid(l, src, masks):
                yield ch + sub, pts, src.colour[1:], ti, None
        else:
            yield ch, src, None, ti, None


def scaled(o, w, h):
    return [(x*w, y*h) for x, y in o.pts]


def solid(l, src, masks):
    """The visible parts of a solid: whole, one part per added mask, or an outline with holes"""
    w, h = src.w, src.h
    if not masks:
        yield [Moving(lambda t: rect(0, 0, w, h))], None
        return
    info = [(m['mkif'][0], m['mkif'][7], m['ADBE Mask Shape'], m.get('ADBE Mask Offset')) for m in masks]
    if any(mode == 2 for _, mode, _, _ in info):
        yield [], [scaled(s.outlines[0], w, h) for _, _, s, _ in info]
        return
    for inverted, mode, s, grow in info:
        assert mode == 1 and all(is_rect(o) for o in s.outlines), l.id
        b = [box(scaled(o, w, h)) for o in s.outlines]
        clamp = lambda x, m: min(max(x, 0), m)
        def at(t, s=s, b=b, grow=grow):
            if not s.keys:
                x = b[0]
            else:
                t = t * s.rate + 1e-5
                j = max([0] + [i for i, k in enumerate(s.keys) if k.t <= t])
                n = min(j + 1, len(b) - 1)
                f = motion.ease(s.keys[j], s.keys[n], 0, 0.0, 1.0, t, s.rate) if n > j and t > s.keys[j].t else 0.0
                x = [p + (q-p)*f for p, q in zip(b[j], b[n])]
            g = motion.value(grow, t)[0] if grow else 0
            return clamp(x[0]-g, w), clamp(x[1]-g, h), clamp(x[2]+g, w), clamp(x[3]+g, h)
        if not inverted:
            yield [Moving(lambda t, at=at: rect(*at(t)))], None
        else:       # what is left of the solid at the four sides
            for side in range(4):
                def strip(t, side=side, at=at):
                    x0, y0, x1, y1 = at(t)
                    return rect(*[(0, 0, x0, h), (x1, 0, w, h), (x0, 0, x1, y0), (x0, y1, x1, h)][side])
                yield [Moving(strip)], None


def outlines(l):
    """A shape layer: groups that do not move by themselves and have the same colour are one outline"""
    run, colour = [], None
    for name, g in group(l.props, 'ADBE Root Vectors Group')[::-1]:
        if name != 'ADBE Vector Group':
            continue
        c, contours = None, []
        for k, v in group(g, 'ADBE Vectors Group'):
            if k == 'ADBE Vector Shape - Group':
                contours += [o.pts for o in dict(v)['ADBE Vector Shape'].outlines]
            elif k == 'ADBE Vector Graphic - Fill':
                c = tuple(x/255 for x in dict(v)['ADBE Vector Fill Color'].value[1:])
            elif k == 'ADBE Vector Graphic - Stroke':
                d = dict(v)
                assert not d['visible'] or d['ADBE Vector Stroke Width'].value[0] < 0.02, l.id
            elif k not in ('ADBE Vector Filter - Merge', 'visible'):
                unsupported.add('%s in layer %d %s' % (k, l.id, l.name))
        t = {k: v for k, v in group(g, 'ADBE Vector Transform Group') if k != 'visible'}
        if any(v.keys for v in t.values()):
            if run:
                yield [], run, colour
            run = []
            yield [Moving(lambda s, t=t: part(t, s))], contours, c
        else:
            m = part(t, 0)
            if run and c != colour:
                yield [], run, colour
                run = []
            colour = c
            run += [[(m[0]*x+m[2]*y+m[4], m[1]*x+m[3]*y+m[5]) for x, y in p] for p in contours]
    if run:
        yield [], run, colour


def part(g, t):
    """The transform of one group inside a shape layer"""
    v = lambda n, d: motion.value(g['ADBE Vector ' + n], t) if 'ADBE Vector ' + n in g else d
    for n in g:
        if n[12:] not in ('Anchor', 'Anchor Point', 'Position', 'Scale', 'Rotation'):
            unsupported.add(n)
    s = v('Scale', (100, 100))
    return motion.place(v('Anchor', v('Anchor Point', (0, 0))), v('Position', (0, 0)), (s[0]/100, s[1]/100), v('Rotation', (0,))[0])
