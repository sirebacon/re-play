#ifndef PE_RE_REPAINT_H
#define PE_RE_REPAINT_H
/* People repainted: some faces of a body take their picture from another page of it, a little further over, with that
 * page's palette (wounds, say). Which, by the game's own numbers, is its pack's (PeReGamePack.repaint); a run keeps
 * which marks each body has taken (PeReScdRun.em_painted), since a game may drop the mark once it has painted. */
#include <stdint.h>

enum { PE_RE_REPAINT_ALL = 0xFF };                 /* tris: every face of the part */
typedef struct {
    uint8_t part, du, dv;                          /* added to each corner, wrapping at 256 */
    uint8_t tris, quads;                           /* how many of each, by their numbers in the part */
    const uint8_t *tri, *quad;
} PeReRepaintFaces;
typedef struct {
    uint16_t mark;                                 /* the Type bit that asks for it */
    uint8_t keeps;                                 /* 1: the bit stays set */
    uint8_t page, palette, count;                  /* how far on from the body's first of each */
    const PeReRepaintFaces *of;
} PeReRepaint;

/* 1 when face `face` of `part` is repainted: *du, *dv are what its picture moves by (all that name it, added up) */
int pe_re_repaint_face(const PeReRepaint *r, unsigned part, int quad, unsigned face, uint8_t *du, uint8_t *dv);

#endif
