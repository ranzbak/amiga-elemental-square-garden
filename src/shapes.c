/* Which shapes are there at a time, and where */
#include "shapes.h"

#define SCALE (W / 1280.f)
#define STILL .75f                      /* pixels: less than this while the shutter is open is no movement */
#define STRAIGHT .5f                    /* and a bend that is less than this off the straight way is none */

static const Shown *list[MOSTSHOWN];
const Shown *const *shown = list;
#ifdef HOST
int counts[COUNTS];
#endif
const u8 *film;
int film_pictures;
static const u8 *uses, *shapes, *starts;
static int nuses, next, nactive, free_, was;
/* Each use of this picture has a slot. What does not move for some time stays there as it is, without a look at the file: this is most of a picture with hundreds of shapes. If it moves inside the picture
   too its places are in other ones, so that a slot has 64 bytes: all that is looked at has to stay in the CPU's cache */
typedef struct { Shown s; Place at; } Slot;
static Slot slot[MOSTSHOWN]; static Place ways[MOSTSHOWN][3]; static const u8 *nodes[MOSTSHOWN];
static u16 unused[MOSTSHOWN];
/* the uses in drawing order; end: the picture where it is not there any more */
static struct { u16 use, end, slot; } active[MOSTSHOWN];

static void none(void) { for (next = nactive = free_ = 0; nactive < MOSTSHOWN; nactive++) unused[nactive] = nactive; nactive = 0; }
int shapes_open(const void *dat, u32 size)
{
	film = dat;
	if (size < 48 || u4(film) != 0x45534753 || u2(film + 4) != 1 || u4(film + 44) != size) return 0;
	film_pictures = u4(film + 12); shapes = film + u4(film + 20); nuses = u4(film + 24); uses = film + u4(film + 28); starts = film + u4(film + 32);
	was = -1; none();
	return !u2(shapes + 4);
}

static void go_to(int picture)
{
	int i, j, n;
	if (picture < was) none();
	was = picture;
	for (i = 0; i < nactive && active[i].end > picture; i++) ;
	for (n = i; i < nactive; i++) if (active[i].end > picture) active[n++] = active[i]; else unused[--free_] = active[i].slot;
#define USE(k) (uses + 20 * u2(starts + 2 * (k)))
	while (next < nuses && (int)u2(USE(next) + 8) <= picture) {
		/* those that begin in one picture are in drawing order: from the last one on they and the ones that are there go to their places */
		const int start = u2(USE(next) + 8), first = next; int added = 0;
		for (; next < nuses && (int)u2(USE(next) + 8) == start; next++) added += start + (int)u2(USE(next) + 10) > picture;
		if (n + added > MOSTSHOWN) continue;
		for (i = n - 1, n += added, j = next; j-- > first; ) {
			const int use = u2(starts + 2 * j), end = start + u2(USE(j) + 10);
			if (end <= picture) continue;
			for (; i >= 0 && active[i].use > use; i--) active[i + added] = active[i];
			added--;
			active[i + 1 + added].use = use; active[i + 1 + added].end = end; active[i + 1 + added].slot = unused[free_++];
			nodes[active[i + 1 + added].slot] = film + u4(USE(j) + 12); slot[active[i + 1 + added].slot].s.until = 0;
		}
	}
	nactive = n;
}

/* A strobe: a square all over the picture for two pictures, and again within four. The scene goes on under it, so the squares are only left out */
void shapes_calm(void)
{
	enum { NEAR = 1 << 15 };                /* half a pixel of the film */
	u8 *last = 0; int i, at = 0;
	for (i = 0; i < nuses; i++) {
		u8 *const use = (u8 *)USE(i); const u8 *const p = film + u4(use + 12) + 4; const int start = u2(use + 8);
		const int x = u4(p), y = u4(p + 4), a = u4(p + 8), d = u4(p + 12);
		if (u2(use) || u2(use + 2) != (UPRIGHT | OPAQUE) || u2(use + 10) > 2 || x > NEAR || y > NEAR || x + a < (1280 << 16) - NEAR || y + d < (720 << 16) - NEAR) continue;
		if (last && start - at <= 4) last[10] = last[11] = use[10] = use[11] = 0;       /* how many pictures it is there */
		last = use; at = start;
	}
	was = -1; none();
}

/* The film begins with "60 FPS version" (shape 2 is the 60), and ours has 50: the 60 is crossed out, and a 50 is written beside it with a thick pen. A stroke is a turned square */
enum { SIXTY = 2, STROKES = 24 };
static Shown stroke[STROKES]; static Place stroke_at[STROKES]; static int nstrokes;
static void pen(float x, float y, float to_x, float to_y, float wide, u32 colour)
{
	const float dx = to_x - x, dy = to_y - y, by = wide / __builtin_sqrtf(dx * dx + dy * dy), a = dx * by, b = dy * by;      /* a, b: as long as the pen is wide */
	Place *const p = stroke_at + nstrokes; Shown *const s = stroke + nstrokes++;
	p->a = dx + a * .3f; p->b = dy + b * .3f; p->c = -b; p->d = a; p->x = x - a * .15f + b * .5f; p->y = y - b * .15f - a * .5f;
	s->at = p; s->colour = colour; s->fade = s->bend = 1; s->places = 1; s->flags = OPAQUE | TURNS; s->seen = 1;
	s->x0 = p->x + least(p->a, 0) + least(p->c, 0); s->x1 = p->x + most(p->a, 0) + most(p->c, 0); s->y0 = p->y + least(p->b, 0) + least(p->d, 0); s->y1 = p->y + most(p->b, 0) + most(p->d, 0);
}
void shapes_fifty(void)
{
	static const u8 five[][2] = { { 54, 0 }, { 14, 2 }, { 8, 6 }, { 5, 38 }, { 10, 40 }, { 22, 35 }, { 40, 37 }, { 51, 49 }, { 51, 66 }, { 41, 80 }, { 22, 86 }, { 0, 78 } },
		zero[][2] = { { 104, 0 }, { 89, 7 }, { 80, 25 }, { 78, 46 }, { 83, 68 }, { 95, 82 }, { 111, 84 }, { 124, 72 }, { 130, 50 }, { 128, 26 }, { 119, 8 }, { 104, 0 } };
	const u8 (*const digit[2])[2] = { five, zero }; static const int points[2] = { sizeof five / 2, sizeof zero / 2 };
	int i, k;
	_Static_assert(2 + sizeof five / 2 - 1 + sizeof zero / 2 - 1 == STROKES, "STROKES");
	nstrokes = 0;
	pen(196, 128, 452, 70, 30, 0); pen(190, 129.4f, 458, 68.6f, 14, 0xffffff);
	for (k = 0; k < 2; k++) for (i = 1; i < points[k]; i++) {
		const u8 *const p = digit[k][i - 1], *const q = digit[k][i];
#define PAPER(p) 470 + .98f * (p)[0] + .17f * (p)[1], 62 - .17f * (p)[0] + .98f * (p)[1]
		pen(PAPER(p), PAPER(q), 19, 0xffffff);
	}
}

INLINE float distance(float a, float b) { return __builtin_fabsf(a - b); }
/* the furthest that a corner is from the other's */
static float far_(const Place *p, const Place *q)
{
	const float x = p->x - q->x, y = p->y - q->y, a = p->a - q->a, b = p->b - q->b, c = p->c - q->c, d = p->d - q->d;
	float m = __builtin_fabsf(x), t;
#define MORE(e) if ((t = __builtin_fabsf(e)) > m) m = t
	MORE(y); MORE(x + a); MORE(y + b); MORE(x + c); MORE(y + d); MORE(x + a + c); MORE(y + b + d);
	return m;
}
/* How an upright square stands: 1 on its side, 2 and 4 seen from behind; -1: it does not stand upright. The same at all places, then it is a plain box on its way */
static int stands(const Place *p)
{
	if (distance(p->b, 0) + distance(p->c, 0) < .1f) return (p->a < 0) * 2 + (p->d < 0) * 4;
	if (distance(p->a, 0) + distance(p->d, 0) < .1f) return 1 + (p->c < 0) * 2 + (p->b < 0) * 4;
	return -1;
}
static int stand_up(Place *p, int n)
{
	const int how = stands(p);
	int i;
	if (how < 0) return 0;
	for (i = 1; i < n; i++) if (stands(p + i) != how) return 0;
	for (; n--; p++) {
		if (how & 1) { p->a = p->c; p->d = p->b; }
		if (how & 2) { p->x += p->a; p->a = -p->a; }
		if (how & 4) { p->y += p->d; p->d = -p->d; }
		p->b = p->c = 0;
	}
	return 1;
}

/* rounded to a float first, as on the PC: the 68k's compiler would add or multiply with all 32 bits */
INLINE float rounded(int i)
{
	float f = i;
#ifdef __mc68000__
	__asm__("" : "+f" (f));
#endif
	return f;
}
int shape_hides(const Shown *s)
{
	int i;
	if (!s->upright || s->fade < 1 || s->flags & ADDS) return 0;
	for (i = 0; i < s->places; i++) if (s->at[i].x > .01f || s->at[i].y > .01f || s->at[i].x + s->at[i].a < W - .01f || s->at[i].y + s->at[i].d < H - .01f) return 0;
	return 1;
}
int shape_covers(const Shown *s, const Shown *under)
{
	int i, k;
	if (s->number || s->fade < 1 || s->flags & ADDS) return 0;
	for (i = 0; i < s->places; i++) {               /* the corners of what is under it are inside it by a pixel */
		const Place *const p = s->at + i; const float area = p->a * p->d - p->b * p->c, one = __builtin_fabsf(area);
		const float u_edge = __builtin_fabsf(p->c) + __builtin_fabsf(p->d), v_edge = __builtin_fabsf(p->a) + __builtin_fabsf(p->b);
		for (k = 0; k < 4; k++) {
			const float x = (k & 1 ? most(least(under->x1, W), 0) : least(most(under->x0, 0), W)) - p->x, y = (k & 2 ? most(least(under->y1, H), 0) : least(most(under->y0, 0), H)) - p->y;
			float u = x * p->d - y * p->c, v = y * p->a - x * p->b;
			if (area < 0) { u = -u; v = -v; }
			if (u < u_edge || u > one - u_edge || v < v_edge || v > one - v_edge) return 0;
		}
	}
	return 1;
}
/* gives if it can be seen, and 2 if it hides all */
static int show(Shown *s, Place *at, Place *one, const u8 *use, const u8 *node, float time)
{
	const int flags = u2(use + 2), places = flags & BENT ? 3 : flags & BLUR ? 2 : 1, values = flags & TURNS ? 6 : 4, all = places * values + (flags & BENT ? 1 : 0) + (flags & FADES ? 1 : 0);
	const u8 *const after = node + 4 + 4 * all;
	const float f = u2(node + 2) ? (time - u2(node)) / u2(node + 2) : 0;
	float v[20], *p = v;
	int i, j, moves = 0;
	s->number = u2(use); s->at = at; s->flags = flags; s->colour = u4(use + 4);
	s->until = u2(node + 2) ? u2(node) + u2(node + 2) : 0xffff;
	node += 4;
	if (u2(node - 2)) for (i = 0; i < all; i++) { const int a = u4(node + 4 * i), b = u4(after + 4 + 4 * i); moves |= a ^ b; v[i] = rounded(a) + rounded(b - a) * f; }
	else for (i = 0; i < all; i++) v[i] = rounded(u4(node + 4 * i));
	s->upright = flags & BITMAP || !s->number;
	for (i = 0; i < places; i++) {
		Place *const q = at + i;
		for (j = 0; j < values; j++) ((float *)q)[j] = p[j] * (SCALE / 65536);
		p += values;
		if (values == 4) q->b = q->c = 0;
	}
	s->bend = flags & BENT ? *p++ * (1 / 65536.f) : 1; s->fade = flags & FADES ? *p * (1 / 65536.f) : 1; if (s->fade > .998f) s->fade = 1;
	s->places = places;
	if (places == 3) {
		const Place *const a = at, *const c = a + 2; const float g = s->bend, h = 1 - g;
		Place m; m.x = a->x * h + c->x * g; m.y = a->y * h + c->y * g; m.a = a->a * h + c->a * g; m.b = a->b * h + c->b * g; m.c = a->c * h + c->c * g; m.d = a->d * h + c->d * g;
		if (far_(&m, a + 1) < STRAIGHT) { at[1] = at[2]; s->places = 2; s->bend = 1; }
	}
	if (s->places == 2 && far_(at, at + 1) < STILL) {         /* in the middle of its way */
		for (j = 0; j < 6; j++) ((float *)at)[j] = (((float *)at)[j] + ((float *)(at + 1))[j]) * .5f;
		s->places = 1;
	}
	if (s->upright && !(flags & UPRIGHT)) s->upright = stand_up(at, s->places);
	if (moves) s->until = 0;
	if (s->places == 1) { *one = *at; s->at = one; }
	s->x0 = s->y0 = 1e9f; s->x1 = s->y1 = -1e9f;
	for (i = 0; i < s->places; i++) {
		const Place *const q = s->at + i;
		const float x0 = q->x + (q->a < 0 ? q->a : 0) + (q->c < 0 ? q->c : 0), x1 = q->x + (q->a > 0 ? q->a : 0) + (q->c > 0 ? q->c : 0);
		const float y0 = q->y + (q->b < 0 ? q->b : 0) + (q->d < 0 ? q->d : 0), y1 = q->y + (q->b > 0 ? q->b : 0) + (q->d > 0 ? q->d : 0);
		if (x0 < s->x0) s->x0 = x0;
		if (x1 > s->x1) s->x1 = x1;
		if (y0 < s->y0) s->y0 = y0;
		if (y1 > s->y1) s->y1 = y1;
	}
	if (shape_hides(s)) return 2;
	return s->x1 > 0 && s->x0 < W && s->y1 > 0 && s->y0 < H && s->x1 - s->x0 > .01f && s->y1 - s->y0 > .01f && s->fade > .002f;
}
/* Leaves out what lies under one large square that stands still, with a pixel to spare for the soft edges: this can be most of the hundreds that there are. Gives how many stay */
static int uncovered(int n)
{
	enum { LARGE = 40, MOST = 8 };
	struct { float x0, x1, y0, y1; } over[MOST]; int nover = 0, i = n, k; const int first = shown - list, end = n;
	while (i-- > first) {
		const Shown *const s = list[i];
		for (k = 0; k < nover && !(s->x0 >= over[k].x0 && s->x1 <= over[k].x1 && s->y0 >= over[k].y0 && s->y1 <= over[k].y1); k++) ;
		if (k < nover) continue;
		list[--n] = s;
		if (s->number || !s->upright || s->places > 1 || s->fade < 1 || s->flags & ADDS || s->x1 - s->x0 < LARGE || s->y1 - s->y0 < LARGE || nover == MOST) continue;
		over[nover].x0 = s->x0 <= 0 ? -1e9f : s->x0 + 1; over[nover].x1 = s->x1 >= W ? 1e9f : s->x1 - 1; over[nover].y0 = s->y0 <= 0 ? -1e9f : s->y0 + 1; over[nover].y1 = s->y1 >= H ? 1e9f : s->y1 - 1; nover++;
	}
	shown = list + n; COUNT(C_SHOWN, end - n);
	return end - n;
}
int shapes_at(float time)
{
	const int picture = time < 0 ? 0 : time < film_pictures ? (int)time : film_pictures - 1;
	int i, n = 0;
	if (picture != was) go_to(picture);
	shown = list;
	for (i = 0; i < nactive; i++) {
		const int k = active[i].slot; Slot *const a = slot + k;
		if (a->s.until <= picture) {
			const u8 *const use = uses + 20 * active[i].use, *node = nodes[k];
			const int flags = u2(use + 2), size = 4 + 4 * ((flags & BENT ? 3 : flags & BLUR ? 2 : 1) * (flags & TURNS ? 6 : 4) + (flags & BENT ? 1 : 0) + (flags & FADES ? 1 : 0));
			while (u2(node + 2) && (int)(u2(node) + u2(node + 2)) <= picture) node += size;
			nodes[k] = node; a->s.seen = show(&a->s, ways[k], &a->at, use, node, time);
		}
		if (a->s.seen == 2) shown = list + n;
		if (a->s.seen) list[n++] = &a->s;
		if (a->s.number == SIXTY && n + nstrokes <= MOSTSHOWN) { int j; for (j = 0; j < nstrokes; j++) list[n++] = stroke + j; }
	}
	COUNT(C_SHAPES, nactive);
	return uncovered(n);
}

Moves shape_moves(int number)
{
	const float by = SCALE / 65536; int i, j, longest = 0;
	Moves m = { 0, 0, 0, 0, 0, 0, 0 };
	for (i = 0; i < nuses; i++) {
		const u8 *const use = uses + 20 * i, *node = film + u4(use + 12);
		const int flags = u2(use + 2), values = flags & TURNS ? 6 : 4, places = flags & BENT ? 3 : flags & BLUR ? 2 : 1;
		if ((int)u2(use) != number || u4(use + 4) && u4(use + 4) != 0xffffff) continue;
		for (;; node += 4 + 4 * (places * values + (flags & BENT ? 1 : 0) + (flags & FADES ? 1 : 0))) {
			const u8 *const p = node + 4, *const last = p + 4 * (places - 1) * values;
			const float x = (int)u4(p) * by, y = (int)u4(p + 4) * by, a = (int)u4(p + 8) * by, d = (int)u4(p + 12) * by;
			if (!m.pictures) { m.w = a; m.h = d; }
			j = u2(node + 2) ? u2(node + 2) : u2(use + 8) + u2(use + 10) - u2(node);
			if (distance(a, m.w) < .1f && distance(d, m.h) < .1f && !(values == 6 && (u4(p + 16) || u4(p + 20) || u4(last + 16) || u4(last + 20)))) {
				const float dx = distance(x, (int)u4(last) * by), dy = distance(y, (int)u4(last + 4) * by);
				m.pictures += j; m.dx = most(m.dx, dx); m.dy = most(m.dy, dy);
				if (most(dx, dy) < STILL && j > longest) { longest = j; m.x = x; m.y = y; }
			}
			if (!u2(node + 2)) break;
		}
	}
	return m;
}
