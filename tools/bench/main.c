/* What the CPU does for a picture: engine_picture(), on the simulated core. It logs clocks and checksums, on the PC (HOST) names and the same checksums: bench.sh puts them side by side.
   Cold: with empty caches; warm: after the picture before, 1/60 s earlier. The textures are not made: only what is known of them, which the PC writes into a header first */
#include "../../src/engine.c"
static const float times[] = { TIMES };
static u32 sum(void)
{
	u32 s = 0; int i;
#define SUM(x) s = (s << 1 | s >> 31) + (u32)(x)
	for (i = 0; i < nspans; i++) SUM(span[i]);
	for (i = 0; i < nbands; i++) { SUM(bands[i].at); SUM(bands[i].rows); }
	for (i = 0; i < nareas; i++) { SUM(area[i].mode); SUM(area[i].light); SUM(area[i].x); SUM(area[i].y); SUM(area[i].n); SUM(area[i].rows); SUM(area[i].du); }
	return s;
}
#ifdef HOST
#include <stdio.h>
#include <stdlib.h>
static void *big(u32 bytes) { static u32 used = 0; u8 *const p = seen_mem + used; used += bytes + 63 & ~63u; return used > SEEN_BYTES ? NULL : p; }
int main(int n, char **v)
{
	FILE *const f = fopen(v[n - 1], "rb"); u8 *const dat = malloc(DATSIZE); unsigned i;
	if (!f || fread(dat, 1, DATSIZE, f) != DATSIZE) return 1;
	seen_mem = calloc(1, SEEN_BYTES);
	if (!shapes_open(dat, DATSIZE) || !engine_open(malloc(ENGINE_LISTS), malloc(ENGINE_TEXTURES), big)) return 1;
	if (n > 2) { for (i = 0; i < u4(film + 16); i++) printf("{ %d, %d, %d, %.9g, %.9g, %.9g, %.9g },\n", texture[i].sizes, texture[i].size, texture[i].down, texture[i].w, texture[i].h, texture[i].x, texture[i].y); return 0; }
	for (i = 0; i < sizeof times / 4; i++) {
		if (times[i] >= 1) engine_picture(times[i] - 1, 0, 1280);
		engine_picture(times[i], 0, 1280); engine_run();
		printf("%g: %d shapes, engine %.0f|picture|1|%08x\n", times[i], shapes_at(times[i]), engine_clocks, sum());
	}
	return 0;
}
#else
#include "bench_start.h"
#include "known.h"
#define LOG (*(volatile u32 *)0x0100F104)
static u32 clock_(void) { __asm__ volatile("nop"); return *(volatile u32 *)0x0100F2AC; }
int main(void)
{
	static u32 lists[ENGINE_LISTS / 4 + 4]; static Texture known_[sizeof known / 28]; unsigned i, j;
	if (!shapes_open((void *)0x200000, DATSIZE)) return 1;
	span = (Span *)((u32)lists + 15 & ~15); bands = (Band *)(span + MOSTSPANS); area = (Area *)(bands + MOSTBANDS); texture = known_;
	for (i = 0; i < sizeof known / 28; i++) { texture[i].sizes = known[i][0]; texture[i].size = known[i][1]; texture[i].down = known[i][2]; texture[i].w = known[i][3]; texture[i].h = known[i][4]; texture[i].x = known[i][5]; texture[i].y = known[i][6]; }
	for (i = 0; i < sizeof times / 4; i++) {
		u32 t, c[2] = { 0, 0 };
		for (j = ONLY_WARM; j < 2; j++) {
			if (times[i] >= 1) engine_picture(times[i] - 1, 0, 1280);
			if (!j) __asm__ volatile("nop\n cpusha %bc\n nop");
			else stamp();
			t = clock_(); engine_picture(times[i], 0, 1280); c[j] = clock_() - t;
			if (j) stamp();
		}
		LOG = c[0]; LOG = c[1]; LOG = sum();
	}
	return 0;
}
#endif
