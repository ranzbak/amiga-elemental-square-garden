/* Shapes as lines of grey: where they cover a pixel in part, for they end there or move, the grey runs evenly from one point of a line to the next */
#include "lines.h"

enum { ONE = 65536, MOSTEDGES = 8192, MOSTRAMPS = 2048 };
#define COPY_WAY 5.f                    /* pixels that an outline moves from one of its copies to the next */
#define LOOK_WAY 12.f                   /* and a turned square from one look at it to the next */
enum { MOSTCOPIES = 16, MOSTCORNERS = 1024, WORK = 1 << 30, MOSTLOOKS = 8, MOSTTURNED = 1024, MOSTCOVERS = 4 * MOSTRAMPS, FINE = 4096 };

/* A shape along a line: each ramp adds h from x0 to x1, and the sum is how much it covers there, of ONE */
typedef struct { int x0, x1, h; } Ramp;
typedef struct { int x; int c; } Cover;
/* An edge of an outline: rows y0 to y1, in FINE steps; its share of the cover, and half of how far it is swept along a row. now, by: as a Side's. Small, for there are thousands */
typedef struct { s16 next, owner, still, moves; int now, by, h, wide, y0, y1; } Edge;
/* A turned square at a moment: its corners round from the topmost one, bottom is the lowest one. Its sides go down from corner to corner, one this way round and one the other. at: the corner before the
   row; now: where the side is at the row's top, and then by more a row for so many rows. whole: its share of the time from the look before, of ONE; still to moves: it is as high as the row is */
typedef struct { float x[4], y[4]; int now[2], by[2], whole; s16 rows[2], still, moves; signed char bottom, at[2]; } Look;
typedef struct { float x, y, mx, my; } Corner;           /* and its way */
/* How a shape covers a row, from row to row. x: where that begins, is even (of c), is not any more, and ends; cover: its points, if it is not only that; due: the row where it has to be worked out again.
   From still to moves it stays the same, else for so many rows at a time as each says; end is not one of them. Kept to 64 bytes, for all that is looked at has to stay in the cache */
enum { PLAIN, SWEPT, TURNED, OUTLINE };
typedef struct { int x[4], c; const Cover *cover; s16 points, due, still, moves, end, next, each, looks, first; u16 grey; u8 adds, kind; const Shown *shape; Cover *own; } Track;

static Track track[MOSTSHOWN];
static Edge edge[MOSTEDGES];
static Look look[MOSTTURNED];
static int nlooks, nedges; static s16 first_shape[H + 1], first_edge[H + 1];
static u8 mark[H + 1];
static Point parts[2][MOSTPOINTS + 64];                /* 64: their beginnings do not take each other's places in the cache */
static Ramp ramp[MOSTRAMPS];
static int nramps;
static Cover covers[MOSTCOVERS]; static int ncovers;
static u32 dirty;                                       /* the columns that are not as in the row before */

INLINE float mix(float a, float b, float f) { return a + (b - a) * f; }
/* what is whole but for rounding is whole: nothing below it is looked at then */
INLINE int whole(int c) { return c < 0 ? 0 : c > ONE - 256 ? ONE : c; }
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
		half = (b > a ? b - a : a - b) >> 1; if (half < e->wide) half = e->wide;
		a = a + b >> 1;
		if (a + half < -FINE) left += h; else if (a - half < (W + 1) * FINE) { add_ramp(a, half, h); sum += h; }
	}
	if (left) add_ramp(-3 * FINE / 2, FINE / 2, left);
	if (sum + left) add_ramp(W * FINE + 5 * FINE / 2, FINE / 2, -(sum + left));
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
				add_ramp(middle + was[k] >> 1, way >= 2 * wide ? way >> 1 : wide, k ? -weight : weight);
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
	static struct { int x, slope; } turn[2 * MOSTRAMPS];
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
			int at = c << 12, slope = 0, x = ramp[i].x0;
			for (; i < j; i++) {
				const int s = (ramp[i].h << 12) / (ramp[i].x1 - ramp[i].x0);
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
				if (turn[k].x > x && turn[k].x < end) { to->x = turn[k].x; to->c = whole(at >> 12); to++; }
				x = turn[k].x;
			}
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
/* a shape over the part of a line at p, that is from a to b: gives the end of the new one at o */
static Point *lay(const Point *p, Point *o, const Cover *s, const Cover *last, int a, int b, int grey, int adds)
{
	int x, c;
#define OVER(V, C) ({ const u32 c__ = C, v__ = V; const int g_ = adds ? v__ + (grey * c__ >> 16) : (v__ * (ONE - c__) >> 16) + (grey * c__ >> 16); g_ > FULL ? FULL : g_; })
	COUNT(C_LAYS, 1);
	while (s[1].x <= a) s++;
	if (s->x <= a) { x = a; c = cover_at(s, a); }
	else for (x = s->x, c = 0; p->x < x; p++) PUT(p->x, p->v);
	if (p->x > x) p--;
	for (;; s++) {
		int to, end;
		while (p[1].x <= x) p++;
		PUT(x, OVER(grey_at(p, x), c));
		if (x == b || s + 1 == last) break;
		to = s[1].x; end = s[1].c;
		if (to > b) { to = b; end = cover_at(s, b); }
		if (c != ONE || end != ONE || adds) for (; p[1].x < to; p++) PUT(p[1].x, OVER(p[1].v, c == end ? c : cover_at(s, p[1].x)));
		x = to; c = end;
	}
	while (p[1].x <= b) { p++; PUT(p->x, p->v); }
	return o;
}
/* ------------------------------------------------------------------ a picture */
static void add_look(const Place *p, const Place *q, float f, float share, int row)
{
	const float x = mix(p->x, q->x, f), y = mix(p->y, q->y, f), a = mix(p->a, q->a, f), b = mix(p->b, q->b, f), c = mix(p->c, q->c, f), d = mix(p->d, q->d, f);
	const float X[4] = { x, x + a, x + a + c, x + c }, Y[4] = { y, y + b, y + b + d, y + d };
	Look *const l = look + nlooks++; int i, k, top = 0;
	const int right = a * d - b * c > 0 ? 3 : 1;            /* round from corner to corner is down its right side first */
	for (i = 1; i < 4; i++) if (Y[i] < Y[top]) top = i;
	for (i = k = 0; i < 4; i++) { const int j = top + i * right & 3; l->x[i] = X[j]; l->y[i] = Y[j]; if (l->y[i] > l->y[k]) k = i; }
	l->bottom = k; l->whole = (int)(share * ONE); l->still = within(up(l->y[0])); l->moves = within(down(l->y[k]));
	for (k = 0; k < 2; k++) { l->at[k] = 0; side_at(l, k, row); }
}
/* the furthest that a corner goes */
static float way_of(const Place *p, const Place *q)
{
	const float x = q->x - p->x, y = q->y - p->y, a = q->a - p->a, b = q->b - p->b, c = q->c - p->c, d = q->d - p->d;
	return most(most(most(__builtin_fabsf(x), __builtin_fabsf(y)), most(__builtin_fabsf(x + a), __builtin_fabsf(y + b))),
		most(most(__builtin_fabsf(x + c), __builtin_fabsf(y + d)), most(__builtin_fabsf(x + a + c), __builtin_fabsf(y + b + d))));
}
static void add_looks(const Shown *s, Track *t, int row)
{
	int i, k;
	t->first = nlooks; t->looks = 0;
	if (nlooks + 1 + 2 * MOSTLOOKS > MOSTTURNED) return;
	add_look(s->at, s->at, 0, s->fade, row);
	for (i = 0; i + 1 < s->places; i++) {
		const Place *const p = s->at + i; const float way = way_of(p, p + 1); const int n = way > LOOK_WAY * MOSTLOOKS ? MOSTLOOKS : up(way / LOOK_WAY + .01f);
		for (k = 1; k <= n; k++) add_look(p, p + 1, (float)k / n, (i ? 1 - s->bend : s->bend) * s->fade / n, row);
	}
	t->looks = nlooks - t->first;
}
static void add_edges(const Shown *s, int owner, const Place *p, const Place *q, float share)
{
	const float mx = q->x - p->x, my = q->y - p->y, ma = q->a - p->a, mb = q->b - p->b, mc = q->c - p->c, md = q->d - p->d;
	const float way = way_of(p, q);
	const int contours = u2(SHAPE(s) + 4), copies = way < COPY_WAY ? 1 : way > COPY_WAY * MOSTCOPIES ? MOSTCOPIES : up(way / COPY_WAY);
	const u8 *const counts = film + u4(SHAPE(s)); const float spread = way / copies + 2;
	static Corner corner[MOSTCORNERS];
	int k, c, i;
	for (k = 0; k < copies; k++) {
		const float f = (k + .5f) / copies, x = p->x + mx * f, y = p->y + my * f, A = p->a + ma * f, B = p->b + mb * f, C = p->c + mc * f, D = p->d + md * f, by = 1.f / copies;
		const float h = (A * D - B * C < 0 ? -share : share) * by;
		const u8 *points = counts + 2 * (contours + (contours & 1));
		for (c = 0; c < contours; c++) {
			const int n = u2(counts + 2 * c);
			float left = 1e9f, right = -1e9f, top = 1e9f, bottom = -1e9f;
			if (n > MOSTCORNERS) return;
			for (i = 0; i < n; i++) {
				const float u = (s16)u2(points + 4 * i) * (1 / 16384.f), v = (s16)u2(points + 4 * i + 2) * (1 / 16384.f);
				const float X = x + A * u + C * v, Y = y + B * u + D * v;
				corner[i].x = X; corner[i].y = Y; corner[i].mx = mx + ma * u + mc * v; corner[i].my = my + mb * u + md * v;
				left = least(left, X); right = most(right, X); top = least(top, Y); bottom = most(bottom, Y);
			}
			points += 4 * n;
			if (right < -spread || left > W + spread || bottom <= 0 || top >= H) continue;          /* beside the picture both of its sides are, too */
			for (i = 0; i < n; i++) {
				const Corner *a = corner + (i ? i : n) - 1, *b = corner + i;
				const float share_ = a->y < b->y ? -h : h; Edge *const e = edge + nedges; int first; float step;
				if (a->y > b->y) { const Corner *const t = a; a = b; b = t; }
				if (b->y - a->y < .001f || b->y <= 0 || a->y >= H || a->x > W + spread && b->x > W + spread || nedges == MOSTEDGES) continue;
				step = (b->x - a->x) / (b->y - a->y);
				e->y0 = fine(a->y); e->y1 = fine(b->y); e->h = (int)share_; e->owner = owner; e->by = fine(step); e->still = within(up(a->y)); e->moves = within(down(b->y));
				e->wide = way < 1 ? 0 : fine(__builtin_fabsf((a->mx + b->mx) - step * (a->my + b->my)) * .25f * by);
				e->now = fine(a->x + (most(a->y, 0) - a->y) * step);
				first = within(down(a->y)); e->next = first_edge[first]; first_edge[first] = nedges++;
			}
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
	const Shown *const a = t->shape; int x[4] = { 0, 0, 0, 0 }, c = -1, m = 0, rows; Cover *now = t->own;
	if (y >= t->still && y < t->moves) { rows = 1; t->due = t->moves; }
	else { t->due = y + t->each; if (y < t->still && t->due > t->still) t->due = t->still; if (t->due > t->end) t->due = t->end; rows = t->due - y; }
	if (t->kind == PLAIN) {
		const Place *const p = a->at; float h = a->fade * ONE;
		if (t->due != t->moves) h *= least(y + 1, p->y + p->d) - most(y, p->y);
		if (!t->points) {
			const int left = (int)(p->x * PIXEL), right = (int)((p->x + p->a) * PIXEL);
			t->x[0] = left - PIXEL / 2; t->x[1] = left + PIXEL / 2; t->x[2] = right - PIXEL / 2; t->x[3] = right + PIXEL / 2; t->points = 4; t->cover = 0;
			if (p->a < 1) { const int i = t->x[1]; t->x[1] = t->x[2]; t->x[2] = i; }
		}
		if (p->a < 1) h *= p->a;
		t->c = whole((int)h);
		changes(t->x[0], t->x[3]);
		return;
	}
	nramps = 0;
	if (t->kind == SWEPT) {
		const float h = a->fade * ONE;
		sweep(a->at, a->at + 1, y, rows, a->places == 3 ? h * a->bend : h); if (a->places == 3) sweep(a->at + 1, a->at + 2, y, rows, h * (1 - a->bend));
	} else if (t->kind == TURNED) m = turned(look + t->first, t->looks, y, rows, now);
	else { cross(t, y); now = covers + ncovers; if (ncovers + 4 * nramps > MOSTCOVERS) nramps = 0; }
	if (nramps && !m) { m = sum_up(now); if (now != t->own) ncovers += m; }
	if (m) {
		x[0] = now[0].x; x[3] = now[m - 1].x;
		if (m == 4 && now[1].c == now[2].c) { c = now[1].c; x[1] = now[1].x; x[2] = now[2].x; now = 0; }
	}
	if (m && t->points && c >= 0 && c == t->c) {
		if (x[0] != t->x[0] || x[1] != t->x[1]) changes(x[0] < t->x[0] ? x[0] : t->x[0], x[1] > t->x[1] ? x[1] : t->x[1]);
		if (x[2] != t->x[2] || x[3] != t->x[3]) changes(x[2] < t->x[2] ? x[2] : t->x[2], x[3] > t->x[3] ? x[3] : t->x[3]);
	} else {
		if (t->points) changes(t->x[0], t->x[3]);
		if (m) changes(x[0], x[3]);
	}
	t->cover = now; t->points = m; t->c = c; t->x[0] = x[0]; t->x[1] = x[1]; t->x[2] = x[2]; t->x[3] = x[3];
}
static Track *active[MOSTSHOWN]; static int nactive;
/* The line from a to b. What lies under a shape that covers all of it is not looked at */
static const Point *part(int a, int b)
{
	static Track *over[MOSTSHOWN]; const Cover *cover; Cover plain[4];
	int n = 0, v = 0, k = 0; Point *p = parts[0] + 2, *o; Track *const *i = active + nactive;
	while (i != active) {
		Track *const t = *--i;
		if (t->x[0] >= b || t->x[3] <= a) continue;             /* no points: 0 to 0 */
		if (t->c == ONE && t->x[1] <= a && t->x[2] >= b && !t->adds) { v = t->grey; break; }
		over[n++] = t;
	}
	p[0].x = a; p[1].x = b; p[0].v = p[1].v = p[2].v = v; p[2].x = RIGHTMOST; o = p + 2;
	while (n--) {
		Track *const t = over[n]; const int grey = t->grey;
		if (o - p == 2 && p[0].v == grey && p[1].v == grey && !t->adds || o - p + t->points > MOSTPOINTS - 8) continue;
		if (!(cover = t->cover)) {
			plain[0].x = t->x[0]; plain[1].x = t->x[1]; plain[2].x = t->x[2]; plain[3].x = t->x[3]; plain[0].c = plain[3].c = 0; plain[1].c = plain[2].c = t->c;
			cover = plain;
		} else if (t->kind == OUTLINE) { while (cover[1].x <= a) { cover++; t->points--; } t->cover = cover; }          /* the next column is further right, and the next row has a new cover */
		o = lay(p, parts[k ^= 1] + 2, cover, cover + t->points, a, b, grey, t->adds);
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
void lines_draw(const Shown *const *s, int n, To *to)
{
	int i, j, y, work = 0, steady, each;
	for (i = 0; i < H; i++) { first_shape[i] = first_edge[i] = -1; mark[i] = 0; }
	mark[0] = mark[H] = 1; nedges = nlooks = nactive = ncovers = 0; parts[0][0].v = parts[0][1].v = parts[1][0].v = parts[1][1].v = -1;
	for (i = 0; i < n; i++) {
		const Shown *const a = s[i]; Track *const t = track + i;
		const int first = within(down(a->y0));
		t->shape = a; t->grey = (a->colour >> 8 & 255) << 8; t->adds = a->flags & ADDS; t->end = within(up(a->y1)); t->points = t->x[0] = t->x[3] = 0; t->due = first; t->each = 0; t->own = covers + ncovers; j = 0;
		if (a->upright) {
			float top = a->at[0].y, bottom = top + a->at[0].d;
			t->kind = a->places > 1 ? SWEPT : PLAIN; if (a->places == 1) t->each = 1;
			for (j = 1; j < a->places; j++) { top = most(top, a->at[j].y); bottom = least(bottom, a->at[j].y + a->at[j].d); }
			t->still = within(up(top)); t->moves = within(down(bottom)); j = 4 * a->places - 4;
			if (t->still >= t->moves) t->still = t->moves = t->end;
			work += (t->still - first + t->end - t->moves) * a->places;
		} else {
			t->still = t->moves = t->end;
			if (!OUTLINED(a)) { t->kind = TURNED; add_looks(a, t, first); j = 4 * t->looks + 4; work += (t->end - first) * (t->looks + 1); if (t->looks == 1) t->each = 1; }
			else {
				t->kind = OUTLINE; t->each = 1; t->first = -1;
				if (a->places == 1) add_edges(a, i, a->at, a->at, a->fade * ONE);
				else { add_edges(a, i, a->at, a->at + 1, a->fade * ONE * a->bend); if (a->places == 3) add_edges(a, i, a->at + 1, a->at + 2, a->fade * ONE * (1 - a->bend)); }
			}
		}
		ncovers += j; if (ncovers > MOSTCOVERS - 8) { ncovers -= j; t->end = first; }
		t->next = first_shape[first]; first_shape[first] = i;
	}
	COUNT(C_EDGES, nedges); COUNT(C_LOOKS, nlooks); COUNT(C_WORK, work);
	each = 1 + work / WORK; steady = ncovers;
	for (i = 0; i < n; i++) {
		Track *const t = track + i;
		if (!t->each) t->each = each;
		for (y = t->due; y < t->still; y += t->each) mark[y] = 1;
		for (y = t->moves; y < t->end; y += t->each) mark[y] = 1;
		mark[t->still] = mark[t->end] = 1;
	}
	for (y = 0; y < H; y = i) {
		for (i = first_edge[y]; i >= 0; i = j) { Track *const t = track + edge[i].owner; j = edge[i].next; enter(t, i); }
		for (i = first_shape[y]; i >= 0; i = track[i].next) { Track *const t = track + i; for (j = nactive++; j && active[j - 1] > t; j--) active[j] = active[j - 1]; active[j] = t; }
		ncovers = steady; dirty = 0;
		if (!y) changes(0, W * PIXEL);
		for (i = j = 0; i < nactive; i++) {
			Track *const t = active[i];
			if (y < t->end) { if (y >= t->due) covers_row(t, y); active[j++] = t; }
			else if (t->points) changes(t->x[0], t->x[3]);
		}
		nactive = j;
		if (dirty) COUNT(C_ROWS, 1);
		for (i = 0; dirty; i++, dirty >>= 1) if (dirty & 1) to(part(i * COLUMN * PIXEL, (i + 1) * COLUMN * PIXEL), i * COLUMN, y);
		for (i = y + 1; !mark[i]; i++) ;
	}
}
