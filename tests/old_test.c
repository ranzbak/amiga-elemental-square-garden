/* old_test film.dat aga.dat step: each picture in one of three buffers in turn, as in the program, against the same in a black one. What differs is something old that stayed.
   But for a falling text that takes what is there, up to half a row off: src/aga.c, waits */
#include "../src/aga.c"
#include <stdio.h>
#include <stdlib.h>
static u8 *load(const char *name, long *size)
{
	FILE *const f = fopen(name, "rb"); u8 *p;
	if (!f) exit((perror(name), 1));
	fseek(f, 0, SEEK_END); *size = ftell(f); rewind(f); p = malloc(*size);
	if (fread(p, 1, *size, f) != (size_t)*size) exit((perror(name), 1));
	return p;
}
static u32 seen(const Buffer *b, int i) { int k, c = 0; for (k = 0; k < b->depth; k++) c |= (b->plane[k][i / 32] >> (31 - i % 32) & 1) << k; return b->colour[c]; }
int main(int n, char **v)
{
	static Buffer b[4]; long size, size2; u8 *dat, *dat2; int i, k, all = 0, bad = 0; float at;
	if (n < 4) return 1;
	dat = load(v[1], &size); dat2 = load(v[2], &size2);
	if (!aga_open(dat, size) || !aga_bitmaps(dat2, size2, malloc(AGA_CANVAS))) return puts("not the files"), 1;
	for (i = 0; i < 4; i++) { for (k = 0; k < 8; k++) b[i].plane[k] = malloc(AGA_CANVAS / 8); b[i].pitch = AGA_CELLS; aga_buffer(b + i); }
	for (at = 0; at < aga_film_pictures; at += atof(v[3]), all++) {
		Buffer *const old = b + all % 3, *const new = b + 3; int pixels = 0, near_enough;
		waits = 0; aga_picture(at, old); near_enough = waits;
		aga_buffer(new); aga_picture(at, new);
		if (!near_enough) for (i = 0; i < W * H; i++) pixels += seen(old, i) != seen(new, i);
		if (pixels) { bad++; printf("picture %g: %d pixels are old\n", at, pixels); }
	}
	printf("%d of %d pictures with something old\n", bad, all);
	return bad != 0;
}
