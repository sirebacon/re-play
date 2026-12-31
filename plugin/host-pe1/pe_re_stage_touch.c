/* Aya's face, hands and feet where the source's person has theirs (pe_re_stage_touch.h) */
#include <math.h>
#include <string.h>
#include "pe_re_stage_touch.h"

void pe_re_touch_pose(const PeImpMd *md, const int (*angle)[3], int parts, const double root[3], PeReTouchPose *out) {
    const int none[3] = {0};
    pe_imp_parents(md, out->parent);
    pe_imp_pose_mats(md, none, angle, parts, out->turn, out->at, out->has);
    for (int i = 0; i < PE_IMP_PARTS_MAX; i++)
        for (int k = 0; out->has[i] && k < 3; k++) out->at[i][k] += root[k];
}

void *pe_re_her_standing(void *const *rows, void *now) {
    return rows[PE_RE_HER_STANDING_ROW] ? rows[PE_RE_HER_STANDING_ROW] : now;
}

static int wrap_angle12(int d) {
    d &= 0xFFF;
    return d >= 0x800 ? d - 0x1000 : d;
}
void pe_re_touch_shoulder(int clav_out[3], const int clav_idle[3], int upper_out[3], const int upper_idle[3]) {
    PeM3 was, now, arm;
    pe_imp_rot_yxz(clav_out, was);
    pe_imp_rot_yxz(upper_out, arm);
    pe_imp_mm(was, arm, arm);
    for (int a = 0; a < 3; a++) {
        const int delta = wrap_angle12(upper_out[a] - upper_idle[a]);
        clav_out[a] = (clav_idle[a] + delta / 4) & 0xFFF;
    }
    pe_imp_rot_yxz(clav_out, now);
    pe_imp_transpose(now, now);
    pe_imp_mm(now, arm, arm);
    pe_imp_to_yxz(arm, upper_out);
}

static double dot(const double a[3], const double b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

/* `turn` swung the shortest way that brings the direction `from` to `to` (neither needs length 1) */
static void swing(PeM3 turn, const double from[3], const double to[3]) {
    const double size = sqrt(dot(from, from) * dot(to, to));
    if (size < 1e-9) return;
    const double c = dot(from, to) / size;
    if (c < -0.999999) return;                  /* straight back: no way is the shortest */
    double x[3];
    for (int i = 0; i < 3; i++) x[i] = (from[(i + 1) % 3] * to[(i + 2) % 3] - from[(i + 2) % 3] * to[(i + 1) % 3]) / size;
    const double k = 1 / (1 + c);
    const PeM3 by = {{c + k * x[0] * x[0], k * x[0] * x[1] - x[2], k * x[0] * x[2] + x[1]},
                     {k * x[0] * x[1] + x[2], c + k * x[1] * x[1], k * x[1] * x[2] - x[0]},
                     {k * x[0] * x[2] - x[1], k * x[1] * x[2] + x[0], c + k * x[2] * x[2]}};
    pe_imp_mm(by, turn, turn);
}

static void own_turn(const PeReTouchPose *pose, int part, int angle[3]) {
    PeM3 back, own;
    if (pose->parent[part] < 0) {
        pe_imp_to_yxz(pose->turn[part], angle);
        return;
    }
    pe_imp_transpose(pose->turn[pose->parent[part]], back);
    pe_imp_mm(back, pose->turn[part], own);
    pe_imp_to_yxz(own, angle);
}

void pe_re_touch_limb(PeReTouchPose *pose, int upper, int lower, int end, const double to[3], const double bend[3], int (*angle)[3]) {
    if (!pose->has[end] || pose->parent[lower] != upper || pose->parent[end] != lower) return;
    double *a = pose->at[upper], *b = pose->at[lower], *c = pose->at[end];
    double first[3], second[3], way[3], side[3], bent[3], rest[3];
    for (int k = 0; k < 3; k++) first[k] = b[k] - a[k], second[k] = c[k] - b[k], way[k] = to[k] - a[k];
    const double l1 = sqrt(dot(first, first)), l2 = sqrt(dot(second, second));
    double far = sqrt(dot(way, way));
    if (l1 < 1e-6 || l2 < 1e-6 || far < 1e-6) return;
    for (int k = 0; k < 3; k++) way[k] /= far;
    const double most = (l1 + l2) * 0.999, least = fabs(l1 - l2) * 1.001;
    far = far > most ? most : far < least ? least : far;
    const double *middle = bend && dot(bend, bend) > 0 ? bend : first;
    const double along = dot(middle, way);      /* the middle joint's side: off the line to the end */
    for (int k = 0; k < 3; k++) side[k] = middle[k] - along * way[k];
    const double off = sqrt(dot(side, side));
    if (off < 1e-6) return;
    const double foot = (l1 * l1 - l2 * l2 + far * far) / (2 * far), out = sqrt(fmax(0, l1 * l1 - foot * foot));
    for (int k = 0; k < 3; k++) bent[k] = foot * way[k] + out * side[k] / off, rest[k] = far * way[k] - bent[k];
    swing(pose->turn[upper], first, bent);
    swing(pose->turn[lower], second, rest);
    for (int k = 0; k < 3; k++) b[k] = a[k] + bent[k], c[k] = b[k] + rest[k];
    own_turn(pose, upper, angle[upper]), own_turn(pose, lower, angle[lower]), own_turn(pose, end, angle[end]);
}

int pe_re_touch_left_hand(const int fingers[3], const int palm[3], PeM3 out) {
    double z[3], x[3];
    for (int k = 0; k < 3; k++) z[k] = -fingers[k], x[k] = -palm[k];
    const double size = sqrt(dot(z, z));
    if (size < 1e-6) return 0;
    for (int k = 0; k < 3; k++) z[k] /= size;
    const double along = dot(x, z);
    for (int k = 0; k < 3; k++) x[k] -= along * z[k];
    const double off = sqrt(dot(x, x));
    if (off < 1e-6) return 0;
    for (int k = 0; k < 3; k++) out[k][0] = x[k] / off, out[k][2] = z[k];
    for (int k = 0; k < 3; k++) {
        const int a = (k + 1) % 3, b = (k + 2) % 3;
        out[k][1] = out[a][2] * out[b][0] - out[b][2] * out[a][0];
    }
    return 1;
}

void pe_re_touch(const PeReTouch *t, const PeImpMd *md, int parts, double root[3], int (*angle)[3]) {
    PeReTouchPose pose;
    double face[3];
    pe_re_touch_pose(md, angle, parts, root, &pose);
    if (t->head < 0 || t->head >= parts || !pose.has[t->head]) return;
    pe_imp_mv(pose.turn[t->head], t->face, face);
    for (int k = 0; k < 3; k++) root[k] += t->face_to[k] - face[k] - pose.at[t->head][k];
    pe_re_touch_pose(md, angle, parts, root, &pose);
    for (int i = 0; i < t->limbs; i++) {
        const int end = t->limb[i].part[2];
        double mid[3], to[3];
        if (t->limb[i].turned) memcpy(pose.turn[end], t->limb[i].turn, sizeof pose.turn[end]);
        pe_imp_mv(pose.turn[end], t->limb[i].mid, mid);
        for (int k = 0; k < 3; k++) to[k] = t->limb[i].to[k] - mid[k];
        pe_re_touch_limb(&pose, t->limb[i].part[0], t->limb[i].part[1], end, to, t->limb[i].bend, angle);
    }
}
