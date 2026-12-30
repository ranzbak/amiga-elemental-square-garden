/* What the CPU does for a picture for AGA: aga_picture(), on the simulated core; as main.c does it for the 3D engine. The planes are a few longs in the cache, so what the way to chip RAM takes is not in it:
   build/playaga says how many longs go there */
#include "../../src/aga.c"
static const float times[] = { TIMES };
static Buffer buffer[3];
static u32 sum(const Buffer *b)
{
	u32 s = 0; int i;
	for (i = 0; i < AGA_CELLS * AGA_H; i++) s = (s << 1 | s >> 31) + b->was[i];
	return s;
}
static void planes(void) { static u32 to[80]; int i, k; for (i = 0; i < 3; i++) { for (k = 0; k < 8; k++) buffer[i].plane[k] = to + 10 * k; aga_buffer(buffer + i); } }
/* the picture before this one first, for the caches. The buffer still has the one before that of the list, so it writes more than in the film: a clock or two for each long */
static Buffer *before(float t, int i) { if (t >= 1.2f) aga_picture(t - 1.2f, buffer + 2); return buffer + i % 2; }
#ifdef HOST
#include <stdio.h>
#include <stdlib.h>
int main(int n, char **v)
{
	static u8 room[AGA_CANVAS]; u8 *dat[2]; unsigned i;
	if (n < 3) return 1;
	for (i = 0; i < 2; i++) { const long size[2] = { DATSIZE, DATSIZE2 }; FILE *const f = fopen(v[1 + i], "rb"); dat[i] = malloc(size[i]); if (!f || fread(dat[i], 1, size[i], f) != (size_t)size[i]) return 1; }
	if (!aga_open(dat[0], DATSIZE) || !aga_bitmaps(dat[1], DATSIZE2, room)) return 1;
	planes();
	for (i = 0; i < sizeof times / 4; i++) {
		Buffer *const b = before(times[i], i); aga_picture(times[i], b);
		printf("%g: %d shapes|picture|1|%08x\n", times[i], shapes_at(times[i]), sum(b));
	}
	return 0;
}
#else
#include "bench_start.h"
#define LOG (*(volatile u32 *)0x0100F104)
static u32 clock_(void) { __asm__ volatile("nop"); return *(volatile u32 *)0x0100F2AC; }
int main(void)
{
	static u8 room[AGA_CANVAS]; unsigned i;
	if (!aga_open((void *)0x200000, DATSIZE) || !aga_bitmaps((void *)0xb00000, DATSIZE2, room)) return 1;
	planes();
	for (i = 0; i < sizeof times / 4; i++) {
		Buffer *const b = before(times[i], i); u32 t;
		stamp(); t = clock_(); aga_picture(times[i], b); t = clock_() - t; stamp();
		LOG = 0; LOG = t; LOG = sum(b);
	}
	return 0;
}
#endif
