"""test_times.py play squares.dat : any time may be asked for, also backwards and between two pictures, and gives the same picture whatever came before"""
import subprocess
import sys

SIZE, N, FIRST, STEP = 640*360*3, 60, 10.5, 78.25
play = lambda first, step: subprocess.run([*sys.argv[1:3], str(first), str(N), str(step)], capture_output=True, check=True).stdout
there, back = play(FIRST, STEP), play(FIRST + (N-1)*STEP, -STEP)
bad = [FIRST + i*STEP for i in range(N) if there[i*SIZE:(i+1)*SIZE] != back[(N-1-i)*SIZE:(N-i)*SIZE]]
assert len(there) == len(back) == N*SIZE and not bad, bad
print('%d times, forwards and backwards: the same pictures' % N)
