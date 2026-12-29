/* The lines of shapes as spans of the engine. A span is a texture of one colour, white, and the light on it runs evenly from one grey to another: so soft edges take no texture */
#include "engine.h"
#include "lines.h"

enum { MODE_BILINEAR = 1, MODE_16BIT = 4, MODE_ADD = 0x40, MODE_MULTIPLY = 0x80, MODE_CLAMP = 0x100 };
enum { MOSTSPANS = 100000, MOSTJOBS = 4096 };

/* pixels side by side: bytes from the row's first pixel, how many, light and what a pixel adds to it */
typedef struct { u16 x, n; u32 light; } Span;
/* the same spans for some rows */
typedef struct { u16 y, rows; int from, n; u32 mode, colour; } Job;
_Static_assert(sizeof(Span) == 8 && MOSTSPANS * 8 + MOSTJOBS * sizeof(Job) <= ENGINE_LISTS, "ENGINE_LISTS");
static Span *span; static Job *job;
static int nspans, njobs, below; static u32 colour, white;
static u32 at_; static int pitch_;

int engine_open(void *lists, void *(*big)(u32 bytes))
{
	u8 *const w = big(512); int i;
	span = lists; job = (Job *)(span + MOSTSPANS);
	if (!w) return 0;
	for (i = 0; i < 512; i++) w[i] = i & 4 ? 0 : 255;
	white = SEES(w);
	return 1;
}

/* ------------------------------------------------------------------ lists */
enum { COPY, MULTIPLY, ADD };
static const u16 modes[3] = { 0, MODE_MULTIPLY, MODE_ADD };
/* The spans of a line. The engine cuts off the low bits, so half of them is added */
enum { ROUND = 3 << 8, SAME = 3 << 8 };
INLINE u32 light(int from, int step) { return (u32)from << 16 | (step & 0xffff); }
static void spans(const Point *p, int y, int rows, int how)
{
	Span *s = span + nspans; const Span *const first = s;
	Job *const j = job + njobs;
	int x = 0, last = 0, flat = 0;                  /* last, flat: the grey of the span before, and if all of it has it */
	if (nspans + 2 * W > MOSTSPANS || njobs == MOSTJOBS) return;
	while (p[1].x <= PIXEL / 2) p++;
	for (; x < W; p++) {
		int end = (p[1].x + PIXEL / 2 - 1) >> 8, a, b, n, v, step;
		if (end > W) end = W;
		n = end - x;
		if (n <= 0) continue;
		if (how == MULTIPLY) { a = p->under; b = p[1].under; } else { a = p->v; b = p[1].v; }
		if (how != COPY && !p->under == !p[1].under && !p->under) goto none;    /* the copy did it */
		if (how == COPY && below && (p->under || p[1].under)) goto none;
		if (how == MULTIPLY ? a == FULL && b == FULL : how == ADD ? !(a | b) : 0) goto none;
		v = a; step = 0;
		if (a != b) {
			const float by = (float)(b - a) / (float)(p[1].x - p->x);
			v += (int)(by * (float)(x * PIXEL + PIXEL / 2 - p->x));
			if (n > 1) step = (int)(by * PIXEL);
		}
		if (how != MULTIPLY || v < FULL - ROUND) v += ROUND;
		if (v > FULL) v = FULL;
		if (step && v + step * (n - 1) > 0xffff) v = 0xffff - step * (n - 1) < 0 ? 0 : 0xffff - step * (n - 1);
		if (flat && !step && v - last < SAME && last - v < SAME && s[-1].x + 2 * s[-1].n == 2 * x) s[-1].n += n;
		else if (n == 1 && s != first && s[-1].n == 1 && s[-1].x + 2 == 2 * x) { s[-1].n = 2; s[-1].light |= (v - last) & 0xffff; flat = 0; }
		else { s->x = 2 * x; s->n = n; s->light = light(v, step); s++; last = v; flat = !step; }
	none:   x = end;
	}
	if (s == first) return;
	j->y = y; j->rows = rows; j->from = nspans; j->n = s - first; j->mode = modes[how]; j->colour = colour;
	njobs++; nspans = s - span;
}
static void band(const Point *p, int n, int y, int rows)
{
	(void)n;
	spans(p, y, rows, COPY);
	if (below) { spans(p, y, rows, MULTIPLY); spans(p, y, rows, ADD); }
}

void engine_picture(float time, u32 at, int pitch)
{
	const int n = shapes_at(time);
	at_ = at; pitch_ = pitch; nspans = njobs = 0;
	colour = 0xffffff; below = 0;
	lines_draw(shown, n, 0, band);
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
/* Clocks of a span, measured on the board (Masagin, docs/board.md, CardCost). Below 8 pixels, and for what a short span that mixes takes more, nothing was measured: the same line goes on */
static void count(int n, float pixel, int mixes)
{
	static const float at[5][2] = { { 0, 17.1f }, { 8, 24.2f }, { 32, 45.4f }, { 128, 174.7f }, { 640, 869 } };
	int i = 0;
	while (i < 3 && n > at[i + 1][0]) i++;
	engine_clocks += at[i][1] + (n - at[i][0]) * (at[i + 1][1] - at[i][1]) / (at[i + 1][0] - at[i][0]) + n * (pixel + (mixes ? .4f : 0));
	engine_spans++; engine_pixels += n;
}
#else
#define ML(r, v) (*(volatile u32 *)(0xdff200 + (r)) = (v))
#define MW(r, v) (*(volatile u16 *)(0xdff200 + (r)) = (v))
#define STATUS (*(volatile u16 *)0xdff264)
#define count(n, pixel, mixes) ((void)0)
#endif
/* While the engine works each store to memory goes all the way there, and the next job waits for it: so nothing is stored here but registers (tools/enginecheck.py looks) */
__attribute__((noinline)) int engine_run(void)
{
	const Job *j = job, *const end = job + njobs;
	int n = 4000000;                                /* looks at the engine: 0.3 s at least, and a picture takes it 0.03 */
#ifdef HOST
	engine.mem = seen_mem; engine.base = SEEN_AT; engine.bytes = SEEN_BYTES;
	engine_clocks = engine_spans = engine_pixels = 0;
#endif
	MW(0x66, 2); ML(0x68, 0); ML(0x6c, 0);
	for (; j != end; j++) {
		const Span *const first = span + j->from, *const last = first + j->n, *s;
		u32 row = at_ + j->y * pitch_; int rows = j->rows; const int pitch = pitch_;
		ML(0x50, white); ML(0x60, 5 << 16 | MODE_16BIT | MODE_CLAMP | j->mode); ML(0x84, j->colour); ML(0x70, 0); ML(0x74, 0); ML(0x78, 0); ML(0x7c, 0);
		do {
			s = first;
			do { ML(0x54, row + s->x); ML(0x80, s->light); MW(0x5e, s->n); count(s->n, 0, j->mode != 0); } while (++s != last);
			row += pitch;
		} while (--rows);
	}
	while (STATUS & 1) if (!--n) return 0;
	return 1;
}
