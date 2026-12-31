/* Meshes past a skeleton's parts (pe_re_spare.h). The swing is RE-Play's own code, written to the behaviour of RE2's
 * EM_SUB.C Kami_rot05 with W_rot and W_rot_x (a reference only). */
#include <math.h>
#include <stddef.h>
#include <string.h>
#include "pe_re_battle_rules.h"
#include "pe_re_spare.h"

#define TURN (6.283185307179586 / 4096)

const PeReSpares *pe_re_spares_of(const char *game, unsigned kind) {
    const PeReBattleRules *rules = pe_re_battle_rules(game);
    for (unsigned i = 0; rules && rules->spares && i < rules->nspares; i++)
        if (rules->spares[i].kind == kind) return &rules->spares[i];
    return NULL;
}

unsigned pe_re_spare_mesh(const PeReSpares *s, unsigned behaviour, unsigned part) {
    return s && s->hand_mesh && part == s->hand && (behaviour & s->hand_type) ? s->hand_mesh : part;
}

/* m = the turn about an axis (0 x, 1 y, 2 z) by `angle`, times m */
static void turn_by(int axis, int angle, double m[3][3]) {
    const double c = cos(angle * TURN), s = sin(angle * TURN);
    const int a = (axis + 1) % 3, b = (axis + 2) % 3;
    for (int k = 0; k < 3; k++) {
        const double p = m[a][k], q = m[b][k];
        m[a][k] = c * p - s * q, m[b][k] = s * p + c * q;
    }
}
static void turned(int x, int y, int z, double m[3][3]) {   /* z first, then x, then y */
    static const double one[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    memcpy(m, one, sizeof one);
    turn_by(2, z, m), turn_by(0, x, m), turn_by(1, y, m);
}
static int angle_of(double across, double up) {             /* up: against the room's y, which runs down */
    return (int)lround(atan(across / up) / TURN);
}
static int half_turn(int a) { a &= 0xFFF; return a & 0x800 ? a - 0x1000 : a; }

void pe_re_swing_step(const PeReSparePart *part, PeReSwung *s, double r[3][3], const double t[3], int yaw, int fastest) {
    const PeReSwing *w = part->swing;
    double now[3], held[3][3], lag[2][3];
    for (int a = 0; a < 3; a++) now[a] = t[a] + r[a][0] * part->at[0] + r[a][1] * part->at[1] + r[a][2] * part->at[2];
    if (!w) return;
    if (!s->on) *s = (PeReSwung){.on = 1, .t = {now[0], now[1], now[2]}, .y = yaw};
    const double far = hypot(now[0] - s->t[0], now[2] - s->t[2]);
    if (fastest && far > fastest)
        for (int a = 0; a < 3; a += 2) s->t[a] = now[a] - (now[a] - s->t[a]) * fastest / far;
    /* where its two points would be had it stayed as it was, a tick's speed further on */
    turned(s->x + s->speed[1], s->y, s->z + s->speed[0], held);
    for (int k = 0; k < 2; k++)
        for (int a = 0; a < 3; a++)
            lag[k][a] = now[a] - (s->t[a] + held[a][1] * w->down[k] + (a == 1 ? w->sink[k] : 0));
    memcpy(s->t, now, sizeof now);
    double back[3][3], v[2][3];
    turned(0, -s->y, 0, back);
    for (int k = 0; k < 2; k++) {
        if (k) turn_by(2, -(s->z + s->speed[0]), back);
        for (int a = 0; a < 3; a++) v[k][a] = back[a][0] * lag[k][0] + back[a][1] * lag[k][1] + back[a][2] * lag[k][2];
    }
    int to[2];
    to[0] = v[0][1] == 0 ? (v[0][0] < 0 ? 0xC00 : 0x1400) : angle_of(v[0][0], -v[0][1]) + (v[0][1] > 0 ? 0x800 : 0);
    to[1] = v[1][1] == 0 ? (-v[1][2] < 0 ? 0x400 : 0xC00) : angle_of(-v[1][2], -v[1][1]) * (v[1][1] > 0 ? -1 : 1);
    for (int k = 0; k < 2; k++) {
        const int pull = (int)floor(w->pull[k] * lround(4096 * sin((to[k] - w->rest[k]) * TURN)) / 4096.0);
        s->speed[k] -= s->speed[k] / w->drag[k];
        s->speed[k] = half_turn(s->speed[k] - pull);
    }
    s->z = to[0], s->x = to[1], s->y = yaw;
}

void pe_re_swing_turn(const PeReSwung *s, double out[3][3]) { turned(s->x, s->y, s->z, out); }
