/* Shapes as lines of grey: where they cover a pixel in part, for they end there or move, the grey runs evenly from one point of a line to the next */
#include "lines.h"

enum { ONE = 65536, MOSTEDGES = 8192, MOSTRAMPS = 2048 };
#define COPY_WAY 10.f                   /* pixels that an outline moves from one of its copies to the next */
#define COPY_DOWN (W == 640 ? COPY_WAY : 4.f)           /* and down or up, where a copy has no blur of its own: the 3D engine has textures for most of these */
#define LOOK_WAY (12.f * W / 640)       /* and a turned square from one look at it to the next, */
#define SMALL 8.f                       /* pixels: a turned square whose box with its way is no larger is drawn as that box, as much fainter, if there are more shapes than FEW */
#define THIN .4f                        /* or this much of its shorter side, for else there are stripes; but not if there are more shapes than FEW: the time is worth more for rows then */
enum { MOSTCOPIES = W == 640 ? 3 : 8, MOSTCORNERS = 1024, MOSTROWS = 6, SLIGHT = ONE / 256, MOSTLOOKS = 16, MOSTTURNED = 1024, MOSTCOVERS = 4 * MOSTRAMPS, FINE = 4096 };

#ifdef EXACT                            /* for tests/test_seen.py: every row and every look, whatever it costs */
enum { WORK = 1 << 28, FEW = 1 << 28 };
#else
enum { WORK = 1700, FEW = MANY };
#endif

/* A shape along a line: each ramp adds h from x0 to x1, and the sum is how much it covers there, of ONE */
typedef struct { int x0, x1, h; } Ramp;
typedef struct { int x; int c; } Cover;
/* An edge of an outline: rows y0 to y1, in FINE steps; its share of the cover, and half of how far it is swept along a row. now, by: as a Side's. Small, for there are thousands */
typedef struct { s16 next, owner, still, moves; int now, by, h, wide, y0, y1; } Edge;
/* A turned square at a moment: its corners round from the topmost one, bottom is the lowest one. Its sides go down from corner to corner, one this way round and one the other. at: the corner before the
   row; now: where the side is at the row's top, and then by more a row for so many rows. whole: its share of the time from the look before, of ONE; still to moves: it is as high as the row is */
typedef struct { float x[4], y[4]; int now[2], by[2], whole; s16 rows[2], still, moves; signed char bottom, at[2]; } Look;
typedef struct { int x, y, mx, my; } Corner;             /* in FINE steps; and its way to the next copy */
/* How a shape covers a row, from row to row. x: where that begins, is even (of c, -1: it is not), is not any more, and ends; cover: its points, if it is not only that; due: the row where it has to be worked out again.
   From still to moves it stays the same, else for so many rows at a time as each says; end is not one of them. Kept to 64 bytes, for all that is looked at has to stay in the cache */
enum { PLAIN, SWEPT, TURNED, OUTLINE };
typedef struct {
	int x[4], c; const Cover *cover;
	union { struct { const Shown *shape; Cover *own; s16 looks, first; }; struct { int top, bottom, full; }; };     /* a plain one: in 1/256 of a row, and its cover, of ONE, in a whole row */
	s16 points, due, still, moves, end, next, each; u16 grey; u8 adds, kind;
} Track;

static Track track[MOSTSHOWN];
static Edge edge[MOSTEDGES];
static struct { int lo, hi; } ends[MOSTEDGES];          /* no further than that when made wider: a nearly flat edge would go on past its corners */
static Look look[MOSTTURNED];
static int nlooks, nedges; static s16 first_shape[2][H + 1], first_edge[H + 1];            /* the shapes that begin in a row, from the last one down: those for which each is known at once, and the others */
static u8 mark[H + 1];
static Point parts[2][MOSTPOINTS + 64];                /* 64: their beginnings do not take each other's places in the cache */
static Ramp ramp[MOSTRAMPS];
static int nramps;
static Cover covers[MOSTCOVERS]; static int ncovers;
static int straight;                                     /* so many shapes take a bent way that they are drawn on a straight one, which is half the work */
static int back;                                         /* the grey of black */
static u32 dirty;                                       /* the columns that are not as in the row before */

INLINE float mix(float a, float b, float f) { return a + (b - a) * f; }
/* what is whole but for rounding is whole: nothing below it is looked at then */
INLINE int whole(int c) { return c < 0 ? 0 : c > ONE - 256 ? ONE : c; }
INLINE int lowest(int a, int b) { return a < b ? a : b; }
INLINE int highest(int a, int b) { return a > b ? a : b; }
INLINE int within(int y) { return y < 0 ? 0 : y > H ? H : y; }

/* ------------------------------------------------------------------ what covers a row */
/* FINE steps a pixel; no further out than where it does not matter any more */
INLINE int fine(float x) { return (int)(least(most(x, -100000), 100000) * FINE); }
/* its middle and how far it goes to both sides, in FINE steps. An edge is a pixel wide at least */
INLINE void add_ramp(int middle, int half, int h)
{
	Ramp *const r = ramp + nramps;
	if (half < FINE / 2) half = FINE / 2;
	if (nramps == MOSTRAMPS || !h) return;
	COUNT(C_RAMPS, 1);
	r->x0 = (middle - half) / (FINE / PIXEL); r->x1 = (middle + half) / (FINE / PIXEL); r->h = h; nramps++;
}
static void ramp_from(float a, float b, int h) { const int i = fine(a), j = fine(b); add_ramp(i + j >> 1, (j > i ? j - i : i - j) >> 1, h); }
/* An upright square on its way from p to q: these rows are in it from one moment to another, and meanwhile its sides move on */
static void sweep(const Place *p, const Place *q, int y, int rows, float h)
{
	const float t0 = p->y, t1 = q->y, b0 = t0 + p->d, b1 = t1 + q->d, dt = t1 - t0, db = b1 - b0, end = y + rows, middle = (y + end) * .5f, top = (t0 + t1) * .5f, bottom = (b0 + b1) * .5f;
	const int still_top = __builtin_fabsf(dt) < 1, still_bottom = __builtin_fabsf(db) < 1;
	float from = 0, to = 1;
	if (still_top) { if (top > y) h *= (end - top) / rows; }
	else { const float t = (middle - t0) / dt; if (dt > 0) to = least(to, t); else from = most(from, t); }
	if (still_bottom) { if (bottom < end) h *= (bottom - most(y, still_top ? top : 0)) / (end - most(y, still_top ? top : 0)); }
	else { const float t = (middle - b0) / db; if (db > 0) from = most(from, t); else to = least(to, t); }
	h *= to - from;
	if (to <= from || h < 1) return;
	ramp_from(mix(p->x, q->x, from), mix(p->x, q->x, to), (int)h);
	ramp_from(mix(p->x + p->a, q->x + q->a, from), mix(p->x + p->a, q->x + q->a, to), -(int)h);
}
/* the edges of an outline that this row meets */
static void cross(Track *t, int y)
{
	int i, left = 0, sum = 0; s16 *before = 0, *at = &t->first;
	while ((i = *at) >= 0) {
		Edge *const e = edge + i;
		int a = e->now, b, h = e->h, half;
		if (y >= e->still && y < e->moves) b = a + e->by;
		else {
			const int from = y * FINE > e->y0 ? y * FINE : e->y0, to = (y + 1) * FINE < e->y1 ? (y + 1) * FINE : e->y1;
			if (to <= from) { *at = e->next; continue; }
			h = h * (to - from) / FINE; b = a + (int)((float)e->by * (float)(to - from) * (1.f / FINE));
		}
		e->now = b;
		if (before && b < edge[*before].now) { edge[*before].next = e->next; e->next = *before; *before = i; at = &edge[e->next].next; before = &e->next; }        /* they stay in order */
		else { before = at; at = &e->next; }
		half = (b > a ? b - a : a - b) >> 1;
		a = a + b >> 1;
		if (half < e->wide) { const int from = highest(a - e->wide, ends[i].lo), end = lowest(a + e->wide, ends[i].hi); a = from + end >> 1; half = end - from >> 1; }
		if (a + half < -FINE) left += h; else if (a - half < (W + 1) * FINE) { add_ramp(a, half, h); sum += h; }
	}
	if (left > -SLIGHT && left < SLIGHT) left = 0;          /* it is only rounding, and the line would be another one from end to end */
	sum += left;
	if (left) add_ramp(-3 * FINE / 2, FINE / 2, left);
	if (sum <= -SLIGHT || sum >= SLIGHT) add_ramp(W * FINE + 5 * FINE / 2, FINE / 2, -sum);
}
/* where a side is at the top of row y, that is not one after the row before */
static __attribute__((noinline)) int side_at(Look *l, int k, int y)
{
	const int last = k ? 4 - l->bottom : l->bottom; int i = l->at[k];
#define CORNER(i) (k ? 4 - (i) & 3 : (i))
	l->by[k] = 0;
	if (y <= l->y[0]) { l->rows[k] = down(least(l->y[0], H + 1)) - y; return l->now[k] = fine(l->x[0]); }
	while (y > l->y[CORNER(i + 1)]) if (++i == last) { l->at[k] = i - 1; l->rows[k] = 2 * H; return l->now[k] = fine(l->x[l->bottom]); }
	l->at[k] = i;
	{
		const int from = CORNER(i), to = CORNER(i + 1); const float high = l->y[to] - l->y[from], step = high > .001f ? (l->x[to] - l->x[from]) / high : 0;
		l->by[k] = fine(step); l->rows[k] = down(least(l->y[to], H + 1)) - y;
		return l->now[k] = fine(l->x[from] + (y - l->y[from]) * step);
	}
}
/* A turned square: where its sides are in this row at each look, and from one look to the next they move on evenly. If a side goes one way, and the other side is not met, these places are the
   points of the cover; gives how many, or 0: they are ramps then */
static int turned(Look *l, int n, int y, int rows, Cover *to)
{
	static int at[2][2 * MOSTLOOKS + 1], sums[2 * MOSTLOOKS + 1];
	int sum = 0, right = 1, left = 1;
	int was[2] = { 0, 0 }, half_was[2] = { 0, 0 }, i, k; const Look *before = l;
	for (i = 0; i < n; i++, before = l++) {
		int weight = l->whole;
		if (y < l->still || y + rows > l->moves || y < before->still || y + rows > before->moves) {
			float high = most(0, least(y + rows, l->y[(int)l->bottom]) - most(y, l->y[0]));
			if (i) high = (high + most(0, least(y + rows, before->y[(int)before->bottom]) - most(y, before->y[0]))) * .5f;
			weight = (int)(weight * high) / rows;
		}
		for (k = 0; k < 2; k++) {
			const int a = l->now[k], b = (l->rows[k] -= rows) >= 0 ? (l->now[k] += l->by[k] * rows) : side_at(l, k, y + rows), middle = a + b >> 1, half = (b > a ? b - a : a - b) >> 1;
			if (n == 1) add_ramp(middle, half, k ? -weight : weight);
			else if (i) {
				const int wide = half > half_was[k] ? half : half_was[k], way = middle > was[k] ? middle - was[k] : was[k] - middle;
				/* a nearly flat side is long in this row at one of the looks, and at the other it may be just its corner: so much of the ramp is further out than both, and is a step beside it */
				const int out = lowest(way >> 1, 2 * wide - half - half_was[k] - (way >> 1));
				int centre = middle + was[k] >> 1, reach = way >= 2 * wide ? way >> 1 : wide, h = k ? -weight : weight;
				if (out > FINE) {
					const int side = middle > was[k] == half > half_was[k] ? -1 : 1, step = (int)((float)h * out / (2 * reach));
					add_ramp(centre + side * (reach - out + FINE / 2), 0, step); h -= step;
					centre -= side * (out >> 1); reach -= out >> 1;
				}
				add_ramp(centre, reach, h);
				if (way < 2 * wide || way < FINE) right = left = 0; else if (middle > was[k]) left = 0; else right = 0;
			}
			was[k] = middle; half_was[k] = half; at[k][i] = middle / (FINE / PIXEL);
		}
		if (i) sum += weight;
		sums[i] = sum;
	}
	if (sum && (right ? at[0][n - 1] <= at[1][0] : left && at[0][0] <= at[1][n - 1])) {
		for (k = 0; k < 2; k++) for (i = 0; i < n; i++, to++) {
			const int j = right ? i : n - 1 - i;
			to->x = at[k][j]; to->c = whole(k == left ? sums[j] : sum - sums[j]);
		}
		return 2 * n;
	}
	return 0;
}
/* the ramps, summed up from left to right */
static int sum_up(Cover *to)
{
	static struct { int x, slope; } last[MOSTRAMPS + 1]; static int first[MOSTRAMPS];          /* the slopes that end, from left to right, and that begin */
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
			int at = c << 12, slope = 0, x = ramp[i].x0, begin = i;
			for (k = i; k < j; k++) {
				const int x1 = ramp[k].x1, s = first[k] = (ramp[k].h << 12) / (x1 - ramp[k].x0); int m;
				sum += ramp[k].h;
				for (m = n++; m && last[m - 1].x > x1; m--) last[m] = last[m - 1];
				last[m].x = x1; last[m].slope = s;
			}
			for (k = 0; k < n; ) {
				const int starts = begin < j && ramp[begin].x0 <= last[k].x, here = starts ? ramp[begin].x0 : last[k].x;
				if (here > x) {
					at += slope * (here - x); x = here;
					if (x < end) { to->x = x; to->c = whole(at >> 12); to++; }
				}
				if (starts) slope += first[begin++]; else slope -= last[k++].slope;
			}
			i = j;
		} else { sum += ramp[i].h; i++; }
		c = sum;
		to->x = end; to->c = i == nramps ? 0 : whole(c); to++;
	}
	return to - was;
}

/* ------------------------------------------------------------------ over what is there */
INLINE int cover_at(const Cover *s, int x) { return between(s->c, s[1].c, s[1].x - s->x, x - s->x); }
/* three points in a row of the same grey are two */
#define PUT(X, V) do { const int x_ = X, v_ = V; if (o[-1].v == v_ && o[-2].v == v_) o[-1].x = x_; else { o->x = x_; o->v = v_; o++; } } while (0)
/* a shape from a to b over the part of a line at p, that ends at end: gives the end of the new one at o */
static Point *lay(const Point *p, Point *o, const Cover *s, const Cover *last, int a, int b, int end, int grey, int adds)
{
	int x, c;
#define OVER(V, C) ({ const u32 c__ = C, v__ = V; const int g_ = adds ? v__ + (grey * c__ >> 16) : (v__ * (ONE - c__) >> 16) + (grey * c__ >> 16); g_ > FULL ? FULL : g_; })
	COUNT(C_LAYS, 1);
	while (s[1].x <= a) s++;
	if (s->x <= a) { x = a; c = cover_at(s, a); } else { x = s->x; c = 0; }
	while (p->x < x) *o++ = *p++;
	if (p->x > x) p--;
	for (;; s++) {
		int to, next;
		while (p[1].x <= x) p++;
		PUT(x, OVER(grey_at(p, x), c));
		if (x == b || s + 1 == last) break;
		to = s[1].x; next = s[1].c;
		if (to > b) { to = b; next = cover_at(s, b); }
		if (c != ONE || next != ONE || adds) for (; p[1].x < to; p++) PUT(p[1].x, OVER(p[1].v, c == next ? c : cover_at(s, p[1].x)));
		x = to; c = next;
	}
	for (c = 2; c-- && p[1].x <= end; ) { p++; PUT(p->x, p->v); }           /* after two points the rest is as it was */
	while (p[1].x <= end) *o++ = *++p;
	return o;
}
/* ------------------------------------------------------------------ a picture */
static void add_look(const Place *p, const Place *q, float f, float share)
{
	const float x = mix(p->x, q->x, f), y = mix(p->y, q->y, f), a = mix(p->a, q->a, f), b = mix(p->b, q->b, f), c = mix(p->c, q->c, f), d = mix(p->d, q->d, f);
	const float X[4] = { x, x + a, x + a + c, x + c }, Y[4] = { y, y + b, y + b + d, y + d };
	Look *const l = look + nlooks++; int i, k, top = 0;
	const int right = a * d - b * c > 0 ? 3 : 1;            /* round from corner to corner is down its right side first */
	for (i = 1; i < 4; i++) if (Y[i] < Y[top]) top = i;
	for (i = k = 0; i < 4; i++) { const int j = top + i * right & 3; l->x[i] = X[j]; l->y[i] = Y[j]; if (l->y[i] > l->y[k]) k = i; }
	l->bottom = k; l->whole = (int)(share * ONE); l->still = within(up(l->y[0])); l->moves = within(down(l->y[k]));
	l->at[0] = l->at[1] = 0;
}
/* the furthest that a corner goes */
static float way_of(const Place *p, const Place *q)
{
	const float x = q->x - p->x, y = q->y - p->y, a = q->a - p->a, b = q->b - p->b, c = q->c - p->c, d = q->d - p->d;
	return most(most(most(__builtin_fabsf(x), __builtin_fabsf(y)), most(__builtin_fabsf(x + a), __builtin_fabsf(y + b))),
		most(most(__builtin_fabsf(x + c), __builtin_fabsf(y + d)), most(__builtin_fabsf(x + a + c), __builtin_fabsf(y + b + d))));
}
static void add_looks(const Shown *s, Track *t, int few)
{
	int i, k;
	t->first = nlooks; t->looks = 0;
	if (nlooks + 1 + 2 * MOSTLOOKS > MOSTTURNED) return;
	add_look(s->at, s->at, 0, s->fade);
	for (i = 0; i + 1 < s->places; i++) {
		const Place *const p = s->at + i, *const q = straight ? p + s->places - 1 : p + 1; const float way = way_of(p, q), thin = few ? least(length(p->a, p->b), length(p->c, p->d)) * THIN : LOOK_WAY, step = thin < 2 ? 2 : least(thin, LOOK_WAY); const int most_ = thin < LOOK_WAY ? MOSTLOOKS : MOSTLOOKS / 2, n = way > step * most_ ? most_ : up(way / step + .01f);
		for (k = 1; k <= n; k++) add_look(p, q, (float)k / n, (straight ? 1 : i ? 1 - s->bend : s->bend) * s->fade / n);
		if (straight) break;
	}
	t->looks = nlooks - t->first;
}
static void add_edges(const Shown *s, int owner, const Place *p, const Place *q, float share)
{
	const Place way = { q->x - p->x, q->y - p->y, q->a - p->a, q->d - p->d, q->b - p->b, q->c - p->c };
	/* a way along the rows is exact in one copy. shortcut: the 3D engine gets copies for it all the same; to be left out there when its pictures may change */
	const Place turns = { W == 640 ? q->x : p->x, q->y, q->a, q->d, q->b, q->c };
	const float far = way_of(p, q);
	const int contours = u2(SHAPE(s) + 4), moves = far >= 1, wanted = up(most(way_of(p, &turns) / COPY_WAY, __builtin_fabsf(way.y) / COPY_DOWN));
	const int copies = wanted < 1 ? 1 : lowest(wanted, nedges > MOSTEDGES / 2 ? 3 : MOSTCOPIES);          /* 3: so that there is room for the edges of all */
	const u8 *const counts = film + u4(SHAPE(s)), *points = counts + 2 * (contours + (contours & 1));
	/* in the middle of the first copy's way; k and g make FINE steps of the points in the file */
	const float by = 1.f / copies, f = .5f * by, k = FINE / 16384.f, g = k * by, x = (p->x + way.x * f) * FINE, y = (p->y + way.y * f) * FINE;
	const float a = (p->a + way.a * f) * k, b = (p->b + way.b * f) * k, c = (p->c + way.c * f) * k, d = (p->d + way.d * f) * k;
	const int h = (int)((a * d - b * c < 0 ? -share : share) * by), spread = fine(far * by + 2);
	static Corner corner[MOSTCORNERS + 1];
	const float ways = copies - 1, x_way = way.x * FINE * by * ways, y_way = way.y * FINE * by * ways, a_way = way.a * g * ways, b_way = way.b * g * ways, c_way = way.c * g * ways, d_way = way.d * g * ways;
	int m, i, copy;
	for (m = 0; m < contours; points += 4 * u2(counts + 2 * m), m++) {
		const int n = u2(counts + 2 * m);
		int u0 = 32767, u1 = -32768, v0 = 32767, v1 = -32768; float x0, x1, y0, y1, x2, x3, y2, y3;
		int area = 0; Corner at, *kept = corner, *e;
		if (n > MOSTCORNERS) return;
		/* the box around it, where the first copy and the last one are: beside the picture both of its sides are, too */
		for (i = 0; i < n; i++) {
			const int u = (s16)u2(points + 4 * i), v = (s16)u2(points + 4 * i + 2);
			if (u < u0) u0 = u;
			if (u > u1) u1 = u;
			if (v < v0) v0 = v;
			if (v > v1) v1 = v;
		}
		x0 = x + least(a * u0, a * u1) + least(c * v0, c * v1); x1 = x + most(a * u0, a * u1) + most(c * v0, c * v1);
		y0 = y + least(b * u0, b * u1) + least(d * v0, d * v1); y1 = y + most(b * u0, b * u1) + most(d * v0, d * v1);
		x2 = x_way + least(a_way * u0, a_way * u1) + least(c_way * v0, c_way * v1); x3 = x_way + most(a_way * u0, a_way * u1) + most(c_way * v0, c_way * v1);
		y2 = y_way + least(b_way * u0, b_way * u1) + least(d_way * v0, d_way * v1); y3 = y_way + most(b_way * u0, b_way * u1) + most(d_way * v0, d_way * v1);
		if (x1 + most(x3, 0) < -spread || x0 + least(x2, 0) > W * FINE + spread || y1 + most(y3, 0) <= -spread || y0 + least(y2, 0) >= H * FINE + spread) continue;
		/* points that are not seen at this size are left out: the area that goes with them is that of an arc over the line, and that may be 1/16 pixel high */
		for (i = 0; i <= n; i++) {
			const u8 *const w = points + 4 * (i == n ? 0 : i);
			const float u = (s16)u2(w), v = (s16)u2(w + 2); const int X = (int)(x + a * u + c * v), Y = (int)(y + b * u + d * v);
			if (i) {
				const int x = X - kept->x >> 8, y = Y - kept->y >> 8, z = (at.x - kept->x >> 8) * y - (at.y - kept->y >> 8) * x;
				area += z < 0 ? -z : z;
				if (area * 3 > 4 * ((x < 0 ? -x : x) + (y < 0 ? -y : y))) { *++kept = at; area = 0; }
			}
			at.x = X; at.y = Y;
			if (moves) { at.mx = (int)(way.x * FINE * by + (way.a * u + way.c * v) * g); at.my = (int)(way.y * FINE * by + (way.b * u + way.d * v) * g); } else at.mx = at.my = 0;
			if (!i) *kept = at;
		}
		*++kept = *corner;
		for (copy = 0; copy < copies; copy++) for (e = corner; e != kept; e++) {
			const Corner *a = e, *b = e + 1; int share_ = -h, high, first; Edge *const t = edge + nedges;
			if (a->y > b->y) { a = b; b = e; share_ = h; }
			high = b->y - a->y;
			if (high && b->y > 0 && a->y < H * FINE && (a->x < W * FINE + spread || b->x < W * FINE + spread) && nedges < MOSTEDGES) {
				t->y0 = a->y; t->y1 = b->y; t->h = share_; t->owner = owner; t->still = within(a->y + FINE - 1 >> 12); t->moves = within(b->y >> 12); t->now = a->x;
				t->by = high == FINE ? b->x - a->x : (int)((float)(b->x - a->x) / (float)(high < FINE / 64 ? FINE / 64 : high) * FINE);
				if (a->y < 0) t->now -= (int)((float)a->y * (float)t->by * (1.f / FINE));
				t->wide = 0;
				if (moves) {
					const int w = a->mx + b->mx - (int)((float)t->by * (float)(a->my + b->my) * (1.f / FINE)); t->wide = (w < 0 ? -w : w) >> 2;
					ends[nedges].lo = lowest(a->x - (__builtin_abs(a->mx) >> 1), b->x - (__builtin_abs(b->mx) >> 1));
					ends[nedges].hi = highest(a->x + (__builtin_abs(a->mx) >> 1), b->x + (__builtin_abs(b->mx) >> 1));
				}
				first = within(a->y >> 12); t->next = first_edge[first]; first_edge[first] = nedges++;
			}
			e->x += e->mx; e->y += e->my;           /* to the next copy */
			if (e + 1 == kept) *kept = *corner;
		}
	}
}

/* ------------------------------------------------------------------ from one row to the next */
static void changes(int a, int b)
{
	enum { L = LCOLUMN + 8 };
	if (b > 0 && a < W * PIXEL) dirty |= (b >= W * PIXEL ? -1u << W / COLUMN : -2u << (b - 1 >> L)) ^ (a <= 0 ? -1u : -1u << (a >> L));
}
/* how a shape covers row y; what is not as in the row before, changes */
static void covers_row(Track *t, int y)
{
	const Shown *a; int x[4] = { 0, 0, 0, 0 }, c = -1, m = 0, rows = 1; Cover *now;
	if (y >= t->still && y < t->moves) t->due = t->moves;
	else { t->due = y + t->each; if (y < t->still && t->due > t->still) t->due = t->still; if (t->due > t->end) t->due = t->end; rows = t->due - y; }
	if (t->kind == PLAIN) {
		const int from = y * PIXEL > t->top ? y * PIXEL : t->top, to = (y + 1) * PIXEL < t->bottom ? (y + 1) * PIXEL : t->bottom;
		t->c = whole(t->full / PIXEL * (to - from)); t->points = 4;
		changes(t->x[0], t->x[3]);
		return;
	}
	a = t->shape; now = t->own;
	nramps = 0;
	if (t->kind == SWEPT) {
		const float h = a->fade * ONE; const int bent = a->places == 3 && !straight;
		sweep(a->at, a->at + (bent ? 1 : a->places - 1), y, rows, bent ? h * a->bend : h); if (bent) sweep(a->at + 1, a->at + 2, y, rows, h * (1 - a->bend));
	} else if (t->kind == TURNED) m = turned(look + t->first, t->looks, y, rows, now);
	else { cross(t, y); now = covers + ncovers; if (ncovers + 4 * nramps > MOSTCOVERS) nramps = 0; }
	if (nramps && !m) { m = sum_up(now); if (t->kind == OUTLINE) ncovers += m; }
	if (m) {
		x[0] = now[0].x; x[3] = now[m - 1].x;
		if (m == 4 && now[1].c == now[2].c) { c = now[1].c; x[1] = now[1].x; x[2] = now[2].x; now = 0; }
		else {
			int i, longest = 0;
			for (i = 1; i < m; i++) if (now[i].c == now[i - 1].c && now[i].x - now[i - 1].x > longest) { x[1] = now[i - 1].x; x[2] = now[i].x; longest = x[2] - x[1]; c = now[i].c; }
		}
	}
	if (m && t->points && c >= 0 && c == t->c) {
		if (now || t->cover || x[0] != t->x[0] || x[1] != t->x[1]) changes(x[0] < t->x[0] ? x[0] : t->x[0], x[1] > t->x[1] ? x[1] : t->x[1]);
		if (now || t->cover || x[2] != t->x[2] || x[3] != t->x[3]) changes(x[2] < t->x[2] ? x[2] : t->x[2], x[3] > t->x[3] ? x[3] : t->x[3]);
	} else {
		if (t->points) changes(t->x[0], t->x[3]);
		if (m) changes(x[0], x[3]);
	}
	t->cover = now; t->points = m; t->c = c; t->x[0] = x[0]; t->x[1] = x[1]; t->x[2] = x[2]; t->x[3] = x[3];
}
/* The shapes of this row, and from where to where they are: what is asked the most, side by side */
typedef struct { int from, to; Track *t; int due; } Active;             /* due: the track's; -1: the shape is over */
static Active active[MOSTSHOWN]; static int nactive;
/* The line from a to b. What lies under a shape that covers all of it is not looked at; and if one covers its beginning or its end, what lies under that is drawn only where it does not */
static const Point *part(int a, int b)
{
	static struct { Track *t; int from, to; } over[MOSTSHOWN]; const Cover *cover; Cover plain[4];
	int n = 0, v = back, k = 0, from = a, to = b; Point *p = parts[0] + 2, *o; const Active *i = active + nactive;
	while (i != active) {
		Track *t;
		if ((--i)->from >= to || i->to <= from) continue;
		t = i->t; over[n].t = t; over[n].from = from; over[n].to = to;
		if (t->c == ONE && !t->adds) {
			if (t->x[1] <= from) { if (t->x[2] >= to) { v = t->grey; break; } if (t->x[2] > from) from = t->x[2]; }
			else if (t->x[2] >= to && t->x[1] < to) to = t->x[1];
		}
		n++;
	}
	p[0].x = a; p[1].x = b; p[0].v = p[1].v = p[2].v = v; p[2].x = RIGHTMOST; o = p + 2;
	while (n--) {
		Track *const t = over[n].t; const int grey = t->grey, from = t->x[0] > over[n].from ? t->x[0] : over[n].from, to = over[n].to; const Point *q = p;
		while (q[1].x <= from) q++;
		if (q->v == grey && q[1].v == grey && (q[1].x >= t->x[3] || q[1].x >= to) && !t->adds || o - p + t->points > MOSTPOINTS - 8) continue;           /* it is there already */
		if (!(cover = t->cover)) {
			plain[0].x = t->x[0]; plain[1].x = t->x[1]; plain[2].x = t->x[2]; plain[3].x = t->x[3]; plain[0].c = plain[3].c = 0; plain[1].c = plain[2].c = t->c;
			cover = plain;
		} else if (t->kind == OUTLINE) { while (cover[1].x <= a) { cover++; t->points--; } t->cover = cover; }          /* the next column is further right, and the next row has a new cover */
		o = lay(p, parts[k ^= 1] + 2, cover, cover + t->points, over[n].from, to, b, grey, t->adds);
		p = parts[k] + 2; o->x = RIGHTMOST; o->v = o[-1].v;
	}
	return p;
}

static void enter(Track *t, int i)
{
	s16 *at = &t->first;
	while (*at >= 0 && edge[*at].now < edge[i].now) at = &edge[*at].next;
	edge[i].next = *at; *at = i;
}
INLINE void starts(Track *t, int i, int late, s16 *begin)
{
	int y = t->due, j;
	if (t->kind == TURNED) for (j = 0; j < t->looks; j++) { side_at(look + t->first + j, 0, y); side_at(look + t->first + j, 1, y); }
	t->next = first_shape[late][y]; first_shape[late][y] = i; begin[y]++;
	for (; y < t->still; y += t->each) mark[y] = 1;
	for (y = t->moves; y < t->end; y += t->each) mark[y] = 1;
	mark[t->still] = mark[t->end] = 1;
}
void lines_draw(const Shown *const *s, int n, int black, int white, To *to)
{
	static s16 later[MOSTSHOWN], begin[H + 1]; Place box; int small, i, j, y, m = 0, work = 0, nlater = 0, each, k, steady, gone, added;
	for (i = 0; i <= H; i++) { first_shape[0][i] = first_shape[1][i] = first_edge[i] = -1; mark[i] = begin[i] = 0; }
	back = black; mark[0] = mark[H] = 1; nedges = nlooks = nactive = ncovers = 0; parts[0][0].v = parts[0][1].v = parts[1][0].v = parts[1][1].v = -1;
	straight = shown_bent > FEW;
	for (i = 0; i < n; i++) {
		const Shown *const a = s[i]; Track *const t = track + m;
		int first;
		if (n > MANY && shape_faint(a)) continue;
		t->adds = a->flags & ADDS; t->grey = (white - black) * (int)(a->colour >> 8 & 255) / 255 + (t->adds ? 0 : black); t->points = 0; t->cover = 0; t->each = 0; j = 0;
		small = n > FEW && !a->upright && !OUTLINED(a) && a->x1 - a->x0 < SMALL && a->y1 - a->y0 < SMALL;
		if (small || a->upright && a->places == 1) {            /* the most are like this */
			const Place *const p = small ? &box : a->at; float fade = a->fade; int left, wide, whole_;
			if (small) {
				box.x = a->x0; box.y = a->y0; box.a = a->x1 - a->x0; box.d = a->y1 - a->y0;
				fade *= __builtin_fabsf(a->at->a * a->at->d - a->at->b * a->at->c) / (box.a * box.d);
			}
			left = (int)(p->x * PIXEL); wide = (int)(p->a * PIXEL); whole_ = fade == 1 ? ONE : (int)(fade * ONE);
			t->top = (int)(p->y * PIXEL); t->bottom = t->top + (int)(p->d * PIXEL);
			t->kind = PLAIN; t->each = 1; t->full = wide < PIXEL ? whole_ / PIXEL * wide : whole_;
			t->x[0] = left - PIXEL / 2; t->x[3] = left + wide + PIXEL / 2; t->x[1] = left + PIXEL / 2; t->x[2] = left + wide - PIXEL / 2;
			if (wide < PIXEL) { t->x[1] = left + wide - PIXEL / 2; t->x[2] = left + PIXEL / 2; }
			first = within(t->top >> 8); t->still = within(t->top + PIXEL - 1 >> 8); t->moves = within(t->bottom >> 8); t->end = within(t->bottom + PIXEL - 1 >> 8);
			if (t->still >= t->moves) t->still = t->moves = t->end;
			goto known;
		}
		first = within(down(a->y0)); t->shape = a; t->end = within(up(a->y1)); t->x[0] = t->x[3] = 0; t->own = covers + ncovers;
		if (a->upright) {
			float top = a->at[0].y, bottom = top + a->at[0].d;
			t->kind = SWEPT;
			for (j = 1; j < a->places; j++) { top = most(top, a->at[j].y); bottom = least(bottom, a->at[j].y + a->at[j].d); }
			t->still = within(up(top)); t->moves = within(down(bottom)); j = 4 * a->places - 4;
			if (t->still >= t->moves) t->still = t->moves = t->end;
			work += (t->still - first + t->end - t->moves) * (straight ? 2 : a->places);
		} else {
			t->still = t->moves = t->end;
			if (!OUTLINED(a)) { t->kind = TURNED; add_looks(a, t, n <= FEW); j = 4 * t->looks + 4; work += (t->end - first) * (t->looks + 1); if (t->looks == 1) t->each = 1; }
			else {
				t->kind = OUTLINE; t->each = 1; t->first = -1;
				for (j = i + 1; j < n && !shape_covers(s[j], a); j++) ;                /* it has many edges, so a look is worth it */
				if (j < n) t->end = first;
				else if (a->places == 1) add_edges(a, m, a->at, a->at, a->fade * ONE);
				else { add_edges(a, m, a->at, a->at + 1, a->fade * ONE * a->bend); if (a->places == 3) add_edges(a, m, a->at + 1, a->at + 2, a->fade * ONE * (1 - a->bend)); }
				j = 0;
			}
		}
		ncovers += j; if (ncovers > MOSTCOVERS - 8) { ncovers -= j; t->end = first; }
	known:
		t->due = first; if (t->each) starts(t, m, 0, begin); else later[nlater++] = m;
		m++;
	}
	COUNT(C_EDGES, nedges); COUNT(C_LOOKS, nlooks); COUNT(C_WORK, work);
	each = n > FEW ? 1 + work / (WORK * 2 / 3) : 1 + work / WORK; j = n > FEW ? 2 * MOSTROWS : MOSTROWS; if (each > j) each = j;           /* many shapes cost time themselves, so that less is left for rows */
	steady = ncovers;
	for (k = 0; k < nlater; k++) {          /* all of them in the same rows, for each row in which one changes is a new line */
		Track *const t = track + later[k];
		t->each = each; t->due -= t->due % each; t->end += each - 1 - (t->end + each - 1) % each; t->still += each - 1 - (t->still + each - 1) % each; t->moves -= t->moves % each;
		if (t->end > H) t->end = H;
		if (t->still >= t->moves) t->still = t->moves = t->end;
		starts(t, later[k], 1, begin);
	}
	for (y = 0; y < H; y = i) {
		for (i = first_edge[y]; i >= 0; i = j) { Track *const t = track + edge[i].owner; j = edge[i].next; enter(t, i); }
		for (j = nactive - 1, added = begin[y], nactive += added; added--; ) {          /* from the last one on they and the ones that are there go to their places */
			Track *const t = track + (first_shape[0][y] > first_shape[1][y] ? first_shape[0][y] : first_shape[1][y]);
			first_shape[first_shape[1][y] == t - track][y] = t->next;
			for (; j >= 0 && active[j].t > t; j--) active[j + added + 1] = active[j];
			active[j + added + 1].t = t; active[j + added + 1].due = y;
		}
		ncovers = steady; dirty = 0;
		if (!y) changes(0, W * PIXEL);
		for (i = 0, gone = 0; i < nactive; i++) {
			Active *const e = active + i; Track *t;
			if (y < e->due) continue;
			t = e->t;
			if (y < t->end) { covers_row(t, y); e->due = t->due; } else { if (t->points) changes(t->x[0], t->x[3]); t->points = 0; gone = 1; e->due = -1; }
			if (t->points) { e->from = t->x[0]; e->to = t->x[3]; } else e->from = e->to = 0;
		}
		if (gone) { for (i = j = 0; i < nactive; i++) if (active[i].due >= 0) active[j++] = active[i]; nactive = j; }
		if (dirty) COUNT(C_ROWS, 1);
		for (i = 0; dirty; i++, dirty >>= 1) if (dirty & 1) to(part(i * COLUMN * PIXEL, (i + 1) * COLUMN * PIXEL), i * COLUMN, y);
		for (i = y + 1; !mark[i]; i++) ;
	}
}
