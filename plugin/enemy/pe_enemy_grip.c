#include <stddef.h>
#include "pe_enemy_grip.h"

int pe_grip_start(const PeGrip *g, PeGripState *s, const PeGripIn *in, const PeGripHost *h) {
    const PeGripState was = *s;
    *s = (PeGripState){0};
    s->born = was.born, s->life = was.life, s->up = in->up, s->loop = 1, s->size = 4096;
    g->start(s, in, h);
    return PE_GRIP_CLIP;
}

int pe_grip_step(const PeGrip *g, PeGripState *s, const PeGripIn *in, const PeGripHost *h) {
    s->ahead = 0, s->spin = 0, s->damage = 0, s->spares = 0;
    return g->step(s, in, h);
}

const char *pe_grip_clip(const PeGrip *g, int clip) {
    for (int i = 0; g && g->clip && g->clip[i]; i++)
        if (i == clip) return g->clip[i];
    return NULL;
}
