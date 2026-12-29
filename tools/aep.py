"""Reads an After Effects CS3 project (.aep, RIFX) into plain Python objects. See docs/data.md.

aep.py project.aep  lists compositions, layers and properties.
"""
import struct
import sys
from types import SimpleNamespace as NS

LISTS = (b'LIST', b'RIFX')


def chunks(d, o, e):
    r = []
    while o + 8 <= e:
        t, n = d[o:o+4], int.from_bytes(d[o+4:o+8], 'big')
        b = o + 8
        if t in LISTS:
            s = d[b:b+4]
            r.append((s.decode('latin1'), chunks(d, b+4, min(b+n, e))))
        else:
            r.append((t.decode('latin1'), d[b:b+n]))
        o = b + n + (n & 1)
    return r


def find(l, t):
    return next((v for k, v in l if k == t), None)


def text(b):
    return b.split(b'\0')[0].decode('utf8', 'replace') if b else ''


def ratio(b, o):
    """A time: signed numerator and unsigned denominator."""
    n, d = struct.unpack_from('>iI', b, o)
    return n / d if d else 0.0


def items(l):
    """count records of the (lhd3, ldat) pair in a LIST 'list'"""
    h, dat = find(l, 'lhd3'), find(l, 'ldat')
    n, size = struct.unpack_from('>H', h, 10)[0], struct.unpack_from('>H', h, 18)[0]
    return [dat[i*size:(i+1)*size] for i in range(n)]


def prop(tdbs, scale):
    """tdbs -> value or keys. Key times count in the composition's units; `rate` of them go in one unit of the layer's own
    time, which a stretched layer needs."""
    b4 = find(tdbs, 'tdb4')
    n = struct.unpack_from('>H', b4, 2)[0]
    p = NS(n=n, spatial=bool(b4[5] & 8), value=None, keys=[], rate=struct.unpack_from('>I', b4, 12)[0] / scale,
           expr=text(find(tdbs, 'Utf8')))
    c = find(tdbs, 'cdat')
    if c:
        p.value = list(struct.unpack_from('>%dd' % min(n, len(c)//8), c))
    l = find(tdbs, 'list')
    for r in items(l) if l else []:
        k = NS(t=struct.unpack_from('>i', r, 0)[0] / scale, ease_in=r[4], ease=r[5], flags=r[7])
        f = struct.unpack_from('>%dd' % ((len(r)-8)//8), r, 8)
        if p.spatial or len(r) == 64:
            k.len = f[1]
            k.si, k.ii, k.so, k.io = ([x] for x in f[2:6])
            k.v, k.ti, k.to = f[6:6+n], f[6+n:6+2*n], f[6+2*n:6+3*n]
        else:
            k.v, k.si, k.ii, k.so, k.io = (f[i*n:i*n+n] for i in range(5))
        k.raw = r
        p.keys.append(k)
    return p


def outline(shap):
    """closed?, points as v0 out0 in1 v1 out1 ... in layer units"""
    h = find(shap, 'shph')
    x0, y0, x1, y1 = struct.unpack_from('>4f', h, 4)
    pts = [struct.unpack('>2f', r) for r in items(find(shap, 'list'))]
    return NS(open=bool(h[3] & 8), pts=[(x0+x*(x1-x0), y0+y*(y1-y0)) for x, y in pts])


def group(l, scale):
    """tdgp -> list of (match name, prop, group or outline)"""
    r, name = [], ''
    pending = None
    for t, v in l:
        if t == 'tdmn':
            name = text(v)
        elif t == 'tdsb':
            r.append(('visible', bool(v[3] & 1)))
        elif t == 'mkif':
            pending = v
        elif t == 'tdbs':
            r.append((name, prop(v, scale)))
        elif t == 'om-s':
            p = prop(find(v, 'tdbs'), scale)
            p.outlines = [outline(s) for k, s in find(v, 'omks') if k == 'shap']
            r.append((name, p))
        elif t in ('tdgp', 'sspc', 'otst'):
            g = group(v, scale)
            if pending:
                g.append(('mkif', pending))
                pending = None
            r.append((name, g))
        elif t not in ('tdsn', 'Utf8', 'parT', 'fnam', 'tdb4'):
            r.append((name, NS(unknown=t, data=v)))
    return r


def file_name(pin):
    a = find(pin, 'Alas')
    b = find(a, 'alas') if a else None
    return b[b.rfind(b':')+1:].split(b'\0')[0].decode('latin1') if b else None


def layer(l, scale):
    d = find(l, 'ldta')
    a = int.from_bytes(d[37:40], 'big')
    return NS(id=struct.unpack_from('>I', d, 0)[0], name=text(find(l, 'Utf8')) or text(d[64:96]),
              start=ratio(d, 12), ip=ratio(d, 20), op=ratio(d, 28),
              stretch=struct.unpack_from('>i', d, 8)[0] / struct.unpack_from('>I', d, 108)[0],
              mode=d[99], matte=d[107], type=d[131], parent=struct.unpack_from('>I', d, 132)[0],
              guide=bool(a >> 16 & 2), auto=bool(a >> 8 & 1), adjust=bool(a >> 8 & 2), three=bool(a >> 8 & 4),
              solo=bool(a >> 8 & 8), null=bool(a >> 8 & 128),
              visible=bool(a & 1), fx=bool(a & 4), blur=bool(a & 8), collapse=bool(a & 128), attr=a, raw=d,
              src=struct.unpack_from('>I', d, 40)[0], props=group(find(l, 'tdgp'), scale))


def project(path):
    d = open(path, 'rb').read()
    out = {}

    def walk(l):
        for t, v in l:
            if t == 'Item':
                h = find(v, 'idta')
                kind, id_ = struct.unpack_from('>H', h, 0)[0], struct.unpack_from('>I', h, 16)[0]
                if kind == 4:
                    c = find(v, 'cdta')
                    scale = struct.unpack_from('>I', c, 8)[0]
                    w, hh = struct.unpack_from('>2H', c, 140)
                    out[id_] = NS(kind='comp', id=id_, w=w, h=hh, scale=scale, raw=c, name=text(find(v, 'Utf8')),
                                  layers=[layer(x, scale) for k, x in v if k == 'Layr'])
                elif kind == 7:
                    pin = find(v, 'Pin ')
                    s, o = find(pin, 'sspc'), find(pin, 'opti')
                    out[id_] = NS(kind='foot', id=id_, w=struct.unpack_from('>H', s, 32)[0],
                                  h=struct.unpack_from('>H', s, 36)[0], type=o[:4], raw=o, pin=pin,
                                  colour=struct.unpack_from('>4f', o, 10) if o[:4] == b'Soli' else None,
                                  file=file_name(pin))
            if t in ('Fold', 'Item', 'Sfdr') and isinstance(v, list):
                walk(v)
    walk(chunks(d, 0, len(d))[0][1])
    return out


def show(g, ind):
    for name, v in g:
        if isinstance(v, list):
            print(ind + name)
            show(v, ind + '  ')
        elif isinstance(v, bytes):
            print(ind + name, v.hex())
        elif isinstance(v, bool):
            if not v:
                print(ind + 'HIDDEN')
        elif hasattr(v, 'unknown'):
            print(ind + name, 'CHUNK', v.unknown, len(v.data))
        else:
            print(ind + name, getattr(v, 'value', None), 'EXPR ' + name if v.expr else '', 'spatial' if v.spatial else '',
                  [([(round(x,3),round(y,3)) for x,y in o.pts], o.open) for o in v.outlines][:3] if hasattr(v, 'outlines') else '')
            for k in v.keys:
                print(ind + '   %.4f %d %d %02x' % (k.t, k.ease_in, k.ease, k.flags),
                      *(str([round(x, 4) for x in getattr(k, a)]) for a in ('v', 'si', 'ii', 'so', 'io', 'ti', 'to')
                        if hasattr(k, a)), 'len %.3f' % k.len if v.spatial else '')


if __name__ == '__main__':
    for id_, i in project(sys.argv[1]).items():
        if i.kind == 'comp':
            print('COMP', id_, i.w, i.h, i.scale, i.raw.hex())
            for y in i.layers:
                print('  LAYER', y.id, y.name, 'src', y.src, 'attr %06x' % y.attr, 'start %.4f in %.4f out %.4f' % (y.start, y.ip, y.op), y.raw.hex())
                show(y.props, '    ')
        else:
            print('FOOT', id_, i.w, i.h, i.type, i.colour, [k for k, _ in i.pin])
