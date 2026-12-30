/* play squares.dat first count step > raw RGB pictures of 640x360: the player's own code, with the model of the engine. step: pictures between two of them.
   play squares.dat first count step costs : instead what each asks of the engine: picture, clocks, spans, pixels; and of the CPU: the counts of src/shapes.h.
   amiga, as the last word: what the Amiga program changes: no strobes, and 50 FPS in the title */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/engine.h"

static u32 used = 1 << 20;                      /* the screen comes first */
static void *big(u32 bytes) { u8 *const p = seen_mem + used; used += bytes + 63 & ~63u; return used > SEEN_BYTES ? NULL : p; }

int main(int n, char **v)
{
	static u8 out[W * H * 3];
	FILE *const f = n > 4 ? fopen(v[1], "rb") : NULL;
	long size; u8 *dat; int i, p;
	if (!f) return fprintf(stderr, "play squares.dat first count step [costs] [amiga]\n"), 1;
	fseek(f, 0, SEEK_END); size = ftell(f); rewind(f); dat = malloc(size); if (fread(dat, 1, size, f) != (size_t)size) return 1;
	seen_mem = calloc(1, SEEN_BYTES);
	if (!shapes_open(dat, size)) return fprintf(stderr, "not the file\n"), 1;
	if (n > 5 && !strcmp(v[n - 1], "amiga")) { shapes_calm(); shapes_fifty(); n--; }
	if (!engine_open(malloc(ENGINE_LISTS), malloc(ENGINE_TEXTURES), big)) return fprintf(stderr, "no room\n"), 1;
	for (p = 0; p < atoi(v[3]); p++) {
		const float time = atof(v[2]) + p * atof(v[4]);
		memset(counts, 0, sizeof counts);
		engine_picture(time, SEEN_AT, 2 * W);
		engine_run();
		if (n > 5) { printf("%g %.0f %d %d", time, engine_clocks, engine_spans, engine_pixels); for (i = 0; i < COUNTS; i++) printf(" %d", counts[i]); puts(""); continue; }
		for (i = 0; i < W * H; i++) {
			const int c = seen_mem[2 * i] << 8 | seen_mem[2 * i + 1], r = c >> 11, g = c >> 5 & 63, b = c & 31;
			out[3 * i] = r << 3 | r >> 2; out[3 * i + 1] = g << 2 | g >> 4; out[3 * i + 2] = b << 3 | b >> 2;
		}
		fwrite(out, sizeof out, 1, stdout);
	}
	return 0;
}
