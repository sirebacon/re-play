/* A skin that bends along its parts (pe_re_mount.h). */
#include <math.h>
#include <stddef.h>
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

const PeReBendJoint *pe_re_bend_joint(const PeReBend *bend, unsigned part, const PeReBendPoint *row) {
    for (unsigned i = 0; i < bend->joints; i++) {
        const PeReBendJoint *j = &bend->joint[i];
        if (part == bend->mesh ? row && !row->share && row->other == j->upper : part == (unsigned)j->lower) return j;
    }
    return NULL;
}

double pe_re_bend_light(int lower, double y, double reach, const double n[3], double out[3]) {
    const double away = fmax(0, lower ? y : -y), share = 0.5 * fmax(0, 1 - away / reach);
    const double size = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]), round = hypot(n[0], n[2]);
    for (int k = 0; k < 3; k++) out[k] = n[k];
    if (share <= 0 || round < size / 4) return share;       /* its very end: there is no way round */
    out[1] *= 1 - 2 * share;                                /* the rounding of each half's end is not the limb's */
    const double now = sqrt(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
    for (int k = 0; k < 3; k++) out[k] *= size / now;
    return share;
}
