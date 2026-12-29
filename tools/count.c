/* count squares.dat : what the film asks of a player at 640x360. The figures are in docs/data.md, which says what each means. */
#define COUNT
#include "film.c"

enum { SHAPES, TURNED, EDGES, BLURRED, PIXELS, RUNS, NEED_PIXELS, NEED_RUNS, CUT_PIXELS, CUT_RUNS, SOFT_UPRIGHT, SOFT_TURNED,
       GREYS, CHANGED, CHANGED2, ROWS };
static const char *names[ROWS] = { "shapes visible", "of them turned or curved", "edges of those", "shapes that move over 1 pixel in the shutter",
    "pixels, all shapes whole", "runs, all shapes whole", "pixels, without fully hidden shapes", "runs, without fully hidden shapes",
    "pixels, hidden parts cut away too", "runs, hidden parts cut away too", "pixels in blurred edges, upright", "pixels in blurred edges, turned",
    "colours of shapes", "pixels different from the picture before", "pixels different from the one two before" };

static int compare(const void *a, const void *b) { return *(int *)a - *(int *)b; }

/* Largest way of a corner while the shutter is open, in pixels of the player */
static double motion(int flags, const Place *w)
{
    double most = 0;
    for (int i = 1; i < (flags & BENT ? 3 : flags & BLUR ? 2 : 1); i++)
        for (int c = 0; c < 4; c++) {
            const Place *p = &w[i-1], *q = &w[i];
            double u = c & 1, v = c >> 1;
            double m = far(p->x + u*p->a + v*p->c, p->y + u*p->b + v*p->d, q->x + u*q->a + v*q->c, q->y + u*q->b + v*q->d);
            if (m > most) most = m;
        }
    return most * W / u2(8);
}

int main(int n, char **v)
{
    if (n < 2 || !load(v[1], 640)) return fprintf(stderr, "count squares.dat\n"), 1;
    int pictures = u4(12), uses = u4(24), size = W*H, moving = 0, blurs = 0;
    int *result = calloc(pictures * ROWS, sizeof *result), *last = malloc(size * sizeof *last);
    int *hidden = malloc(uses * sizeof *hidden), *row = malloc((W+2) * sizeof *row);
    uint8_t *old = calloc(3*size, 3), *now;
    long run[3][4] = { { 0 } }; double (*largest)[2] = calloc(u4(16), sizeof *largest);
    for (int p = 0; p < pictures; p++) {
        int *r = result + p*ROWS; uint32_t colours[256];
        picture(p);
        now = old + 3*size*(p % 3);
        uint8_t *a = old + 3*size*((p+2) % 3), *b = old + 3*size*((p+1) % 3);
        for (int i = 0; i < 3*size; i++) now[i] = pic[i] + 0.5f;
        for (int i = 0; i < 3*size; i += 3) {
            r[CHANGED] += p > 0 && memcmp(now+i, a+i, 3) != 0;
            r[CHANGED2] += p > 1 && memcmp(now+i, b+i, 3) != 0;
        }
        for (int i = 0; i < size; i++) last[i] = -1;
        for (int pass = 0; pass < 2; pass++) for (int i = 0; i < uses; i++) {
            uint32_t u = u4(28) + 20*i, s = u4(20) + 8*u2(u); int flags = u2(u+2);
            if (!on(u, p)) continue;
            Place way[3];
            int solid = cover(u, p, way) > 0.998 && !(flags & ADDS);
            if (flags & BITMAP) {           /* as a full square of its size */
                top = H; bottom = 0;
                double k = W / (double)u2(8), x0 = way[0].x*k, y0 = way[0].y*k, x1 = x0 + way[0].a*k, y1 = y0 + way[0].d*k;
                edge(x0, y0, x0, y1, 1); edge(x1, y0, x1, y1, -1);
            }
            int pixels = 0, runs = 0, cut_pixels = 0, cut_runs = 0, soft = 0, length[4] = { 0 }, cut_length[4] = { 0 };
            int moves = motion(flags, way) >= 1, curved = !(flags & (UPRIGHT | BITMAP));
            for (int y = top; y < bottom; y++) {
                float *q = acc + y*(W+2); double c = 0; int in = 0, visible = 0;
                for (int x = 0; x <= W; x++) {
                    if (x < W) { c += q[x]; q[x] = 0; }
                    int inside = x < W && c >= 1/512.0, shown = inside && last[y*W+x] <= i;
                    if (x < W && !pass && solid && c > 0.998) last[y*W+x] = i;
                    pixels += inside; cut_pixels += shown;
                    soft += inside && c < 0.998 && moves;
                    if (inside) in++;
                    else if (in) { runs++; length[in < 8 ? 0 : in < 32 ? 1 : in < 128 ? 2 : 3]++; in = 0; }
                    if (shown) visible++;
                    else if (visible) { cut_runs++; cut_length[visible < 8 ? 0 : visible < 32 ? 1 : visible < 128 ? 2 : 3]++; visible = 0; }
                }
                q[W] = q[W+1] = 0;
            }
            if (!pass || !pixels) continue;
            r[PIXELS] += pixels; r[RUNS] += runs;
            for (int k = 0; k < 4; k++) run[0][k] += length[k];
            if (!cut_pixels) continue;
            r[NEED_PIXELS] += pixels; r[NEED_RUNS] += runs; r[CUT_PIXELS] += cut_pixels; r[CUT_RUNS] += cut_runs;
            for (int k = 0; k < 4; k++) run[1][k] += length[k], run[2][k] += cut_length[k];
            r[SHAPES]++; r[BLURRED] += moves;
            r[curved ? SOFT_TURNED : SOFT_UPRIGHT] += soft;
            if (!(flags & BITMAP)) {
                int k = 0; uint32_t colour = u4(u+4);
                while (k < r[GREYS] && colours[k] != colour) k++;
                if (k == r[GREYS] && k < 256) colours[r[GREYS]++] = colour;
            }
            if (curved) {
                r[TURNED]++; r[EDGES] += u2(s+4) ? u2(s+6) : 4;
                double k = W / (double)u2(8), w = hypot(way[0].a, way[0].b)*k, h = hypot(way[0].c, way[0].d)*k, *l = largest[u2(u)];
                if (w > l[0]) l[0] = w;
                if (h > l[1]) l[1] = h;
            }
        }
        moving += r[BLURRED] > 0; blurs += r[BLURRED];
    }
    printf("counted at %dx%d over %d pictures\n\n| in one picture | median | worst | picture | time |\n|---|---|---|---|---|\n", W, H, pictures);
    int *column = malloc(pictures * sizeof *column);
    for (int k = 0; k < ROWS; k++) {
        int worst = 0;
        for (int p = 0; p < pictures; p++) {
            column[p] = result[p*ROWS+k];
            if (column[p] > result[worst*ROWS+k]) worst = p;
        }
        qsort(column, pictures, sizeof *column, compare);
        printf("| %s | %d | %d | %d | %.2f s |\n", names[k], column[pictures/2], column[pictures-1], worst, worst / 60.0);
    }
    printf("\n| runs in the whole film | below 8 | 8-31 | 32-127 | 128 and more |\n|---|---|---|---|---|\n");
    const char *sets[3] = { "all shapes whole", "without fully hidden shapes", "hidden parts cut away too" };
    for (int k = 0; k < 3; k++) printf("| %s | %ld | %ld | %ld | %ld |\n", sets[k], run[k][0], run[k][1], run[k][2], run[k][3]);
    printf("\npictures with a shape that moves over 1 pixel in the shutter: %d; such shapes in all pictures together: %d\n", moving, blurs);
    printf("\nturned or curved shapes, largest width and height on the screen:\n");
    for (uint32_t i = 0; i < u4(16); i++) if (largest[i][0] > 0)
        printf("shape %u, %d points: %.0f x %.0f\n", i, u2(u4(20)+8*i+4) ? (int)u2(u4(20)+8*i+6) : 4, largest[i][0], largest[i][1]);
    return 0;
}
