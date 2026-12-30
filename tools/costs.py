"""costs.py play squares.dat clocks.txt [aga.dat] : what each picture costs, per part of the film.
The engine's clocks are the spans' measured ones (src/engine.c, count), and the writes. The CPU's are simulated for the pictures of clocks.txt (tools/bench/bench.sh; a picture and its clocks a line); for the others
they are a sum over the counts of src/shapes.h, each times a weight that suits those best.
With aga.dat, play is playaga, and in place of the engine there is the way to chip RAM: the longs that are written if 50 pictures a second are shown. In that mode the counts columns, spans and areas are the pixels of
outlines that are blurred, those that are laid down, and canvases made planes"""
import os
import subprocess
import sys

import numpy as np
from scipy.optimize import nnls

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from original import PARTS, PICTURES

NAMES = 'rows lays ramps columns work spans edges looks shapes areas shown'.split()
CLOCK = 113.44e6
WRITES = 24                                 # the registers of a span: the board's engine time for each part (2026-12-30) is that much above the spans' own clocks
LONG = 77                                   # a long to chip RAM: 5.9 MB/s, measured on the board with Masagin's AGA screen of 8 planes
SLOWER = 1.22                               # the board against the simulator, for the CPU's part: measured with Masagin


def table(*args):
    return np.array([l.split() for l in subprocess.run([*args, 'costs'], capture_output=True, text=True, check=True).stdout.splitlines()], float)


def main(play, data, clocks, bitmaps=None):
    if bitmaps:
        a, shown = table(play, data, bitmaps, '0', str(PICTURES), '1'), table(play, data, bitmaps, '0', str(int(PICTURES / 1.2)), '1.2')[:, 1]
        engine, counts = LONG * shown[np.minimum(np.arange(PICTURES) / 1.2, len(shown) - 1).astype(int)], np.column_stack([a[:, 3:], np.ones(PICTURES)])
    else:
        a = table(play, data, '0', str(PICTURES), '1')
        engine, counts = a[:, 1] + WRITES * a[:, 2], np.column_stack([a[:, 4:], np.ones(len(a))])
    known = {int(p): float(c) for p, c in (l.split() for l in open(clocks) if l[0] != '#')}
    at, real = np.array(list(known)), np.array(list(known.values()))
    by = 1 / (real + 1e5)                       # so that a picture counts by how far off it is of its own clocks
    weights = nnls(counts[at] * by[:, None], real * by)[0]
    cpu = counts @ weights
    off = cpu[at] / real - 1
    print('CPU: %d pictures simulated; the sum of counts is off by %.0f %% of them in the middle, %.0f %% at most for those over 0.5 M clocks' % (len(at), 100 * np.median(abs(off)), 100 * abs(off[real > 5e5]).max()))
    print('clocks for each: ' + ', '.join('%s %.0f' % x for x in zip(NAMES + ['picture'], weights)))
    cpu[at] = real
    both = cpu + engine
    print('\nmillions of clocks          %s                  CPU                  both       worst  %% of the pictures in time: 60/s 50/s; if the CPU takes %.2f times as long: 60/s 50/s 20/s 15/s' % ('to chip' if bitmaps else 'engine', SLOWER))
    print('part                  pictures' + 3 * '    50 %   95 %  worst' + '      at')
    for (start, name), (end, _) in zip(PARTS + [(0, 'whole film')], PARTS[1:] + 2 * [(PICTURES, '')]):
        part = slice(start, end)
        print('%-21s %4d-%4d' % (name, start, end - 1) + ''.join(' %7.2f %6.2f %6.2f' % (*np.percentile(x[part], (50, 95)) / 1e6, x[part].max() / 1e6) for x in (engine, cpu, both)) + ' %7d' % (start + both[part].argmax())
              + ''.join(' %7.1f' % (100 * (engine[part] + by * cpu[part] <= CLOCK / rate).mean()) for by, rate in ((1, 60), (1, 50), (SLOWER, 60), (SLOWER, 50), (SLOWER, 20), (SLOWER, 15))))
    if (late := np.where(engine + SLOWER * cpu > CLOCK / 20)[0]).size:
        print('\nover 20/s: ' + ', '.join('%d%s %.1f' % (p, '' if p in known else ' (fitted)', (engine[p] + SLOWER * cpu[p]) / 1e6) for p in late))

main(*sys.argv[1:])
