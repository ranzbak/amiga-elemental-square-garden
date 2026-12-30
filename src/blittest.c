/* BlitTest: how fast the blitter fills on this machine, fed by the CPU and fed by the copper, and what the CPU's own work loses meanwhile; and from which size on a rectangle costs the CPU less as a piece of a copper
   list than drawn by itself. For any AGA machine with a 68020 or better: no FPU, no graphics card, 1 MB. One table, which decides how the demos use the blitter: plan/doing/E06.
   How: the time is CIA-B's count of screen lines, 64 us each. Each figure is 0.1 to 0.2 s of work, with interrupts off and all rows of the screen shown, black. The blitter is polite (BLTPRI off). */
#include <stdarg.h>
#pragma pack(push, 2)
#include <exec/exec.h>
#include <exec/execbase.h>
#include <dos/dosextens.h>
#include <intuition/intuition.h>
#include <graphics/gfxbase.h>
#include <graphics/modeid.h>
#include <hardware/custom.h>
#include <hardware/cia.h>
#include <hardware/dmabits.h>
#include <hardware/intbits.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#pragma pack(pop)

typedef unsigned long u32;
#define custom ((volatile struct Custom *)0xdff000)
#define ciab   ((volatile struct CIA *)0xbfd000)
struct ExecBase *SysBase;
struct DosLibrary *DOSBase;
struct IntuitionBase *IntuitionBase;
struct GfxBase *GfxBase;
__attribute__((used)) static const char ver[] = "$VER: BlitTest 1.0 (30.12.2026)";

enum { ROWS = 180, RECTS = 100, SIZES = 4, BANK = 32768, FAST = 256 * 1024 };
enum { NOTHING, FASTRAM, CHIPRAM };             /* what the CPU does meanwhile */
static const short size[SIZES] = { 8, 16, 32, 64 };
static const struct { const char *name; ULONG mode; int wide, planes; } screen[2] = { { "320x180, 5 planes", LORES_KEY, 320, 5 }, { "640x360, 4 planes", HIRES_KEY, 640, 4 } };
typedef struct { u32 fills, work; } Speed;      /* fills: KB or rectangles a second; work: KB/s */
static struct { u32 fast, chip; Speed big[2][3], small[2][3]; u32 draw[SIZES], list[SIZES], blit[SIZES]; } result[2];

static struct Screen *scr;
static UBYTE *plane[8], *block;                 /* block: chip RAM for the copper's lists */
static u32 *head, *list, *idle, *fast;
static int pitch, wide, planes, high, rate, failed;     /* rate: lines a second */

void *memset(void *d, int v, unsigned long n) { UBYTE *p = d; while (n--) { *p++ = v; __asm__ volatile(""); } return d; }

static u32 lines(void) { const u32 h = ciab->ciatodhi, m = ciab->ciatodmid; return h << 16 | m << 8 | ciab->ciatodlow; }        /* high holds the others until low is read */
/* When the count goes on by a carry, it is 4096 less for some us (a fault of the 8520): so begin where it goes on by one, and never go back */
static u32 begin(void) { u32 a = lines(), b, n = 4000000; while ((b = lines()) != a + 1 && --n) a = b; if (!n) failed = 3; return b; }
static u32 since(u32 t) { u32 n; while ((n = lines() - t & 0xffffff) >> 23) ; return n; }
/* one at least: the division by it */
static u32 took(u32 t) { const u32 n = since(t); return n ? n : 1; }

/* ------------------------------------------------------------------ the CPU's work: 1 KB in fast RAM, or 256 bytes to chip RAM */
static u32 done;
static void work(int what)
{
	static u32 at; int i;
	if (what == FASTRAM) {
		u32 *p = fast + at;             /* 256 KB in turn: more than any cache here */
		for (i = 32; i--; p += 8) { p[0] += i; p[1] += i; p[2] += i; p[3] += i; p[4] += i; p[5] += i; p[6] += i; p[7] += i; }
		at = at + 256 & FAST / 4 - 1; done += 4;
	} else if (what == CHIPRAM) {
		volatile u32 *p = (u32 *)plane[7];              /* not shown */
		for (i = 8; i--; p += 8) { p[0] = i; p[1] = i; p[2] = i; p[3] = i; p[4] = i; p[5] = i; p[6] = i; p[7] = i; }
		done++;
	} else for (i = 50; i--; ) __asm__ volatile("");        /* so that the questions do not take the bus from the blitter */
}
static u32 kbs(u32 n, u32 t) { return n * (rate / 4) / t; }                                      /* n: pieces of 256 bytes */

/* ------------------------------------------------------------------ the blitter, fed by the CPU */
static int busy(void) { (void)custom->dmaconr; return custom->dmaconr & DMAF_BLTDONE; }          /* twice: the first Agnus says it too late */
static void ready(void)
{
	int n = 1000000;
	while (custom->dmaconr & DMAF_BLTDONE) if (!--n) { failed = 1; return; }                 /* over 0.2 s, a blit takes 10 ms at most */
}
static void whole(int i)
{
	custom->bltcon0 = i & 1 ? 0x1ff : 0x100; custom->bltcon1 = 0; custom->bltdmod = pitch - wide / 8;
	custom->bltdpt = plane[i % planes]; custom->bltsize = ROWS << 6 | wide / 16;
}
/* where a rectangle is in a plane, in words, and the masks of its left and right end */
typedef struct { u32 at; int words, h, left, right, x; } Rect;
static Rect rect(int i, int s)
{
	Rect r; const int x = (i * 73 + 5) % (wide - 80), y = i * 41 % (ROWS - 64), end = x + s - 1;
	r.x = x; r.h = s; r.at = y * pitch + (x >> 4) * 2; r.words = (end >> 4) - (x >> 4) + 1; r.left = 0xffff >> (x & 15); r.right = 0xffff << 15 - (end & 15) & 0xffff;
	return r;
}
/* D = A or C, D = C without A; A is the masks */
#define CON0(grey, k) ((grey) >> (k) & 1 ? 0x3fa : 0x30a)
static void blit_rect(int i, int s)
{
	const Rect r = rect(i, s); int k;
	for (k = 0; k < 4; k++) {
		void *const at = plane[k] + r.at;
		ready();
		if (!k) { custom->bltcon1 = 0; custom->bltafwm = r.left; custom->bltalwm = r.right; custom->bltcmod = custom->bltdmod = pitch - 2 * r.words; }
		custom->bltcon0 = CON0(i, k); custom->bltcpt = at; custom->bltdpt = at; custom->bltsize = r.h << 6 | r.words;
	}
}
/* ------------------------------------------------------------------ and by the copper
   At each vertical blank the copper begins again at the top, with the screen's list, and that one ends with a jump to COP2LC. So after each blit the list says there where to go on: the low half is enough, for the
   list lies in one bank of 64 KB. If the blank comes between a blit and that, the blit is made twice, and nobody sees it. The end tells the CPU by the copper's interrupt bit. */
#define MOVE(reg, v) (*l++ = (u32)(reg) << 16 | (u32)(v) & 0xffff)
#define BLIT_DONE (*l++ = 0x00010000)           /* wait for line 0 and the blitter */
#define NEXT (l++, l[-1] = 0x00860000 | (u32)l & 0xffff)
static u32 *end(u32 *l) { BLIT_DONE; MOVE(0x9c, INTF_SETCLR | INTF_COPER); MOVE(0x86, (u32)idle); *l++ = 0xfffffffe; return l; }
static u32 *list_whole(u32 *l, int i)
{
	const u32 at = (u32)plane[i % planes];
	BLIT_DONE; MOVE(0x40, i & 1 ? 0x1ff : 0x100); MOVE(0x42, 0); MOVE(0x66, pitch - wide / 8); MOVE(0x54, at >> 16); MOVE(0x56, at); MOVE(0x58, ROWS << 6 | wide / 16); NEXT;
	return l;
}
static u32 *list_rect(u32 *l, int i, int s)
{
	const Rect r = rect(i, s); int k;
	for (k = 0; k < 4; k++) {
		const u32 at = (u32)plane[k] + r.at;
		BLIT_DONE;
		if (!k) { MOVE(0x42, 0); MOVE(0x44, r.left); MOVE(0x46, r.right); MOVE(0x60, pitch - 2 * r.words); MOVE(0x66, pitch - 2 * r.words); }
		MOVE(0x40, CON0(i, k)); MOVE(0x48, at >> 16); MOVE(0x4a, at); MOVE(0x54, at >> 16); MOVE(0x56, at); MOVE(0x58, r.h << 6 | r.words); NEXT;
	}
	return l;
}
static void list_rects(int s) { u32 *l = list; int i; for (i = 0; i < RECTS; i++) l = list_rect(l, i, s); end(l); }
static void list_run(int what)
{
	const u32 t = begin();
	custom->intreq = INTF_COPER;
	custom->cop2lc = (u32)list; custom->copjmp2 = 0;
	do {
		work(what);
		if (since(t) > (u32)rate) { failed = 2; return; }
	} while (!(custom->intreqr & INTF_COPER));
}
/* ------------------------------------------------------------------ the CPU draws it, a long at a time */
static void draw_rect(int i, int s)
{
	const Rect r = rect(i, s); const int bit = r.x & 31, n = (bit + s - 1 >> 5) - 1; const u32 left = 0xffffffff >> bit, right = 0xffffffff << 31 - (bit + s - 1 & 31); int k, y, j;
	for (k = 0; k < 4; k++) {
		volatile u32 *p = (u32 *)(plane[k] + r.at - (r.x >> 4 & 1) * 2); const u32 v = i >> k & 1 ? 0xffffffff : 0;
		for (y = s; y--; p += pitch / 4) {
			if (n < 0) { const u32 m = left & right; *p = *p & ~m | v & m; continue; }
			*p = *p & ~left | v & left;
			for (j = 1; j <= n; j++) p[j] = v;
			p[j] = p[j] & ~right | v & right;
		}
	}
}
/* ------------------------------------------------------------------ the figures */
static Speed fills(int copper, int small, int what)
{
	Speed s = { 0, 0 }; u32 n = 0, t; int i, each = small ? RECTS : 2 * planes;
	if (copper) { if (small) list_rects(16); else { u32 *l = list; for (i = 0; i < each; i++) l = list_whole(l, i); end(l); } }
	done = 0; t = begin();
	do {
		if (copper) list_run(what);
		else for (i = 0; i < each; i++) if (small) blit_rect(i, 16); else { whole(i); do work(what); while (busy() && since(t) < 2 * (u32)rate); }
		n += each;
	} while (since(t) < (u32)rate / 5 && !failed);
	if (!copper) ready();
	t = took(t); s.work = kbs(done, t); s.fills = small ? n * rate / t : kbs(n * (wide / 8 * ROWS) / 256, t);
	return s;
}
static u32 alone(int what)
{
	u32 t = begin(); int i;
	done = 0;
	do for (i = 20; i--; ) { work(what); (void)busy(); } while (since(t) < (u32)rate / 5);
	return kbs(done, took(t));
}
/* tenths of a microsecond for a rectangle */
static u32 each(int how, int s)
{
	u32 n = 0, t; int i;
	list_rects(s); t = begin();
	do {
		if (!how) for (i = 0; i < RECTS; i++) draw_rect(i, s); else if (how == 1) list_rects(s); else list_run(NOTHING);
		n++;
	} while (since(t) < (u32)rate / 10 && !failed);
	return took(t) * (10000000 / rate) / (n * RECTS);
}
static void measure(int k)
{
	int i, j;
	result[k].fast = alone(FASTRAM); result[k].chip = alone(CHIPRAM);
	for (i = 0; i < 2; i++) for (j = 0; j < 3 && !failed; j++) { result[k].big[i][j] = fills(i, 0, j); if (i || !j) result[k].small[i][j] = fills(i, 1, j); }
	for (i = 0; i < SIZES && !failed; i++) { result[k].draw[i] = each(0, size[i]); result[k].list[i] = each(1, size[i]); result[k].blit[i] = each(2, size[i]); }
}
/* The screen's own copper list up to where it ends at the bottom, with this many planes, then the jump. 0: it is not as it should be */
static int copy_list(void)
{
	const struct View *const v = GfxBase->ActiView; const struct cprlist *const c = v ? v->LOFCprList : 0; const UWORD *s; u32 *l = head; int i, found = 0;
	if (!c || v->SHFCprList) return 0;
	s = c->start; i = c->MaxCount;
	for (; i-- && !(*s == 0xffff && s[1] == 0xfffe); s += 2) {
		if (*s & 1 && *s >= 0xc000) break;
		if ((u32 *)l >= list - 2) return 0;
		*l = (u32)*s << 16 | s[1];
		if (*s == 0x100 && (s[1] & 0x7010) == 0x10) { *l = *l & ~0x7010 | planes << 12; found = 1; }
		l++;
	}
	MOVE(0x8a, 0); *l++ = 0xfffffffe;
	return found;
}
static const char *test(int k)
{
	static ULONG black[2 + 3 * 256] = { 256UL << 16 }; struct Window *win; struct View *view; const char *err = 0; UWORD dma, req; int i;
	wide = screen[k].wide; planes = screen[k].planes;
	/* 8 planes, of which fewer are shown: so the OS takes the widest fetch, as for the demos */
	if (!(scr = OpenScreenTags(NULL, SA_DisplayID, screen[k].mode, SA_Width, wide, SA_Height, high, SA_Depth, 8, SA_Type, CUSTOMSCREEN, SA_Colors32, (ULONG)black, SA_Quiet, TRUE, SA_ShowTitle, FALSE, TAG_DONE)))
		return "Cannot open the screen: too little chip RAM?";
	win = OpenWindowTags(NULL, WA_CustomScreen, (ULONG)scr, WA_Width, wide, WA_Height, high, WA_Borderless, TRUE, WA_Backdrop, TRUE, WA_Activate, TRUE, WA_RMBTrap, TRUE, TAG_DONE);
	WaitTOF(); WaitTOF();
	pitch = scr->RastPort.BitMap->BytesPerRow;
	for (i = 0; i < 8; i++) plane[i] = scr->RastPort.BitMap->Planes[i];
	if (!win || !copy_list()) err = "The screen's copper list is not as it should be.";
	else {
		view = GfxBase->ActiView;
		LoadView(NULL); WaitTOF(); WaitTOF();
		OwnBlitter(); WaitBlit();
		Disable();
		dma = custom->dmaconr; req = custom->intreqr;
		custom->dmacon = DMAF_SPRITE | DMAF_DISK | DMAF_BLITHOG;
		custom->copcon = 2;                             /* the copper may write the blitter's registers */
		custom->cop1lc = (ULONG)head; custom->cop2lc = (ULONG)idle; custom->copjmp1 = 0;
		custom->dmacon = DMAF_SETCLR | DMAF_MASTER | DMAF_RASTER | DMAF_COPPER | DMAF_BLITTER;
		custom->bltadat = 0xffff; custom->bltafwm = custom->bltalwm = 0xffff;
		measure(k);
		custom->dmacon = DMAF_COPPER;                   /* a list that did not end ends here */
		ready();
		custom->copcon = 0; custom->cop1lc = (ULONG)GfxBase->copinit;
		if (!(req & INTF_COPER)) custom->intreq = INTF_COPER;
		custom->dmacon = DMAF_SETCLR | dma & (DMAF_ALL | DMAF_BLITHOG);
		Enable();
		DisownBlitter();
		LoadView(view); WaitTOF(); WaitTOF();
		if (failed) err = failed == 1 ? "A blit did not end." : "The copper did not come to the end of a list of blits.";
	}
	if (win) CloseWindow(win);
	CloseScreen(scr); RethinkDisplay();
	return err;
}
/* ------------------------------------------------------------------ the table */
static void say(const char *s) { PutStr((STRPTR)s); }
#define MB(v) (v) / 1000, (v) % 1000 / 10
static void print(const char *s, ...) { va_list a; va_start(a, s); VPrintf((STRPTR)s, (LONG *)a); va_end(a); }          /* each argument is a long */
static void say_fills(const char *name, const Speed *s, int k, int big)
{
	static const char *const how[3] = { "%s%6ld.%02ld MB/s", "%6ld.%02ld MB/s, CPU %3ld%%", "%6ld.%02ld MB/s, CPU %3ld%%" }; int j;
	for (j = 0; j < 3; j++) {
		const u32 v = s[j].fills, all = j == FASTRAM ? result[k].fast : result[k].chip, part = (s[j].work * 100 + all / 2) / (all ? all : 1);
		if (j && !v) break;
		if (big) { if (j) print(how[j], MB(v), part); else print(how[0], name, MB(v)); }
		else if (j) print("%7ld /s,   CPU %3ld%%", v, part); else print("%s%7ld /s  ", name, v);
	}
	say("\n");
}
static void table(void)
{
	static const struct { int bit; const char *name; } cpu[] = { { 10, "68080" }, { 7, "68060" }, { 3, "68040" }, { 2, "68030" }, { 1, "68020" }, { 0, "68010" } };
	const int flags = SysBase->AttnFlags; int i, k;
	for (i = 0; i < 5 && !(flags >> cpu[i].bit & 1); i++) ;
	print("BlitTest 1.0: %s%s, chip RAM %ld.%02ld MB/s; %s, %ld KB chip, %ld KB fast\n", cpu[i].name, flags & (AFF_68881 | AFF_68882 | AFF_FPU40) ? " with FPU" : "", MB(result[0].chip), high == 256 ? "PAL" : "NTSC",
		AvailMem(MEMF_CHIP | MEMF_TOTAL) >> 10, AvailMem(MEMF_FAST | MEMF_TOTAL) >> 10);
	for (k = 0; k < 2; k++) {
		print("\n%s; the CPU alone: chip RAM %ld.%02ld, %s RAM %ld.%02ld MB/s\n", screen[k].name, MB(result[k].chip), TypeOfMem(fast) & MEMF_FAST ? "fast" : "NO FAST", MB(result[k].fast));
		say("Fills, fed by          alone        and the CPU in fast RAM  and the CPU to chip RAM\n");
		say_fills("planes  CPU   ", result[k].big[0], k, 1); say_fills("        copper", result[k].big[1], k, 1);
		say_fills("16x16x4 CPU   ", result[k].small[0], k, 0); say_fills("        copper", result[k].small[1], k, 0);
	}
	print("\nus for one, 4 planes   %s             %s\n", screen[0].name, screen[1].name);
	say("              CPU draws   writes list  blitter    CPU draws   writes list  blitter\n");
	for (i = 0; i < SIZES; i++) {
		print("%6ldx%-2ld", size[i], size[i]);
		for (k = 0; k < 2; k++) print("  %7ld.%ld  %9ld.%ld %8ld.%ld  ", result[k].draw[i] / 10, result[k].draw[i] % 10, result[k].list[i] / 10, result[k].list[i] % 10, result[k].blit[i] / 10, result[k].blit[i] % 10);
		say("\n");
	}
	say("The list costs the CPU less from");
	for (k = 0; k < 2; k++) {
		for (i = SIZES; i && result[k].list[i - 1] < result[k].draw[i - 1]; i--) ;
		if (i < SIZES) print(k ? ", %ldx%ld" : " %ldx%ld", size[i], size[i]); else say(k ? ", no size" : " no size");
	}
	say(" on.\nBlack screen, all its rows fetched, OS off, BLTPRI off; 0.1-0.2 s each, by CIA-B's lines.\n");
}

__attribute__((used, section(".text.unlikely"))) int _start(void)
{
	const char *err = 0; struct Process *pr; struct Message *wb = 0; int k, rc = 20; BPTR con = 0, old = 0;
	SysBase = *(struct ExecBase *volatile *)4;
	pr = (struct Process *)FindTask(NULL);
	if (!pr->pr_CLI) { WaitPort(&pr->pr_MsgPort); wb = GetMsg(&pr->pr_MsgPort); }
	DOSBase = (struct DosLibrary *)OpenLibrary((STRPTR)"dos.library", 39);
	IntuitionBase = (struct IntuitionBase *)OpenLibrary((STRPTR)"intuition.library", 39);
	GfxBase = (struct GfxBase *)OpenLibrary((STRPTR)"graphics.library", 39);
	if (DOSBase && IntuitionBase && GfxBase) {
		if (wb && (con = Open((STRPTR)"CON:0/0/640/256/BlitTest/CLOSE/WAIT", MODE_NEWFILE))) old = SelectOutput(con);
		if (!(GfxBase->ChipRevBits0 & GFXF_AA_ALICE)) SetChipRev(SETCHIPREV_BEST);
		high = GfxBase->DisplayFlags & PAL ? 256 : 200; rate = high == 256 ? 15625 : 15734;
		fast = AllocMem(FAST, MEMF_ANY); block = AllocMem(2 * BANK, MEMF_CHIP);
		if (!(GfxBase->ChipRevBits0 & GFXF_AA_ALICE)) err = "BlitTest needs AGA.";
		else if (!fast || !block) err = "Not enough memory.";
		else if (begin(), failed) err = "CIA-B does not count the screen's lines.";
		else {
			head = (u32 *)((u32)block + BANK - 1 & -BANK); list = head + 2048; idle = list - 1; *idle = 0xfffffffe;
			say("BlitTest: a black screen for some 8 seconds, then a table.\n");
			for (k = 0; k < 2 && !err; k++) err = test(k);
			if (!err) table();
		}
		if (block) FreeMem(block, 2 * BANK);
		if (fast) FreeMem(fast, FAST);
		if (err) { say(err); say("\n"); }
		rc = err ? 10 : 0;
		if (con) { SelectOutput(old); Close(con); }
	}
	if (GfxBase) CloseLibrary((struct Library *)GfxBase);
	if (IntuitionBase) CloseLibrary((struct Library *)IntuitionBase);
	if (DOSBase) CloseLibrary((struct Library *)DOSBase);
	if (wb) { Forbid(); ReplyMsg(wb); }
	return rc;
}
