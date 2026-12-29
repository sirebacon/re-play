#ifndef PE_RE_CANVAS_H
#define PE_RE_CANVAS_H
/* A PlayStation screen for a skin to draw on (pe_re_skin.h): 320 x 240, laid out once in the game's own
 * pixels, then sized to the window. Three canvas pixels to each of the game's (PE_RE_CANVAS_ZOOM), so small
 * letters can be drawn at two thirds and stay sharp. In a window of another shape the canvas is wider or
 * taller than the screen, which stays in its middle; what is drawn there fills the sides. Host-free. */
#include <stdint.h>

enum { PE_RE_CANVAS_WIDE = 320, PE_RE_CANVAS_TALL = 240, PE_RE_CANVAS_ZOOM = 3, PE_RE_CANVAS_TINT = 0x80 };

typedef struct {
    int w, h;                                  /* canvas pixels */
    int x0, y0;                                /* where the screen's corner is in them */
    uint8_t *rgb;
} PeReCanvas;

/* A TIM's picture in one of its palettes, read in place. */
typedef struct {
    const uint8_t *palette, *pixels;           /* PS1 colours; indices */
    unsigned w, h, stride, bits;               /* 4 or 8 bits a pixel */
} PeReTexture;

/* Black, shaped as a win_w x win_h window. 0 when it can't be made. */
int pe_re_canvas_open(PeReCanvas *c, int win_w, int win_h);
void pe_re_canvas_close(PeReCanvas *c);
/* Row `palette` of a TIM's palettes. 0 when it isn't a 4 or 8 bit TIM with that row. */
int pe_re_texture(PeReTexture *t, const uint8_t *tim, uint32_t size, unsigned palette);

/* Positions are canvas pixels from the screen's corner, so ZOOM times the game's. */

/* A PS1 colour as the PlayStation puts it on the screen: scaled by tint (TINT leaves it), nothing for colour 0,
 * and with `clear` half and half with what is under it where the colour's top bit is set. zoom x zoom pixels. */
void pe_re_canvas_put(PeReCanvas *c, int x, int y, int zoom, unsigned colour, int tint, int clear);
/* The w x h part of `t` at (u, v). */
void pe_re_canvas_sprite(PeReCanvas *c, const PeReTexture *t, int u, int v, int w, int h, int x, int y, int zoom, int tint, int clear);
/* The whole canvas in w x h tiles of `t`, one with its corner on the screen's. */
void pe_re_canvas_tiles(PeReCanvas *c, const PeReTexture *t, int u, int v, int w, int h);
/* A rectangle of one colour. */
void pe_re_canvas_fill(PeReCanvas *c, int x, int y, int w, int h, int r, int g, int b);
/* A rectangle of one colour, half and half with what is under it. */
void pe_re_canvas_shade(PeReCanvas *c, int x, int y, int w, int h, int r, int g, int b);
/* An RGBA picture sw x sh pixels large as a w x h one: its pixels as they are when made larger, their mean when smaller. */
void pe_re_canvas_image(PeReCanvas *c, const uint8_t *rgba, int sw, int sh, int x, int y, int w, int h, int tint);
/* The canvas as the whole window, win_w x win_h RGBA. 0 when there's no memory for it.
 * One thread's at a time. */
int pe_re_canvas_show(const PeReCanvas *c, uint8_t *rgba, int win_w, int win_h);
/* What it keeps of the last one, to make only the changed lines of the next: let go of as the screen closes. */
void pe_re_canvas_forget(void);

#endif
