/* playaga film.dat aga.dat first count step [amiga] > raw RGB pictures of 320x180: the player's own code for AGA, seen through the planes and the palette. step: pictures between two of them.
   playaga film.dat aga.dat first count step costs [amiga] : instead what each asks of the CPU: picture, longs written to chip RAM, planes, and the counts of src/shapes.h.
   There are three buffers in turn, as in the program, so the longs are those of a film at 60 / step pictures a second. */
#include "../src/half.h"
#include "../src/aga.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static u8 *load(const char *name, long *size)
{
	FILE *const f = fopen(name, "rb"); u8 *p;
	if (!f) exit((perror(name), 1));
	fseek(f, 0, SEEK_END); *size = ftell(f); rewind(f); p = malloc(*size);
	if (fread(p, 1, *size, f) != (size_t)*size) exit((perror(name), 1));
	return p;
}
int main(int n, char **v)
{
	static u8 out[AGA_W * AGA_H * 3]; static Buffer buffer[3]; const int amiga = n > 6 && !strcmp(v[n - 1], "amiga"), costs = n > 6 && !strcmp(v[6], "costs");
	long size, size2; u8 *dat, *dat2; int i, p, k;
	if (n < 6) return fprintf(stderr, "playaga film.dat aga.dat first count step [costs] [amiga]\n"), 1;
	dat = load(v[1], &size); dat2 = load(v[2], &size2);
	if (!aga_open(dat, size) || !aga_bitmaps(dat2, size2, malloc(AGA_CANVAS))) return fprintf(stderr, "not the files\n"), 1;
	if (amiga) { aga_calm(); aga_fifty(); }
	for (i = 0; i < 3; i++) { Buffer *const b = buffer + i; u32 *const planes = malloc(AGA_CANVAS); for (k = 0; k < 8; k++) b->plane[k] = planes + k * AGA_CANVAS / 32; b->pitch = AGA_CELLS; aga_buffer(b); }
	for (p = 0; p < atoi(v[4]); p++) {
		const float time = atof(v[3]) + p * atof(v[5]); Buffer *const b = buffer + p % 3;
		memset(counts, 0, sizeof counts);
		aga_picture(time, b);
		if (costs) { printf("%g %d %d", time, b->longs, b->depth); for (i = 0; i < COUNTS; i++) printf(" %d", counts[i]); puts(""); continue; }
		for (i = 0; i < AGA_W * AGA_H; i++) {
			int c = 0; u32 rgb;
			for (k = 0; k < b->depth; k++) c |= (b->plane[k][i / 32] >> (31 - i % 32) & 1) << k;
			rgb = b->colour[c]; out[3 * i] = rgb >> 16; out[3 * i + 1] = rgb >> 8; out[3 * i + 2] = rgb;
		}
		fwrite(out, sizeof out, 1, stdout);
	}
	return 0;
}
