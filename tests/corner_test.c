/* A turned square on its way has nothing outside the box around all of its places, but for a pixel of soft edge; and it has its middle. Nearly flat ones above all: there a side is as long as the square in
   one row. Black on white, turned a bit both ways, seen from each side, moving and turning in all directions; half of them as an outline */
#include "../src/lines.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

int counts[COUNTS], shown_bent;                 /* of src/shapes.c, which is not needed */
/* a film with the square, and its outline as shape 1: where the shapes are, then they, then that one's points */
static const u8 data[] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 24, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 40, 0, 1, 0, 4, 0, 4, 0, 0, 0, 0, 0, 0, 64, 0, 0, 0, 64, 0, 64, 0, 0, 0, 64, 0 };
const u8 *film = data;
int shape_covers(const Shown *s, const Shown *under) { (void)s; (void)under; return 0; }
int shape_faint(const Shown *s) { (void)s; return 0; }

static float pic[H][W]; static u8 has[H][W / COLUMN];
static void to(const Point *p, int x, int y)
{
	int i;
	for (i = x; i < x + COLUMN; i++) { while (p[1].x <= i * PIXEL + PIXEL / 2) p++; pic[y][i] = grey_at(p, i * PIXEL + PIXEL / 2) / 256.f; }
	has[y][x / COLUMN] = 1;
}
static float at_random(float from, float end) { return from + (end - from) * (rand() / (float)RAND_MAX); }

int main(void)
{
	enum { SOFT = 8 };                      /* of 255 */
	static Place all[2] = { { 0, 0, W, H, 0, 0 } }; static Shown ground, s; const Shown *const list[2] = { &ground, &s };
	int n, x, y, i, bad = 0; float worst = 0;
	ground.at = all; ground.colour = 0xffffff; ground.fade = ground.bend = 1; ground.places = 1; ground.upright = 1; ground.x1 = W; ground.y1 = H; ground.flags = OPAQUE;
	for (n = 0; n < 4000; n++) {
		Place at[2]; const float size = at_random(20, 240), turn = at_random(-.03f, .03f) + (n & 1 ? 1.5708f : 0), more = at_random(-.02f, .02f), dx = at_random(-9, 9), dy = at_random(-9, 9), px = at_random(280, 360), py = at_random(150, 210);
		float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; int off = 0;
		for (i = 0; i < 2; i++) {
			const float t = turn + i * more, c = size * cosf(t) * (n & 2 ? -1 : 1), d = size * sinf(t), e = size * cosf(t) * (n & 4 ? -1 : 1), g = size * sinf(t) * (n & 2 ? 1 : -1) * (n & 4 ? -1 : 1);
			Place *const p = at + i; int k;
			p->a = c; p->b = d; p->c = g; p->d = e; p->x = px + i * dx - (c + g) / 2; p->y = py + i * dy - (d + e) / 2;
			for (k = 0; k < 4; k++) { const float X = p->x + (k & 1 ? c : 0) + (k & 2 ? g : 0), Y = p->y + (k & 1 ? d : 0) + (k & 2 ? e : 0); x0 = least(x0, X); x1 = most(x1, X); y0 = least(y0, Y); y1 = most(y1, Y); }
		}
		s.at = at; s.fade = s.bend = 1; s.places = 2; s.number = n >> 3 & 1; s.flags = OPAQUE | BLUR | TURNS; s.x0 = x0; s.x1 = x1; s.y0 = y0; s.y1 = y1;
		for (y = 0; y < H; y++) for (x = 0; x < W / COLUMN; x++) has[y][x] = 0;
		lines_draw(list, 2, 0, FULL, to);
		for (y = 0; y < H; y++) for (x = 0; x < W; x++) {
			if (!has[y][x / COLUMN]) pic[y][x] = pic[y - 1][x];             /* as in the row before */
			if ((x + 1 < x0 - 1 || x > x1 + 1 || y + 1 < y0 - 1 || y > y1 + 1) && 255 - pic[y][x] > SOFT) { off++; if (255 - pic[y][x] > worst) worst = 255 - pic[y][x]; }
		}
		if (off || pic[(int)(py + dy / 2)][(int)(px + dx / 2)] > SOFT) { if (!bad++) printf("%s %d, %.0f wide, turned %.4f to %.4f, moved %.1f %.1f: %d pixels outside\n", s.number ? "outline" : "square", n, size, turn, turn + more, dx, dy, off); }
	}
	printf("%d of %d squares have something outside, up to %.0f of 255\n", bad, n, worst);
	return bad != 0;
}
