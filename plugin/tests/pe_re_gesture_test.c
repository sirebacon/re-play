/* A movement made by hand laid over a pose (pe_re_gesture.c), and Sherry's throw (pe_re_gesture_re2.c). */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "pe_re_aside.h"
#include "pe_re_game_re2.h"
#include "pe_re_gesture.h"
#include "re_host.h"

const ReHost *re_host(void) { static const ReHost k_none = {0}; return &k_none; }

enum { BONES = 4 };
static const int16_t k_parent[BONES] = {-1, 0, 0, 2};               /* chest, hips, arm, hand */
static const int32_t k_rel[BONES][3] = {{0, 0, 0}, {0, 100, 0}, {0, -400, -200}, {0, 300, 0}};
static const PeReGesturePose k_poses[] = {{10, 0, 0, {{0, {0, 1024, 0}}, {2, {0, 0, -1024}}}}, {20, 0, 0, {{0, {0, 0, 0}}, {2, {0, 0, -2048}}}}};
static const PeReGesture k_wave = {.frames = 30, .poses = 2, .turns = 2, .pose = k_poses, .stays = 1u << 1, .ahead = 100, .up = 20, .gravity = 10};
static const PeReTurn k_same = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};

static void stand(PeReTurn r[BONES], double t[BONES][3]) {
    for (int b = 0; b < BONES; b++) {
        memcpy(r[b], k_same, sizeof r[b]);
        for (int c = 0; c < 3; c++) t[b][c] = k_rel[b][c] + (k_parent[b] > 0 ? t[k_parent[b]][c] : c == 1 ? -1200 : 0);
    }
}
static int near(double a, double b) { return fabs(a - b) < 0.5; }
static void turned(const PeReTurn m) {                              /* a turn, not a squash or a mirror */
    const double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
                       m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    assert(fabs(det - 1) < 1e-6);
}

int main(void) {
    PeReTurn r[BONES], r0[BONES];
    double t[BONES][3], t0[BONES][3];
    stand(r0, t0);
    /* before it and once it's over she is as she was */
    const double out[] = {0, 30, 45};
    for (int i = 0; i < 3; i++) {
        stand(r, t), pe_re_gesture_pose(&k_wave, out[i], k_same, BONES, k_parent, k_rel, r, t);
        assert(!memcmp(r, r0, sizeof r) && !memcmp(t, t0, sizeof t));
    }
    /* on a pose's own frame: the chest a quarter round, the arm (down, +Y) ahead of it, the hand at its end */
    stand(r, t), pe_re_gesture_pose(&k_wave, 10, k_same, BONES, k_parent, k_rel, r, t);
    assert(near(t[0][1], -1200));                                   /* the first part stays where it is */
    assert(near(t[2][0], -200) && near(t[2][1], -1600) && near(t[2][2], 0));
    assert(near(t[3][0], -200) && near(t[3][1], -1600) && near(t[3][2], -300));
    assert(!memcmp(r[1], r0[1], sizeof r[1]));                      /* the hips keep their own way round */
    /* it goes the way she faces */
    const PeReTurn behind = {{-1, 0, 0}, {0, 1, 0}, {0, 0, -1}};
    stand(r, t), pe_re_gesture_pose(&k_wave, 20, behind, BONES, k_parent, k_rel, r, t);
    assert(near(r[0][0][0], -1) && near(r[0][2][2], -1));
    /* a step: her first part goes ahead and down, and the hips, which stay, turn on the way she faces */
    static const PeReGesturePose k_down = {10, 50, 1000, {{1, {0, 1024, 0}}}};
    static const PeReGesture k_step = {.frames = 20, .poses = 1, .turns = 1, .pose = &k_down, .stays = 1u << 1};
    stand(r, t), pe_re_gesture_pose(&k_step, 10, behind, BONES, k_parent, k_rel, r, t);
    assert(near(t[0][0], -50) && near(t[0][1], -1000) && near(t[1][1], -900) && near(r[1][0][2], -1) && near(r[0][0][0], 1));
    /* every frame is a turn, and none jumps from the one before */
    PeReTurn was[BONES];
    memcpy(was, r0, sizeof was);
    for (int f = 1; f <= 30; f++) {
        stand(r, t), pe_re_gesture_pose(&k_wave, f, k_same, BONES, k_parent, k_rel, r, t);
        for (int b = 0; b < BONES; b++) {
            turned(r[b]);
            for (int i = 0; i < 9; i++) assert(fabs(r[b][i / 3][i % 3] - was[b][i / 3][i % 3]) < 0.6);
        }
        memcpy(was, r, sizeof was);
    }
    /* out of a pose she was last seen in: that one at first, her own at last, and each part still at the end of its parent */
    PeReTurn held[BONES], now[BONES];
    double held_at[BONES][3], now_at[BONES][3];
    stand(held, held_at), pe_re_gesture_pose(&k_wave, 10, behind, BONES, k_parent, k_rel, held, held_at);
    held_at[0][0] += 300;
    for (int i = 0; i <= 4; i++) {
        stand(now, now_at), pe_re_gesture_out_of(i / 4.0, held, held_at[0], BONES, k_parent, k_rel, now, now_at);
        assert(near(now_at[0][0], 300 - 75 * i) && near(hypot(hypot(now_at[3][0] - now_at[2][0], now_at[3][1] - now_at[2][1]), now_at[3][2] - now_at[2][2]), 300));
        for (int b = 0; b < BONES; b++) {
            turned(now[b]);
            for (int c = 0; c < 9 && !(i % 4); c++) assert(fabs(now[b][c / 3][c % 3] - (i ? r0 : held)[b][c / 3][c % 3]) < 1e-6);
        }
    }
    /* what she lets go of goes ahead, up, then down to the floor */
    const double from[3] = {0, -1000, 0};
    double at[3];
    assert(pe_re_gesture_flies(&k_wave, 1, from, k_same, 0, at) && near(at[0], 100) && at[1] < -1000);
    assert(pe_re_gesture_flies(&k_wave, 5, from, behind, 0, at) && near(at[0], -500));
    assert(!pe_re_gesture_flies(&k_wave, 60, from, k_same, 0, at));
    /* thrown at something: it meets it once, wherever that stands, then falls off it to the floor */
    const double marks[][3] = {{1000, -700, 0}, {-600, -700, 800}, {0, -700, 0}, {90000, -700, 0}};
    for (unsigned m = 0; m < sizeof marks / sizeof *marks; m++) {
        int met = 0, f = 1, how;
        for (; (how = pe_re_gesture_flies_to(&k_wave, f, from, marks[m], 0, at)) != PE_RE_GESTURE_NONE; f++) {
            assert(f < 200);
            if (how == PE_RE_GESTURE_MEETS) met++, assert(near(at[0], marks[m][0]) && near(at[1], marks[m][1]) && near(at[2], marks[m][2]));
            else assert(how == PE_RE_GESTURE_FLIES);
        }
        assert(met == 1 && at[1] >= 0);
    }

    /* Sherry's: only she has one, its poses are in order and it lets go before it ends */
    const PeReSubPlayer *sherry = pe_re_sub_player(&pe_re_game_pack_re2, 0x0F), *ada = pe_re_sub_player(&pe_re_game_pack_re2, 0x0E);
    assert(sherry && ada && sherry->throws && !ada->throws);
    const PeReGesture *g = sherry->slips;
    assert(g && !ada->slips && !g->thing && g->frames <= 40);       /* she lets go of nothing, and is soon up again */
    for (unsigned p = 0; p < g->poses; p++) assert(g->pose[p].frame < g->frames && (!p || g->pose[p].frame > g->pose[p - 1].frame) && g->pose[p].height < 1254);
    g = sherry->throws;
    assert(g->thing && g->leaves < g->frames && g->hand < PE_RE_GESTURE_PARTS);
    for (unsigned p = 0; p < g->poses; p++) {
        assert(g->pose[p].frame > (p ? g->pose[p - 1].frame : 0) && g->pose[p].frame < g->frames);
        for (unsigned i = 0; i < g->turns; i++) assert(g->pose[p].turn[i].part == g->pose[0].turn[i].part);
    }
    puts("gesture ok");
    return 0;
}
