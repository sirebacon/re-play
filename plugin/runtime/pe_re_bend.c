/* A skin that bends along its parts (pe_re_mount.h). */
#include <math.h>
#include "pe_re_mount.h"

const PeReBendRing *pe_re_bend_at(const PeReBend *bend, double x) {
    const PeReBendRing *near = bend->ring;
    for (unsigned i = 1; i < bend->rings; i++)
        if (fabs(bend->ring[i].x - x) < fabs(near->x - x)) near = &bend->ring[i];
    return near;
}

int pe_re_bend_point_at(const PeReBend *bend, const short (*at)[3], unsigned count, const short v[3]) {
    for (unsigned n = 0; n < count; n++) {
        if (at[n][0] != v[0] || at[n][1] != v[1] || at[n][2] != v[2]) continue;
        for (unsigned i = bend->points; i-- > 0;) if ((unsigned)bend->point[i].number == n) return (int)i;
    }
    return -1;
}
