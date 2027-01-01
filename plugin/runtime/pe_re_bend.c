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

static double apart(const short at[3], const double v[3]) {
    const double dx = at[0] - v[0], dy = at[1] - v[1], dz = at[2] - v[2];
    return dx * dx + dy * dy + dz * dz;
}

int pe_re_bend_point_near(const PeReBend *bend, const short (*at)[3], unsigned count, const double v[3], double within) {
    double near = within * within;
    int any = 0;
    for (unsigned n = 0; n < count; n++)
        if (apart(at[n], v) <= near) near = apart(at[n], v), any = 1;
    for (unsigned n = 0; any && n < count; n++) {   /* of the points there, the first with a row, as pe_re_bend_point_at */
        if (apart(at[n], v) != near) continue;
        for (unsigned i = bend->points; i-- > 0;) if ((unsigned)bend->point[i].number == n) return (int)i;
    }
    return -1;
}

int pe_re_bend_onto(const PeReBendPose pose[3], const double rest[3][3], int share, const double v[3], double out[3]) {
    const double (*m)[3] = pose[0].m, s = share / 4096.0;
    double to[3], inv[3][3];
    for (int r = 0; r < 3; r++) {
        to[r] = -pose[0].t[r];
        for (int k = 1; k < 3; k++) {
            double at = pose[k].t[r];
            for (int c = 0; c < 3; c++) at += pose[k].m[r][c] * (v[c] - rest[k][c]);
            to[r] += (k == 1 ? s : 1 - s) * at;
        }
    }
    const double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
                       m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    if (fabs(det) < 1e-12) return -1;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) {
            const int r1 = (c + 1) % 3, r2 = (c + 2) % 3, c1 = (r + 1) % 3, c2 = (r + 2) % 3;
            inv[r][c] = (m[r1][c1] * m[r2][c2] - m[r1][c2] * m[r2][c1]) / det;
        }
    for (int r = 0; r < 3; r++) out[r] = rest[0][r] + inv[r][0] * to[0] + inv[r][1] * to[1] + inv[r][2] * to[2];
    return 0;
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
