/* The film's pictures for AGA by the CPU, 320x180 in bitplanes: docs/aga.md */
#pragma once
#include "shapes.h"

enum { AGA_W = 320, AGA_H = 180, AGA_CELL = 32, AGA_CELLS = AGA_W / AGA_CELL };         /* a cell: the pixels that a long of a plane shows */
/* A screen's buffer. was: what each cell of it shows, row by row: the colour's number if it is only one, else a hash of its longs; so it stays in the CPU's cache, and the longs would not */
typedef struct {
	volatile u32 *plane[8]; int pitch;      /* longs from row to row */
	u32 was[AGA_CELLS * AGA_H];
	int depth, colours; u32 colour[256];    /* what the last picture has to be shown with: 00RRGGBB */
	int longs;                              /* how many of them it had to write */
	u32 bitmaps;                            /* those that it shows, 0: none */
	u32 shapes;                             /* a hash of all that it shows, 0: draw it whatever it is */
} Buffer;
enum { AGA_CANVAS = AGA_W * AGA_H, AGA_NEW = 256 };             /* bytes; and what a cell in was is that has to be written, whatever it shows */

int aga_open(const void *dat, u32 size);        /* these three are shapes_open(), shapes_calm() and shapes_fifty() for this size: src/half.h */
void aga_calm(void);
void aga_fifty(void);
extern int aga_film_pictures;
int aga_bitmaps(const void *dat, u32 size, void *canvas);       /* aga.dat, from tools/agadat.py, after that; canvas: AGA_CANVAS bytes. 0: it is not that, or not for this squares.dat */
void aga_buffer(Buffer *b);                     /* its planes and pitch are set: makes all of it black */
void aga_picture(float time, Buffer *b);        /* in 1/60 s */
