"""check.py film squares.dat film.avi [play film.dat [aga.dat]] : compares every picture with the original at 640x360, per part; fails above the limits.
With play the pictures are the engine's, and beside it stands how far film's are from the original and play's from film's.
With aga.dat, too, play is playaga: the pictures for AGA, and all of it at 320x180"""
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

TURN = 'a quick turn inside one picture: two straight pieces in the shutter are too few'
RAMP = 'the film\'s blur is denser at one end than the keys say; the reason was not found'
JOLT = 'last picture before the camera jumps: the film blurs its big shapes evenly, the keys hold them for 4/5 of the shutter'
KNOWN = [(422, 425, 2, 'the edge of a composition moves while the shutter is open: ours is soft, the film\'s is sharp'),
         (1889, 1890, 45, 'a composition played backwards turns 90 degrees in one picture: its shutter times are only near'),
         (2077, 2077, 7, RAMP), (2108, 2108, 7, RAMP), (2119, 2119, 5, TURN), (2127, 2127, 6, RAMP), (2152, 2152, 4, TURN),
         (2723, 2909, 5, JOLT),
         (3759, 3761, 30, 'Unsharp Mask makes the first faint photo brighter; ours sharpens the photo before it fades in'),
         (3880, 3880, 5, TURN), (4042, 4042, 4, RAMP), (4070, 4070, 5, RAMP)]
ENGINE_MEAN = 0.6
AGA_MEAN = 1.2          # most of it is because there are 31 greys
ROWS = 'fast shapes in a full picture: the engine\'s lines are worked out for several rows at a time'
MANY = 'more than 64 shapes: up to twelve rows at a time, bent ways drawn straight, and what is hardly seen on its way left out'
BLUR = 'a quick text is a texture, blurred by the nearest of some sizes of it, and the blurs of two that meet are multiplied'
ENGINE = sorted([k for k in KNOWN if k[0] not in (422, 2723, 3759, 3880, 4070)] + [
    (422, 425, 3, KNOWN[0][3]), (325, 327, 3, BLUR), (2151, 2151, 3, ROWS), (2156, 2156, 3, ROWS), (2669, 2669, 2, MANY), (2723, 2930, 17, MANY + '; and ' + JOLT), (3002, 3002, 2, MANY),
    (3759, 3761, 35, KNOWN[-4][3]), (3880, 3889, 5, ROWS), (419, 419, 2, ROWS), (4069, 4070, 5, KNOWN[-1][3]), (4166, 4171, 4, BLUR), (4222, 4232, 6, BLUR), (4293, 4295, 4, BLUR), (4321, 4322, 5, BLUR)])
FALL = 'a text falls in fast: its blur is some copies of its outline, 4 pixels apart'
AGA = [(422, 425, 3, KNOWN[0][3]), KNOWN[1], (2077, 2077, 7, RAMP), (2108, 2108, 7, RAMP), (2127, 2127, 6, RAMP), (2152, 2152, 4, TURN), (2665, 2665, 2, MANY), (2708, 2930, 13, MANY + '; and ' + JOLT), (3002, 3002, 3, MANY),
       (3759, 3761, 27, KNOWN[-4][3]), (3880, 3889, 5, ROWS.replace('the engine\'s ', '')), (4070, 4070, 4, RAMP), (4168, 4175, 4, FALL), (4218, 4231, 4, FALL)]


def around(x, op):
    """largest or smallest of each pixel and its eight neighbours"""
    q = np.pad(x, 1, mode='edge')
    r = op(op(q[:-2], q[1:-1]), q[2:])
    return op(op(r[:, :-2], r[:, 1:-1]), r[:, 2:])


def grey(p):
    return np.frombuffer(p.stdout.read(3*W*H), np.uint8).reshape(H, W, 3) @ np.array([0.299, 0.587, 0.114])


def main(film, data, avi, play=None, *seen):
    global W, H
    known_misses, limit_all = (ENGINE, ENGINE_MEAN) if play else (KNOWN, MEAN)
    if len(seen) > 1:
        W, H, known_misses, limit_all = 320, 180, AGA, AGA_MEAN
    exact = subprocess.Popen([film, data, '0', str(original.PICTURES), str(W)], stdout=subprocess.PIPE)
    p = subprocess.Popen([play, *seen, '0', str(original.PICTURES), '1'], stdout=subprocess.PIPE) if play else exact
    mean, off, drawn, between = np.zeros((4, original.PICTURES))
    for f, d in enumerate(original.pictures(avi, W, H, 'gray')):
        a = np.frombuffer(d, np.uint8).reshape(H, W).astype(np.int16)
        b = grey(p)
        mean[f] = np.abs(a - b).mean()
        off[f] = 100 * ((b > around(a, np.maximum) + NOISE) | (b < around(a, np.minimum) - NOISE)).mean()
        if play:
            e = grey(exact)
            drawn[f], between[f] = np.abs(a - e).mean(), np.abs(b - e).mean()
    known = np.zeros(len(off), bool)
    bad = []
    print('part                 pictures   mean diff  worst    off by over 1 pixel: mean %  worst %  at' + (4*' ' + 'exact drawing: to the film  to ours' if play else ''))
    for (a, name), (b, _) in zip(original.PARTS, original.PARTS[1:] + [(original.PICTURES, '')]):
        w = a + off[a:b].argmax()
        print('%-20s %4d-%4d %7.2f %8.2f %27.3f %9.2f  %4d' % (name, a, b-1, mean[a:b].mean(), mean[a:b].max(), off[a:b].mean(), off[w], w)
              + ('%22.2f %19.2f' % (drawn[a:b].mean(), between[a:b].mean()) if play else ''))
    print('\nknown misses, with their own limits:')
    for a, b, limit, why in known_misses:
        known[a:b+1] = True
        n, w = (off[a:b+1] > LIMIT).sum(), off[a:b+1].max()
        print('%4d-%4d  %2d picture(s) over %.0f %%, worst %5.2f %% (limit %d): %s' % (a, b, n, LIMIT, w, limit, why))
        if w > limit:
            bad.append('pictures %d-%d: %.2f %%' % (a, b, w))
    for f in np.where(~known & ((off > LIMIT) | (mean > MEAN)))[0]:
        bad.append('picture %d: mean %.2f, off %.2f %%' % (f, mean[f], off[f]))
    if mean.mean() > limit_all:
        bad.append('the mean of the film is over %.1f' % limit_all)
    print('\nwhole film: mean difference %.3f of 255; %d of %d pictures over %.0f %%' % (mean.mean(), (off > LIMIT).sum(), len(off), LIMIT))
    print('\n'.join(['FAILED'] + bad) if bad else 'ok')
    return bool(bad)


sys.exit(main(*sys.argv[1:]))
