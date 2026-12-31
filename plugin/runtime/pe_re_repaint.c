#include "pe_re_repaint.h"

int pe_re_repaint_face(const PeReRepaint *r, unsigned part, int quad, unsigned face, uint8_t *du, uint8_t *dv) {
    int hit = 0;
    *du = *dv = 0;
    for (unsigned i = 0; r && i < r->count; i++) {
        const PeReRepaintFaces *f = &r->of[i];
        if (f->part != part) continue;
        int in = f->tris == PE_RE_REPAINT_ALL;
        const uint8_t *list = quad ? f->quad : f->tri;
        for (unsigned k = 0; !in && k < (quad ? f->quads : f->tris); k++) in = list[k] == face;
        if (in) hit = 1, *du = (uint8_t)(*du + f->du), *dv = (uint8_t)(*dv + f->dv);
    }
    return hit;
}
