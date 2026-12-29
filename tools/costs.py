"""costs.py play squares.dat clocks.txt : what each picture costs, per part of the film.
The engine's clocks are the spans' measured ones (src/engine.c, count). The CPU's are simulated for the pictures of clocks.txt (tools/bench/bench.sh; a picture and its clocks a line); for the others
they are a sum over the counts of src/shapes.h, each times a weight that suits those best."""
import os
import subprocess
import sys

import numpy as np
from scipy.optimize import nnls

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from original import PARTS, PICTURES

NAMES = 'rows lays ramps columns work spans edges looks shapes areas'.split()
FRAME = 113.44e6 / 60


def main(play, data, clocks):
    a = np.array([l.split() for l in subprocess.run([play, data, '0', str(PICTURES), '1', 'costs'], capture_output=True, text=True, check=True).stdout.splitlines()], float)
    engine, counts = a[:, 1], np.column_stack([a[:, 4:], np.ones(len(a))])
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
    print('\nmillions of clocks (a 60th of a second is %.2f)        engine                  CPU                  both          over that' % (FRAME / 1e6))
    print('part                  pictures' + 3 * '    50 %   95 %  worst' + '   pictures      %  worst at')
    for (start, name), (end, _) in zip(PARTS + [(0, 'whole film')], PARTS[1:] + 2 * [(PICTURES, '')]):
        print('%-21s %4d-%4d' % (name, start, end - 1) + ''.join(' %7.2f %6.2f %6.2f' % (*np.percentile(x[start:end], (50, 95)) / 1e6, x[start:end].max() / 1e6) for x in (engine, cpu, both))
              + ' %10d %6.1f %9d' % ((both[start:end] > FRAME).sum(), 100 * (both[start:end] > FRAME).mean(), start + both[start:end].argmax()))


main(*sys.argv[1:])
