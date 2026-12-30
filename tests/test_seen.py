"""test_seen.py play_exact squares.dat film.dat : what the player leaves out (seen.dat) is not missed. All rows are drawn, at times between pictures, too, and with what the Amiga program changes"""
import subprocess
import sys

import numpy as np

SIZE, STEP, SOFT = 640*360*3, 1.7, 72           # SOFT: what a soft edge upon another one may change (EDGE in tools/seen.c), and a step of 565
PICTURES = int(4744/STEP)
worst = []
for word in ([], ['amiga']):
    a, b = [subprocess.Popen([sys.argv[1], dat, '0', str(PICTURES), str(STEP), *word], stdout=subprocess.PIPE) for dat in sys.argv[2:]]
    for i in range(PICTURES):
        x, y = [np.frombuffer(p.stdout.read(SIZE), np.uint8).astype(np.int16) for p in (a, b)]
        off = int((abs(x - y) > SOFT).sum())
        if off: worst.append((off, round(i*STEP, 1), *word))
worst.sort(reverse=True)
print('%d pictures, twice: %d differ; the most, in bytes of 691200: %s' % (PICTURES, len(worst), worst[:12]))
sys.exit(bool(worst) and worst[0][0] > 300)
