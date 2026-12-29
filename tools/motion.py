"""How After Effects moves a layer: values between keys, and transforms. See docs/data.md."""
import math


def bezier(a, b, c, d, u):
    v = 1 - u
    return v*v*v*a + 3*v*v*u*b + 3*v*u*u*c + u*u*u*d


def solve(x1, x2, x):
    """u where the bezier 0, x1, x2, 1 reaches x; it never falls for x1, x2 in 0..1"""
    lo, hi = 0.0, 1.0
    for _ in range(40):
        u = (lo + hi) / 2
        if bezier(0, x1, x2, 1, u) < x:
            lo = u
        else:
            hi = u
    return (lo + hi) / 2


def ease(k0, k1, i, v0, v1, t, rate):
    """Component i between two keys, from v0 to v1, at time t. Speeds are per unit of the layer's own time."""
    dt = k1.t - k0.t
    x = (t - k0.t) / dt
    lin0, lin1 = k0.ease == 1, k1.ease_in == 1
    if lin0 and lin1:
        return v0 + (v1 - v0) * x
    mean = (v1 - v0) / dt
    so, io = (mean, 1/6) if lin0 else (k0.so[i] / rate, k0.io[i])
    si, ii = (mean, 1/6) if lin1 else (k1.si[i] / rate, k1.ii[i])
    u = solve(io, 1 - ii, x)
    return bezier(v0, v0 + so*io*dt, v1 - si*ii*dt, v1, u)


def path(k0, k1):
    """The way between two position keys as points at even steps, with the length up to each."""
    if not hasattr(k0, 'path'):
        n = len(k0.v)
        straight = all(abs(x) < 1e-6 for x in k0.to) and all(abs(x) < 1e-6 for x in k1.ti)
        steps = 1 if straight else 200
        p = [[bezier(k0.v[i], k0.v[i]+k0.to[i], k1.v[i]+k1.ti[i], k1.v[i], u/steps) for i in range(n)]
             for u in range(steps+1)]
        l = [0.0]
        for a, b in zip(p, p[1:]):
            l.append(l[-1] + math.dist(a, b))
        k0.path = p, l
    return k0.path


def value(p, t):
    """The property's value at time t of its layer."""
    if not p.keys:
        return p.value
    t = t * p.rate + 1e-5       # a key counts from its own time on, whatever the rounding
    k = p.keys
    if t <= k[0].t:
        return k[0].v
    if t >= k[-1].t:
        return k[-1].v
    j = next(j for j in range(len(k)-1) if t < k[j+1].t)
    k0, k1 = k[j], k[j+1]
    if k0.ease == 3:
        return k0.v
    if not p.spatial:
        return [ease(k0, k1, i, k0.v[i], k1.v[i], t, p.rate) for i in range(p.n)]
    pts, l = path(k0, k1)
    s = min(max(ease(k0, k1, 0, 0.0, l[-1], t, p.rate), 0.0), l[-1])
    lo, hi = 0, len(l) - 1
    while hi - lo > 1:
        m = (lo + hi) // 2
        lo, hi = (m, hi) if l[m] <= s else (lo, m)
    f = (s - l[lo]) / (l[hi] - l[lo]) if l[hi] > l[lo] else 0.0
    return [a + (b - a)*f for a, b in zip(pts[lo], pts[hi])]


def mul(m, n):
    """m after n; a matrix is a b c d x y: X = a*x + c*y + x0, Y = b*x + d*y + y0"""
    a, b, c, d, x, y = m
    e, f, g, h, u, v = n
    return (a*e + c*f, b*e + d*f, a*g + c*h, b*g + d*h, a*u + c*v + x, b*u + d*v + y)


def place(anchor, position, scale, degrees):
    r = math.radians(degrees)
    co, si = math.cos(r), math.sin(r)
    if degrees % 90 == 0:       # upright stays exactly upright
        co, si = round(co), round(si)
    a, b, c, d = co*scale[0], si*scale[0], -si*scale[1], co*scale[1]
    return (a, b, c, d, position[0] - a*anchor[0] - c*anchor[1], position[1] - b*anchor[0] - d*anchor[1])
