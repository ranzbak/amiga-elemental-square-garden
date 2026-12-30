/* The film's pictures by the Honig 3D engine of the board (compatible with Apollo's Maggie 3D): docs/engine.md */
#pragma once
#include "shapes.h"

enum { ENGINE_LISTS = 352000, ENGINE_TEXTURES = 64000 };         /* bytes for the lists and for what is known of the textures, on multiples of 16: any memory */
/* the textures are made in what big() gives: memory that the engine sees, on a multiple of 64, or 0. 0: there is no room */
int engine_open(void *lists, void *textures, void *(*big)(u32 bytes));
void engine_picture(float time, u32 at, int pitch);     /* works out the picture of this time, in 1/60 s, for a card with RGB565; at: as the engine sees it */
int engine_run(void);                           /* and then draws it: nothing is written meanwhile but registers. 0: the engine did not end */

#ifdef HOST                                     /* the engine is tools/honig/model.c: it sees SEEN_BYTES at seen_mem */
extern u8 *seen_mem;
extern float engine_clocks; extern int engine_spans, engine_pixels;     /* of the last engine_run(), by CardCost's figures */
enum { SEEN_AT = 0x40000000, SEEN_BYTES = 64 << 20 };
#define SEES(p) (SEEN_AT + (u32)((const u8 *)(p) - seen_mem))
#else
#define SEES(p) ((u32)(p))
#endif
