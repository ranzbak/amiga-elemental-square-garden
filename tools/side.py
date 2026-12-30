"""side.py film squares.dat film.avi out.mp4 [last] : the film on the left, ours on the right, with the film's sound. last: the last argument of the program that draws ours, the width if there is none"""
import os
import subprocess
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import original

W, H = 640, 360
film, data, avi, out, last = (sys.argv[1:] + [str(W)])[:5]
ours = subprocess.Popen([film, data, '0', str(original.PICTURES), last], stdout=subprocess.PIPE)
video = subprocess.Popen(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', '%dx%d' % (2*W, H), '-r', '60', '-i', '-',
                          '-i', avi, '-map', '0:v', '-map', '1:a', '-c:v', 'libx264', '-threads', '1', '-preset', 'veryfast', '-crf', '18',
                          '-pix_fmt', 'yuv420p', '-c:a', 'aac', '-b:a', '192k', '-shortest', out], stdin=subprocess.PIPE)
for d in original.pictures(avi, W, H):
    a, b = (np.frombuffer(x, np.uint8).reshape(H, W, 3) for x in (d, ours.stdout.read(3*W*H)))
    video.stdin.write(np.concatenate([a, b], 1).tobytes())
video.stdin.close()
sys.exit(video.wait())
