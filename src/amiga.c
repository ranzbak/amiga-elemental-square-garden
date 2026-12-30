/* Elemental Square Garden on the Amiga: a Picasso96 screen of 16 bits on which the 3D engine draws, with the OS alive; the sound through AHI or from Paula, the clock that the picture follows; and the way out.
   From Masagin d856c33, src/amiga.c */
#pragma pack(push, 2)                           /* -malign-int is for our own: the system's structures have longs at any even address */
#include <exec/exec.h>
#include <exec/execbase.h>
#include <dos/dosextens.h>
#include <workbench/startup.h>
#include <intuition/intuition.h>
#include <graphics/gfxbase.h>
#include <graphics/modeid.h>
#include <devices/timer.h>
#include <hardware/custom.h>
#include <hardware/cia.h>
#include <hardware/dmabits.h>
#include <utility/hooks.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/cia.h>
#include <proto/timer.h>
#include <proto/utility.h>
#pragma pack(pop)
#include "engine.h"
#include "machine.h"
#include "adpcm.h"

#define custom ((volatile struct Custom *)0xdff000)
#define ciab   ((volatile struct CIA *)0xbfd000)

struct ExecBase *SysBase;
struct DosLibrary *DOSBase;
struct IntuitionBase *IntuitionBase;
struct GfxBase *GfxBase;
struct Device *TimerBase;
struct UtilityBase *UtilityBase;                /* for Stricmp() */
static struct Library *P96Base;

__attribute__((used)) static const char ver[] = "$VER: Garden 0.4 (30.12.2026)";
enum { FILM_SECONDS = 79 };

void *memset(void *d, int v, unsigned long n) { u8 *p = d; while (n--) { *p++ = v; __asm__ volatile(""); } return d; }
void *memcpy(void *d, const void *s, unsigned long n) { u8 *p = d; const u8 *q = s; while (n--) { *p++ = *q++; __asm__ volatile(""); } return d; }

/* ----------------------------------------------- the three Picasso96 calls */
struct RenderInfo { UBYTE *Memory; WORD BytesPerRow, pad; ULONG RGBFormat; };
enum { R5G6B5 = 10 };                           /* RGBFB_R5G6B5: big endian, the only one that the engine writes */
#define TAG_P96(n) (TAG_USER + 96 + (n))
static ULONG p96BestModeIDTagList(struct TagItem *t)
{
	register ULONG d0 __asm("d0"); register void *a0 __asm("a0") = t; register struct Library *a6 __asm("a6") = P96Base;
	__asm__ volatile("jsr -0x3c(%%a6)" : "=r"(d0), "+r"(a0) : "r"(a6) : "d1", "a1", "cc", "memory");
	return d0;
}
static LONG p96LockBitMap(struct BitMap *b, struct RenderInfo *r)
{
	register LONG d0 __asm("d0") = sizeof *r; register void *a0 __asm("a0") = b; register void *a1 __asm("a1") = r;
	register struct Library *a6 __asm("a6") = P96Base;
	__asm__ volatile("jsr -0x30(%%a6)" : "+r"(d0), "+r"(a0), "+r"(a1) : "r"(a6) : "d1", "cc", "memory");
	return d0;
}
static void p96UnlockBitMap(struct BitMap *b, LONG lock)
{
	register LONG d0 __asm("d0") = lock; register void *a0 __asm("a0") = b; register struct Library *a6 __asm("a6") = P96Base;
	__asm__ volatile("jsr -0x36(%%a6)" : "+r"(d0), "+r"(a0) : "r"(a6) : "d1", "a1", "cc", "memory");
}

static void say(const char *s) { if (Output()) { PutStr((STRPTR)s); Flush(Output()); } }       /* from the Workbench there may be no window */

/* ---------------------------------------------------------------- the memory
   In pieces of 1 MB at least, for the engine asks for many small textures. On a multiple of 64, a cache line. Not cleared */
static void *pieces;                            /* each begins with the one before */
static u8 *free_at; static ULONG free_bytes;
static void *big(u32 n)
{
	u8 *p;
	n = (n + 63) & ~63UL;
	if (n > free_bytes) {
		const ULONG bytes = n > 1 << 20 ? n : 1 << 20;
		void **const m = AllocVec(bytes + 128, MEMF_ANY);
		if (!m) return 0;
		*m = pieces; pieces = m;
		free_at = (u8 *)(((ULONG)m + 4 + 63) & ~63UL); free_bytes = bytes;
	}
	p = free_at; free_at += n; free_bytes -= n;
	return p;
}
/* The 3D engine reaches memory from here on; the card and its memory for textures are there */
static int sees(const void *p, ULONG n) { return (ULONG)p >= 0x40000000 && (ULONG)p + n > (ULONG)p; }
static int unseen;                              /* there was memory, but not for the engine */
static void *big_seen(u32 n)
{
	void *const p = big(n);
	if (p && !sees(p, n)) { unseen = 1; return 0; }
	return p;
}

/* ----------------------------------------------------------------- the clock */
static struct timerequest treq;
static ULONG efreq;                             /* E clock ticks a second */
static struct Library *ciares;
static struct Interrupt ciaint;
static int timer = -1;                          /* the CIA-B timer of Paula's ring, 0 A, 1 B */
static int per;                                 /* Paula's period */
static volatile ULONG beats;                    /* that timer's underflows */
static ULONG cia_clock(void)                    /* the E clock from that timer */
{
	volatile UBYTE *hi = timer ? &ciab->ciatbhi : &ciab->ciatahi, *lo = timer ? &ciab->ciatblo : &ciab->ciatalo;
	UWORD t1, t2;
	ULONG h;
	UBYTE a, b;
	do {                                    /* t1 just after an underflow: its interrupt may still come */
		do { a = *hi; t1 = a << 8 | *lo; b = *hi; } while (a != b);
		h = beats;
		do { a = *hi; t2 = a << 8 | *lo; b = *hi; } while (a != b);
	} while (t2 > t1 || t1 > LATCH(per) - 16);
	return h * (LATCH(per) + 1) + LATCH(per) - t1;
}
static ULONG eclock(void) { struct EClockVal v; ReadEClock(&v); return v.ev_lo; }
/* Asleep, never in a loop around eclock(): ReadEClock() switches the interrupts off, and on the board AHI's calls stopped for good when Masagin did that */
static void sleep_until(ULONG at)
{
	const LONG left = at - eclock();
	if (left <= 0) return;
	treq.tr_node.io_Command = TR_ADDREQUEST;
	treq.tr_time.tv_secs = 0; treq.tr_time.tv_micro = left;         /* UNIT_ECLOCK: a struct EClockVal, ticks from now */
	DoIO(&treq.tr_node);
}

/* ----------------------------------------------------------------- the sound */
static long frames;                             /* of the track, 44,100 a second */
static float from;                              /* FROM: the second it starts at */
static volatile int playing;                    /* 1: the next interrupt starts the sound, 2: it plays */

/* Paula: two rings in chip RAM (machine.h) */
static signed char *bytes, *chip;               /* the whole track, a block left, a block right; the rings, left and right */
static long blocks, block0;                     /* of the track; the first one played */
static ULONG beat0;
static void fill(long n)                        /* block n after the start into the rings; silence after the end */
{
	const long k = block0 + n;
	ULONG *l = (ULONG *)(chip + n % BLOCKS * BLOCK), *r = l + BLOCKS * BLOCK / 4;
	const ULONG *s = (ULONG *)(bytes + k * (2 * BLOCK));
	int i;
	if (k < blocks) for (i = BLOCK / 4; i; i--) { *l++ = *s; *r++ = s[BLOCK / 4]; s++; }
	else for (i = BLOCK / 4; i; i--) *l++ = *r++ = 0;
}
static void irq(void)
{
	beats++;
	if (playing == 2) fill(beats - beat0 + LEAD);
	else if (playing == 1) {                /* the rings hold blocks 0 to LEAD; from here on Paula repeats them by itself */
		custom->dmacon = DMAF_SETCLR | DMAF_AUD0 | DMAF_AUD1;
		beat0 = beats; playing = 2;
	}
}
static int paula_start(void)                    /* the timer; the sound waits for playing */
{
	int t, i;
	ciaint.is_Node.ln_Type = NT_INTERRUPT;
	ciaint.is_Node.ln_Name = "Garden sound";
	ciaint.is_Code = (void (*)())irq;
	if (!(ciares = OpenResource((STRPTR)"ciab.resource"))) return 0;
	Disable();
	for (t = 0; t < 2 && timer < 0; t++)
		if (!AddICRVector(ciares, t ? CIAICRB_TB : CIAICRB_TA, &ciaint)) timer = t;
	if (timer >= 0) {
		custom->dmacon = DMAF_AUDIO;
		custom->adkcon = 0xff;                  /* no modulation between channels */
		for (i = 0; i < 2; i++) {               /* channel 0 is left, 1 right */
			custom->aud[i].ac_ptr = (UWORD *)(chip + i * BLOCKS * BLOCK);
			custom->aud[i].ac_len = BLOCKS * BLOCK / 2;
			custom->aud[i].ac_per = per;
			custom->aud[i].ac_vol = 64;
		}
		if (timer) {
			ciab->ciacrb = ciab->ciacrb & 0x80;
			ciab->ciatblo = LATCH(per) & 255; ciab->ciatbhi = LATCH(per) >> 8;
			ciab->ciacrb |= CIACRBF_LOAD | CIACRBF_START;
		} else {
			ciab->ciacra = ciab->ciacra & 0xc0;
			ciab->ciatalo = LATCH(per) & 255; ciab->ciatahi = LATCH(per) >> 8;
			ciab->ciacra |= CIACRAF_LOAD | CIACRAF_START;
		}
	}
	Enable();
	return timer >= 0;
}

/* A sound card through AHI: the mode of AHI's preferences, or when that is Paula (which has the ring above) a Toccata's.
   AHI calls ahi_tick() 50 times a second. */
#define AHI(n) (TAG_USER + (n))
#define AHI_INVALID_ID (~0UL)
static struct { struct IORequest r; ULONG rest[12]; } ahireq;   /* longer than a struct AHIRequest */
static struct Library *AHIBase;
static void *ahi;                               /* the struct AHIAudioCtrl, 0: Paula plays */
static char ahiname[64];
static struct Hook ahihook;

static ULONG ahi_call(int lvo, ULONG n0, ULONG n1, ULONG n2, ULONG n3, ULONG n4, const void *p0, const void *p1)
{       /* every AHI function takes a subset of these, with the audio control in A2 */
	register ULONG d0 __asm("d0") = n0, d1 __asm("d1") = n1, d2 __asm("d2") = n2, d3 __asm("d3") = n3, d4 __asm("d4") = n4;
	register const void *a0 __asm("a0") = p0, *a1 __asm("a1") = p1;
	register void *a2 __asm("a2") = ahi;
	register struct Library *a6 __asm("a6") = AHIBase;
	register char *a3 __asm("a3") = (char *)AHIBase - lvo;
	__asm__ volatile("jsr (%%a3)" : "+r"(d0), "+r"(d1), "+r"(a0), "+r"(a1) : "r"(d2), "r"(d3), "r"(d4), "r"(a2), "r"(a3), "r"(a6) : "cc", "memory");
	return d0;
}
#define ahi_attrs(id, tags)             ahi_call(108, id, 0, 0, 0, 0, 0, tags)
#define ahi_control(tags)               ahi_call(60, 0, 0, 0, 0, 0, 0, tags)
#define ahi_vol(ch, vol, pan)           ahi_call(66, ch, vol, pan, 1, 0, 0, 0)          /* 1: AHISF_IMM */
#define ahi_freq(ch, hz)                ahi_call(72, ch, hz, 1, 0, 0, 0, 0)
#define ahi_sound(ch, snd, off, len, f) ahi_call(78, ch, snd, off, len, f, 0, 0)

static short *samples;                          /* the whole track for AHI, left and right, 16 bits */
static ULONG sample0;                           /* FROM. Worked out before: an interrupt keeps its hands off the FPU's registers */
static volatile ULONG calls, call_e;            /* AHI's, since the start, and when the last one came */
static float t_ahi;                             /* music_time() at the last look, and when that was */
static ULONG e_ahi;
static float silent;                            /* AHI did not call for half a second, at this second of the track: from there on the E clock alone counts. 0: it calls */

static void ahi_tick(void)
{
	call_e = eclock();
	if (playing == 2) calls++;
	else if (playing == 1) {
		ahi_freq(0, 44100);
		ahi_vol(0, 0x10000, 0x8000);
		ahi_sound(0, 0, sample0, frames - sample0, 1);
		ahi_sound(0, 0xffff, 0, 0, 0);          /* silence after it */
		calls = 0; playing = 2;
	}
}
static int ahi_load(void)                       /* before the first sound */
{
	ULONG s[3] = { 3, (ULONG)samples, frames };     /* AHIST_S16S */
	return !ahi_call(90, 0, 0, 0, 0, 0, s, 0);
}
static int ahi_alloc(ULONG id)     /* 0: this mode does not open, or it is Paula */
{
	struct TagItem at[] = { { AHI(1), id }, { AHI(2), 44100 }, { AHI(3), 1 }, { AHI(4), 1 }, { AHI(6), (ULONG)&ahihook },
		{ AHI(7), 50UL << 16 }, { AHI(8), 50UL << 16 }, { AHI(9), 50UL << 16 }, { TAG_DONE, 0 } };      /* channels, sounds, player */
	char drv[16] = "";
	struct TagItem qt[] = { { AHI(122), sizeof drv }, { AHI(0x8000 + 101), (ULONG)drv }, { TAG_DONE, 0 } };
	struct TagItem nt[] = { { AHI(122), sizeof ahiname }, { AHI(0x8000 + 109), (ULONG)ahiname }, { TAG_DONE, 0 } };

	ahihook.h_Entry = (ULONG (*)())ahi_tick;
	if (!(ahi = (void *)ahi_call(42, 0, 0, 0, 0, 0, 0, at))) return 0;
	ahi_attrs(AHI_INVALID_ID, qt);          /* of the mode just opened */
	ahi_attrs(AHI_INVALID_ID, nt);
	if (Stricmp((STRPTR)drv, (STRPTR)"paula")) return 1;
	ahi_call(48, 0, 0, 0, 0, 0, 0, 0); ahi = 0; ahiname[0] = 0;
	return 0;
}
static void ahi_open(void)
{
	ULONG id = AHI_INVALID_ID, best = 0, most_bits = 0;
	ahireq.r.io_Message.mn_Length = 80;
	((UWORD *)&ahireq)[24] = 4;             /* ahir_Version */
	if (OpenDevice((STRPTR)"ahi.device", 255, &ahireq.r, 0)) return;        /* 255: AHI_NO_UNIT, the library calls */
	AHIBase = (struct Library *)ahireq.r.io_Device;
	if (ahi_alloc(0)) return;            /* 0: as in the preferences */
	while ((id = ahi_call(102, id, 0, 0, 0, 0, 0, 0)) != AHI_INVALID_ID) {
		char drv[16] = "";
		ULONG bits = 0, stereo = 0, pan = 0, hifi = 0;
		struct TagItem qt[] = { { AHI(122), sizeof drv }, { AHI(0x8000 + 101), (ULONG)drv }, { AHI(110), (ULONG)&bits },
			{ AHI(105), (ULONG)&stereo }, { AHI(104), (ULONG)&pan }, { AHI(106), (ULONG)&hifi }, { TAG_DONE, 0 } };
		ahi_attrs(id, qt);
		if (!Stricmp((STRPTR)drv, (STRPTR)"toccata") && stereo && pan && !hifi && bits > most_bits) { best = id; most_bits = bits; }
	}
	if (best && ahi_alloc(best)) return;
	CloseDevice(&ahireq.r); AHIBase = 0;
}
static void ahi_close(void)
{
	struct TagItem stop[] = { { AHI(80), FALSE }, { TAG_DONE, 0 } };
	if (!AHIBase) return;
	ahi_control(stop);
	ahi_call(48, 0, 0, 0, 0, 0, 0, 0); ahi = 0;     /* its sound goes with it */
	CloseDevice(&ahireq.r); AHIBase = 0;
}

static void music_begin(void)                   /* from FROM, with the next interrupt or call; also if it plays already */
{
	int i;
	playing = 0;
	if (ahi) { e_ahi = eclock(); t_ahi = 0; }
	else {
		custom->dmacon = DMAF_AUD0 | DMAF_AUD1;
		for (i = 0; i <= LEAD; i++) fill(i);
	}
	playing = 1;
}
static float music_time(void)                   /* the second of the track that sounds now */
{
	ULONG e, n, c;
	float count, dt;
	if (playing != 2 && !(ahi && eclock() - e_ahi > efreq / 2)) return from;
	if (!ahi) return from + (LONG)(cia_clock() - beat0 * (LATCH(per) + 1)) * (5.f / RATE) / per;
	do { n = calls; c = call_e; e = eclock(); } while (n != calls);
	dt = (e - e_ahi) / (float)efreq; e_ahi = e;
	if (silent) return from + (t_ahi += dt);
	if (playing != 2) { silent = from + .001f; return from; }               /* it never began */
	count = (LONG)(e - c) / (float)efreq;
	if (count > .5f) { silent = from + n * .02f + .001f; return from + (t_ahi = n * .02f + count); }
	count = n * .02f + (count > .02f ? .02f : count);       /* since that call, but not beyond the next */
	t_ahi = follow(t_ahi, dt, count);
	return from + t_ahi;
}
static void music_stop(void)
{
	playing = 0;
	ahi_close();
	if (timer < 0) return;
	Disable();
	if (timer) ciab->ciacrb &= ~CIACRBF_START; else ciab->ciacra &= ~CIACRAF_START;
	RemICRVector(ciares, timer ? CIAICRB_TB : CIAICRB_TA, &ciaint);
	custom->dmacon = DMAF_AUDIO;
	custom->aud[0].ac_vol = custom->aud[1].ac_vol = 0;
	timer = -1;
	Enable();
}

/* ----------------------------------------------------------------- the files */
/* squares.dat, the shapes and how they move, and behind it seen.dat, which of them can be seen: all of it stays in memory. It goes without the second one, too, but slower */
static BOOL seen;                                          /* seen.dat is there */
static const char *film_load(void)
{
	const BPTR f = Open((STRPTR)"PROGDIR:squares.dat", MODE_OLDFILE);
	ULONG head[12], *dat = 0;                               /* the last one of these is the file's size */
	const BPTR g = Open((STRPTR)"PROGDIR:seen.dat", MODE_OLDFILE); LONG more = 0;
	const char *err = 0;
	if (!f) { if (g) Close(g); return "Cannot open squares.dat: it belongs beside the program."; }
	if (g) { Seek(g, 0, OFFSET_END); more = Seek(g, 0, OFFSET_BEGINNING); if (more < 0 || more > 1 << 20) more = 0; }
	if (Read(f, head, sizeof head) != sizeof head || head[11] < sizeof head || head[11] > 64 << 20) err = "squares.dat is damaged.";
	else if (!(dat = big(head[11] + more))) err = "Not enough memory for the shapes.";
	else {
		memcpy(dat, head, sizeof head);
		if (Read(f, dat + 12, head[11] - sizeof head) != (LONG)(head[11] - sizeof head)) err = "squares.dat is too short.";
		else {
			seen = more && Read(g, (UBYTE *)dat + head[11], more) == more && shapes_open(dat, head[11] + more);
			if (!seen && !shapes_open(dat, head[11])) err = "squares.dat is damaged.";
		}
	}
	Close(f); if (g) Close(g);
	return err;
}
/* garden.snd, a piece at a time: read, decoded, and for Paula made smaller */
static const char *sound_load(void)
{
	enum { PIECE = 400 * BLOCK };                    /* frames: 200 of Paula's blocks */
	static short part[2 * (PIECE + 4)];             /* and 4 frames of the piece before, for the filter */
	int state[4] = { 0, 0, 0, 0 };
	ULONG head[3];
	const char *err = 0;
	const BPTR f = Open((STRPTR)"PROGDIR:garden.snd", MODE_OLDFILE);
	u8 *in = 0;
	long done, n, i, out = 0;
	if (!f) return "Cannot open garden.snd: it belongs beside the program.";
	if (Read(f, head, 12) != 12 || head[0] != 0x4d534e44 || head[1] != 44100 || head[2] < FILM_SECONDS * 44100 || head[2] > 0x1000000) err = "garden.snd is damaged.";
	frames = head[2];
	blocks = (frames / 2 + BLOCK - 1) / BLOCK;
	if (!err && ahi && !(samples = big(frames * 4))) ahi_close();          /* 14 MB; without them Paula, with 4 */
	if (!err && ((!ahi && !(bytes = big(blocks * (2 * BLOCK)))) || !(in = big(PIECE)))) err = "Not enough memory for the sound.";
	for (done = 0; !err && done < frames; done += n) {
		if (SetSignal(0, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C) { err = "Stopped."; break; }
		n = frames - done < PIECE ? frames - done : PIECE;
		if (Read(f, in, n) != n) { err = "garden.snd is too short."; break; }
		if (ahi) adpcm_decode(in, samples + 2 * done, n, state);
		else {
			adpcm_decode(in, part + 8, n, state);
			for (i = n; i < PIECE; i++) part[2 * i + 8] = part[2 * i + 9] = 0;      /* the last: silence to the end of its block */
			/* a value needs the frame after it: so all lies 2 frames back, 45 us */
			for (i = 0; i < PIECE / 2 && out < blocks; i += BLOCK, out++)
				paula_bytes(part + 4 + 4 * i, bytes + out * (2 * BLOCK), bytes + out * (2 * BLOCK) + BLOCK, BLOCK);
			for (i = 0; i < 8; i++) part[i] = part[2 * PIECE + i];
		}
	}
	Close(f);
	return err;
}

/* ---------------------------------------------------------------- the screen */
enum { HIGH = 480 };                            /* of the screen: the picture is in its middle */
static struct Screen *scr;
static struct Window *win;
static struct ScreenBuffer *sb[3];
static UWORD *blank;
static int quit;                                /* Esc, F10, Ctrl-C or a mouse button */

/* F1: the pictures a second in the top right corner, over the last second: "12.3" in digits of 3 x 5 on black, a dot of them 4 pixels wide */
static int fps_on;
static u32 fps_bits[7];                         /* 16 dots a line; the first and the last line stay empty */
static void fps_set(int n)                      /* in tenths */
{
	static const UWORD digit[10] = { 075557, 026227, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717 };
	int k;
	for (k = 0; k < 5; k++) {
		u32 b = 0;
		if (n >= 100) b |= (u32)(digit[n / 100] >> (12 - 3 * k) & 7) << 12;
		b |= (u32)(digit[n / 10 % 10] >> (12 - 3 * k) & 7) << 8;
		if (k == 4) b |= 1 << 6;                /* the point */
		b |= (u32)(digit[n % 10] >> (12 - 3 * k) & 7) << 2;
		fps_bits[k + 1] = b;
	}
}
static void digits(u8 *to, long bpr)            /* when the engine has ended */
{
	int y, n;
	for (y = 0; y < 28; y++) {
		ULONG *d = (ULONG *)(to + (y + 4) * bpr) + W / 2 - 34;
		for (n = 15; n >= 0; n--) { d[0] = d[1] = fps_bits[y / 4] >> n & 1 ? ~0UL : 0; d += 2; }
	}
}
static int black(int b)                         /* all of a buffer: the borders stay so. 0: this is no screen for the engine */
{
	struct RenderInfo ri;
	const LONG lock = p96LockBitMap(sb[b]->sb_BitMap, &ri);
	const int ok = lock && ri.RGBFormat == R5G6B5 && sees(ri.Memory, HIGH * (long)ri.BytesPerRow);
	int x, y;
	if (ok) for (y = 0; y < HIGH; y++) { volatile ULONG *d = (ULONG *)(ri.Memory + y * (long)ri.BytesPerRow); for (x = W / 2; x; x--) *d++ = 0; }
	if (lock) p96UnlockBitMap(sb[b]->sb_BitMap, lock);
	return ok;
}
/* One picture a frame at most: that is 50 a second on a screen of 50 Hz (Paul), as all modes of the OpenAARS's own driver are, and each picture then stays as long as the others.
   A core with a raster of its own for the card says when the vertical blank is: rtl/rtg/rtg_crtc.v and amiga_sw/rtg/minimig.card.asm, CRTC_STATUS, in MinimigAGA_TC64. Else 50 a second by the clock */
#define RASTER (*(volatile UWORD *)0xb80160)    /* $C7 in the upper byte, 1 in the lowest bit: vertical blank */
enum { LOOKS = 1 << 18 };                       /* at the raster for one frame, at most, whatever it says: 20 ms at 76 ns each, and one takes about 500 */
static int raster;
static const char *pace = "the card's raster";
static ULONG frame, blank_at;                   /* E clock ticks: how long a frame takes, and when one began */
static ULONG flipped[2];                        /* the last flip, the one before */
static void raster_find(void)                   /* the core's number is known already */
{
	ULONG first = 0;
	int k, n;
	raster = RASTER >> 8 == 0xc7;
	if (!raster) pace = "the clock: the card has no raster";
	for (k = 0; k < 9 && raster; k++) {
		n = LOOKS;
		while (RASTER & 1 && --n) ;
		while (!(RASTER & 1) && --n > 0) ;
		blank_at = eclock();
		if (!k) first = blank_at;
		if (n <= 0) { raster = 0; pace = "the clock: the raster stands still"; }
	}
	frame = (blank_at - first) / 8;
	if (raster && frame < efreq / 51) pace = "the clock: the raster is quicker";
	if (!raster || frame < efreq / 51) { raster = 0; frame = efreq / 50; blank_at = eclock(); }
}
static void next_frame(void)                    /* waits if the last flip was in this frame */
{
	const ULONG now = eclock(), begun = now - (now - blank_at) % frame;
	int n = LOOKS;
	if ((LONG)(flipped[0] - begun) < 0) return;
	if (!raster) { sleep_until(begun + frame); return; }
	sleep_until(begun + frame - efreq / 1000);              /* the last millisecond, awake: so the count of frames never drifts from the screen */
	while (!(RASTER & 1) && --n) ;
	blank_at = eclock();
	if (!n) { raster = 0; pace = "the clock: the raster stopped"; }
}
static void events(void)
{
	struct IntuiMessage *m;
	if (SetSignal(0, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C) quit = 1;
	while ((m = (struct IntuiMessage *)GetMsg(win->UserPort))) {
		if (m->Class == IDCMP_RAWKEY && !(m->Qualifier & IEQUALIFIER_REPEAT)) {
			if (m->Code == 0x59 || m->Code == 0x45) quit = 1;
			else if (m->Code == 0x50) fps_on ^= 1;
		}
		if (m->Class == IDCMP_MOUSEBUTTONS && !(m->Code & IECODE_UP_PREFIX)) quit = 1;
		ReplyMsg((struct Message *)m);
	}
}

/* STATS: ticks for a loop in registers, a fifth of a second or so: longer by what interrupts take */
static ULONG spin(void)
{
	ULONG n = 20000000;
	const ULONG t = eclock();
	__asm__ volatile("1: subq.l #1,%0\n bne.s 1b" : "+d"(n) : : "cc");
	return eclock() - t;
}
static ULONG spins(void) { const ULONG a = spin(), b = spin(), c = spin(), d = a < b ? a : b; return c < d ? c : d; }     /* what else runs only adds */

/* The parts of the film for STATS: up to which second */
static const struct { const char *name; float end; } parts[] = {
	{ "titles", 6.5 }, { "boxes", 17.8 }, { "towers", 23.5 }, { "bowling", 31.5 }, { "four squares", 36.5 }, { "white", 45 }, { "city", 50.4 }, { "grid", 60 },
	{ "donut", 65 }, { "tunnel", 66.7 }, { "days", 75.5 }, { "cheese", 1000 } };
enum { PARTS = sizeof parts / sizeof *parts };
static struct Part { ULONG n, all, lists, engine, slowest; float at; } part[PARTS + 1];          /* pictures, E clock ticks, and the second of the slowest; the last: the whole film */

#define TENTHS(at, n) (a[at] = (n), a[at + 1] = a[at] % 10, a[at] /= 10)
#define MS(e, n) (LONG)(1e4f * (e) / efreq / (n) + .5f)
static void say_part(const char *name, const struct Part *p)
{
	LONG a[11];
	if (!p->n) return;
	a[0] = (LONG)name; TENTHS(1, (LONG)(10.f * efreq * p->n / p->all + .5f)); TENTHS(3, MS(p->lists, p->n)); TENTHS(5, MS(p->engine, p->n)); TENTHS(7, MS(p->slowest, 1)); TENTHS(9, (LONG)(10 * p->at));
	VPrintf((STRPTR)"%-12s %2ld.%ld fps, lists %2ld.%ld ms, engine %2ld.%ld; slowest %3ld.%ld at %2ld.%ld s\n", a);
}

/* not inlined: it saves FPU registers before its first line, so go() looks for the FPU */
static __attribute__((noinline)) const char *run(int stats, long start, long secs, int paula, int strobe)
{
	struct TagItem mt[] = { { TAG_P96(3), W }, { TAG_P96(4), HIGH }, { TAG_P96(5), 16 }, { TAG_P96(1), 1UL << R5G6B5 }, { TAG_DONE, 0 } };    /* width, height, depth, formats */
	struct TagItem play[] = { { AHI(80), TRUE }, { TAG_DONE, 0 } };
	ULONG id, t0, t1, t2, t3, ft, begin, making, ended, showing = 0, over20 = 0, over15 = 0, busy = 0, idle;
	long drawn = 0, fn = 0;
	int b, k, lastb, viaahi;
	const char *err;
	float t = 0;

	if (*(volatile UWORD *)0xdff3ea != 12847) return "This demo needs the board's 3D engine (compatible with Maggie 3D), and there is none.";
	if (!(treq.tr_node.io_Message.mn_ReplyPort = CreateMsgPort()) || OpenDevice((STRPTR)TIMERNAME, UNIT_ECLOCK, &treq.tr_node, 0)) return "No timer.";
	TimerBase = treq.tr_node.io_Device;
	{ struct EClockVal v; efreq = ReadEClock(&v); }
	per = efreq > 712000 ? 162 : 161;               /* NTSC, PAL */
	if (!(P96Base = OpenLibrary((STRPTR)"Picasso96API.library", 2)) || (id = p96BestModeIDTagList(mt)) == (ULONG)INVALID_ID)
		return "This demo needs Picasso96 with a 640x480 mode of 16 bits (R5G6B5).";

	if (!paula) ahi_open();
	say("Loading the shapes ...\n");
	if ((err = film_load())) return err;
	if (!strobe) shapes_calm();
	shapes_fifty();
	say("Loading the sound ...\n");
	if ((err = sound_load())) return err;
	say("Making the textures ...\n");
	t0 = eclock();
	{
		void *const lists = big(ENGINE_LISTS), *const textures = big(ENGINE_TEXTURES);
		if (!lists || !textures || !engine_open(lists, textures, big_seen))
			return unseen ? "The 3D engine needs memory at 40000000 or above for its textures." : "Not enough memory for the textures.";
	}
	making = eclock() - t0;
	from = start; sample0 = start * 44100;
	if (!ahi) {
		block0 = start * RATE / BLOCK;  /* a whole block: up to 20 ms earlier */
		from = block0 * (float)BLOCK / RATE;
		if (!(chip = AllocMem(2 * BLOCKS * BLOCK, MEMF_CHIP))) return "Not enough chip RAM for the sound.";
	}
	blank = AllocVec(12, MEMF_CHIP | MEMF_CLEAR);

	scr = OpenScreenTags(NULL, SA_DisplayID, id, SA_Width, W, SA_Height, HIGH, SA_Depth, 16, SA_Type, CUSTOMSCREEN,
			     SA_Quiet, TRUE, SA_ShowTitle, FALSE, SA_Draggable, FALSE, SA_Title, (ULONG)"Garden", TAG_DONE);
	if (!scr) return "Cannot open the screen.";
	win = OpenWindowTags(NULL, WA_CustomScreen, (ULONG)scr, WA_Left, 0, WA_Top, 0, WA_Width, W, WA_Height, HIGH,
			     WA_Borderless, TRUE, WA_Backdrop, TRUE, WA_Activate, TRUE, WA_RMBTrap, TRUE, WA_NoCareRefresh, TRUE,
			     WA_SimpleRefresh, TRUE, WA_IDCMP, IDCMP_RAWKEY | IDCMP_MOUSEBUTTONS, TAG_DONE);
	if (!win) return "Cannot open the window.";
	if (blank) SetPointer(win, blank, 1, 16, 0, 0);
	for (b = 0; b < 3; b++) if (!(sb[b] = AllocScreenBuffer(scr, NULL, b ? 0 : SB_SCREEN_BITMAP))) return "Not enough memory for three screens.";
	for (b = 0; b < 3; b++) if (!black(b)) return "The screen is not R5G6B5 in memory that the 3D engine sees.";
	SetTaskPri(FindTask(NULL), 5);
	if (ahi ? !ahi_load() || ahi_control(play) : !paula_start()) return ahi ? "AHI does not play." : "Both CIA-B timers are in use.";
	raster_find();
	music_begin();
	if (stats) { spin(); busy = spins(); music_begin(); }   /* the sound plays by the second one. Then from the start again, for this took most of a second */
	b = 0;
	ft = begin = ended = eclock(); flipped[0] = flipped[1] = begin - efreq;

	for (;;) {
		struct Part *p;
		struct RenderInfo ri;
		LONG lock;
		int ok;
		/* A flip shows from the next frame on, and with Picasso96 nothing waits for it. So the buffer whose turn it is can be seen until a frame has begun after the one that took its place */
		sleep_until(flipped[1] + frame);
		events();
		t = music_time();
		if (quit || t >= film_pictures / 60.f || (secs && t >= start + secs)) break;
		lastb = b; b = b == 2 ? 0 : b + 1;
		t0 = eclock();
		if (!(lock = p96LockBitMap(sb[b]->sb_BitMap, &ri))) { b = lastb; WaitTOF(); continue; }
		ri.Memory += (HIGH - H) / 2 * (long)ri.BytesPerRow;
		engine_picture(t * 60, (u32)ri.Memory, ri.BytesPerRow);
		t1 = eclock();
		ok = engine_run();
		t2 = eclock();
		if (t2 - ft >= efreq) { fps_set((drawn - fn) * 10.f * efreq / (t2 - ft) + .5f); ft = t2; fn = drawn; }
		if (ok && fps_on) digits(ri.Memory, ri.BytesPerRow);
		p96UnlockBitMap(sb[b]->sb_BitMap, lock);
		if (!ok) return "The 3D engine did not end.";
		next_frame();
		while (!ChangeScreenBuffer(scr, sb[b])) WaitTOF();
		t3 = eclock();
		flipped[1] = flipped[0]; flipped[0] = t3;
		drawn++;
		for (k = 0; t >= parts[k].end; k++) ;
		for (p = part + k; ; p = part + PARTS) {
			p->n++; p->all += t3 - ended; p->lists += t1 - t0; p->engine += t2 - t1;
			if (t3 - ended > p->slowest) { p->slowest = t3 - ended; p->at = t; }
			if (p == part + PARTS) break;
		}
		showing += t3 - ended - (t2 - t0);
		over20 += t3 - ended > efreq / 20; over15 += t3 - ended > efreq / 15;
		ended = t3;
	}
	begin = eclock() - begin;
	viaahi = ahi != 0;
	music_stop();
	if (stats && drawn) {
		LONG a[8];
		idle = spins();                 /* before the Shell has anything to print */
		for (k = 0; k < PARTS; k++) say_part(parts[k].name, part + k);
		say_part("ALL", part + PARTS);
		TENTHS(0, MS(showing, drawn));
		VPrintf((STRPTR)"  flip and wait for the screen %ld.%ld ms a picture\n", a);
		a[0] = drawn; a[1] = over20; a[2] = over15;
		VPrintf((STRPTR)"  %ld pictures; %ld took longer than 1/20 s, %ld of them longer than 1/15 s\n", a);
		TENTHS(0, (LONG)(10.f * efreq / frame + .5f)); a[2] = (LONG)pace; TENTHS(3, MS(making, 1000));
		VPrintf((STRPTR)"  %ld.%ld frames a second by %s; the textures took %ld.%ld s to make\n", a);
		if (!seen) VPrintf((STRPTR)"  SLOWER THAN IT CAN BE: no seen.dat that belongs to squares.dat\n", 0);
		a[0] = (LONG)(viaahi ? ahiname : "Paula"); TENTHS(1, (LONG)(10 * from)); TENTHS(3, (LONG)(10 * t)); a[6] = MS(begin, 10); a[5] = a[6] / 1000; a[6] %= 1000;
		VPrintf((STRPTR)"  played by %s, from second %ld.%ld to %ld.%ld in %ld.%03ld s\n", a);
		if (silent) { TENTHS(0, (LONG)(10 * silent)); VPrintf((STRPTR)"  THE SOUND STOPPED at second %ld.%ld: AHI did not call any more, and the E clock went on alone\n", a); }
		TENTHS(0, busy > idle ? (LONG)(1e3f * (busy - idle) / busy) : 0); a[2] = busy; a[3] = idle;
		VPrintf((STRPTR)"  the sound takes %ld.%ld %% of the processor (%ld ticks with it, %ld without)\n", a);
	}
	return 0;
}

static void cleanup(void)
{
	int i;
	music_stop();                                   /* a no-op unless it runs */
	if (scr && sb[0]) while (!ChangeScreenBuffer(scr, sb[0])) WaitTOF();
	WaitTOF(); WaitTOF();                           /* the other buffers are off the screen */
	for (i = 2; i >= 0; i--) if (sb[i]) FreeScreenBuffer(scr, sb[i]);
	if (win) CloseWindow(win);
	if (scr) CloseScreen(scr);
	if (chip) FreeMem(chip, 2 * BLOCKS * BLOCK);
	if (blank) FreeVec(blank);
	while (pieces) { void *const m = pieces; pieces = *(void **)m; FreeVec(m); }
	if (P96Base) CloseLibrary(P96Base);
	if (TimerBase) CloseDevice(&treq.tr_node);
	if (treq.tr_node.io_Message.mn_ReplyPort) DeleteMsgPort(treq.tr_node.io_Message.mn_ReplyPort);
}

int go(void)
{
	struct Process *pr;
	struct Message *wb = 0;
	struct RDArgs *ra = 0;
	LONG arg[6] = { 0 };
	const char *err = 0;
	int rc = 20;

	pr = (struct Process *)FindTask(NULL);
	if (!pr->pr_CLI) { WaitPort(&pr->pr_MsgPort); wb = GetMsg(&pr->pr_MsgPort); }
	DOSBase = (struct DosLibrary *)OpenLibrary((STRPTR)"dos.library", 39);
	IntuitionBase = (struct IntuitionBase *)OpenLibrary((STRPTR)"intuition.library", 39);
	GfxBase = (struct GfxBase *)OpenLibrary((STRPTR)"graphics.library", 39);
	if (DOSBase && IntuitionBase && GfxBase) {
		UtilityBase = (struct UtilityBase *)DOSBase->dl_UtilityBase;
		if (!wb && !(ra = ReadArgs((STRPTR)"STATS/S,FROM/N,TIME/N,PAULA/S,STROBE/S,HELP/S", arg, NULL))) PrintFault(IoErr(), (STRPTR)"Garden");
		else if (arg[5]) {
			say(
			"Elemental Square Garden, a film by 1/2-bit Cheese (2008)\n"
			"Amiga port by Kloot (2026), made without the original authors\n"
			"\n"
			"Garden [STATS] [FROM seconds] [TIME seconds] [PAULA] [STROBE] [HELP]\n"
			"  STATS   at the end: pictures a second for each part of the film\n"
			"  FROM    where to begin, 0 to 78\n"
			"  TIME    for how long\n"
			"  PAULA   sound from Paula, also if there is AHI\n"
			"  STROBE  the original's strobe, 15 flashes a second at 50 to 57 s\n"
			"  HELP    this text\n"
			"\n"
			"F1 shows or hides the pictures a second.\n"
			"Esc, F10, Ctrl-C or a mouse button end the film.\n"
			"Warning: the film has flashing pictures, and most of all with STROBE.\n");
			rc = 0;
		}
		else {
			const BYTE pri = pr->pr_Task.tc_Node.ln_Pri;
			const long start = arg[1] ? *(LONG *)arg[1] : 0, secs = arg[2] ? *(LONG *)arg[2] : 0;
			const BPTR con = wb ? Open((STRPTR)"CON:0/20/640/90/Garden", MODE_NEWFILE) : 0, old = con ? SelectOutput(con) : 0;
			say("Elemental Square Garden, a film by 1/2-bit Cheese (2008)\n"
				"graphics: maxon, music: D Fast; not for commercial use\n"
				"Amiga port by Kloot (2026), made without the original authors,\n"
				"and not endorsed by them\n"
				"Warning: the film has flashing pictures\n");
			err = start < 0 || start >= FILM_SECONDS || secs < 0 ? "FROM and TIME are seconds, and the film has 79." :
			      !(SysBase->AttnFlags & AFF_FPU40) ? "This demo needs a 68080: a processor with an FPU." : run(arg[0] && !wb, start, secs, arg[3], arg[4]);
			cleanup();
			if (con) { SelectOutput(old); Close(con); }
			SetTaskPri((struct Task *)pr, pri);
			rc = err ? 10 : 0;
			if (err && !wb) { say(err); say("\n"); }
			if (err && wb) {
				struct EasyStruct es = { sizeof es, 0, (STRPTR)"Garden", (STRPTR)err, (STRPTR)"OK" };
				EasyRequestArgs(NULL, &es, NULL, NULL);
			}
		}
		if (ra) FreeArgs(ra);
	}
	if (GfxBase) CloseLibrary((struct Library *)GfxBase);
	if (IntuitionBase) CloseLibrary((struct Library *)IntuitionBase);
	if (DOSBase) CloseLibrary((struct Library *)DOSBase);
	if (wb) { Forbid(); ReplyMsg(wb); }
	return rc;
}

/* a shell gives 4 KB of stack: too little for Picasso96 under the drawing */
#define STACK 32768
int on_stack(struct StackSwapStruct *s, int (*f)(void));
__asm__(".text\n.balign 4\non_stack: move.l 4(%sp),%d0\n move.l 8(%sp),%d1\n movem.l %a2-%a3/%a6,-(%sp)\n move.l %d0,%a2\n move.l %d1,%a3\n"
	" move.l 4.w,%a6\n move.l %a2,%a0\n jsr -732(%a6)\n jsr (%a3)\n move.l %d0,%a3\n move.l 4.w,%a6\n move.l %a2,%a0\n jsr -732(%a6)\n" /* StackSwap */
	" move.l %a3,%d0\n movem.l (%sp)+,%a2-%a3/%a6\n rts\n");
__attribute__((used, section(".text.unlikely"))) int _start(void)
{
	struct StackSwapStruct s;
	int rc = 20;
	SysBase = *(struct ExecBase *volatile *)4;
	if ((s.stk_Lower = AllocMem(STACK, MEMF_ANY))) {
		s.stk_Upper = (ULONG)s.stk_Lower + STACK; s.stk_Pointer = (APTR)s.stk_Upper;
		rc = on_stack(&s, go);
		FreeMem(s.stk_Lower, STACK);            /* after the second swap this is ours again */
	}
	return rc;
}
