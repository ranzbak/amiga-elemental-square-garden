/* The film's shapes at a time, from squares.dat (docs/data.md). Both ways to draw share this: the 3D engine and the CPU */
#pragma once
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef short s16;
#define INLINE static inline __attribute__((always_inline))

#ifndef WIDTH                           /* src/aga.c has all of this once more, half as wide */
#define WIDTH 640
#endif
enum { W = WIDTH, H = WIDTH * 9 / 16, MOSTSHOWN = 1024 };
enum { UPRIGHT = 1, OPAQUE = 2, BLUR = 4, FADES = 8, TURNS = 16, ADDS = 32, BITMAP = 64, BENT = 128 };

INLINE float least(float a, float b) { return a < b ? a : b; }
INLINE float most(float a, float b) { return a > b ? a : b; }
INLINE float length(float x, float y) { return __builtin_fabsf(x) + __builtin_fabsf(y); }
INLINE int down(float x) { const int i = (int)x; return i - (i > x); }  /* the whole number below it */
INLINE int up(float x) { return -down(-x); }

/* the file is big endian */
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
INLINE u32 u4(const u8 *p) { return *(const u32 *)p; }
INLINE u32 u2(const u8 *p) { return *(const u16 *)p; }
#else
INLINE u32 u2(const u8 *p) { return p[0] << 8 | p[1]; }
INLINE u32 u4(const u8 *p) { return u2(p) << 16 | u2(p + 2); }
#endif

/* Where a shape is: its point (u, v) of 0..1 is at x + a * u + c * v, y + b * u + d * v, in pixels of the picture */
typedef struct { float x, y, a, d, b, c; } Place;
typedef struct {
	const Place *at;                /* where it is when the shutter opens, bends and closes: one place if it does not move */
	u32 colour;
	float fade, bend;               /* opacity; with 3 places: the part of the time before the second one */
	float x0, x1, y0, y1;           /* the box around all of them */
	u16 number, until;              /* of the shape; until: for shapes.c alone, as seen: it stays as it is up to this picture */
	u8 flags, places, upright, seen;        /* the use's flags; upright: a square or a bitmap that stands upright at all its places, a and d not negative; seen: 0, 1, 2: it hides all that is before it */
} Shown;
/* a shape in the file: its offset, contours, points. The first one is the square, all others that are no bitmaps are outlines */
#define SHAPE(s) (film + u4(film + 20) + 8 * (s)->number)
#define OUTLINED(s) (s)->number
extern const Shown *const *shown;       /* what can be seen, back to front */
extern int shown_bent, shown_others;    /* how many of them have 3 places; are not just squares in a grey, or fade over all of the picture */

extern const u8 *film;                  /* squares.dat */
extern int film_pictures;
enum { RUN = 10 };                      /* bytes of a run in seen.dat */
/* What stands out less than level is not drawn if it is there in one of these pictures; and then in none of its run, so that nothing goes on and off. Levels: tools/seen.c, 1 to 255. The last one of a list is empty */
typedef struct { u16 from, to, level; } Limit;
extern const Limit *shapes_limits;      /* 0: all is drawn that makes a difference */
int shapes_open(const void *dat, u32 size);     /* 0: this is not the file. seen.dat may lie right behind it: size is that of both */
void shapes_calm(void);                 /* after that, without the film's strobes: changes the file in memory */
void shapes_fifty(void);                /* after that the 60 of "60 FPS version" is crossed out, and 50 is written beside it */
int shapes_at(float time);              /* what is there at this time, in 1/60 s: gives how many in shown */
int shape_hides(const Shown *s);        /* nothing under it can be seen */
int shape_covers(const Shown *s, const Shown *under);        /* nor anything of that one */
enum { MANY = 64 };                     /* with more shapes than that there is no time for all that can be seen */
int shape_faint(const Shown *s);        /* so small for its way that it is hardly seen on it */
/* An outline that is white or black, and upright: its size when it is first, in pixels, and for how many pictures it is there in that size; the longest ways across and down while the shutter is open; and
   where it stands the longest */
typedef struct { float w, h, dx, dy, x, y; int pictures; } Moves;
Moves shape_moves(int number);

#ifdef HOST                             /* what a picture asks of the CPU: tools/costs.py makes clocks of it */
enum { C_ROWS, C_LAYS, C_RAMPS, C_COLUMNS, C_WORK, C_SPANS, C_EDGES, C_LOOKS, C_SHAPES, C_AREAS, C_SHOWN, COUNTS };
extern int counts[COUNTS];
#define COUNT(what, n) (counts[what] += (n))
#else
#define COUNT(what, n) ((void)0)
#endif
