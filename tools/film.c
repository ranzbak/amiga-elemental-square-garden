/* film squares.dat first count width > raw RGB pictures. Draws the film from squares.dat alone; the format is in docs/data.md. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { UPRIGHT = 1, OPAQUE = 2, BLUR = 4, FADES = 8, TURNS = 16, ADDS = 32, BITMAP = 64, BENT = 128 };

static uint8_t *d;
static int W, H;
static float *acc, *pic;
static int top, bottom;         /* rows with something in acc */

static uint32_t u2(uint32_t o) { return d[o] << 8 | d[o+1]; }
static uint32_t u4(uint32_t o) { return u2(o) << 16 | u2(o+2); }
static double fx(uint32_t o) { return (int32_t)u4(o) / 65536.0; }

typedef struct { double a, b, c, d, x, y; } Place;

static uint32_t get(uint32_t o, int turns, Place *m)
{
    m->x = fx(o); m->y = fx(o+4); m->a = fx(o+8); m->d = fx(o+12);
    m->b = turns ? fx(o+16) : 0; m->c = turns ? fx(o+20) : 0;
    return o + (turns ? 24 : 16);
}

static double mix(double a, double b, double f) { return a + (b-a)*f; }

static Place between(Place p, Place q, double f)
{
    return (Place){ mix(p.a,q.a,f), mix(p.b,q.b,f), mix(p.c,q.c,f), mix(p.d,q.d,f), mix(p.x,q.x,f), mix(p.y,q.y,f) };
}

/* A use's places while the shutter is open (at open, where the way bends, at close), the part of the time before the bend,
   and its opacity, in one picture */
static double track(uint32_t o, int flags, int picture, Place *way, double *bend)
{
    int n = flags & BENT ? 3 : flags & BLUR ? 2 : 1, size = 4 + (flags & TURNS ? 24 : 16) * n + (flags & BENT ? 4 : 0) + (flags & FADES ? 4 : 0);
    while (u2(o+2) && (int)(u2(o) + u2(o+2)) <= picture) o += size;
    double f = u2(o+2) ? (picture - (int)u2(o)) / (double)u2(o+2) : 0;
    Place p[2][3]; double fade[2] = { 1, 1 }, part[2] = { 1, 1 };
    for (int i = 0; i < 2; i++) {
        uint32_t q = o + (f > 0 ? i : 0) * size + 4;
        for (int j = 0; j < n; j++) q = get(q, flags & TURNS, &p[i][j]);
        if (flags & BENT) part[i] = fx(q), q += 4;
        if (flags & FADES) fade[i] = fx(q);
    }
    for (int j = 0; j < n; j++) way[j] = between(p[0][j], p[1][j], f);
    *bend = mix(part[0], part[1], f);
    return mix(fade[0], fade[1], f);
}

/* Adds the area right of an edge to acc, w for each row of height 1; the sum along a row is then the cover */
static void edge(double x0, double y0, double x1, double y1, double w)
{
    if (y0 == y1) return;
    if (y0 > y1) { double t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; w = -w; }
    double dx = (x1-x0) / (y1-y0);
    if (y0 < 0) { x0 -= y0*dx; y0 = 0; }
    if (y1 > H) y1 = H;
    if (y0 < top) top = y0;
    if (y1 > bottom) bottom = ceil(y1);
    for (int y = (int)y0; y < H && y < y1; y++) {
        double ya = y > y0 ? y : y0, yb = y+1 < y1 ? y+1 : y1;
        double xa = x0 + (ya-y0)*dx, xb = x0 + (yb-y0)*dx, h = (yb-ya)*w;
        float *r = acc + y*(W+2);
        if (xa > xb) { double t = xa; xa = xb; xb = t; }
        if (xa < 0) {           /* left of the screen: it all counts */
            double part = xb <= 0 ? 1 : -xa/(xb-xa);
            r[0] += h*part; h -= h*part; xa = 0;
            if (xb <= 0) continue;
        }
        if (xa >= W) continue;
        if (xb > W) { h *= (W-xa)/(xb-xa); xb = W; }
        int i = (int)xa, j = (int)ceil(xb);
        if (j <= i+1) {
            double m = (xa+xb)/2 - i;
            r[i] += h*(1-m); r[i+1] += h*m;
        } else {
            double s = 1/(xb-xa), before = 0;
            for (int k = i; k < j; k++) {       /* area to the right of the edge, pixel by pixel */
                double l = k > xa ? k : xa, u = k+1 < xb ? k+1 : xb, p = (u-l)*s;
                double all = before + p*((k+1) - (l+u)/2) ;
                double prev = before; before += p;
                /* cover of pixel k is `all`; acc holds differences */
                r[k] += h*(all - prev); r[k+1] += h*(before - all);
            }
        }
    }
}

static void shape(uint32_t s, Place m, double w)
{
    double k = W / (double)u2(8);
    m.a *= k; m.b *= k; m.c *= k; m.d *= k; m.x *= k; m.y *= k;
    if (m.a*m.d - m.b*m.c < 0) w = -w;
    int contours = u2(s+4);
    uint32_t n = u4(s), p = n + 2*(contours + (contours & 1));
    if (!contours) {
        double x[4] = { m.x, m.x+m.a, m.x+m.a+m.c, m.x+m.c }, y[4] = { m.y, m.y+m.b, m.y+m.b+m.d, m.y+m.d };
        for (int i = 0; i < 4; i++) edge(x[i], y[i], x[(i+1)&3], y[(i+1)&3], -w);
        return;
    }
    for (int c = 0; c < contours; c++) {
        int count = u2(n + 2*c);
        double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        for (int i = 0; i <= count; i++) {
            uint32_t q = p + 4*(i % count);
            double u = (int16_t)u2(q)/16384.0, v = (int16_t)u2(q+2)/16384.0;
            x1 = m.x + m.a*u + m.c*v; y1 = m.y + m.b*u + m.d*v;
            if (i) edge(x0, y0, x1, y1, -w);
            x0 = x1; y0 = y1;
        }
        p += 4*count;
    }
}

static double far(double a, double b, double c, double d) { double x = fabs(a-c), y = fabs(b-d); return x > y ? x : y; }

/* The shape on its way from o to c, weight w: enough copies that none is over a pixel from the next */
static void sweep(uint32_t s, Place o, Place c, double w)
{
    double way = far(o.x, o.y, c.x, c.y), t;
    if ((t = far(o.x+o.a, o.y+o.b, c.x+c.a, c.y+c.b)) > way) way = t;
    if ((t = far(o.x+o.c, o.y+o.d, c.x+c.c, c.y+c.d)) > way) way = t;
    if ((t = far(o.x+o.a+o.c, o.y+o.b+o.d, c.x+c.a+c.c, c.y+c.b+c.d)) > way) way = t;
    int n = 1 + (int)(way * W / u2(8));
    if (n > 256) n = 256;
    for (int i = 0; i < n; i++) shape(s, between(o, c, (i+0.5)/n), w/n);
}

static float clamp(float x, float last) { return x < 0 ? 0 : x > last ? last : x; }

/* An upright picture: 8 bits a pixel with its own 256 colours; between pixels it is mixed */
static void bitmap(uint32_t s, Place m, double fade)
{
    int w = u2(s+4), h = u2(s+6);
    uint32_t pal = u4(s), data = pal + 1024;
    double k = W / (double)u2(8);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        double u = ((x+0.5)/k - m.x) / m.a, v = ((y+0.5)/k - m.y) / m.d;
        if (u < 0 || u >= 1 || v < 0 || v >= 1) continue;
        float a = clamp(u*w - 0.5, w-1), b = clamp(v*h - 0.5, h-1);
        int i = a, j = b, i1 = i+1 < w ? i+1 : i, j1 = j+1 < h ? j+1 : j;
        a -= i; b -= j;
        for (int c = 0; c < 3; c++) {
#define TEXEL(i, j) d[pal + 4*d[data + (j)*w + (i)] + 1 + c]
            float t = (TEXEL(i,j)*(1-a) + TEXEL(i1,j)*a) * (1-b) + (TEXEL(i,j1)*(1-a) + TEXEL(i1,j1)*a) * b;
            float *q = pic + 3*(y*W + x) + c;
            *q += (t - *q) * fade;
        }
    }
}

/* Puts the edges of a use in acc, and its places; gives its opacity */
static double cover(uint32_t u, int picture, Place *way)
{
    int flags = u2(u+2); uint32_t s = u4(20) + 8*u2(u);
    double bend, fade = track(u4(u+12), flags, picture, way, &bend);
    if (flags & BITMAP) return fade;
    top = H; bottom = 0;
    if (!(flags & BLUR)) shape(s, way[0], 1);
    else if (!(flags & BENT)) sweep(s, way[0], way[1], 1);
    else { sweep(s, way[0], way[1], bend); sweep(s, way[1], way[2], 1 - bend); }
    return fade;
}

static void draw(uint32_t u, int picture)
{
    int flags = u2(u+2); uint32_t colour = u4(u+4);
    Place way[3];
    double fade = cover(u, picture, way);
    if (flags & BITMAP) { bitmap(u4(20) + 8*u2(u), way[0], fade); return; }
    float rgb[3] = { colour >> 16 & 255, colour >> 8 & 255, colour & 255 };
    for (int y = top; y < bottom; y++) {
        float *r = acc + y*(W+2), *q = pic + 3*y*W; double a = 0;
        for (int x = 0; x < W; x++, q += 3) {
            a += r[x]; r[x] = 0;
            if (a < 1e-4) continue;
            float k = (a > 1 ? 1 : a) * fade;
            for (int i = 0; i < 3; i++) q[i] = flags & ADDS ? fminf(q[i] + k*rgb[i], 255) : q[i] + k*(rgb[i]-q[i]);
        }
        r[W] = r[W+1] = 0;
    }
}

static int load(const char *name, int width)
{
    FILE *f = fopen(name, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END); long size = ftell(f); rewind(f);
    d = malloc(size);
    if (fread(d, 1, size, f) != (size_t)size || size < 48 || memcmp(d, "ESGS", 4) || u4(44) != size) return 0;
    fclose(f);
    W = width; H = W * u2(10) / u2(8);
    acc = calloc((W+2)*H, sizeof *acc); pic = malloc(3*W*H*sizeof *pic);
    return 1;
}

static int on(uint32_t u, int picture) { return (unsigned)(picture - (int)u2(u+8)) < u2(u+10); }

static void picture(int p)
{
    memset(pic, 0, 3*W*H*sizeof *pic);
    for (uint32_t i = 0, u = u4(28); i < u4(24); i++, u += 20) if (on(u, p)) draw(u, p);
}

#ifndef COUNT
int main(int n, char **v)
{
    if (n < 5 || !load(v[1], atoi(v[4]))) return fprintf(stderr, "film squares.dat first count width\n"), 1;
    uint8_t *out = malloc(3*W*H);
    for (int p = atoi(v[2]), end = p + atoi(v[3]); p < end; p++) {
        picture(p);
        for (int i = 0; i < 3*W*H; i++) out[i] = pic[i] + 0.5f;
        fwrite(out, 3*W*H, 1, stdout);
    }
    return 0;
}
#endif
