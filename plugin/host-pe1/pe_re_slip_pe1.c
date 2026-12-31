/* See pe_re_slip_pe1.h. */
#include "pe_re_slip_pe1.h"

#include <math.h>

#include "pe1/battle_runtime.h"
#include "pe_game.h"
#include "pe_mod_api.h"
#include "pe_re_enemy_rules.h"
#include "pe_re_gesture.h"
#include "pe_re_stage.h"

#define PI 3.14159265358979323846
#define FARTHER 1.5             /* and how much farther off she ends */
#define HER_RADIUS 350.0        /* the room's units */
/* the movement's frames she runs in; in how many she comes round to the way she runs; and how long one may be in coming (a clip of the hold's still has her) */
enum { FOES = 7, RUNS_FROM = 3, RUNS_TO = 27, TURNS_IN = 10, WAITS_MOST = 8 };

static const PeReGesture *s_how;
static struct {
    int on, started, frame, waits, locked;
    double x, z, from, off;                         /* what she slips from; her bearing and how far, from it */
    int turned;                                     /* how far from the way she runs she faced as it began (4096 a turn) */
    double round;                                   /* how far round it she gets, either way */
} s;

void pe_re_slip_set(const PeReGesture *how) { s_how = how; }
int pe_re_slip_can(void) { return s_how != NULL; }
int pe_re_slip_busy(void) { return s.on; }
void pe_re_slip_over(void) {
    if (s.locked) g_FieldMoveLock &= ~1;
    s.on = s.locked = 0;
}

static double eased(double k) { return k <= 0 ? 0 : k >= 1 ? 1 : k * k * (3 - 2 * k); }
/* `k` of the way, off the one she slips from */
static void along(double round, double k, double at[2]) {
    const double a = s.from + round * k, r = s.off * (1 + (FARTHER - 1) * k);
    at[0] = sin(a) * r, at[1] = cos(a) * r;
}
/* Where she is after `frame` frames of it: she gathers speed, and loses it again */
static void way(double round, int frame, double at[2]) { along(round, eased((double)(frame - RUNS_FROM) / (RUNS_TO - RUNS_FROM)), at); }
/* The way she faces, running there */
static int faces(double round, int frame) {
    const double k = fmin(eased((double)(frame - RUNS_FROM) / (RUNS_TO - RUNS_FROM)), 0.999);
    double a[2], b[2];
    along(round, k, a), along(round, k + 0.001, b);
    return (int)lrint(atan2(b[0] - a[0], b[1] - a[1]) * 2048 / PI) - 0x800;
}
/* How far from the nearest of the others she comes out that way; less than nothing when a wall is in it, the less the sooner */
static double worth(double round, int foe) {
    double was[2], at[2];
    way(round, RUNS_FROM, was);
    for (int f = RUNS_FROM + 1; f <= RUNS_TO; f++) {
        way(round, f, at);
        double step[2] = {at[0] - was[0], at[1] - was[1]};
        if (pe_re_stage_battle_slide(s.x + was[0], s.z + was[1], HER_RADIUS, step)) return f - RUNS_TO - 1;
        was[0] = at[0], was[1] = at[1];
    }
    double nearest = 1e9, x, z;
    for (int i = 0; i < FOES; i++)
        if (i != foe && pe_re_enemy_rules_where(i, &x, &z)) nearest = fmin(nearest, hypot(s.x + was[0] - x, s.z + was[1] - z));
    return nearest;
}

void pe_re_slip_from(int foe) {
    static const double k_round[] = {5, -5, 4, -4, 3, -3};           /* sixths of half way: behind it first, or to its side */
    double x, z;
    const FieldActor *her = g_PlayerEntity;
    if (!s_how || !her || s.on || !pe_re_enemy_rules_where(foe, &x, &z)) return;
    const double dx = her->pos_x / 65536.0 - x, dz = her->pos_z / 65536.0 - z;
    s.x = x, s.z = z, s.off = hypot(dx, dz), s.from = s.off > 0 ? atan2(dx, dz) : 0;
    s.on = 1, s.started = s.frame = s.waits = 0;
    double best = -1e9;
    for (unsigned i = 0; i < sizeof k_round / sizeof *k_round; i++) {
        const double round = k_round[i] * PI / 6, is = worth(round, foe);
        if (is > best) best = is, s.round = round;
    }
    s.turned = ((her->rot_y - faces(s.round, 0) + 0x800) & 0xFFF) - 0x800;
    pe_mod_log("pe_re_play", "battle: she slips away");
}

void pe_re_slip_frame(int runs) {
    FieldActor *her = g_PlayerEntity;
    if (!s.on || !runs || !her) return;
    if (!s.started) {
        if (!pe_re_stage_stand_in_gesture(s_how)) {
            if (++s.waits > WAITS_MOST) pe_re_slip_over();
            return;
        }
        s.started = 1;
        if (!(g_FieldMoveLock & 1)) g_FieldMoveLock |= 1, s.locked = 1;
    }
    const int does = pe_re_stage_gesture_state();
    if (does == PE_RE_GESTURE_NONE || does == PE_RE_GESTURE_BROKEN) { pe_re_slip_over(); return; }
    if (s.frame >= RUNS_TO) return;
    double was[2], at[2];
    way(s.round, s.frame, was), way(s.round, ++s.frame, at);
    double step[2] = {at[0] - was[0], at[1] - was[1]};
    her->rot_y = (short)((faces(s.round, s.frame) + (int)lrint(s.turned * (1 - eased((double)s.frame / TURNS_IN)))) & 0xFFF);
    pe_re_stage_battle_slide(her->pos_x / 65536.0, her->pos_z / 65536.0, HER_RADIUS, step);
    her->pos_x += (int)lrint(step[0] * 65536), her->pos_z += (int)lrint(step[1] * 65536);
}
