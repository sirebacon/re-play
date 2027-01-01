#ifndef PE_RE_MIRROR_H
#define PE_RE_MIRROR_H

#include <stdint.h>

/* A room's mirror: which way it faces, what it reflects and whether the camera sees a body in it. Game-
 * neutral: a script's mirror command sets the plane (PeReMirror: its axis, where it stands, and how far it
 * runs), and any host draws each body a second time at its image. The rule is RE2's, written anew from how
 * it behaves (MD_SUB.C Mirror_view, Mirror_in_view, Mirror_model_cp):
 *  - axis 0: the glass stands across the room's z, at z = pos, and runs from min to max along x;
 *    axis 1: it stands across x, at x = pos, and runs along z; any other: a floor or ceiling at y = pos,
 *    which shows everyone.
 *  - the camera sees a body in it when the body and the camera are on the same side of the glass and the
 *    line from the camera to the body's image crosses the plane inside the glass.
 *  - the image is the body's own model, turned inside out by the reflection, tinted by the game's mirror
 *    colour (RE2's is a faint blue). */

struct PeReMirror;

enum { PE_RE_MIRROR_Z = 0, PE_RE_MIRROR_X = 1, PE_RE_MIRROR_Y = 2 };

/* The room axis (0 x, 1 y, 2 z) the mirror's plane stands across. */
int pe_re_mirror_axis(const struct PeReMirror *m);

/* A room point's image in the glass, in place. */
void pe_re_mirror_point(const struct PeReMirror *m, double p[3]);

/* 1 if the camera at `eye` (room units) sees the point `at` in the glass. */
int pe_re_mirror_sees(const struct PeReMirror *m, const double eye[3], const double at[3]);

/* A colour (r, g, b bytes) seen in the glass: each scaled by the mirror colour `rgb` (the PlayStation's
 * 0xBBGGRR, 0x80 a channel as it is; 0: no tint). */
void pe_re_mirror_tint(uint32_t rgb, uint8_t colour[3]);

#endif
