/* Slipping out of a hold (host-pe1/pe_re_slip_pe1.c), on a made-up floor: she comes out behind it or beside it, off the walls
 * and away from the others, and is her own again after. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "pe1/battle_runtime.h"
#include "pe_game.h"
#include "pe_re_gesture.h"
#include "pe_re_slip_pe1.h"

FieldActor *g_PlayerEntity;
int g_FieldMoveLock;
static FieldActor s_her;
static const PeReGesture k_duck = {.frames = 34};
static double s_foe[5][2], s_wall = 1e9;            /* where they are; a wall along x, beyond it */
static int s_foes, s_can = 1, s_left, s_does;

int pe_re_enemy_rules_where(int foe, double *x, double *z) {
    if (foe < 0 || foe >= s_foes) return 0;
    *x = s_foe[foe][0], *z = s_foe[foe][1];
    return 1;
}
int pe_re_stage_stand_in_gesture(const PeReGesture *g) {
    assert(g == &k_duck);
    if (!s_can) return 0;
    s_left = 34, s_does = PE_RE_GESTURE_HELD;
    return 1;
}
int pe_re_stage_gesture_state(void) { return s_does = s_left-- > 0 ? s_does : PE_RE_GESTURE_NONE; }
int pe_re_stage_battle_slide(double x, double z, double radius, double step[2]) {
    (void)z, (void)radius;
    if (x + step[0] <= s_wall) return 0;
    step[0] = s_wall - x;
    return 1;
}
static double s_eye[2];
static int s_camera;
int pe_re_stage_camera_view(double eye[3], double target[3]) {
    (void)target;
    eye[0] = s_eye[0], eye[1] = 0, eye[2] = s_eye[1];
    return s_camera;
}
int pe_re_stage_battle_point(int to_room, double x, double z, double *out_x, double *out_z) {
    assert(!to_room);
    *out_x = x, *out_z = z;
    return 0;
}
void pe_mod_log(const char *mod, const char *fmt, ...) { (void)mod, (void)fmt; }

static double at_x(void) { return s_her.pos_x / 65536.0; }
static double at_z(void) { return s_her.pos_z / 65536.0; }
static void held(void) {                            /* it is at 0, 0 and has her 400 ahead of it (+z) */
    s_her.pos_x = 0, s_her.pos_z = 400 * 65536, s_her.rot_y = 0;
    pe_re_slip_from(0);
}
static double s_jolt;                               /* the most her step changed from a frame to the next */
static int s_spin;                                  /* and the most she turned in one */
static int runs(void) {
    int frames = 0;
    double was[2] = {0, 0};
    s_jolt = s_spin = 0;
    while (pe_re_slip_busy() && frames < 100) {
        const double x = at_x(), z = at_z();
        const int faced = s_her.rot_y;
        pe_re_slip_frame(1), frames++;
        assert(at_x() <= s_wall + 1);
        const int spun = abs((((s_her.rot_y - faced) + 0x800) & 0xFFF) - 0x800);
        s_jolt = fmax(s_jolt, hypot(at_x() - x - was[0], at_z() - z - was[1])), s_spin = spun > s_spin ? spun : s_spin;
        was[0] = at_x() - x, was[1] = at_z() - z;
    }
    return frames;
}

int main(void) {
    g_PlayerEntity = &s_her;
    s_foes = 1;
    held();
    assert(!pe_re_slip_can() && !pe_re_slip_busy());            /* not everybody does */
    pe_re_slip_set(&k_duck);
    held();
    assert(pe_re_slip_can() && pe_re_slip_busy());
    pe_re_slip_frame(1);
    assert(g_FieldMoveLock & 1);                                /* the pad doesn't walk her meanwhile */
    const double x = at_x(), z = at_z();
    pe_re_slip_frame(0);
    assert(at_x() == x && at_z() == z);                         /* and time that stands still doesn't move her */
    assert(runs() < 45 && !(g_FieldMoveLock & 1));
    assert(at_z() < -300 && hypot(at_x(), at_z()) > 500);       /* behind it, and farther off */

    assert(s_jolt < 18 && s_spin < 256);                        /* no jump on the way (it is some 1400 long), and no spin */

    s_wall = 200;                                               /* a wall on one side: by the other */
    held(), runs();
    assert(at_z() < 0 && at_x() < 0);
    s_wall = 1e9;
    s_foes = 2, s_foe[1][0] = -300, s_foe[1][1] = -520;         /* another one there: not to it */
    held(), runs();
    assert(hypot(at_x() - s_foe[1][0], at_z() - s_foe[1][1]) > 600);
    s_wall = 50, s_foe[1][0] = -600, s_foe[1][1] = 0;           /* past the other sooner than into the wall */
    held(), runs();
    assert(at_x() < 0);

    s_wall = 1e9, s_foes = 1, s_camera = 1;                     /* both sides clear: the one the camera sees, whichever that is */
    s_eye[0] = 2000, s_eye[1] = 200, held(), runs();
    assert(at_x() > 200);
    s_eye[0] = -2000, held(), runs();
    assert(at_x() < -200);
    static const double k_there[][2] = {{-300, -520}, {-620, -360}, {-880, 0}, {-930, 250}};
    for (int i = 0; i < 4; i++) s_foe[i + 1][0] = k_there[i][0], s_foe[i + 1][1] = k_there[i][1];
    s_foes = 5, held(), runs();                                 /* but not to the others, all along that side */
    assert(at_x() > 0);
    s_foes = 1, s_camera = 0;

    s_can = 0;                                    /* no body to do it with: she isn't kept waiting */
    held();
    assert(runs() < 20 && at_z() == 400 && !(g_FieldMoveLock & 1));
    s_can = 1;
    g_FieldMoveLock = 1;                                        /* locked by somebody else: it stays so */
    held(), runs();
    assert(g_FieldMoveLock == 1);
    puts("slip ok");
    return 0;
}
