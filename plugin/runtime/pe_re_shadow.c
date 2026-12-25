#include "pe_re_shadow.h"

#include <string.h>

typedef struct { double x, z, dark; } Corner;

/* The part of a convex shape on one side of a line: x (or z) no less, or no more, than `edge` */
static int keep_side(const Corner *in, int n, int along_z, int above, double edge, Corner *out) {
    int kept = 0;
    for (int i = 0; i < n; i++) {
        const Corner *a = &in[i], *b = &in[(i + 1) % n];
        const double da = ((along_z ? a->z : a->x) - edge) * (above ? 1 : -1);
        const double db = ((along_z ? b->z : b->x) - edge) * (above ? 1 : -1);
        if (da >= 0) out[kept++] = *a;
        if ((da > 0 && db < 0) || (da < 0 && db > 0)) {
            const double t = da / (da - db);
            out[kept++] = (Corner){a->x + (b->x - a->x) * t, a->z + (b->z - a->z) * t, a->dark + (b->dark - a->dark) * t};
        }
    }
    return kept;
}

void pe_re_shadow_cut(int half_x, int half_z, int tiled, PeReShadowCut *out) {
    static const double k = 0.70710678;
    const double cx[PE_RE_SHADOW_SLICES] = {1, k, 0, -k, -1, -k, 0, k}, cz[PE_RE_SHADOW_SLICES] = {0, k, 1, k, 0, -k, -1, -k};
    memset(out, 0, sizeof *out);
    /* EM_SUB.C: the sheet runs from -half - 2 to half, across and (far edge first) along */
    const int x0 = -half_x - 2, z0 = half_z, x3 = half_x, z3 = -half_z - 2;
    const int dx = (x3 - x0) / 3, dz = (z3 - z0) / 3;
    const int xs[4] = {x0, x0 + dx, x0 + dx * 2, x3}, zs[4] = {z0, z0 + dz, z0 + dz * 2, z3};
    const int across = tiled ? 3 : 1;
    for (int row = 0; row < across; row++)
        for (int col = 0; col < across; col++) {
            const double left = xs[col], right = tiled ? xs[col + 1] : x3, high = zs[row], low = tiled ? zs[row + 1] : z3;
            const int sheet = out->sheets++;
            const double corner[4][2] = {{left, high}, {right, high}, {left, low}, {right, low}};
            memcpy(out->sheet[sheet], corner, sizeof corner);
            for (int s = 0; s < PE_RE_SHADOW_SLICES; s++) {
                const int e = (s + 1) % PE_RE_SHADOW_SLICES;
                Corner shape[8] = {{0, 0, 1}, {half_x * cx[s], half_z * cz[s], 0}, {half_x * cx[e], half_z * cz[e], 0}}, next[8];
                int n = 3;
                if (tiled) {
                    n = keep_side(shape, n, 0, 1, left, next);
                    n = keep_side(next, n, 0, 0, right, shape);
                    n = keep_side(shape, n, 1, 1, low, next);
                    n = keep_side(next, n, 1, 0, high, shape);
                }
                for (int i = 2; i < n && out->pieces < PE_RE_SHADOW_PIECES_MAX; i++) {
                    const Corner *c[3] = {&shape[0], &shape[i - 1], &shape[i]};
                    const double twice = (c[1]->x - c[0]->x) * (c[2]->z - c[0]->z) - (c[1]->z - c[0]->z) * (c[2]->x - c[0]->x);
                    if (twice > -1e-6 && twice < 1e-6) continue;       /* only touches the sheet */
                    PeReShadowPiece *p = &out->piece[out->pieces++];
                    p->sheet = sheet;
                    for (int j = 0; j < 3; j++) p->at[j][0] = c[j]->x, p->at[j][1] = c[j]->z, p->dark[j] = c[j]->dark;
                }
            }
        }
}
