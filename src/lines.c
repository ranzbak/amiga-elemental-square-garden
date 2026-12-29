/* Shapes as lines of grey: where they cover a pixel in part, for they end there or move, the grey runs evenly from one point of a line to the next */
#include "lines.h"

enum { ONE = 65536, MOSTEDGES = 24576, MOSTRAMPS = 2048 };
#define COPY_WAY 5.f                    /* pixels that a turned shape moves from one of its copies to the next */
#define MOSTCOPIES 16

/* A shape along a line: each ramp adds h from x0 to x1, and the sum is how much it covers there, of ONE */
typedef struct { int x0, x1, h; } Ramp;
typedef struct { int x; int c; } Cover;
/* an edge of a turned shape or an outline: rows y0 to y1, x at y0 and what a row adds; its share of the cover, and how far it is swept along a row */
typedef struct { float y0, y1, x, step, h, wide; int owner, next; } Edge;
/* a shape's rows, end is not one of them; from still to moves they are all the same, and in cover */
typedef struct { int still, moves, end, next, edges, points; Cover cover[8]; } Track;

static Track track[MOSTSHOWN];
static Edge edge[MOSTEDGES];
static int nedges, first_shape[H], first_edge[H];
static u8 mark[H + 1];
static Point line[MOSTPOINTS], made[MOSTPOINTS];
static Ramp ramp[MOSTRAMPS];
static int nramps, nline;
static Cover cover[2 * MOSTRAMPS + 4];

INLINE int down(float x) { const int i = (int)x; return i - (i > x); }
INLINE int up(float x) { return -down(-x); }
INLINE float least(float a, float b) { return a < b ? a : b; }
INLINE float most(float a, float b) { return a > b ? a : b; }
INLINE float mix(float a, float b, float f) { return a + (b - a) * f; }
/* what is whole but for rounding is whole: nothing below it is looked at then */
INLINE int whole(int c) { return c < 0 ? 0 : c > ONE - 256 ? ONE : c; }
INLINE int row(int y) { return y < 0 ? 0 : y > H ? H : y; }

/* ------------------------------------------------------------------ what covers a row */
static void add_ramp(float a, float b, int h)
{
	Ramp *const r = ramp + nramps;
	const int m = (int)((a + b) * (PIXEL / 2)); int half = (int)(__builtin_fabsf(b - a) * (PIXEL / 2));
	if (half < PIXEL / 2) half = PIXEL / 2;
	if (nramps == MOSTRAMPS || !h) return;
	r->x0 = m - half; r->x1 = m + half; r->h = h; nramps++;
}
/* An upright square on its way from p to q: this row is in it from one moment to another, and meanwhile its sides move on */
static void sweep(const Place *p, const Place *q, int y, float h)
{
	const float t0 = p->y, t1 = q->y, b0 = t0 + p->d, b1 = t1 + q->d, dt = t1 - t0, db = b1 - b0;
	const int still_top = __builtin_fabsf(dt) < 1, still_bottom = __builtin_fabsf(db) < 1;
	float from = 0, to = 1;
	if (still_top && still_bottom) h *= least(y + 1, (b0 + b1) * .5f) - most(y, (t0 + t1) * .5f);
	else {
		const float middle = y + .5f;
		if (still_top) h *= least(1, y + 1 - (t0 + t1) * .5f);
		else { const float t = (middle - t0) / dt; if (dt > 0) to = least(to, t); else from = most(from, t); }
		if (still_bottom) h *= least(1, (b0 + b1) * .5f - y);
		else { const float t = (middle - b0) / db; if (db > 0) from = most(from, t); else to = least(to, t); }
		h *= to - from;
		if (to <= from) return;
	}
	if (h < 1) return;
	add_ramp(mix(p->x, q->x, from), mix(p->x, q->x, to), (int)h);
	add_ramp(mix(p->x + p->a, q->x + q->a, from), mix(p->x + p->a, q->x + q->a, to), -(int)h);
}
/* the edges of a turned shape or an outline that this row meets */
static void cross(Track *t, int y)
{
	int *at = &t->edges, i, left = 0, sum = 0;
	while ((i = *at) >= 0) {
		const Edge *const e = edge + i;
		const float ya = most(y, e->y0), yb = least(y + 1, e->y1);
		float a, b, half;
		int h;
		if (yb <= ya) { *at = e->next; continue; }
		at = &edge[i].next;
		h = (int)((yb - ya) * e->h);
		a = e->x + (ya - e->y0) * e->step; b = e->x + (yb - e->y0) * e->step;
		half = __builtin_fabsf(b - a);
		if (e->wide > half) { const float m = (a + b) * .5f; half = e->wide * .5f; a = m - half; b = m + half; }
		if (most(a, b) < -1) left += h; else if (least(a, b) < W + 1) { add_ramp(a, b, h); sum += h; }
	}
	if (left) add_ramp(-2, -1, left);
	if (sum + left) add_ramp(W + 2, W + 3, -(sum + left));
}
/* the ramps, summed up from left to right */
static int sum_up(Cover *to)
{
	static struct { int x; float slope; } turn[2 * MOSTRAMPS];
	Cover *const was = to;
	int i, j, c = 0;
	if (nramps == 2) {              /* a side and the other */
		const Ramp *const a = ramp + (ramp[0].h < 0), *const b = ramp + (ramp[0].h >= 0);
		if (a->x1 <= b->x0 && a->h > 0 && b->h == -a->h) {
			to[0].x = a->x0; to[1].x = a->x1; to[2].x = b->x0; to[3].x = b->x1; to[0].c = to[3].c = 0; to[1].c = to[2].c = whole(a->h);
			return 4;
		}
	}
	for (i = 1; i < nramps; i++) { const Ramp r = ramp[i]; for (j = i; j && ramp[j - 1].x0 > r.x0; j--) ramp[j] = ramp[j - 1]; ramp[j] = r; }
	for (i = 0; i < nramps; ) {
		int end = ramp[i].x1, n = 0, k, sum;
		for (j = i + 1; j < nramps && ramp[j].x0 < end; j++) if (ramp[j].x1 > end) end = ramp[j].x1;
		to->x = ramp[i].x0; to->c = whole(c); to++;
		sum = c;
		if (j > i + 1) {        /* some run at once: how steep it is changes at both ends of each */
			float at = c, slope = 0; int x = ramp[i].x0;
			for (; i < j; i++) {
				const float s = (float)ramp[i].h / (ramp[i].x1 - ramp[i].x0);
				int m;
				sum += ramp[i].h;
				for (m = 0; m < 2; m++) {
					const int here = m ? ramp[i].x1 : ramp[i].x0;
					for (k = n++; k && turn[k - 1].x > here; k--) turn[k] = turn[k - 1];
					turn[k].x = here; turn[k].slope = m ? -s : s;
				}
			}
			for (k = 0; k < n; k++) {
				at += slope * (turn[k].x - x); slope += turn[k].slope;
				if (turn[k].x > x && turn[k].x < end) { to->x = turn[k].x; to->c = whole((int)at); to++; }
				x = turn[k].x;
			}
		} else { sum += ramp[i].h; i++; }
		c = sum;
		to->x = end; to->c = i == nramps ? 0 : whole(c); to++;
	}
	return to - was;
}

/* ------------------------------------------------------------------ over what is there */
INLINE int between(int a, int b, const Point *p, int x) { return a == b ? a : a + (int)((float)(b - a) * (float)(x - p->x) / (float)(p[1].x - p->x)); }
static void lay(const Cover *s, int m, int grey, int adds)
{
	Point *o = made;
	int i = 0, j, k, n, high = nline - 1;
	while (high - i > 1) { const int middle = (i + high) >> 1; if (line[middle].x <= s->x) i = middle; else high = middle; }
	j = i;
#define PUT(X, V, UNDER, C) do { \
	const u32 c_ = C, v_ = V, w_ = UNDER; const int x_ = X; \
	u32 g_ = adds ? v_ + (grey * c_ >> 16) : (v_ * (ONE - c_) >> 16) + (grey * c_ >> 16), u_ = adds ? w_ : w_ * (ONE - c_) >> 16; \
	if (g_ > FULL) g_ = FULL; \
	if (o - made > 1 && o[-1].v == g_ && o[-2].v == g_ && o[-1].under == u_ && o[-2].under == u_) o[-1].x = x_; \
	else { o->x = x_; o->v = g_; o->under = u_; o++; } } while (0)
	for (k = 0; k < m; k++) {
		const int x = s[k].x, c = s[k].c;
		while (line[j + 1].x <= x) j++;
		PUT(x, between(line[j].v, line[j + 1].v, line + j, x), between(line[j].under, line[j + 1].under, line + j, x), c);
		if (k == m - 1) break;
		if (c == ONE && s[k + 1].c == ONE && !adds) continue;
		for (; line[j + 1].x < s[k + 1].x; j++) PUT(line[j + 1].x, line[j + 1].v, line[j + 1].under, c == s[k + 1].c ? c : c + (int)((float)(s[k + 1].c - c) * (float)(line[j + 1].x - x) / (float)(s[k + 1].x - x)));
	}
	/* made takes the place of the points i + 1 to j */
	n = o - made; k = n - (j - i);
	if (nline + k > MOSTPOINTS) return;
	if (k > 0) { Point *p = line + nline; const Point *const q = line + j + 1; while (p-- != q) p[k] = p[0]; }
	else if (k < 0) { Point *p = line + j + 1; const Point *const q = line + nline; for (; p != q; p++) p[k] = p[0]; }
	nline += k;
	for (j = 0; j < n; j++) line[i + 1 + j] = made[j];
}

/* ------------------------------------------------------------------ a picture */
static void add_edges(const Shown *s, int owner, const Place *p, const Place *q, float share)
{
	const float mx = q->x - p->x, my = q->y - p->y, ma = q->a - p->a, mb = q->b - p->b, mc = q->c - p->c, md = q->d - p->d;
	const float way = most(most(most(__builtin_fabsf(mx), __builtin_fabsf(my)), most(__builtin_fabsf(mx + ma), __builtin_fabsf(my + mb))),
		most(most(__builtin_fabsf(mx + mc), __builtin_fabsf(my + md)), most(__builtin_fabsf(mx + ma + mc), __builtin_fabsf(my + mb + md))));
	static const s16 square[8] = { 0, 0, 16384, 0, 16384, 16384, 0, 16384 };
	const int contours = u2(s->shape + 4), copies = way < COPY_WAY ? 1 : way > COPY_WAY * MOSTCOPIES ? MOSTCOPIES : up(way / COPY_WAY);
	const u8 *const counts = film + u4(s->shape);
	int k, c, i;
	for (k = 0; k < copies; k++) {
		const float f = (k + .5f) / copies, x = p->x + mx * f, y = p->y + my * f, A = p->a + ma * f, B = p->b + mb * f, C = p->c + mc * f, D = p->d + md * f, by = 1.f / copies;
		const float h = (A * D - B * C < 0 ? -share : share) * by;
		const u8 *points = counts + 2 * (contours + (contours & 1));
		for (c = 0; c < (contours ? contours : 1); c++) {
			const int n = contours ? (int)u2(counts + 2 * c) : 4;
			float x0 = 0, y0 = 0, mx0 = 0, my0 = 0;
			for (i = -1; i < n; i++) {
				const int at = i < 0 ? n - 1 : i;
				const float u = (contours ? (s16)u2(points + 4 * at) : square[2 * at]) * (1 / 16384.f), v = (contours ? (s16)u2(points + 4 * at + 2) : square[2 * at + 1]) * (1 / 16384.f);
				const float x1 = x + A * u + C * v, y1 = y + B * u + D * v, mx1 = mx + ma * u + mc * v, my1 = my + mb * u + md * v;
				if (i >= 0 && __builtin_fabsf(y1 - y0) > .001f && nedges < MOSTEDGES) {
					const int falls = y1 > y0;
					Edge *const e = edge + nedges;
					e->y0 = falls ? y0 : y1; e->y1 = falls ? y1 : y0; e->x = falls ? x0 : x1; e->step = (x1 - x0) / (y1 - y0); e->h = falls ? -h : h; e->owner = owner;
					if (e->y1 > 0 && e->y0 < H) {
						const int first = row(down(e->y0));
						e->wide = way < 1 ? 0 : __builtin_fabsf((mx0 + mx1) * .5f - e->step * (my0 + my1) * .5f) * by;
						e->next = first_edge[first]; first_edge[first] = nedges++;
					}
				}
				x0 = x1; y0 = y1; mx0 = mx1; my0 = my1;
			}
			points += 4 * n;
		}
	}
}

void lines_draw(const Shown *s, int n, int below, void (*band)(const Point *p, int n, int y, int rows))
{
	static u16 active[MOSTSHOWN];
	int i, j, y, nactive = 0;
	for (i = 0; i < H; i++) { first_shape[i] = first_edge[i] = -1; mark[i] = 0; }
	mark[0] = mark[H] = 1; nedges = 0;
	for (i = 0; i < n; i++) {
		const Shown *const a = s + i; Track *const t = track + i;
		const int first = row(down(a->y0));
		t->end = row(up(a->y1)); t->edges = -1; t->points = 0;
		if (a->upright) {
			float top = a->at[0].y, bottom = top + a->at[0].d;
			for (j = 1; j < a->places; j++) { top = most(top, a->at[j].y); bottom = least(bottom, a->at[j].y + a->at[j].d); }
			t->still = row(up(top)); t->moves = row(down(bottom));
			if (t->still >= t->moves) t->still = t->moves = t->end;
		} else {
			t->still = t->moves = t->end;
			if (a->places == 1) add_edges(a, i, a->at, a->at, a->fade * ONE);
			else { add_edges(a, i, a->at, a->at + 1, a->fade * ONE * a->bend); if (a->places == 3) add_edges(a, i, a->at + 1, a->at + 2, a->fade * ONE * (1 - a->bend)); }
		}
		t->next = first_shape[first]; first_shape[first] = i;
		for (y = first; y < t->still; y++) mark[y] = 1;
		for (y = t->moves; y < t->end; y++) mark[y] = 1;
		mark[t->still] = mark[t->end] = 1;
	}
	for (y = 0; y < H; y = i) {
		for (i = first_edge[y]; i >= 0; i = j) { Track *const t = track + edge[i].owner; j = edge[i].next; edge[i].next = t->edges; t->edges = i; }
		for (i = first_shape[y]; i >= 0; i = track[i].next) { for (j = nactive++; j && active[j - 1] > i; j--) active[j] = active[j - 1]; active[j] = i; }
		nline = 2; line[0].x = LEFTMOST; line[1].x = RIGHTMOST; line[0].v = line[1].v = 0; line[0].under = line[1].under = below ? FULL : 0;
		for (i = j = 0; i < nactive; i++) {
			const int k = active[i]; const Shown *const a = s + k; Track *const t = track + k;
			const int still = y >= t->still && y < t->moves;
			const Cover *c = cover; int m;
			if (y >= t->end) continue;
			active[j++] = k;
			if (still && t->points) { c = t->cover; m = t->points; }
			else {
				nramps = 0;
				if (a->upright) {
					const float h = a->fade * ONE;
					if (a->places == 1) sweep(a->at, a->at, y, h);
					else { sweep(a->at, a->at + 1, y, a->places == 3 ? h * a->bend : h); if (a->places == 3) sweep(a->at + 1, a->at + 2, y, h * (1 - a->bend)); }
				} else cross(t, y);
				if (!nramps) continue;
				if (still) { m = t->points = sum_up(t->cover); c = t->cover; } else m = sum_up(cover);
			}
			lay(c, m, (a->colour >> 8 & 255) << 8, a->flags & ADDS);
		}
		nactive = j;
		for (i = y + 1; !mark[i]; i++) ;
		band(line, nline, y, i - y);
	}
}
