#ifndef PE_RE_SHADOW_H
#define PE_RE_SHADOW_H

/* A floor shadow as the pieces a host draws: an oval of eight slices, dark in the middle and gone at the
 * rim, cut along the sheets the game sorts it in. A small body's shadow is one sheet. A large one's
 * (`tiled`) is three by three, each sheet sorted by its own corners and PE_RE_SHADOW_TILE_NEARER nearer,
 * so a long shadow lies right on a floor that is itself drawn as a model. Host-neutral. */

#define PE_RE_SHADOW_SLICES 8
#define PE_RE_SHADOW_TILE_NEARER 0x20   /* in the units of pe_re_depth_z */
#define PE_RE_SHADOW_PIECES_MAX 160     /* no oval is cut into more (pe_re_depth_test.c) */

typedef struct PeReShadowPiece {
    double at[3][2];             /* a triangle's corners: x and z from the shadow's middle, before its turn */
    double dark[3];              /* how dark each is: 1 in the middle, 0 at the rim */
    int sheet;                   /* the sheet it is part of */
} PeReShadowPiece;

typedef struct PeReShadowCut {
    int sheets, pieces;
    double sheet[9][4][2];       /* each sheet's corners, x and z: what it is sorted by */
    PeReShadowPiece piece[PE_RE_SHADOW_PIECES_MAX];
} PeReShadowCut;

void pe_re_shadow_cut(int half_x, int half_z, int tiled, PeReShadowCut *out);

#endif
