"""test_calm.py play squares.dat : without the strobes the background behind the big box stays as it is, and all pictures outside of them stay the same"""
import subprocess
import sys

SIZE, STEP = 640*360*3, 9
play = lambda first, n, step, *more: subprocess.run([*sys.argv[1:3], str(first), str(n), str(step), *more], capture_output=True, check=True).stdout
mean = lambda pictures, i: sum(pictures[i*SIZE:(i+1)*SIZE:101]) / len(range(0, SIZE, 101))
def jumps(*more):
    p = play(3019, 420, 1, *more)
    m = [mean(p, i) for i in range(420)]
    return sum(abs(a - b) > 60 for a, b in zip(m, m[1:]))
strobe, calm = jumps(), jumps('calm')
assert strobe > 200 and not calm, (strobe, calm)
for first, n in ((0, 334), (3442, 145)):
    assert play(first, n, STEP) == play(first, n, STEP, 'calm'), first
print('calm: no jumps in the strobe, the rest of the film is the same')
