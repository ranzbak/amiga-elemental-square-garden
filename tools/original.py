"""The original film's pictures by number. The .avi leaves out pictures equal to the one before; their time stamps show it."""
import subprocess

PICTURES = 4745


def pictures(path, width, height, pixels='rgb24'):
    size = width * height * (3 if pixels == 'rgb24' else 1)
    r = subprocess.run(['ffprobe', '-v', 'error', '-select_streams', 'v', '-show_entries', 'frame=best_effort_timestamp',
                        '-of', 'csv=p=0', path], capture_output=True, text=True, check=True).stdout.split()
    first = int(r[0].strip(','))
    at = [int(x.strip(',')) - first for x in r[:-1]]        # the last has no stamp
    p = subprocess.Popen(['ffmpeg', '-v', 'fatal', '-threads', '1', '-i', path, '-an', '-fps_mode', 'passthrough', '-vf',
                          'scale=%d:%d:flags=area:out_range=full' % (width, height), '-pix_fmt', pixels, '-f', 'rawvideo', '-'],
                         stdout=subprocess.PIPE, stdin=subprocess.DEVNULL)
    n, i = 0, 0
    while n < PICTURES:
        if i <= len(at) and (i == 0 or (n >= at[i] if i < len(at) else n > at[-1])):
            new = p.stdout.read(size)
            i += 1
            data = new if len(new) == size else data
        yield data
        n += 1
    p.kill()
