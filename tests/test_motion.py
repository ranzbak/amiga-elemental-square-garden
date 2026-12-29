"""The easing and the transforms, against values worked out by hand"""
import os
import sys
from types import SimpleNamespace as NS

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import convert
import flatten
import motion

LINEAR, BEZIER, HOLD = 1, 2, 3


def key(t, v, kind=LINEAR, speed=0.0, influence=1/3, **more):
    return NS(t=t, v=v, ease=kind, ease_in=kind, si=[speed], so=[speed], ii=[influence], io=[influence], **more)


def prop(*keys, spatial=False, rate=1):
    return NS(keys=list(keys), n=len(keys[0].v), spatial=spatial, rate=rate, value=None)


def near(a, b, tol=1e-3):       # value() reads 0.00001 s late on purpose
    assert all(abs(x - y) < tol for x, y in zip(a, b)) and len(a) == len(b), (a, b)


# between linear keys: a quarter of the way
near(motion.value(prop(key(1, [10]), key(3, [18])), 1.5), [12])
# before the first and after the last key the value stays
near(motion.value(prop(key(1, [10]), key(3, [18])), 0), [10])
near(motion.value(prop(key(1, [10]), key(3, [18])), 9), [18])
near(motion.value(prop(key(0, [5], HOLD), key(1, [7])), 0.9), [5])
near(motion.value(prop(key(0, [5], HOLD), key(1, [7])), 1), [7])
# speed 0 and influence 1/3 at both ends: time is u itself, the value 3u^2 - 2u^3; at 1/4 that is 3/16 - 2/64 = 5/32
near(motion.value(prop(key(0, [0], BEZIER), key(1, [32], BEZIER)), 0.25), [5])
# speed 3 with influence 1/3: the first inner point is 0 + 3 * 1/3 = 1, so v = 3(1-u)^2 u + 3(1-u)u^2 + u^3 = 0.875 at 1/2
near(motion.value(prop(key(0, [0], BEZIER, 3.0), key(1, [1], BEZIER)), 0.5), [0.875])
# a stretch of 2 has two units of key time in one of the layer's; the speed is per layer unit, so 6 is the 3 from above
near(motion.value(prop(key(0, [0], BEZIER, 6.0), key(1, [1], BEZIER), rate=2), 0.25), [0.875])
# a position runs along its way: 3-4-5 triangle, half of the length of 10
near(motion.value(prop(key(0, [0, 0], to=[0, 0], ti=[0, 0]), key(1, [6, 8], to=[0, 0], ti=[0, 0]), spatial=True), 0.5), [3, 4])
# a curved way: the bezier (0,0) (0,3) (3,3)... with even handles passes (0.5*3, 0.75*4) in the middle
near(motion.value(prop(key(0, [0, 0], to=[0, 4], ti=[0, 0]), key(1, [3, 0], to=[0, 0], ti=[0, 4]), spatial=True), 0.5), [1.5, 3])

# anchor (10, 0) goes to the position (100, 50); the point (20, 0) is 10 from it, twice as large 20, turned by 90 degrees down
m = motion.place((10, 0), (100, 50), (2, 2), 90)
at = lambda m, x, y: (m[0]*x + m[2]*y + m[4], m[1]*x + m[3]*y + m[5])
near(at(m, 10, 0), (100, 50))
near(at(m, 20, 0), (100, 70))
# the parent moves by (5, 6) and doubles: 2 * (100, 70) + (5, 6)
near(at(motion.mul(motion.place((0, 0), (5, 6), (2, 2), 0), m), 20, 0), (205, 146))

# a layer that starts at 10 and runs at half speed is at 1 of its own time at 12
near([flatten.own_time(NS(start=10, stretch=2), 12)], [1])
# a triangle of area 50 cut at x = 5 keeps 50 - 25/2
near([convert.area(convert.inside([[(0, 0), (10, 0), (0, 10)]], (0, 0, 5, 20)))], [37.5])
# the way 0 0 1 2 needs its corner and nothing else
assert convert.nodes(convert.np.array([[0.], [0], [1], [2]]), 0.01) == [0, 1, 3]
print('ok')
