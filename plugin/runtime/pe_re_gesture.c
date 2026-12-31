/* pe_re_gesture.c - a movement made by hand laid over a pose. See pe_re_gesture.h. */
#include "pe_re_gesture.h"

#include <math.h>
#include <string.h>

typedef double Quat[4];

static void times(const PeReTurn a, const PeReTurn b, PeReTurn out) {
    PeReTurn m;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) m[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c];
    memcpy(out, m, sizeof m);
}
static void back(const PeReTurn a, PeReTurn out) {
    PeReTurn m;
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) m[r][c] = a[c][r];
    memcpy(out, m, sizeof m);
}
static void of_angles(const int16_t turn[3], PeReTurn m) {
    const double unit = 3.14159265358979323846 / 2048;
    double s[3], c[3];
    for (int k = 0; k < 3; k++) s[k] = sin(turn[k] * unit), c[k] = cos(turn[k] * unit);
    const PeReTurn is = {{c[1] * c[2], -c[1] * s[2], s[1]},
                         {s[0] * s[1] * c[2] + c[0] * s[2], c[0] * c[2] - s[0] * s[1] * s[2], -s[0] * c[1]},
                         {s[0] * s[2] - c[0] * s[1] * c[2], c[0] * s[1] * s[2] + s[0] * c[2], c[0] * c[1]}};
    memcpy(m, is, sizeof is);
}
static void to_quat(const PeReTurn m, Quat q) {
    const double d[4] = {1 + m[0][0] + m[1][1] + m[2][2], 1 + m[0][0] - m[1][1] - m[2][2],
                         1 - m[0][0] + m[1][1] - m[2][2], 1 - m[0][0] - m[1][1] + m[2][2]};
    int most = 0;                               /* from its largest part, which can't be near 0 */
    for (int k = 1; k < 4; k++) if (d[k] > d[most]) most = k;
    const double x = m[2][1] - m[1][2], y = m[0][2] - m[2][0], z = m[1][0] - m[0][1];
    const double xy = m[0][1] + m[1][0], xz = m[0][2] + m[2][0], yz = m[1][2] + m[2][1];
    const Quat all[4] = {{d[0], x, y, z}, {x, d[1], xy, xz}, {y, xy, d[2], yz}, {z, xz, yz, d[3]}};
    const double size = 2 * sqrt(d[most]);
    for (int k = 0; k < 4; k++) q[k] = all[most][k] / size;
}
void pe_re_gesture_between(const PeReTurn a, const PeReTurn b, double k, PeReTurn out) {
    Quat p, q;
    to_quat(a, p), to_quat(b, q);
    double same = 0, size = 0;
    for (int i = 0; i < 4; i++) same += p[i] * q[i];
    const double way = same < 0 ? -1 : 1, angle = acos(fmin(fabs(same), 1)), s = sin(angle);
    const double from = s > 1e-4 ? sin((1 - k) * angle) / s : 1 - k, to = way * (s > 1e-4 ? sin(k * angle) / s : k);
    for (int i = 0; i < 4; i++) q[i] = from * p[i] + to * q[i], size += q[i] * q[i];
    size = sqrt(size);
    const double w = q[0] / size, x = q[1] / size, y = q[2] / size, z = q[3] / size;
    const PeReTurn m = {{1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)},
                        {2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)},
                        {2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)}};
    memcpy(out, m, sizeof m);
}

void pe_re_gesture_pose(const PeReGesture *g, double frame, const PeReTurn faces, unsigned bones, const int16_t *parent,
                        const int32_t (*rel)[3], PeReTurn *r, double (*t)[3]) {
    if (!g || !g->poses || frame <= 0 || frame >= g->frames || bones > PE_RE_GESTURE_PARTS) return;
    unsigned next = 0;
    while (next < g->poses && g->pose[next].frame <= frame) next++;
    const PeReGesturePose *a = next ? &g->pose[next - 1] : NULL, *b = next < g->poses ? &g->pose[next] : NULL;
    const double from = a ? a->frame : 0, to = b ? b->frame : g->frames;
    double k = to > from ? (frame - from) / (to - from) : 1;
    if (!a || !b) k = k * k * (3 - 2 * k);      /* gently out of her own pose, and back into it */

    PeReTurn was[PE_RE_GESTURE_PARTS], own[PE_RE_GESTURE_PARTS];
    memcpy(was, r, bones * sizeof *was);
    for (unsigned n = 0; n < bones; n++) {
        PeReTurn up;
        if (parent[n] < 0) memcpy(own[n], was[n], sizeof own[n]);
        else if (g->stays >> n & 1) memcpy(own[n], was[n], sizeof own[n]);      /* (in the room, not on its parent) */
        else back(was[parent[n]], up), times(up, was[n], own[n]);
    }
    for (unsigned i = 0; i < g->turns; i++) {
        const unsigned n = g->pose[0].turn[i].part;
        if (n >= bones) continue;
        PeReTurn left, right;
        memcpy(left, own[n], sizeof left), memcpy(right, own[n], sizeof right);
        if (a) of_angles(a->turn[i].turn, left);
        if (b) of_angles(b->turn[i].turn, right);
        const int room = parent[n] < 0 || (g->stays >> n & 1);
        if (a && room) times(faces, left, left);
        if (b && room) times(faces, right, right);
        pe_re_gesture_between(left, right, k, own[n]);
    }
    const double ahead = (a ? a->ahead : 0) * (1 - k) + (b ? b->ahead : 0) * k, stood = t[0][1];
    for (int c = 0; c < 3; c++) t[0][c] += faces[c][0] * ahead;
    t[0][1] = (a && a->height ? -a->height : stood) * (1 - k) + (b && b->height ? -b->height : stood) * k;
    for (unsigned n = 0; n < bones; n++) {      /* (a part's parent comes before it) */
        const int p = parent[n];
        if (p < 0) { memcpy(r[n], own[n], sizeof r[n]); continue; }
        if (g->stays >> n & 1) memcpy(r[n], own[n], sizeof r[n]);
        else times(r[p], own[n], r[n]);
        for (int c = 0; c < 3; c++) t[n][c] = t[p][c] + r[p][c][0] * rel[n][0] + r[p][c][1] * rel[n][1] + r[p][c][2] * rel[n][2];
    }
}

void pe_re_gesture_out_of(double k, const PeReTurn *was, const double at[3], unsigned bones, const int16_t *parent,
                          const int32_t (*rel)[3], PeReTurn *r, double (*t)[3]) {
    if (k >= 1 || bones > PE_RE_GESTURE_PARTS) return;
    PeReTurn now[PE_RE_GESTURE_PARTS];
    memcpy(now, r, bones * sizeof *now);
    for (unsigned n = 0; n < bones; n++) {      /* each part on its parent, or an arm would cut across her */
        const int p = parent[n];
        if (p < 0) {
            pe_re_gesture_between(was[n], now[n], k, r[n]);
            for (int c = 0; c < 3; c++) t[n][c] = at[c] + (t[n][c] - at[c]) * k;
            continue;
        }
        PeReTurn up, then, is;
        back(was[p], up), times(up, was[n], then);
        back(now[p], up), times(up, now[n], is);
        pe_re_gesture_between(then, is, k, is);
        times(r[p], is, r[n]);
        for (int c = 0; c < 3; c++) t[n][c] = t[p][c] + r[p][c][0] * rel[n][0] + r[p][c][1] * rel[n][1] + r[p][c][2] * rel[n][2];
    }
}

int pe_re_gesture_flies(const PeReGesture *g, double frames, const double from[3], const PeReTurn faces, double floor, double at[3]) {
    for (int c = 0; c < 3; c++) at[c] = from[c] + faces[c][0] * g->ahead * frames;
    at[1] = from[1] - g->up * frames + g->gravity * frames * frames / 2;
    return at[1] < floor;
}
int pe_re_gesture_flies_to(const PeReGesture *g, unsigned frames, const double from[3], const double to[3], double floor, double at[3]) {
    enum { LEAST = 3, MOST = 40, SLOWER = 6 };              /* the frames it takes; and what is left of its speed off what it hits */
    const double dx = to[0] - from[0], dz = to[2] - from[2], takes = ceil(hypot(dx, dz) / g->ahead);
    const double n = takes < LEAST ? LEAST : takes > MOST ? MOST : takes, back = frames > n ? frames - n : 0, t = frames > n ? n : frames;
    const double up = (from[1] - to[1] + g->gravity * n * n / 2) / n;
    at[0] = from[0] + dx / n * (t - back / SLOWER), at[2] = from[2] + dz / n * (t - back / SLOWER);
    at[1] = from[1] - up * t + g->gravity * t * t / 2 - g->up * back + g->gravity * back * back / 2;
    if (frames == (unsigned)n) return PE_RE_GESTURE_MEETS;
    return at[1] < floor || !back ? PE_RE_GESTURE_FLIES : PE_RE_GESTURE_NONE;
}
