"""check.py film squares.dat film.avi : compares every picture with the original at 640x360, per part; fails above the limits"""
import os
import subprocess
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import original

W, H = 640, 360
NOISE = 24              # of 255: the film's own compression, and the greys of a soft edge
LIMIT = 1.0             # % of the picture that may be off by more than a pixel
MEAN = 5.0              # of 255: mean difference

PARTS = [(0, 'logo, titles'), (425, 'boxes'), (1350, 'bowling ball'), (1883, 'four squares'), (2191, 'wave of squares'),
         (2256, 'rolling boxes'), (2696, 'city'), (3020, 'big box'), (3442, 'grid of squares'), (3572, 'squares in squares'),
         (3759, 'photos'), (3873, 'corridor'), (3987, 'texts'), (4531, 'cheese')]

TURN = 'a quick turn inside one picture: two straight pieces in the shutter are too few'
RAMP = 'the film\'s blur is denser at one end than the keys say; the reason was not found'
JOLT = 'last picture before the camera jumps: the film blurs its big shapes evenly, the keys hold them for 4/5 of the shutter'
KNOWN = [(422, 425, 2, 'the edge of a composition moves while the shutter is open: ours is soft, the film\'s is sharp'),
         (1889, 1890, 45, 'a composition played backwards turns 90 degrees in one picture: its shutter times are only near'),
         (2077, 2077, 7, RAMP), (2108, 2108, 7, RAMP), (2119, 2119, 5, TURN), (2127, 2127, 6, RAMP), (2152, 2152, 4, TURN),
         (2723, 2909, 5, JOLT),
         (3759, 3761, 30, 'Unsharp Mask makes the first faint photo brighter; ours sharpens the photo before it fades in'),
         (3880, 3880, 5, TURN), (4042, 4042, 4, RAMP), (4070, 4070, 5, RAMP)]


def around(x, op):
    """largest or smallest of each pixel and its eight neighbours"""
    q = np.pad(x, 1, mode='edge')
    r = op(op(q[:-2], q[1:-1]), q[2:])
    return op(op(r[:, :-2], r[:, 1:-1]), r[:, 2:])


def main(film, data, avi):
    p = subprocess.Popen([film, data, '0', str(original.PICTURES), str(W)], stdout=subprocess.PIPE)
    mean, off = np.zeros(original.PICTURES), np.zeros(original.PICTURES)
    for f, d in enumerate(original.pictures(avi, W, H, 'gray')):
        a = np.frombuffer(d, np.uint8).reshape(H, W).astype(np.int16)
        b = np.frombuffer(p.stdout.read(3*W*H), np.uint8).reshape(H, W, 3) @ np.array([0.299, 0.587, 0.114])
        mean[f] = np.abs(a - b).mean()
        off[f] = 100 * ((b > around(a, np.maximum) + NOISE) | (b < around(a, np.minimum) - NOISE)).mean()
    known = np.zeros(len(off), bool)
    bad = []
    print('part                 pictures   mean diff  worst    off by over 1 pixel: mean %  worst %  at')
    for (a, name), (b, _) in zip(PARTS, PARTS[1:] + [(original.PICTURES, '')]):
        w = a + off[a:b].argmax()
        print('%-20s %4d-%4d %7.2f %8.2f %27.3f %9.2f  %d' % (name, a, b-1, mean[a:b].mean(), mean[a:b].max(), off[a:b].mean(), off[w], w))
    print('\nknown misses, with their own limits:')
    for a, b, limit, why in KNOWN:
        known[a:b+1] = True
        n, w = (off[a:b+1] > LIMIT).sum(), off[a:b+1].max()
        print('%4d-%4d  %2d picture(s) over %.0f %%, worst %5.2f %% (limit %d): %s' % (a, b, n, LIMIT, w, limit, why))
        if w > limit:
            bad.append('pictures %d-%d: %.2f %%' % (a, b, w))
    for f in np.where(~known & ((off > LIMIT) | (mean > MEAN)))[0]:
        bad.append('picture %d: mean %.2f, off %.2f %%' % (f, mean[f], off[f]))
    print('\nwhole film: mean difference %.3f of 255; %d of %d pictures over %.0f %%' % (mean.mean(), (off > LIMIT).sum(), len(off), LIMIT))
    print('\n'.join(['FAILED'] + bad) if bad else 'ok')
    return bool(bad)


sys.exit(main(*sys.argv[1:]))
