/* The film for AGA: the lines of shapes become bitplanes, 32 pixels at a time, and only the longs that this buffer does not show yet go to chip RAM. Fades of all of the picture, its red and the way from one
   bitmap to another are palettes, wherever that can be. docs/aga.md */
#include "half.h"
#include "aga.h"
#include "lines.h"
#include "c2p.h"
void *memset(void *, int, unsigned long); void *memcpy(void *, const void *, unsigned long);
_Static_assert((int)COLUMN == (int)AGA_CELL && (int)W == (int)AGA_W && (int)H == (int)AGA_H, "a column of the lines is a long of a plane");

#ifndef DEPTH
#define DEPTH 5
#endif
enum { GREYS = 1 << DEPTH };
/* What stands out less than 3 pixels of white is not drawn: docs/engine.md, "seen.dat" */
static const Limit limits[] = { { 0, 65535, 30 }, { 0, 0, 0 } };
static u8 greys[GREYS], level[256];             /* the palette's from 1 on, and which of them is the nearest to each grey. Colour 0 is the screen around the picture, and stays black */
static Buffer *to_;

/* ------------------------------------------------------------------ to the planes */
/* code: as in was */
INLINE void put(int cell, int y, const u32 *d, u32 code, int depth)
{
	u32 *const was = to_->was + y * AGA_CELLS + cell, old = *was; const int at = y * to_->pitch + cell; int i;
	if (old == code) return;
	*was = code;
	for (i = 0; i < depth; i++) if ((old | code) >= AGA_NEW || (old ^ code) >> i & 1) { to_->plane[i][at] = d[i]; to_->longs++; }
}
/* of longs that are not all of one colour; the upper bit tells it from a colour. A product takes nothing down, so the upper half goes down between two of them: with one of them a few pixels that change in two planes,
   as edges do, had the same hash now and then, and stayed on the screen (Bad Apple, fd7b80d) */
INLINE u32 hash(const u32 *d, int depth) { u32 h = 0; int i; for (i = 0; i < depth; i++) { h = (h ^ d[i]) * 0x9e3779b1; h = (h ^ h >> 16) * 0x85ebca6b; } return h | 0x80000000; }
INLINE void planes_of(u32 *d, u32 *to) { int i; c2p32(d); for (i = 0; i < 8; i++) to[c2p_plane[i]] = d[i]; }

static struct { u32 d[8], code; int from; } open_[AGA_CELLS];         /* the last lines of each column, and their first row */
static void close_(int cell, int y) { int i; for (i = open_[cell].from; i < y; i++) put(cell, i, open_[cell].d, open_[cell].code, DEPTH); }
/* the greys of a column of the lines */
INLINE int bytes(const Point *p, int x, u8 *to, const u8 *table)
{
	const int end = x + COLUMN;
	if (p[1].x >= end * PIXEL && p->v == p[1].v) return 1;
	for (; x < end; p++) {
		int next = p[1].x + PIXEL / 2 - 1 >> 8, v = p->v;
		if (next > end) next = end;
		if (next <= x) continue;
		if (v == p[1].v) { const int c = table[v >> 8]; do *to++ = c; while (++x < next); }
		else {
			const int by = steep(p[1].v - v, p[1].x - p->x) >> 6;
			v += by * (x * PIXEL + PIXEL / 2 - p->x) >> 8;
			do { *to++ = table[v >> 8 & 255]; v += by; } while (++x < next);
		}
	}
	return 0;
}
static void to_planes(const Point *p, int x, int y)
{
	const int cell = x / COLUMN; union { u8 b[COLUMN]; u32 l[8]; } c; int i;
	close_(cell, y); open_[cell].from = y;
	if (bytes(p, x, c.b, level)) { const int k = level[p->v >> 8]; for (i = 0; i < DEPTH; i++) open_[cell].d[i] = -(k >> i & 1); open_[cell].code = k; return; }
#ifdef HOST
	for (i = 0; i < 8; i++) c.l[i] = u4(c.b + 4 * i);
#endif
	planes_of(c.l, open_[cell].d); open_[cell].code = hash(open_[cell].d, DEPTH);
}

/* ------------------------------------------------------------------ bitmaps */
/* In aga.dat, each with 24 bytes: the shape; if it fades over another one its number, for which the same pixels have colours too; the rectangle; where its pixels, colours and those of the other one are. A grey
   one has its greys as pixels. The canvas has a byte a pixel */
static const u8 *bitmaps; static int nbitmaps; static u8 *canvas;
static const u8 *bitmap(int shape) { int i; for (i = 0; i < nbitmaps; i++) if ((int)u2(bitmaps + 12 + 24 * i) == shape) return bitmaps + 12 + 24 * i; return 0; }
int aga_bitmaps(const void *dat, u32 size, void *room)
{
	int i; const u8 *const p = dat;
	bitmaps = p; canvas = room; shapes_limits = limits;
	if (size < 12 || u4(p) != 0x45534741 || u4(p + 4) != u4(film + 44)) return 0;
	nbitmaps = u4(p + 8);
	if (12 + 24 * nbitmaps > (int)size) return 0;
	for (i = 0; i < nbitmaps; i++) {
		const u8 *const b = p + 12 + 24 * i;
		if (u2(b + 4) + u2(b + 8) > W || u2(b + 6) + u2(b + 10) > H || u4(b + 12) + u2(b + 8) * u2(b + 10) > size || u4(b + 16) + 1024 > size || u4(b + 20) + 1024 > size) return 0;
	}
	return 1;
}
static void copy_down(int cell, int y) { int i; for (i = open_[cell].from + 1; i < y; i++) memcpy(canvas + i * W + cell * COLUMN, canvas + open_[cell].from * W + cell * COLUMN, COLUMN); }
static void to_bytes(const Point *p, int x, int y)
{
	static u8 same[256]; u8 *const to = canvas + y * W + x; int i;
	if (!same[1]) for (i = 0; i < 256; i++) same[i] = i;
	copy_down(x / COLUMN, y); open_[x / COLUMN].from = y;
	if (bytes(p, x, to, same)) memset(to, p->v >> 8, COLUMN);
}
/* over what the canvas has, so much of 256 */
static void lay_bitmap(const u8 *b, int part)
{
	const u8 *from = (const u8 *)bitmaps + u4(b + 12); const int n = u2(b + 8); u8 *to = canvas + u2(b + 6) * W + u2(b + 4); int rows = u2(b + 10), x;
	for (; rows--; from += n, to += W) {
		if (part == 256) { memcpy(to, from, n); continue; }
		for (x = 0; x < n; x += 4) {            /* it is as wide as the picture: bitmaps_picture() */
			const u32 p = *(const u32 *)(from + x), q = *(u32 *)(to + x), low = 0xff00ff;
			*(u32 *)(to + x) = ((p & low) * part + (q & low) * (256 - part) + 0x800080 >> 8 & low) | ((p >> 8 & low) * part + (q >> 8 & low) * (256 - part) + 0x800080 & ~low);
		}
	}
}
static void canvas_to_planes(void)
{
	const u8 *from = canvas; int x, y, i;
	COUNT(C_AREAS, 2);              /* it takes about twice as long: more planes, and nothing is plain */
	for (y = 0; y < H; y++) for (x = 0; x < AGA_CELLS; x++) {
		u32 d[8], to[8];
		for (i = 0; i < 8; i++, from += 4) d[i] = u4(from);
		planes_of(d, to); put(x, y, to, hash(to, 8), 8);
	}
}

/* ------------------------------------------------------------------ a picture */
/* where it has another depth than before nothing is known of the planes that are new */
static void depth_is(Buffer *b, int depth) { int i; if (b->depth != depth) for (i = 0; i < AGA_CELLS * H; i++) b->was[i] = AGA_NEW; b->depth = depth; b->colours = 1 << depth; }
typedef struct { float r, g, b; } Colour;
INLINE Colour colour_of(u32 c) { const Colour k = { c >> 16 & 255, c >> 8 & 255, c & 255 }; return k; }
INLINE Colour colour_mix(Colour a, float part_a, Colour b, float part_b) { const Colour k = { a.r * part_a + b.r * part_b, a.g * part_a + b.g * part_b, a.b * part_a + b.b * part_b }; return k; }
INLINE u32 rgb(Colour c) { return (u32)(int)(least(c.r, 255) + .5f) << 16 | (int)(least(c.g, 255) + .5f) << 8 | (int)(least(c.b, 255) + .5f); }
INLINE int grey(const Shown *s) { return !((s->colour >> 8 ^ s->colour) & 0xffff); }
static int all_over(const Shown *a) { return a->upright && a->places == 1 && !(a->flags & BITMAP) && a->x0 <= 0 && a->x1 >= W && a->y0 <= 0 && a->y1 >= H; }

/* The bitmaps from shown[first] on, and the lines of what is under them. shortcut: nothing lies over them, those with colours that fade are over one more at most, and a grey one that fades is all over the
   picture; tools/check.py sees it if a film has others */
static void bitmaps_picture(Buffer *b, int first, int n)
{
	enum { MOST = 16, FAINT_PART = 3 };     /* parts are of 256, and less than that is not seen */
	const u8 *layer[MOST], *top, *colours; int part[MOST], number[MOST], i, m = 0, lines = first; u32 stamp = 1;
	for (i = first; i < n; i++) {
		const Shown *const s = shown[i]; const int p = (int)(s->fade * 256 + .5f); const u8 *const l = s->flags & BITMAP && p >= FAINT_PART ? bitmap(s->number) : 0;
		if (!l || m == MOST) continue;
		if (p == 256 && u2(l + 8) == W && u2(l + 10) == H) m = lines = 0;
		layer[m] = l; part[m] = p; number[m++] = s->number;
	}
	if (!m) return;
	top = layer[m - 1]; colours = bitmaps + u4(top + 16); depth_is(b, 8);
	if (part[m - 1] < 256 && u2(top + 2)) {         /* it has what is under it, too: only the colours fade */
		const u8 *const others = bitmaps + u4(top + 20); const float f = part[m - 1] / 256.f, g = m > 1 && number[m - 2] == (int)u2(top + 2) ? part[m - 2] / 256.f * (1 - f) : 0;
		for (i = 0; i < 256; i++) b->colour[i] = rgb(colour_mix(colour_of(u4(colours + 4 * i)), f, colour_of(u4(others + 4 * i)), g));
		layer[0] = top; part[0] = 256; number[0] = number[m - 1]; m = 1; lines = 0;
	} else for (i = 0; i < 256; i++) b->colour[i] = u4(colours + 4 * i);
	for (i = 0; i < m; i++) stamp = stamp * 1009 + number[i] * 256 + part[i];
	if (lines) stamp = 0;
	else if (stamp == b->bitmaps) return;
	b->bitmaps = stamp;
	if (lines) { lines_draw(shown, lines, 0, FULL, to_bytes); for (i = 0; i < AGA_CELLS; i++) copy_down(i, H); }
	else if (part[0] < 256) memset(canvas, 0, AGA_CANVAS);
	for (i = 0; i < m; i++) lay_bitmap(layer[i], part[i]);
	canvas_to_planes();
}
/* ------------------------------------------------------------------ outlines that stand still or go up or down
   For the lines each row of a blur like that is another one, and it needs many copies. So the outline is drawn once, still, and each pixel becomes the sum over those above it, which is exact. It is kept for the
   next pictures and for the other lines of a text that are like it */
#define FALLS 3.f                               /* pixels: from here on one alone is worth it, too */
enum { STILLS = 16, ROOM = 16384, SMOOTH = 3 };        /* a picture of the text that falls in needs up to eight still ones and eight blurred ones */
static struct { Place at; int number, quarter, blur, rows, last; } still[STILLS]; static u8 still_pixels[STILLS][ROOM]; static int turn, made, waits;
INLINE int near(float a, float b) { return __builtin_fabsf(a - b) < .05f; }
INLINE int in_place(const Place *p, const Place *q) { return near(p->x, q->x) && near(p->a, q->a) && near(p->b, q->b) && near(p->c, q->c) && near(p->d, q->d); }
static int left_of(const Shown *s) { return s->x0 < 4 ? 0 : (int)s->x0 - 1 & ~3; }
static int right_of(const Shown *s) { return s->x1 > W - 4 ? W : (int)s->x1 + 5 & ~3; }
static float way_of(const Shown *s) { return s->at[s->places - 1].y - s->at->y; }
static int falls(const Shown *s)
{
	return OUTLINED(s) && s->places < 3 && in_place(s->at, s->at + s->places - 1) && !(s->flags & (ADDS | BITMAP)) && s->y1 - s->y0 < H - 3 && s->x1 > 0 && s->x0 < W && (right_of(s) - left_of(s)) * (s->y1 - s->y0 + 3) <= ROOM;
}
static int apart(const Shown *s, const Shown *t) { return s->x1 <= t->x0 || t->x1 <= s->x0 || s->y1 <= t->y0 || t->y1 <= s->y0; }
/* How much s covers, of 255, from left_of() to right_of(), if the top of its box is so many quarters of a pixel below a row, and it goes down so many rows from there; -1 quarters: any will do. Gives its number
   in still. To draw one takes 0.7 M clocks, so a picture gets one of an outline that is there at another quarter; the other lines take what is there, up to half a row off, and waits says so */
static int still_of(const Shown *s, int quarter, int blur)
{
	const Shown *list; Shown one = *s; Place at = *s->at; u8 *const keep = canvas; static u8 room[AGA_CANVAS] __attribute__((aligned(4)));
	const float high = s->y1 - s->y0 - __builtin_fabsf(way_of(s)); const int x0 = left_of(s), n = right_of(s) - x0; int i, k, from = 0, rows, other = -1; float top;
	turn++;
	for (i = 0; i < STILLS; i++) if (still[i].number == s->number && still[i].blur == blur && in_place(&still[i].at, s->at)) {
		if (quarter < 0 || still[i].quarter == quarter) { still[i].last = turn; return i; }
		other = i;
	}
	if (other >= 0 && !blur && made++) { waits = 1; still[other].last = turn; return other; }
	if (blur) quarter = still[from = still_of(s, quarter, 0)].quarter; else if (quarter < 0) quarter = 0;
	top = quarter * .25f; rows = up(top + high) + 1;
	for (k = 0, i = 1; i < STILLS; i++) if (still[i].last < still[k].last) k = i;
	if (blur) {
		static u32 sum[W], row[W / 4]; static const u32 none[W / 4]; const u32 by = (1 << 24) / blur; const int sharp = rows; int x, y;
		rows += blur;
		COUNT(C_COLUMNS, rows * n);
		for (x = 0; x < n; x++) sum[x] = row[x >> 2] = 0;
#define ROW(y) ((y) >= 0 && (y) < sharp ? still_pixels[from] + (y) * n : (const u8 *)none)
		for (y = 0; y < rows; y++) {
			const u8 *const in = ROW(y), *const out = ROW(y - blur);
			for (x = 0; x < n; x += 4) if (*(const u32 *)(in + x) != *(const u32 *)(out + x)) for (i = x; i < x + 4; i++) ((u8 *)row)[i] = (sum[i] += in[i] - out[i]) * by >> 24;
			memcpy(still_pixels[k] + y * n, row, n);
		}
	} else {
		at.y = least(at.y, at.y + way_of(s)) - s->y0 + top;
		one.at = &at; one.places = 1; one.colour = 0xffffff; one.fade = 1; one.y0 = top; one.y1 = top + high; list = &one;
		canvas = room; lines_draw(&list, 1, 0, FULL, to_bytes); for (i = 0; i < AGA_CELLS; i++) copy_down(i, rows); canvas = keep;
		for (i = 0; i < rows; i++) memcpy(still_pixels[k] + i * n, room + i * W + x0, n);
	}
	still[k].at = *s->at; still[k].number = s->number; still[k].quarter = quarter; still[k].blur = blur; still[k].rows = rows; still[k].last = turn;
	return k;
}
/* and s over the canvas */
static void lay_still(const Shown *s)
{
	const float way = __builtin_fabsf(way_of(s)); const int whole = (int)(way + .5f), fine = down((s->y0 + (whole ? .5f : way * .5f)) * 4 + .5f);          /* .5: the sums begin with a whole row */
	const int k = still_of(s, whole < SMOOTH ? fine & 3 : -1, whole), at = fine - still[k].quarter + 2 >> 2;               /* in a long blur parts of a row are not seen, and all lines of a text are the same */
	const int x0 = left_of(s), n = right_of(s) - x0, rows = still[k].rows, grey = s->colour & 255, full = (int)(s->fade * 258), plain = s->fade == 1 && (grey == 255 || !grey);
	const u32 under = grey ? 0 : 0xffffffff; int x, y, i;
	COUNT(C_SPANS, rows * n);
	for (y = at < 0 ? -at : 0; y < rows && y + at < H; y++) {
		const u8 *const from = still_pixels[k] + y * n; u8 *const to = canvas + (y + at) * W + x0;
		for (x = 0; x < n; x += 4) {
			const u32 c = *(const u32 *)(from + x);
			if (!c) continue;
			if (plain && *(u32 *)(to + x) == under) *(u32 *)(to + x) = c ^ under;           /* the most are like this */
			else for (i = x; i < x + 4; i++) to[i] += (grey - to[i]) * (from[i] * full >> 8) >> 8;
		}
	}
}
/* The picture if some fall. 0: none does, or something of another colour lies over one: with the same colour it does not matter which is above */
static int falling_picture(const Shown *const *s, int n)
{
	enum { MOST = 32 };
	const Shown *fast[MOST], *rest[MANY]; int i, j, m = 0, k = 0, x, y, worth = 0;
	made = waits = 0;
	if (n > MANY) return 0;
	for (i = 0; i < n; i++) {
		if (m < MOST && falls(s[i])) { if (__builtin_fabsf(way_of(s[i])) >= FALLS || m && fast[m - 1]->number == s[i]->number) worth = 1; fast[m++] = s[i]; continue; }
		for (j = 0; j < m; j++) if ((s[i]->colour != fast[j]->colour || s[i]->flags & ADDS) && !apart(s[i], fast[j])) return 0;
		rest[k++] = s[i];
	}
	if (!worth) return 0;
	lines_draw(rest, k, 0, FULL, to_bytes); for (i = 0; i < AGA_CELLS; i++) copy_down(i, H);
	for (i = 0; i < m; i++) lay_still(fast[i]);
	COUNT(C_AREAS, 1);
	for (y = 0; y < H; y++) for (x = 0; x < AGA_CELLS; x++) {
		const u32 *const from = (const u32 *)(canvas + y * W + x * AGA_CELL); const u32 one = *from; u32 d[8], to[8]; const int c = level[one & 255];
		for (i = 1; i < 8 && from[i] == one; i++) ;
		if (i == 8 && (one ^ (one >> 8 | one << 24)) == 0) { for (i = 0; i < DEPTH; i++) to[i] = -(c >> i & 1); put(x, y, to, c, DEPTH); continue; }
		for (i = 0; i < 8; i++) { const u32 p = from[i]; d[i] = level[p >> 24] << 24 | level[p >> 16 & 255] << 16 | level[p >> 8 & 255] << 8 | level[p & 255]; }
#ifdef HOST
		for (i = 0; i < 8; i++) d[i] = __builtin_bswap32(d[i]);
#endif
		planes_of(d, to); put(x, y, to, hash(to, DEPTH), DEPTH);
	}
	return 1;
}
/* Of all that makes a picture; never 0 */
static u32 shapes_hash(int n)
{
	u32 h = n; int i; unsigned k;
	for (i = 0; i < n; i++) {
		const Shown *const s = shown[i]; const u32 *const p = (const u32 *)s->at;
		h = (h ^ s->colour ^ s->number << 8 ^ (u32)(s->fade * 65536) ^ (u32)(s->bend * 65536) << 12 ^ s->flags << 24) * 0x9e3779b1 + (h >> 15);
		for (k = 0; k < s->places * sizeof(Place) / 4; k++) h = (h ^ p[k]) * 0x9e3779b1 + (h >> 15);
	}
	return h | 1;
}
void aga_picture(float time, Buffer *b)
{
	const int n = shapes_at(time); const u32 all = shapes_hash(n); int i, first = 0, last = n; Colour zero = { 0, 0, 0 }, one = { 255, 255, 255 };
	to_ = b; b->longs = 0;
	if (b->shapes == all) return;           /* it stands still */
	b->shapes = all;
	if (shown_others) {
		for (i = 0; i < n; i++) if (shown[i]->flags & BITMAP) { bitmaps_picture(b, i, n); return; }
		if (n && !grey(shown[0]) && shape_hides(shown[0])) zero = colour_of(shown[first++]->colour);            /* what has a colour is all over the picture: then it is another black */
		while (last > first && all_over(shown[last - 1])) last--;               /* what is over all of it at last only changes the colours */
		for (i = last; i < n; i++) {
			const Shown *const s = shown[i]; const Colour c = colour_of(s->colour); const float left = s->flags & ADDS ? 1 : 1 - s->fade;
			zero = colour_mix(zero, left, c, s->fade); one = colour_mix(one, left, c, s->fade);
		}
	}
	depth_is(b, DEPTH); b->bitmaps = 0;
	b->colour[0] = 0; for (i = 1; i < GREYS; i++) b->colour[i] = rgb(colour_mix(zero, 1 - greys[i] / 255.f, one, greys[i] / 255.f));
	if (falling_picture(shown + first, last - first)) { if (waits) b->shapes = 0; return; }
	lines_draw(shown + first, last - first, 0, FULL, to_planes);
	for (i = 0; i < AGA_CELLS; i++) close_(i, H);
}

/* The palette's greys: even steps, but for the two that whole squares have in the film */
static void greys_open(void)
{
	enum { STEPS = GREYS - 2 };
	static const u8 exact[] = { 0x47, 0xb2 }; int i, k;
	for (i = 1; i < GREYS; i++) greys[i] = ((i - 1) * 255 + STEPS / 2) / STEPS;
	for (k = 0; k < 2; k++) greys[1 + (exact[k] * STEPS + 127) / 255] = exact[k];
	for (i = 0, k = 1; i < 256; i++) { while (k < GREYS - 1 && greys[k + 1] - i <= i - greys[k]) k++; level[i] = k; }
}
void aga_buffer(Buffer *b)
{
	int i, y, x;
	greys_open();
	for (y = 0; y < H; y++) for (i = 0; i < 8; i++) for (x = 0; x < AGA_CELLS; x++) b->plane[i][y * b->pitch + x] = 0;
	for (i = 0; i < AGA_CELLS * H; i++) b->was[i] = 0;
	b->bitmaps = b->shapes = 0; b->depth = DEPTH;
}
