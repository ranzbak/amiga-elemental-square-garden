"""The few parts of the film that are pictures: the project's graded photos, and the end that is in no project file."""
import numpy as np
from PIL import Image, ImageFilter

import flatten
import original

SIZE = 640, 360         # what the pictures are kept at; the player's own size


def saturate(a, percent):
    """Hue/Saturation: away from or towards the middle of the largest and smallest colour"""
    a = a.astype(float)
    light = (a.max(2) + a.min(2))[..., None] / 2
    return np.clip(light + (a - light) * (1 + percent/100), 0, 255).round().astype(np.uint8)


def graded(path, layers):
    """A photo after the effects on the layers it is in"""
    a = np.asarray(Image.open(path).convert('RGB').resize((1280, 720), Image.BOX))
    for l in reversed(layers):
        for name, g in flatten.effects(l):
            data = lambda n: dict(g[name + n].data)['aRbp']
            if name == 'ADBE HUE SATURATION':
                a = saturate(a, int.from_bytes(data('-0003')[4:8], 'big', signed=True))
            elif name == 'ADBE CurvesCustom':
                a = np.frombuffer(data('-0001')[4:260], np.uint8)[a]
            elif name == 'ADBE Unsharp Mask2':
                a = np.asarray(Image.fromarray(a).filter(
                    ImageFilter.UnsharpMask(g[name + '-0002'].value[0], round(g[name + '-0001'].value[0]), 0)))
            else:
                flatten.unsupported.add('%s on layer %d %s' % (name, l.id, l.name))
    return Image.fromarray(a).resize(SIZE, Image.BOX)


def tail(film, first):
    """The film from a picture on, as what changes: (picture, x, y, image), until it goes black"""
    shown = np.zeros((SIZE[1], SIZE[0], 3), np.uint8)
    for f, d in enumerate(original.pictures(film, *SIZE)):
        if f < first:
            continue
        a = np.frombuffer(d, np.uint8).reshape(shown.shape)
        new = np.abs(a.astype(int) - shown).max(2) > 16        # less is noise of the film's own compression
        if new.sum() < 9:
            continue
        if a.max() < 24:
            yield f, 0, 0, None
            return
        ys, xs = np.where(new)
        x0, y0, x1, y1 = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
        shown[y0:y1, x0:x1] = a[y0:y1, x0:x1]
        yield f, x0, y0, Image.fromarray(a[y0:y1, x0:x1])
