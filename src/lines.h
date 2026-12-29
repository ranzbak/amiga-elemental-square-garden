/* A picture of shapes as lines of grey, for whoever draws it: the 3D engine or the CPU */
#pragma once
#include "shapes.h"

/* A line of the picture is points from left to right, and between two of them the grey changes evenly. x: pixels * 256, a pixel is met in its middle.
   v: grey, 255 * 256 is white. under: how much of what lies below these shapes shows, 255 * 256 is all */
typedef struct { int x; u16 v, under; } Point;
enum { PIXEL = 256, FULL = 255 * 256, LEFTMOST = -(1 << 29), RIGHTMOST = 1 << 29, MOSTPOINTS = 4096 };

/* Works out all lines of these shapes, one over the other. band() gets each line and for how many rows it is the same. The first point is LEFTMOST and the last RIGHTMOST.
   below: 1: something is drawn already; 0: black. blur: 0 leaves the shapes where they are when the shutter opens */
void lines_draw(const Shown *s, int n, int below, void (*band)(const Point *p, int n, int y, int rows));
