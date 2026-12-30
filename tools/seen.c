/* seen squares.dat seen.dat : in which pictures each use makes a difference, and how much it stands out. The player takes seen.dat behind squares.dat (src/shapes.c); without it it draws all.
   Each picture is looked at at some moments up to the next one, with the film's strobes and without them, for the player may leave them out. A use counts if at one of them it has a pixel, soft edges
   included, that nothing opaque hides and that has another colour without it: from the back to the front, without the ones that do not count. It is decided for all moments at once, for what one
   leaves out can be what another one hides.
   In a picture with many shapes the faint ones do not count: the player does not draw them anyway.
   Its level is 8 * log2(1 + its pixels times contrast), that is 0 to 143: the most of a run of pictures, and of the runs next to it, so that nothing goes on and off for being small. Small ones side by
   side stand out together: the ones that stand out no more than it does, in its field of 40 x 40 pixels, count for a quarter. */
#include "../src/shapes.c"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MOMENTS = 4, FIELD = 40, NEAR_RUN = 60, MOVED = 8, MIXED = 0x1000000, KEPT = 255, EDGE = 64 };
static const float moment[MOMENTS] = { 0, .33f, .66f, .99f };
typedef struct { Shown s; Place at[3]; int use, there; } Item;
static Item item[MOMENTS][MOSTSHOWN];
/* a canvas for each moment with the strobes and without: the last opaque one at each pixel; its colour, or MIXED, and about which grey that is */
static struct { s16 top[H][W]; int colour[H][W]; float grey[H][W]; } canvas[MOMENTS][2];
static u8 *strobe, *level;              /* level: for each picture and use, 0: makes no difference */

static float way(const Shown *s) { return s->places < 2 ? 0 : most(far_(s->at, s->at + 1), s->places > 2 ? far_(s->at + 1, s->at + 2) : 0); }
/* 2: the pixel is inside it all the time, with half a pixel to spare; 0: outside, or it is too quick to say; else 1 */
static int inside(const Shown *s, int x, int y, float moved)
{
	int i, k, in = 2, out = 15;
	const float spare = 1.2f + (s->upright ? 0 : moved * .5f);
	if (s->number && !(s->flags & BITMAP)) return 1;
	if (s->upright) {
		for (i = 0; i < s->places; i++) { const Place *const p = s->at + i; if (x - .5f < p->x && p->x > 0 || y < p->y && p->y > 0 || x + 1.5f > p->x + p->a && p->x + p->a < W || y + 1 > p->y + p->d && p->y + p->d < H) return 1; }
		return 2;
	}
	if (moved > MOVED) return 1;
	for (i = 0; i < s->places; i++) {
		const Place *const p = s->at + i; const float area = p->a * p->d - p->b * p->c, one = fabsf(area), X = x + .5f - p->x, Y = y + .5f - p->y, sign = area < 0 ? -1 : 1;
		const float u = sign * (X * p->d - Y * p->c), v = sign * (Y * p->a - X * p->b), across = spare * hypotf(p->c, p->d), down_ = spare * hypotf(p->a, p->b);
		const float far[4] = { u + across, one - u + across, v + down_, one - v + down_ }, near_[4] = { u - across, one - u - across, v - down_, one - v - down_ };
		for (k = 0; k < 4; k++) { if (far[k] >= 0) out &= ~(1 << k); if (near_[k] < 0) in = 1; }
	}
	return out ? 0 : in;
}
#define PIXELS(s) for (y = within_(down((s)->y0 + .001f), H); y < within_(up((s)->y1 - .001f), H); y++) for (x = within_(down((s)->x0 - .5f), W); x < within_(up((s)->x1 + .5f), W); x++)
static int within_(int i, int end) { return i < 0 ? 0 : i > end ? end : i; }

/* one use at one moment on one canvas: how much stands out, 0: nothing; paint: it goes on it, where it is hidden, too, for what hides it may not count */
static float draw(int m, int calm, int i, int paint)
{
	const Shown *const s = &item[m][i].s; const int flat = s->fade == 1 && !(s->flags & (ADDS | BITMAP)), colour = s->flags & BITMAP ? MIXED : s->colour; const float moved = way(s);
	const float grey = s->flags & BITMAP ? 128 : ((colour >> 16 & 255) + (colour >> 8 & 255) + (colour & 255)) / 3.f;
	float stands_out = 0, share = 1; int x, y, any = 0;
	const int whole = !moved && !s->number && s->x1 - s->x0 >= 2 && s->y1 - s->y0 >= 2;        /* its edges alone do not count if they change little: they lie on those of one like it */
	if (moved) {            /* what it covers, over all the pixels that it meets */
		const Place *const p = s->at; const float box = (s->x1 - s->x0) * (s->y1 - s->y0); share = least(1, fabsf(p->a * p->d - p->b * p->c) / most(box, 1));
	}
	PIXELS(s) {
		int *const c = &canvas[m][calm].colour[y][x]; float *const g = &canvas[m][calm].grey[y][x], part, change; int in;
		if (!paint && canvas[m][calm].top[y][x] > i || *c == colour && colour != MIXED && !(s->flags & ADDS)) continue;
		if (!(in = inside(s, x, y, moved))) continue;
		part = s->fade * (in == 2 ? 1 : moved ? share : !s->upright ? .5f : most(0, least(x + 1, s->x1) - most(x, s->x0)) * most(0, least(y + 1, s->y1) - most(y, s->y0)));
		change = part * (s->flags & BITMAP || colour & 0xffff ^ colour >> 8 ? most(128, fabsf(grey - *g)) : s->flags & ADDS ? grey : fabsf(grey - *g));
		if (in == 2 || !whole || change > EDGE) any = 1;
		stands_out += change / 255;
		if (!paint) continue;
		*g = s->flags & ADDS ? least(255, *g + grey * part) : *g + (grey - *g) * part;
		*c = in == 2 && flat ? colour : MIXED;
	}
	return any ? stands_out + 1e-6f : 0;
}
static void look_at(int p)
{
	static struct { float x, y, much; } out[MOSTSHOWN];
	int m, i, j, calm, x, y, n = 0, still = 1, moments, all = 0;
	for (m = 0; m < MOMENTS; m++) {
		const int many = shapes_at(p + moment[m]) > MANY; n = nactive;
		for (i = 0; i < n; i++) {
			Item *const t = item[m] + i; const Slot *const a = slot + active[i].slot;
			t->s = a->s; t->use = active[i].use; t->there = a->s.seen && !(many && shape_faint(&a->s));
			memcpy(t->at, a->s.at, a->s.places * sizeof(Place)); t->s.at = t->at;
			if (m && (a->s.places != item[0][i].s.places || a->s.fade != item[0][i].s.fade || memcmp(t->at, item[0][i].at, a->s.places * sizeof(Place)))) still = 0;
			all |= a->s.number == SIXTY;            /* the player draws over this one what the file does not know */
		}
	}
	moments = still ? 1 : MOMENTS;
	for (m = 0; m < moments; m++) for (calm = 0; calm < 2; calm++) {
		memset(&canvas[m][calm], 0, sizeof canvas[m][calm]); memset(canvas[m][calm].top, -1, sizeof canvas[m][calm].top);
		for (i = 0; i < n; i++) {
			const Shown *const s = &item[m][i].s; const float moved = way(s);
			if (!item[m][i].there || s->number && !(s->flags & BITMAP) || s->fade < 1 || s->flags & ADDS || calm && strobe[item[m][i].use]) continue;
			PIXELS(s) if (inside(s, x, y, moved) == 2) canvas[m][calm].top[y][x] = i;
		}
	}
	for (i = 0; i < n; i++) {
		const int use = item[0][i].use, own = strobe[use]; float much = 0;
		for (m = 0; m < moments; m++) for (calm = 0; calm < 2 - own; calm++) if (item[m][i].there) much = most(much, draw(m, calm, i, 0));
		if (all || own) much = 1e9f;
		out[i].much = much; out[i].x = (item[0][i].s.x0 + item[0][i].s.x1) / 2; out[i].y = (item[0][i].s.y0 + item[0][i].s.y1) / 2;
		if (much > 0) for (m = 0; m < moments; m++) for (calm = 0; calm < 2 - own; calm++) if (item[m][i].there) draw(m, calm, i, 1);
	}
	for (i = 0; i < n; i++) if (out[i].much > 0) {
		float sum = 0; int l;
		for (j = 0; j < n; j++) if (out[j].much <= out[i].much && fabsf(out[j].x - out[i].x) < FIELD / 2 && fabsf(out[j].y - out[i].y) < FIELD / 2) sum += out[j].much;
		l = out[i].much > 1e8f ? KEPT : 1 + (int)(8 * log2f(1 + most(out[i].much, sum / 4)));
		level[p * nuses + item[0][i].use] = l;
	}
}
static void put2(FILE *f, int v) { fputc(v >> 8, f); fputc(v & 255, f); }

int main(int n, char **v)
{
	FILE *f = n > 2 ? fopen(v[1], "rb") : 0;
	long size; u8 *dat, *calm; int i, p, count = 0;
	if (!f) return fprintf(stderr, "seen squares.dat seen.dat\n"), 1;
	fseek(f, 0, SEEK_END); size = ftell(f); rewind(f); dat = malloc(size); calm = malloc(size);
	if (fread(dat, 1, size, f) != (size_t)size || !shapes_open(memcpy(calm, dat, size), size)) return fprintf(stderr, "not the file\n"), 1;
	fclose(f);
	strobe = calloc(nuses, 1); level = calloc(film_pictures, nuses);
	shapes_calm(); for (i = 0; i < nuses; i++) strobe[i] = !u2(uses + 20 * i + 10);
	shapes_open(dat, size); for (i = 0; i < nuses; i++) strobe[i] = strobe[i] && u2(uses + 20 * i + 10);
	for (p = 0; p < film_pictures; p++) look_at(p);
	if (!(f = fopen(v[2], "wb"))) return perror(v[2]), 1;
	fwrite("ESGV", 1, 4, f); put2(f, size >> 16); put2(f, size & 65535); put2(f, 0); put2(f, 0);
	for (p = 0; p < film_pictures; p++) for (i = 0; i < nuses; i++) {               /* in the order of their beginnings, then back to front */
#define LEVEL(p) level[(p) * nuses + i]
		if (LEVEL(p) && !(p && LEVEL(p - 1))) {
			const u8 *const use = uses + 20 * i, *node = film + u4(use + 12); int end = p, q, most_ = 0, nodes_ = 0;
			while (end < film_pictures && LEVEL(end)) end++;
			for (q = p - NEAR_RUN; q < end + NEAR_RUN; q++) if (q >= 0 && q < film_pictures && LEVEL(q) > most_) most_ = LEVEL(q);
			for (; u2(node + 2) && (int)(u2(node) + u2(node + 2)) <= p; nodes_++) node += node_size(u2(use + 2));
			put2(f, p); put2(f, end - p); put2(f, i); put2(f, nodes_); put2(f, most_); count++;
		}
	}
	fseek(f, 8, SEEK_SET); put2(f, count >> 16); put2(f, count);
	return fclose(f) ? perror(v[2]), 1 : (printf("%d uses, %d runs, %d bytes\n", nuses, count, 12 + RUN * count), 0);
}
