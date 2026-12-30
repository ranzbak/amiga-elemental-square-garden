/* The lines of shapes as spans of the engine, and textures added to them: docs/engine.md. A span of the lines is a texture of one colour, white, and the light on it runs evenly from one grey
   to another: so soft edges take no texture */
#include "engine.h"
#include "lines.h"

enum { MODE_BILINEAR = 1, MODE_16BIT = 4, MODE_ADD = 0x40, MODE_MULTIPLY = 0x80, MODE_CLAMP = 0x100 };
enum { MOSTSPANS = 40960, MOSTBANDS = W / COLUMN * H, MOSTAREAS = 256 };

/* Pixels side by side: the light's upper nine bits, how many, and what a pixel adds to the light. It is small because the CPU's cache is: what does not stay in it costs 9 clocks a byte */
typedef u32 Span;
enum { SPAN = 16, N_OF_SPAN = 127 };
/* the same spans for some rows of a column of the lines; at: y * 32 + column */
typedef struct { u16 at, rows, from, n; } Band;
/* a rectangle of a texture, or of white in some colour. u, v at its first pixel, 8.24; rows go down in the texture by dv */
typedef struct { u32 tex; u16 size, mode; u32 colour, light; int u, v, du, dv; s16 x, y, n, rows; } Area;
_Static_assert(MOSTSPANS * sizeof(Span) + MOSTBANDS * sizeof(Band) + MOSTAREAS * sizeof(Area) <= ENGINE_LISTS, "ENGINE_LISTS");
static Span *span; static Band *bands; static Area *area;
static int nspans, nbands, nareas;
static Band *open_[W / COLUMN];                          /* the last one of each column */
static u32 white, at_; static int pitch_;

/* ------------------------------------------------------------------ textures */
/* One for each bitmap, and for each outline that is worth it. An outline is made of tiles, INNER texels from one to the next, for they need the texel after; and if it moves there are more of it, each of
   them has fewer texels along its way than the one before: they are its blur. Each tile is there twice, the second one is what it leaves of what is under it */
enum { MARGIN = 2, LTILE = 9, INNER = (1 << LTILE) - 2, SIZES = 13 };
static const float shrinks[SIZES] = { 1, 1, 1.4142136f, 2, 2.8284271f, 4, 5.6568542f, 8, 11.313708f, 16, 22.627417f, 32, 45.254834f };
/* All but the first are the mean of two texels, and the filter mixes two again: about even blur over the square root of 6 texels. The first one for ways that are shorter than that and half a step more */
INLINE int longer(float way, int k) { return way > (k ? shrinks[k] * 2.9f : 1.6f); }
typedef struct { u8 *tile[SIZES]; s16 sizes, size, down; float w, h, x, y; } Texture;    /* size: 1 << size texels a side; w, h: texels of the first one; down: it goes up and down; x, y: see make_outline */
static Texture *texture;
static void *(*room)(u32 bytes);

/* The engine cuts off the low bits of 565, and the highest grey of the fewer bits is white. So half a step is added to black first, and less and less above it. Twice as much to a photo that fades, for then
   there is another one under it */
enum { ROUND = 3, WHITE = 253 };

/* The colours that a pixel can be: as the engine has them, and how bright. Pixels in DXT1: 4 x 4, the brightest and the darkest, and 3 and 5 eighths between them */
static struct { u16 c, bright; } ink[256];
static void set_ink(int i, int r, int g, int b) { ink[i].c = (r * 31 + 127) / 255 << 11 | (g * 63 + 127) / 255 << 5 | (b * 31 + 127) / 255; ink[i].bright = r + 2 * g + b; }
static void block(u8 *to, const u8 *p)
{
	int i, high = p[0], low = p[0], most, c0, c1; u32 bits = 0;
	for (i = 1; i < 16; i++) { const int v = ink[p[i]].bright; if (v > ink[high].bright) high = p[i]; if (v < ink[low].bright) low = p[i]; }
	c0 = ink[high].c; c1 = ink[low].c; low = ink[low].bright; most = ink[high].bright - low;
	if (c0 != c1) for (i = 16; i--; ) { const int d = 16 * (ink[p[i]].bright - low); bits = bits << 2 | (d >= 8 * most ? d >= 13 * most ? 0 : 2 : d >= 3 * most ? 3 : 1); }
	if (c0 < c1) { const int c = c0; c0 = c1; c1 = c; bits ^= 0x55555555; }
	to[0] = c0; to[1] = c0 >> 8; to[2] = c1; to[3] = c1 >> 8; to[4] = bits; to[5] = bits >> 8; to[6] = bits >> 16; to[7] = bits >> 24;
}
static int size_of(int n) { int k = 5; while (1 << k < n) k++; return k; }
/* fades: a second one that is a bit brighter */
static int make_bitmap(Texture *t, const u8 *shape, int fades)
{
	const u8 *const colours = film + u4(shape), *const pixels = colours + 1024;
	const int w = u2(shape + 4), h = u2(shape + 6); int x, y, i, k; u8 *to;
	t->size = size_of(w > h ? w : h); t->w = w; t->h = h;
	for (k = 0; k <= fades; k++, t->sizes++) {
		for (i = 0; i < 256; i++) {
			const u8 *const c = colours + 4 * i + 1; const int more = k * ROUND * 2, r = c[0] + more, g = c[1] + more, b = c[2] + more;
			set_ink(i, r > 255 ? 255 : r, g > 255 ? 255 : g, b > 255 ? 255 : b);
		}
		if (!(to = t->tile[k] = room((h + 7 >> 2) << t->size + 1))) return 0;
		for (y = 0; y < h + 4; y += 4) for (x = 0; x < 1 << t->size; x += 4, to += 8) if (x < w + 4) {
			u8 p[16];
			for (i = 0; i < 16; i++) { const int a = x + (i & 3), b = y + (i >> 2); p[i] = pixels[(b < h ? b : h - 1) * w + (a < w ? a : w - 1)]; }
			block(to, p);
		}
	}
	return 1;
}
/* A line of an outline as greys, and each fourth one as blocks. mean: of two texels, 1: side by side, 2: one over the other */
static u8 *tile_at, *tile_end; static int mean, tile_y; static u8 tile_line[1 << LTILE];
static void tile_rows(int end)
{
	enum { N = 1 << LTILE };
	static u8 before[N]; static union { u8 at[N]; u32 four[N / 4]; } texels[4]; int x, i, last = 0;
	static u8 line[N];
	if (tile_y == end) return;
	for (x = 0; x < N; x++) { const int v = tile_line[x]; line[x] = mean == 1 ? v + last + 1 >> 1 : v; last = v; }
	for (; tile_y < end && tile_at != tile_end; tile_y++) {
		const int y = tile_y;
		for (x = 0; x < N; x++) {
			const int v = mean == 2 && y ? line[x] + before[x] + 1 >> 1 : line[x];
			texels[y & 3].at[x] = v && v < 255 ? v + ROUND - ((255 - WHITE + ROUND) * v >> 8) : v; before[x] = line[x];
		}
		if ((y & 3) == 3) for (x = 0; x < N; x += 4, tile_at += 8) {
			const u32 one = texels[0].four[x / 4]; u32 p[4];
			for (i = 0; i < 4; i++) p[i] = texels[i].four[x / 4];
			if (one == (one & 255) * 0x01010101 && one == p[1] && one == p[2] && one == p[3]) {        /* most are of one grey, and block() takes long */
				const int c = ink[one & 255].c;
				tile_at[0] = tile_at[2] = c; tile_at[1] = tile_at[3] = c >> 8; tile_at[4] = tile_at[5] = tile_at[6] = tile_at[7] = 0;
			} else block(tile_at, (const u8 *)p);
		}
	}
	tile_y = end;
}
static void to_tile(const Point *p, int x, int y)
{
	int i;
	if (x >= 1 << LTILE) return;
	tile_rows(y);
	for (i = x * PIXEL + PIXEL / 2; i < (x + COLUMN) * PIXEL; i += PIXEL) { while (p[1].x <= i) p++; tile_line[i / PIXEL] = grey_at(p, i) >> 8; }
}
static int make_outline(Texture *t, int number)
{
	static Shown s; static Place p; const Shown *const list = &s;
	const Moves m = shape_moves(number); const float way = most(m.dx, m.dy); int k, i;
	if (m.pictures < 10 || m.w > 8 * W || m.h + 2 * MARGIN > H) return 1;
	for (i = 0; i < 256; i++) set_ink(i, i, i, i);
	t->size = LTILE; t->down = m.dy > m.dx; t->w = m.w; t->h = m.h;
	t->x = m.x - down(m.x); t->y = m.y - down(m.y);         /* the first one is made so far off the texels as it stands off the pixels, and is sharp there */
	s.number = number; s.at = &p; s.flags = OPAQUE; s.colour = 0xffffff; s.places = 1; s.bend = s.fade = 1;
	for (k = 0; k < SIZES && (!k || longer(way, k - 1)); k++, t->sizes++) {
		const float by = 1 / shrinks[k], a = t->down ? t->w : t->w * by, d = t->down ? t->h * by : t->h;
		const int tiles = (up(a) + 2 * MARGIN + INNER - 1) / INNER, rows = up(d) + 2 * MARGIN + 7 >> 2, bytes = rows << LTILE + 1;
		mean = k ? 1 + t->down : 0;
		if (!(t->tile[k] = room(2 * tiles * bytes))) return 0;
		for (i = 0; i < tiles; i++) {
			p.x = MARGIN - i * INNER - (mean == 1 ? .5f : 0) + (k ? 0 : t->x); p.y = MARGIN - (mean == 2 ? .5f : 0) + (k ? 0 : t->y); p.a = a; p.d = d; s.y0 = p.y; s.y1 = s.y0 + d;
			tile_at = t->tile[k] + i * bytes; tile_end = tile_at + bytes; tile_y = 0;
			lines_draw(&list, 1, 0, FULL, to_tile); tile_rows(H);
		}
		for (i = 0; i < tiles * bytes; i += 8) {        /* white less these: the colours change places */
			const u8 *const from = t->tile[k] + i; u8 *const to = t->tile[k] + tiles * bytes + i; int j;
			for (j = 0; j < 4; j++) to[j] = ~from[j ^ 2];
			for (; j < 8; j++) to[j] = from[0] == from[2] && from[1] == from[3] ? 0 : from[j] ^ 0x55;
		}
	}
	return 1;
}

int engine_open(void *lists, void *memory, void *(*big)(u32 bytes))
{
	const u8 *const shape = film + u4(film + 20); const int n = u4(film + 16);
	u8 *const w = big(512); int i;
	span = lists; bands = (Band *)(span + MOSTSPANS); area = (Area *)(bands + MOSTBANDS); texture = memory; room = big;
	if (!w || n * sizeof(Texture) > ENGINE_TEXTURES) return 0;
	for (i = 0; i < 512; i++) w[i] = i & 4 ? 0 : 255;
	white = SEES(w);
	for (i = 0; i < n; i++) texture[i].sizes = 0;
	for (i = 0; i < (int)u4(film + 24); i++) {      /* the bitmaps are the shapes of uses that say so */
		const u8 *const use = film + u4(film + 28) + 20 * i; const int k = u2(use);
		if (u2(use + 2) & BITMAP && !texture[k].sizes && !make_bitmap(texture + k, shape + 8 * k, u2(use + 2) / FADES & 1)) return 0;
	}
	for (i = 0; i < n; i++) if (!texture[i].sizes && u2(shape + 8 * i + 4) && !make_outline(texture + i, i)) return 0;
	return 1;
}

/* ------------------------------------------------------------------ lists */
/* The spans of a column. Greys that are as good as the same are one */
enum { SAME = 3 << 8 };
static void to_spans(const Point *p, int x, int y)
{
	Span *s = span + nspans; const Span *const first = s; const int end = x + COLUMN;
	Band *const b = bands + nbands, **const open = open_ + (x >> LCOLUMN);
	int n = 0, was = 0, change = 0;                 /* the last one: its pixels, light, and what a pixel adds */
	if (nspans + COLUMN > MOSTSPANS) return;
	if (*open) (*open)->rows = y - ((*open)->at >> 5);
	*open = b; b->at = y << 5 | x >> LCOLUMN;
#define PUT() (*s++ = (u32)was << 16 & 0xff800000 | n << SPAN | change & 0xffff)
	for (; x < end; p++) {
		int to = p[1].x + PIXEL / 2 - 1 >> 8, k, v = p->v, step = 0;
		if (to > end) to = end;
		k = to - x;
		if (k <= 0) continue;
		if (v != p[1].v) {
			const int by = steep(p[1].v - v, p[1].x - p->x);
			v += by * (x * PIXEL + PIXEL / 2 - p->x) >> 14;
			if (k > 1) step = by + 32 >> 6;
		}
		if (n && !change && !step && v - was < SAME && was - v < SAME) n += k;
		else if (n == 1 && k == 1) { change = v - was; n = 2; }         /* any two pixels are even */
		else { if (n) PUT(); was = v; n = k; change = step; }
		x = to;
	}
	PUT();
#undef PUT
	b->from = nspans; b->n = s - first; nspans = s - span; nbands++;
	COUNT(C_SPANS, b->n); COUNT(C_COLUMNS, 1);
}
/* A texture with its texel u, v (its middle) at the first pixel's middle; all in texels. light: 0 to 1. rows, n: may be off the picture */
static void add_area(u32 tex, int size, int mode, u32 colour, float light, int x, int y, int n, int rows, float u, float v, float du, float dv)
{
	Area *const a = area + nareas; const float one = 1 << 24 - size; const int l = (int)(light * 255 + .5f);
	if (x < 0) { u -= x * du; n += x; x = 0; }
	if (y < 0) { v -= y * dv; rows += y; y = 0; }
	if (n > W - x) n = W - x;
	if (rows > H - y) rows = H - y;
	if (n <= 0 || rows <= 0 || !l || nareas == MOSTAREAS) return;
	a->tex = tex; a->size = size; a->mode = mode; a->colour = colour; a->light = (u32)l << 24;
	a->u = (int)(u * one); a->v = (int)(v * one); a->du = (int)(du * one); a->dv = (int)(dv * one); a->x = x; a->y = y; a->n = n; a->rows = rows;
	nareas++; COUNT(C_AREAS, 1);
}
static void add_bitmap(const Shown *s, const Texture *t, int mode, float light)
{
	const Place *const p = s->at; const int x = down(p->x + .5f), y = down(p->y + .5f); const float du = t->w / p->a, dv = t->h / p->d;
	add_area(SEES(t->tile[light < 1 && t->sizes > 1]), t->size, MODE_BILINEAR | mode, 0xffffff, light, x, y, down(p->x + p->a + .5f) - x, down(p->y + p->d + .5f) - y, (x + .5f - p->x) * du - .5f, (y + .5f - p->y) * dv - .5f, du, dv);
}
/* The outline on its way from px, py to qx, qy, whose blur is one of its sizes. under: 1: so much of what is there is taken away first */
static void add_way(const Texture *t, float px, float py, float qx, float qy, float light, int under)
{
	const float way = __builtin_fabsf(t->down ? qy - py : qx - px);
	float x = (px + qx) * .5f, y = (py + qy) * .5f, du = 1, dv = 1, w, h, v; int k = 0, i, x1, y0, y1, bytes, tiles, from, to;
	while (k + 1 < t->sizes && longer(way, k)) k++;
	if (t->down) dv = 1 / shrinks[k]; else du = 1 / shrinks[k];
	w = t->w * du; h = t->h * dv; bytes = (up(h) + 2 * MARGIN + 7 >> 2) << LTILE + 1; tiles = (up(w) + 2 * MARGIN + INNER - 1) / INNER;
	if (!k) { x -= t->x; y -= t->y; w++; h++; }
	x1 = down(x + (w + .5f) / du - .5f) + 1; y0 = up(y - .5f / dv - .5f); y1 = down(y + (h + .5f) / dv - .5f) + 1; v = (y0 + .5f - y) * dv + MARGIN - .5f;
	for (i = 0, from = up(x - .5f / du - .5f); from < x1 && from < W; from = to, i++) {
		const float u = (from + .5f - x) * du + MARGIN - .5f - i * INNER; const u8 *const tile = t->tile[k] + i * bytes;
		to = up(x - .5f + ((i + 1) * INNER - MARGIN + .5f) / du); if (to > x1) to = x1;
		if (to <= 0) continue;
		if (under) add_area(SEES(tile + tiles * bytes), LTILE, MODE_BILINEAR | MODE_MULTIPLY, 0xffffff, 1, from, y0, to - from, y1 - y0, u, v, du, dv);
		add_area(SEES(tile), LTILE, MODE_BILINEAR | MODE_ADD, 0xffffff, light, from, y0, to - from, y1 - y0, u, v, du, dv);
	}
}
static void add_outline(const Shown *s, const Texture *t, float light, int under)
{
	const Place *p = s->at, *const last = p + s->places - 1; int i;
	if (under || p == last) { add_way(t, p->x, p->y, last->x, last->y, light, under); return; }
	for (i = 0; p != last; p++, i++) {              /* the halves of a way together are more even than its blur in one */
		const float part = light * (i ? 1 - s->bend : s->bend) * .5f, x = (p->x + p[1].x) * .5f, y = (p->y + p[1].y) * .5f;
		add_way(t, p->x, p->y, x, y, part, 0); add_way(t, x, y, p[1].x, p[1].y, part, 0);
	}
}
static int all_over(const Shown *a) { return a->upright && a->places == 1 && a->x0 <= 0 && a->x1 >= W && a->y0 <= 0 && a->y1 >= H; }
static int meet(const Shown *a, const Shown *b) { return a->x0 < b->x1 && a->x1 > b->x0 && a->y0 < b->y1 && a->y1 > b->y0; }

/* it stands upright in the size that its texture has */
static int fits(const Shown *s, const Texture *t)
{
	int i;
	for (i = 0; i < s->places; i++) { const Place *const p = s->at + i; if (p->b || p->c || __builtin_fabsf(p->a - t->w) + __builtin_fabsf(p->d - t->h) > .2f) return 0; }
	return 1;
}
INLINE int grey(const Shown *s) { return !((s->colour >> 8 ^ s->colour) & 0xffff); }
/* How an outline can be a texture over the lines, 0: it cannot. ADDED: to black. OVER: so much of what is there is taken away first. What lies over it but is in the lines comes too early: that is as good
   if both are white or both are black, and what is all over the picture changes the texture's light */
enum { ADDED = 1, OVER };
static int as_texture(int k, int n)
{
	const Shown *const s = shown[k]; const Texture *const t = texture + s->number; const int black = !s->colour; int i, way = black ? OVER : ADDED;
	if (!t->sizes || s->flags & BITMAP || !black && s->colour != 0xffffff || !fits(s, t)) return 0;
	for (i = 0; i < n; i++) {
		const Shown *const a = shown[i];
		if (i == k || !meet(a, s) || !black && a->flags & ADDS) continue;
		if (i < k) { if (a->colour && !(s->flags & ADDS) && (s->fade == 1 || a->colour != 0xffffff || a->fade < 1)) way = OVER; continue; }
		if (all_over(a) || !grey(a) || as_texture(i, n)) continue;
		if (a->colour != s->colour || a->flags & (ADDS | BITMAP)) return 0;
		way = OVER;
	}
	return way == OVER && (s->fade < 1 || s->flags & ADDS) ? 0 : way;
}
/* The shapes are lines, and what is a texture or has a colour is drawn over them. shortcut: no line lies over a bitmap or a colour but one that is all over the picture, and what has a colour is a whole
   rectangle; make check sees it if a film has others */
/* the end of the city is all that takes more than 1/20 s with all its shapes: what stands out less than two pixels of white on black is left out */
static const Limit limits[] = {
#ifndef EXACT
	{ 2968, 3008, 14 },
#endif
	{ 0 } };
void engine_picture(float time, u32 at, int pitch)
{
	static const Shown *list[MOSTSHOWN]; static struct { const Shown *s; float share, zero; int way; } over[MOSTSHOWN];     /* what is all over the picture makes zero of black, and share more than that of white */
	const int n = (shapes_limits = limits, shapes_at(time)), bare = n && shape_hides(*shown) && ((*shown)->flags & BITMAP || !grey(*shown));
	int i, j, nlist = shown_others ? 0 : n, nover = 0, black = ROUND << 8, bright = WHITE << 8;
	at_ = at; pitch_ = pitch; nspans = nbands = nareas = 0;
	for (i = nlist; i < n; i++) {
		const Shown *const s = shown[i]; const int picture = s->flags & BITMAP, way = OUTLINED(s) ? as_texture(i, n) : 0, is_over = !grey(s) || picture || way;
		if (picture ? s->fade < 1 : !is_over && !(s->flags & ADDS) && s->fade < 1 && all_over(s)) {              /* what is there fades by as much */
			for (j = 0; j < nover; j++) { over[j].share *= 1 - s->fade; over[j].zero *= 1 - s->fade; if (!picture && s->colour) over[j].zero += s->fade * (s->colour & 255) / 255; }
			if (picture && !bare) list[nlist++] = s;
		}
		if (is_over) { over[nover].s = s; over[nover].share = s->fade; over[nover].zero = 0; over[nover++].way = way; } else list[nlist++] = s;
	}
	for (i = 0; i < W / COLUMN; i++) open_[i] = 0;
	/* what is over all of the lines at last only changes their greys */
	for (; shown_others && nlist && all_over(list[nlist - 1]) && list[nlist - 1]->fade < 1 && !(list[nlist - 1]->flags & ADDS); nlist--) {
		const Shown *const s = list[nlist - 1]; const float to = (ROUND << 8) + (s->colour & 255) * ((WHITE - ROUND << 8) / 255.f);
		black += (int)((to - black) * s->fade); bright += (int)((to - bright) * s->fade);
	}
	if (!bare) lines_draw(shown_others ? list : shown, nlist, black, bright, to_spans);
	for (i = 0; i < W / COLUMN; i++) if (open_[i]) open_[i]->rows = H - (open_[i]->at >> 5);
	for (i = 0; i < nover; i++) {
		const Shown *const s = over[i].s; const Texture *const t = texture + s->number; const int mode = s->fade < 1 || s->flags & ADDS ? MODE_ADD : 0; const float share = over[i].share;
		if (s->flags & BITMAP) add_bitmap(s, t, mode, share);
		else if (!grey(s)) add_area(white, 5, mode, s->colour, share, down(s->x0 + .5f), down(s->y0 + .5f), down(s->x1 + .5f) - down(s->x0 + .5f), down(s->y1 + .5f) - down(s->y0 + .5f), 0, 0, 0, 0);
		else add_outline(s, t, over[i].way == ADDED ? share : over[i].zero + (s->colour ? share : 0), over[i].way == OVER);
	}
}

/* ------------------------------------------------------------------ the engine */
#ifdef HOST
#include "../tools/honig/model.h"
u8 *seen_mem;
float engine_clocks; int engine_spans, engine_pixels;
static mag engine;
#define ML(r, v) mag_write(&engine, 0xdff200 + (r), v, 4)
#define MW(r, v) mag_write(&engine, 0xdff200 + (r), v, 2)
#define STATUS 0
/* Clocks of a span, measured on the board (Masagin, docs/board.md, CardCost). One colour: a line through its figures, and on below 8 pixels, where nothing was measured. Textures: 1.4 a pixel copied with
   half a texel to it, 1.6 with one, and .4 more if they are added; 16 for the registers */
static void count(int n, float texels, int adds)
{
	static const float at[5][2] = { { 0, 17.1f }, { 8, 24.2f }, { 32, 45.4f }, { 128, 174.7f }, { 640, 869 } };
	int i = 0;
	while (i < 3 && n > at[i + 1][0]) i++;
	if (texels) engine_clocks += 16 + n * (1.2f + .4f * (texels < .5f ? .5f : texels) + (adds ? .4f : 0));
	else engine_clocks += at[i][1] + (n - at[i][0]) * (at[i + 1][1] - at[i][1]) / (at[i + 1][0] - at[i][0]) + (adds ? .4f * n : 0);
	engine_spans++; engine_pixels += n;
}
#else
#define ML(r, v) (*(volatile u32 *)(0xdff200 + (r)) = (v))
#define MW(r, v) (*(volatile u16 *)(0xdff200 + (r)) = (v))
#define STATUS (*(volatile u16 *)0xdff264)
#define count(n, texels, adds) ((void)0)
#endif
/* While the engine works each store to memory goes all the way there, and the next job waits for it: so nothing is stored here but registers (tools/enginecheck.py looks) */
__attribute__((noinline)) int engine_run(void)
{
	const Band *b = bands, *const last_band = b + nbands; const Area *a = area, *const last_area = a + nareas;
	const u32 at = at_; const int pitch = pitch_;
	int n = 4000000;                                /* looks at the engine: 0.3 s at least, and a picture takes it 0.03 */
#ifdef HOST
	engine.mem = seen_mem; engine.base = SEEN_AT; engine.bytes = SEEN_BYTES;
	engine_clocks = engine_spans = engine_pixels = 0;
#endif
	MW(0x66, 2); ML(0x68, 0); ML(0x6c, 0);
	ML(0x50, white); ML(0x60, 5 << 16 | MODE_16BIT | MODE_CLAMP); ML(0x84, 0xffffff); ML(0x70, 0); ML(0x74, 0); ML(0x78, 0); ML(0x7c, 0);
	for (; b != last_band; b++) {
		const Span *const first = span + b->from, *const last = first + b->n, *s;
		u32 row = at + (b->at >> 5) * pitch + 2 * COLUMN * (b->at & 31); int rows = b->rows;
		do {
			u32 to = row;
			s = first;
			do { const u32 l = *s; const int len = l >> SPAN & N_OF_SPAN; ML(0x54, to); ML(0x80, l); MW(0x5e, len); count(len, 0, 0); to += 2 * len; } while (++s != last);
			row += pitch;
		} while (--rows);
	}
	for (; a != last_area; a++) {
		u32 row = at + a->y * pitch + 2 * a->x; int rows = a->rows, v = a->v; const int dv = a->dv, u = a->u, len = a->n;
		ML(0x50, a->tex); ML(0x60, (u32)a->size << 16 | MODE_16BIT | MODE_CLAMP | a->mode); ML(0x84, a->colour); ML(0x80, a->light); ML(0x78, a->du); ML(0x7c, 0);
		do { ML(0x54, row); ML(0x70, u); ML(0x74, v); MW(0x5e, len); count(len, a->tex == white ? 0 : a->du / (float)(1 << 24 - a->size), a->mode & (MODE_ADD | MODE_MULTIPLY)); row += pitch; v += dv; } while (--rows);
	}
	while (STATUS & 1) if (!--n) return 0;
	return 1;
}
