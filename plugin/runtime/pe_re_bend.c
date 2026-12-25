/* A skin that bends along its parts (pe_re_mount.h). */
#include <math.h>
#include "pe_re_mount.h"

const PeReBendRing *pe_re_bend_at(const PeReBend *bend, double x) {
    const PeReBendRing *near = bend->ring;
    for (unsigned i = 1; i < bend->rings; i++)
        if (fabs(bend->ring[i].x - x) < fabs(near->x - x)) near = &bend->ring[i];
    return near;
}
