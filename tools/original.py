"""The original film's pictures by number. The .avi leaves out pictures equal to the one before; their time stamps show it."""
import subprocess

PICTURES = 4745
# where the parts of the film begin
PARTS = [(0, 'logo, titles'), (425, 'boxes'), (1350, 'bowling ball'), (1883, 'four squares'), (2191, 'wave of squares'),
         (2256, 'rolling boxes'), (2696, 'city'), (3020, 'big box'), (3442, 'grid of squares'), (3572, 'squares in squares'),
         (3759, 'photos'), (3873, 'corridor'), (3987, 'texts'), (4531, 'cheese')]


def pictures(path, width, height, pixels='rgb24'):
    size = width * height * (3 if pixels == 'rgb24' else 1)
    r = subprocess.run(['ffprobe', '-v', 'error', '-select_streams', 'v', '-show_entries', 'frame=best_effort_timestamp',
                        '-of', 'csv=p=0', path], capture_output=True, text=True, check=True).stdout.split()
    first = int(r[0].strip(','))
    at = [int(x.strip(',')) - first for x in r[:-1]]        # the last has no stamp
    p = subprocess.Popen(['ffmpeg', '-v', 'fatal', '-threads', '1', '-i', path, '-an', '-fps_mode', 'passthrough', '-vf',
                          'scale=%d:%d:flags=area:out_range=full' % (width, height), '-pix_fmt', pixels, '-f', 'rawvideo', '-'],
                         stdout=subprocess.PIPE, stdin=subprocess.DEVNULL)
    n, data = 0, None
    for last in at + [PICTURES - 1]:        # a left out picture is a repeat of the one before it, which got the later stamp
        new = p.stdout.read(size)
        data = new if len(new) == size else data
        while n <= last:
            yield data
            n += 1
    p.kill()
