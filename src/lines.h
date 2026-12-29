/* A picture of shapes as lines of grey, for whoever draws it: the 3D engine or the CPU */
#pragma once
#include "shapes.h"

/* A line of the picture is points from left to right, and between two of them the grey changes evenly. x: pixels * 256, a pixel is met in its middle; v: grey, 255 * 256 is white */
typedef struct { int x, v; } Point;
enum { PIXEL = 256, FULL = 255 * 256, LEFTMOST = -(1 << 29), RIGHTMOST = 1 << 29, MOSTPOINTS = 4096 };

/* the grey between p[0] and p[1] */
INLINE int grey_at(const Point *p, int x) { return p->v == p[1].v ? p->v : p->v + (int)((float)(p[1].v - p->v) * (float)(x - p->x) / (float)(p[1].x - p->x)); }

/* Works out all lines of these shapes, one over the other, on black. band() gets each line and for how many rows it is the same. The first point is LEFTMOST and the last RIGHTMOST */
void lines_draw(const Shown *const *s, int n, void (*band)(const Point *p, int y, int rows));
