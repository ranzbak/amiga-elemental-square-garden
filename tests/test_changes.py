"""test_changes.py play squares.dat : what the Amiga program changes. Without the strobes the background behind the big box stays as it is; in the title the 60 is crossed out for a 50; all else is the same"""
import subprocess
import sys

W, SIZE, STEP = 640*3, 640*360*3, 9
play = lambda first, n, step, *more: subprocess.run([*sys.argv[1:3], str(first), str(n), str(step), *more], capture_output=True, check=True).stdout
mean = lambda pictures, i: sum(pictures[i*SIZE:(i+1)*SIZE:101]) / len(range(0, SIZE, 101))
def jumps(*more):
    p = play(3019, 420, 1, *more)
    m = [mean(p, i) for i in range(420)]
    return sum(abs(a - b) > 60 for a, b in zip(m, m[1:]))
strobe, calm = jumps(), jumps('amiga')
assert strobe > 200 and not calm, (strobe, calm)
for first, n in ((72, 326), (3442, 145)):
    assert play(first, n, STEP) == play(first, n, STEP, 'amiga'), first
sixty, fifty = play(30, 1, 1), play(30, 1, 1, 'amiga')
other = {(i % W // 3, i // W) for i in range(SIZE) if abs(sixty[i] - fifty[i]) > 16}         # the 60's soft edges are drawn another way: a bit different
xs, ys = zip(*other)
assert len(other) > 1000 and 180 <= min(xs) and 600 < max(xs) < 630 and 20 <= min(ys) and max(ys) <= 171, (len(other), min(xs), max(xs), min(ys), max(ys))
print('the strobe is gone, the title has its 50, the rest of the film is the same')
