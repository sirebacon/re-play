#ifndef PE_RE_DEPTH_H
#define PE_RE_DEPTH_H

/* One depth rule for what RE-Play sorts among a host's own actors: a room's foreground masks, door
 * scenes, props and effects, in the field and in battle alike. Whether Aya passes behind a cupboard
 * comes down to the cupboard's mask and her model landing on the right sides of each other in the
 * host's ordering table, so both are worked out here from one camera depth.
 *
 * Host-neutral: a host says how many of its camera units make one ordering step and which steps are
 * free; a game says what one unit of its mask depth is. tests/pe_re_depth_test.c holds PE1's actor
 * rule against this one. */

typedef struct PeReDepth {
    double re_per_host;        /* game units per host unit (RE-Play's room scale) */
    int host_z_per_step;       /* host camera Z per ordering step (PE1: 4, its faces sort at Z / 4) */
    int first, last;           /* the steps RE-Play may use, nearest and farthest (inclusive) */
} PeReDepth;

/* RE2's foreground masks keep camera Z / 32 (RE2 units) per pixel. */
#define PE_RE_MASK_UNIT_RE2 32

/* Where a point at game camera depth `z` (game units) sorts, in ordering steps (not cut to a whole
 * step: a caller that sorts several points takes their mean first). Steps grow with distance. */
static inline double pe_re_depth_at(const PeReDepth *d, double z) { return z / (d->host_z_per_step * d->re_per_host); }

/* A mask pixel's step from its stored depth: never nearer than `first` (the host's own top steps stay
 * free), -1 when past `last` (behind the backdrop: not drawn). */
static inline int pe_re_depth_mask_step(const PeReDepth *d, unsigned stored, int unit) {
    const int step = (int)pe_re_depth_at(d, (double)stored * unit);
    if (step > d->last) return -1;
    return step < d->first ? d->first : step;
}

/* How far a whole face is, from its corners' camera depths, as the PS1 works it out (gte_avsz3 and avsz4
 * with InitGeom's factors): about a quarter of their mean. A quad is one face, never two triangles. */
static inline int pe_re_depth_z(const double *z, int corners) {
    long sum = 0;
    for (int k = 0; k < corners; k++) sum += z[k] < 0 ? 0 : z[k] > 65535 ? 65535 : (long)z[k];
    return (int)(sum * (corners == 4 ? 256 : 341) >> 12);
}

/* RE2 draws a lit model's face only from here on (JOINT.C SortGT3_neo, SortGT4_neo) */
#define PE_RE_DEPTH_Z_LIT_NEAREST 8

/* Where something at depth `z` (pe_re_depth_z) sorts. RE2 sorts in steps of 8 of these, a mask unit each,
 * and within a step the masks draw last, then bodies, shadows, props and effects. A host's steps are
 * finer: this is the last one before the next mask unit, so the host's own actor in the same unit stays
 * in front, and what a host links there in RE2's order (its latest drawn first) draws in RE2's order. */
static inline int pe_re_depth_z_step(const PeReDepth *d, int z) {
    const int step = pe_re_depth_mask_step(d, ((unsigned)(z < 0 ? 0 : z > 0x1FFF ? 0x1FFF : z) >> 3) + 1, PE_RE_MASK_UNIT_RE2);
    return step < 0 ? d->last : step;
}

/* A face seen from behind, by three corners on screen (gte_nclip): RE2 doesn't draw it */
static inline int pe_re_face_turned_away(const double *a, const double *b, const double *c) {
    return (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]) < 0;
}

#endif
