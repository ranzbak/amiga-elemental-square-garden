/* What the Amiga program computes, on the PC: machine_test garden.snd garden.pcm. From Masagin */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "../src/shapes.h"
#include "../src/machine.h"
#include "../src/adpcm.h"

#define CHECK(c) do { if (!(c)) { printf("machine_test.c:%d: %s\n", __LINE__, #c); exit(1); } } while (0)

/* the ring over a whole song: does every block Paula begins hold the right piece, and is it left alone while it plays?
   latch: what the timer gets; late: the longest delay of an interrupt, in timer ticks */
static int ring(int per, int latch, int late, double *drift)
{
	long slot[BLOCKS], n, k, blocks = 80L * RATE / BLOCK;
	double play = 88. * per;                        /* timer ticks Paula needs for a block */
	for (k = 0; k < BLOCKS; k++) slot[k] = k <= LEAD ? k : -1;
	n = 1;
	for (k = 0; k < blocks; k++) {                  /* block k plays from k * play to (k + 1) * play */
		for (; n * (latch + 1.) + (n % 7 ? 0 : late) < (k + 1) * play; n++) {
			double at = n * (latch + 1.) + (n % 7 ? 0 : late);
			if ((n + LEAD) % BLOCKS == k % BLOCKS && at >= k * play) return 0;
			slot[(n + LEAD) % BLOCKS] = n + LEAD;
			if (at < k * play) continue;
		}
		if (slot[k % BLOCKS] != k && k > LEAD) return 0;
	}
	*drift = blocks * (latch + 1. - play);
	return 1;
}

static u32 rnd(void) { static u32 r = 1; return r = r * 69069 + 1; }

int main(int argc, char **argv)
{
	double drift;
	int i;

	CHECK(argc == 3);
	CHECK(LATCH(161) + 1 == 14168 && 14168 * 5 == 161 * BLOCK);
	CHECK(ring(161, LATCH(161), 0, &drift) && drift == 0);
	CHECK(ring(162, LATCH(162), 0, &drift) && drift == 0);                          /* NTSC */
	CHECK(ring(161, LATCH(161), 8 * 14168, &drift));                                /* kept waiting for 0.16 s */
	CHECK(!ring(161, LATCH(161), 12 * 14168, &drift));                              /* the test does find a late one */

	{       /* sound: a sine keeps its height, limits hold, the sides stay apart */
		short in[2 * 2002]; signed char l[1000], r[1000];
		for (i = 0; i < 2002; i++) { in[2 * i] = 32767; in[2 * i + 1] = -32768; }
		paula_bytes(in + 2, l, r, 1000);
		for (i = 0; i < 1000; i++) CHECK(l[i] == 127 && r[i] == -128);
		for (i = 0; i < 2002; i++) { in[2 * i] = lrint(20000 * sin(i * .01)); in[2 * i + 1] = i & 1 ? 1 : -1; }
		paula_bytes(in + 2, l, r, 1000);
		for (i = 0; i < 1000; i++) CHECK(fabs(l[i] * 256. - 20000 * sin((2 * i + 1) * .01)) < 131 && r[i] == 0);
	}
	{       /* AHI's clock: calls of 50 a second in bunches of 5, a card 1.3 % slow, pictures of 15 to 65 ms */
		double now = 0, t0 = 0; float t = 0, worst = 0;
		while (now < 80) {
			double dt = .015 + rnd() % 50 * .001, real; float was = t;
			now += dt;
			real = now * .987;
			t = follow(t, dt, floor(real * 10) * .1 );
			CHECK(t > was && t - was < dt * 1.051 + 1e-4);
			if (now > 5) worst = fmaxf(worst, fabs(t - (real - .05)));
			t0 = real;
		}
		(void)t0;
		printf("AHI's clock with calls in bunches of 0.1 s: within %.0f ms\n", worst * 1000);
		CHECK(worst < .05);
		CHECK(follow(1, .02, 5) == 5);
	}
	{       /* the packed track against the film's own, to its last frame */
		FILE *const snd = fopen(argv[1], "rb"), *const pcm = fopen(argv[2], "rb");
		u8 head[12], in[4096]; s16 out[8192], want[8192]; int state[4] = { 0 }; long n, frames = 0; double off = 0, loud = 0;
		CHECK(snd && pcm && fread(head, 1, 12, snd) == 12 && u4(head) == 0x4d534e44 && u4(head + 4) == 44100);
		while ((n = fread(in, 1, sizeof in, snd)) > 0) {
			CHECK((long)fread(want, 4, n, pcm) == n);
			adpcm_decode(in, out, n, state); frames += n;
			for (i = 0; i < 2 * n; i++) { off += (out[i] - want[i]) * (double)(out[i] - want[i]); loud += want[i] * (double)want[i]; }
		}
		CHECK(frames == (long)u4(head + 8) && fread(want, 4, 1, pcm) == 0);
		printf("the sound: %.2f s, the packing's noise is %.1f dB below it\n", frames / 44100., 10 * log10(loud / off));
		CHECK(loud > 100 * off);                  /* 4 bits a sample: 20 dB at least */
	}
	puts("machine: ok");
	return 0;
}
