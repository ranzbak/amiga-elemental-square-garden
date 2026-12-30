/* What the Amiga program computes and the PC can check (tests/machine_test.c): the Paula ring, its sound, AHI's clock. From Masagin d856c33 */

/* Paula: a ring for each side, which the hardware repeats by itself. A CIA-B timer writes block n + LEAD when block n begins.
   Paula takes a byte every PER colour clocks, the timer counts every fifth of them: a block is exactly 88 * PER timer
   ticks. The CIA counts one more than its latch. */
#define BLOCK   440
#define BLOCKS  20
#define LEAD    10                              /* 0.2 s: how long the interrupt may be kept waiting */
#define RATE    22050                           /* bytes for a second of the song; played at 22030, 0.09 % slow */
#define LATCH(per) (88 * (per) - 1)

/* 16-bit stereo at 44.1 kHz to a byte a side at half of that, 1 2 1 filtered and rounded. in[-2], in[-1] and
   two values after the last must be there. n: bytes a side */
static void paula_bytes(const short *in, signed char *l, signed char *r, int n)
{
	for (; n > 0; n--, in += 4) {
		int a = (in[-2] + 2 * in[0] + in[2] + 512) >> 10, b = (in[-1] + 2 * in[1] + in[3] + 512) >> 10;
		*l++ = a > 127 ? 127 : a; *r++ = b > 127 ? 127 : b;
	}
}

/* AHI counts by calls, and a driver may make several in a row. So the time runs by the E clock and is drawn to the count,
   by 5 % of the time that went by at most: it never stands still or jumps, unless it is off by more than 0.2 s */
static float follow(float t, float dt, float count)
{
	const float off = count - (t += dt), most = dt * .05f;
	if (off > .2f || off < -.2f) return count;
	return t + (off > most ? most : off < -most ? -most : off);
}

