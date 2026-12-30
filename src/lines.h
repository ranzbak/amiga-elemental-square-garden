/* A picture of shapes as lines of grey, for whoever draws it: the 3D engine or the CPU */
#pragma once
#include "shapes.h"

/* A line of the picture is points from left to right, and between two of them the grey changes evenly. x: pixels * 256, a pixel is met in its middle; v: grey */
typedef struct { int x, v; } Point;
enum { PIXEL = 256, FULL = 255 * 256, RIGHTMOST = 1 << 29, MOSTPOINTS = 2048, LCOLUMN = W == 640 ? 6 : 5, COLUMN = 1 << LCOLUMN };

/* Where something is that runs from a to b while x goes on by way: at x = at. The CPU's divide takes 17 clocks, less than floats there and back; and the most are a pixel wide */
INLINE int steep(int by, int way) { return way == PIXEL ? by * ((1 << 14) / PIXEL) : by * (1 << 14) / way; }
INLINE int between(int a, int b, int way, int at) { return a == b ? a : a + (steep(b - a, way) * at >> 14); }
INLINE int grey_at(const Point *p, int x) { return between(p->v, p[1].v, p[1].x - p->x, x - p->x); }

/* Works out all lines of these shapes, one over the other, on black. black and white: the greys that whoever draws has for them, up to FULL. Each line is cut into columns, COLUMN pixels wide, and to() gets those that are not as in the row before: the pixels from x on are like
   this from row y on. The points go from x to x + COLUMN, and there is one more at RIGHTMOST */
typedef void To(const Point *p, int x, int y);
void lines_draw(const Shown *const *s, int n, int black, int white, To *to);
