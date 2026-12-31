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
#define STUMBLES 150.0          /* what let go of her goes on so far, to where she was */
#define HER_RADIUS 350.0        /* the room's units */
#define CLEAR 250.0             /* another one farther off than this doesn't matter */
#define HIDES 160.0             /* its arms and all, it hides some of her from the camera so near the line to her */
/* the movement's frames she runs in; in how many she comes round to the way she runs; and how long one may be in coming (a clip of the hold's still has her) */
enum { FOES = 7, RUNS_FROM = 3, RUNS_TO = 27, TURNS_IN = 10, WAITS_MOST = 8 };

typedef struct { double round, farther; } Way;      /* how far round it she gets, in sixths of half a turn, either way; and how much farther off */
static const PeReGesture *s_how;
static struct {
    int on, started, frame, waits, locked, foe;
    double x, z, from, off;                         /* what she slips from; her bearing and how far, from it */
    int turned;                                     /* how far from the way she runs she faced as it began (4096 a turn) */
    Way way;
} s;

void pe_re_slip_set(const PeReGesture *how) { s_how = how; }
int pe_re_slip_can(void) { return s_how != NULL; }
int pe_re_slip_busy(void) { return s.on; }
void pe_re_slip_over(void) {
    if (s.locked) g_FieldMoveLock &= ~1;
    s.on = s.locked = 0;
}

static double eased(double k) { return k <= 0 ? 0 : k >= 1 ? 1 : k * k * (3 - 2 * k); }
static double run(int frame) { return eased((double)(frame - RUNS_FROM) / (RUNS_TO - RUNS_FROM)); }     /* she gathers speed, and loses it again */
/* `k` of the way `w`, off where the one she slips from stood */
static void along(const Way *w, double k, double at[2]) {
    const double a = s.from + w->round * PI / 6 * k, r = s.off * (1 + (w->farther - 1) * k);
    at[0] = sin(a) * r, at[1] = cos(a) * r;
}
/* The way she faces, running there */
static int faces(const Way *w, int frame) {
    const double k = fmin(run(frame), 0.999);
    double a[2], b[2];
    along(w, k, a), along(w, k + 0.001, b);
    return (int)lrint(atan2(b[0] - a[0], b[1] - a[1]) * 2048 / PI) - 0x800;
}
/* How much of her the camera sees at `at`: 0 right behind the one she slips from, at `it`, 1 beside it, or nearer */
static double sight(const double eye[2], const double it[2], const double at[2]) {
    const double ex = eye[0] - it[0], ez = eye[1] - it[1], dx = at[0] - eye[0], dz = at[1] - eye[1], d2 = dx * dx + dz * dz;
    const double k = d2 > 0 ? -(ex * dx + ez * dz) / d2 : 0;
    return k > 0 && k < 1 ? fmin(hypot(ex + k * dx, ez + k * dz) / HIDES, 1) : 1;
}
/* And all that way, 0 to 1, while it stumbles on to where she was; 0 when it isn't known where the camera is */
static double seen(const Way *w) {
    double eye[3], look[3], from[2], at[2], all = 0;
    if (!pe_re_stage_camera_view(eye, look) || pe_re_stage_battle_point(0, eye[0], eye[2], &from[0], &from[1])) return 0;
    from[0] -= s.x, from[1] -= s.z;
    for (int f = RUNS_FROM; f <= RUNS_TO; f++) {
        const double on = STUMBLES * f / RUNS_TO, it[2] = {sin(s.from) * on, cos(s.from) * on};
        along(w, run(f), at), all += sight(from, it, at);
    }
    return all / (RUNS_TO - RUNS_FROM + 1);
}
/* How far from the nearest of the others she comes out that way; less than nothing when a wall is in it, the less the sooner */
static double worth(const Way *w) {
    double was[2], at[2];
    along(w, 0, was);
    for (int f = RUNS_FROM + 1; f <= RUNS_TO; f++) {
        along(w, run(f), at);
        double step[2] = {at[0] - was[0], at[1] - was[1]};
        if (pe_re_stage_battle_slide(s.x + was[0], s.z + was[1], HER_RADIUS, step)) return f - RUNS_TO - 1;
        was[0] = at[0], was[1] = at[1];
    }
    double nearest = 1e9, x, z;
    for (int i = 0; i < FOES; i++)
        if (i != s.foe && pe_re_enemy_rules_where(i, &x, &z)) nearest = fmin(nearest, hypot(s.x + was[0] - x, s.z + was[1] - z));
    return nearest;
}

/* It stands where it was let go from only now */
static int sets_out(void) {
    /* behind it, or to its side: the less round it, the farther off, all about as long */
    static const Way k_ways[] = {{5, 1.5}, {-5, 1.5}, {4, 1.8}, {-4, 1.8}, {3, 2.2}, {-3, 2.2}, {2.5, 2.4}, {-2.5, 2.4}};
    double x, z;
    const FieldActor *her = g_PlayerEntity;
    if (!pe_re_enemy_rules_where(s.foe, &x, &z)) return 0;
    const double dx = her->pos_x / 65536.0 - x, dz = her->pos_z / 65536.0 - z;
    s.x = x, s.z = z, s.off = hypot(dx, dz), s.from = s.off > 0 ? atan2(dx, dz) : 0;
    double best = -1e9;
    for (unsigned i = 0; i < sizeof k_ways / sizeof *k_ways; i++) {
        const double is = fmin(worth(&k_ways[i]), CLEAR) + seen(&k_ways[i]);      /* safe first, then in sight */
        if (is > best) best = is, s.way = k_ways[i];
    }
    s.turned = ((her->rot_y - faces(&s.way, 0) + 0x800) & 0xFFF) - 0x800;
    return 1;
}
void pe_re_slip_from(int foe) {
    if (!s_how || !g_PlayerEntity || s.on) return;
    s.on = 1, s.started = s.frame = s.waits = 0, s.foe = foe;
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
        if (!sets_out()) { pe_re_slip_over(); return; }
        s.started = 1;
        if (!(g_FieldMoveLock & 1)) g_FieldMoveLock |= 1, s.locked = 1;
    }
    const int does = pe_re_stage_gesture_state();
    if (does == PE_RE_GESTURE_NONE || does == PE_RE_GESTURE_BROKEN) { pe_re_slip_over(); return; }
    if (s.frame >= RUNS_TO) return;
    double was[2], at[2];
    along(&s.way, run(s.frame), was), along(&s.way, run(++s.frame), at);
    double step[2] = {at[0] - was[0], at[1] - was[1]};
    her->rot_y = (short)((faces(&s.way, s.frame) + (int)lrint(s.turned * (1 - eased((double)s.frame / TURNS_IN)))) & 0xFFF);
    pe_re_stage_battle_slide(her->pos_x / 65536.0, her->pos_z / 65536.0, HER_RADIUS, step);
    her->pos_x += (int)lrint(step[0] * 65536), her->pos_z += (int)lrint(step[1] * 65536);
}
