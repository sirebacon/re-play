/* Two bodies moved by one hold: the paths they follow from the point they share */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "pe_enemy_flinch_re2.h"
#include "pe_enemy_ivy_re2.h"
#include "pe_enemy_pair.h"

static int near_to(double a, double b) { return fabs(a - b) < 1e-6; }
static int s_first, s_roll;                                 /* the next byte, then every other */
static int rnd(void *ctx) { (void)ctx; const int r = s_first ? s_first : s_roll; s_first = 0; return r; }

int main(void) {
    static const int16_t k_takes[] = {-900, 5, -80, -880, 5, -60}, k_holds[] = {-800, 0, 0, -300, 0, 40, -700, 0, 10};
    static int16_t k_long[3 * (PE_PAIR_FRAMES + 1)];
    static PePairPath p;
    double at[2] = {1, 1};
    /* Cdir_ck: the same way, its back to what faces that way; face to face, not; its edges are RE2's (0x400 under 0x800) */
    assert(pe_pair_along(300, 300) && !pe_pair_along(300 + 0x800, 300) && pe_pair_along(4000, 100) && pe_pair_along(100, 4000));
    assert(pe_pair_along(-0x400, 0) && !pe_pair_along(0x400, 0) && pe_pair_along(0x3FF, 0) && !pe_pair_along(-0x401, 0));
    pe_pair_clear(&p);
    assert(!pe_pair_at(&p, PE_PAIR_TAKES, 0, at) && at[0] == 1);              /* no such step: nothing is touched */
    assert(!pe_pair_add(&p, PE_PAIR_TAKES, k_takes, 2) && !pe_pair_add(&p, PE_PAIR_HOLDS, k_holds, 3));
    assert(pe_pair_at(&p, PE_PAIR_TAKES, 1, at) && at[0] == -880 && at[1] == -60);
    assert(pe_pair_at(&p, PE_PAIR_HOLDS, 1, at) && at[0] == -300 && at[1] == 40);
    assert(pe_pair_at(&p, PE_PAIR_HOLDS, 99, at) && at[0] == -700 && pe_pair_at(&p, PE_PAIR_HOLDS, -4, at) && at[0] == -800);
    assert(!pe_pair_at(&p, PE_PAIR_PARTS, 0, at) && !pe_pair_at(&p, -1, 0, at) && !pe_pair_at(&p, PE_PAIR_STEPS, 0, at));
    /* what doesn't fit is refused whole, and what was there stays */
    assert(pe_pair_add(&p, PE_PAIR_PARTS, k_long, PE_PAIR_FRAMES + 1) && pe_pair_add(&p, PE_PAIR_PARTS, k_long, PE_PAIR_FRAMES - 4));
    assert(pe_pair_add(&p, PE_PAIR_PARTS, NULL, 3) && pe_pair_add(&p, PE_PAIR_PARTS, k_long, 0) && pe_pair_add(&p, 9, k_long, 1));
    assert(p.used == 5 && !pe_pair_add(&p, PE_PAIR_PARTS, k_long, PE_PAIR_FRAMES - 5) && p.used == PE_PAIR_FRAMES);
    /* laid along its facing: 0 is +z, a quarter turn on is +x; the gap is the same whichever way it faces */
    const double ahead[2] = {570, 0}, side[2] = {0, 570};
    double o[2];
    pe_pair_lay(ahead, 0, 5.7, o);
    assert(near_to(o[0], 0) && near_to(o[1], 100));
    pe_pair_lay(ahead, 0x400, 5.7, o);
    assert(near_to(o[0], 100) && near_to(o[1], 0));
    pe_pair_lay(side, 0, 5.7, o);
    assert(near_to(o[0], -100) && near_to(o[1], 0));
    for (int turn = 0; turn < 4096; turn += 333) {
        double a[2], b[2];
        pe_pair_lay(ahead, turn, 5.7, a), pe_pair_lay(side, turn, 5.7, b);
        assert(near_to(hypot(a[0] - b[0], a[1] - b[1]), 100 * sqrt(2)));
    }
    /* its steps one after another, by one count, with a step it lacks passed over */
    int step, frame;
    pe_pair_clear(&p);
    assert(!pe_pair_by_age(&p, 0, &step, &frame) && step == -1);
    assert(!pe_pair_add(&p, PE_PAIR_TAKES, k_takes, 2) && !pe_pair_add(&p, PE_PAIR_PARTS, k_holds, 3));
    assert(pe_pair_by_age(&p, 1, &step, &frame) && step == PE_PAIR_TAKES && frame == 1);
    assert(pe_pair_by_age(&p, 2, &step, &frame) && step == PE_PAIR_PARTS && !frame);
    assert(pe_pair_by_age(&p, 4, &step, &frame) && frame == 2);
    assert(!pe_pair_by_age(&p, 5, &step, &frame) && step == PE_PAIR_PARTS && frame == 2);
    assert(pe_pair_by_age(&p, -3, &step, &frame) && step == PE_PAIR_TAKES && !frame);
    /* thrown: a frame's travel, its first from nothing, half as much again along her way only, and over at its end */
    static const int16_t k_thrown[] = {757, 0, 37, 1000, 0, 40, 993, 0, 40};
    double by[2];
    assert(pe_pair_thrown(k_thrown, 3, 0, 0, by) && by[0] == 757 && by[1] == 37);
    assert(pe_pair_thrown(k_thrown, 3, 1, 0, by) && by[0] == 757 + 378 && by[1] == 37);
    assert(pe_pair_thrown(k_thrown, 3, 1, 1, by) && by[0] == 243 + 121 && by[1] == 3);
    assert(pe_pair_thrown(k_thrown, 3, 1, 2, by) && by[0] == -7 - 4 && !by[1]);
    assert(!pe_pair_thrown(k_thrown, 3, 0, 3, by) && !by[0] && !pe_pair_thrown(k_thrown, 3, 0, -1, by) && !pe_pair_thrown(NULL, 3, 0, 0, by));
    /* drawn to a place: half of what is left, or so much and never past it */
    double her[2] = {0, 80};
    const double to[2] = {60, 0};
    pe_pair_nearer(her, to, 0);
    assert(near_to(her[0], 30) && near_to(her[1], 40));
    pe_pair_nearer(her, to, 25);
    assert(near_to(her[0], 45) && near_to(her[1], 20));
    pe_pair_nearer(her, to, 200);
    assert(near_to(her[0], 60) && near_to(her[1], 0));
    pe_pair_nearer(her, to, 200);
    assert(near_to(her[0], 60) && near_to(her[1], 0));
    /* the plant draws her in from where it caught her, then closer, and keeps her there */
    assert(pe_re2_ivy_held_at(0, 2271) == 1471 + 7 * 100 && pe_re2_ivy_held_at(6, 2271) == 1571);
    assert(pe_re2_ivy_held_at(7, 2271) == 1471 && pe_re2_ivy_held_at(37, 2271) == 1187 + 9 && pe_re2_ivy_held_at(38, 2271) == 1187);
    assert(pe_re2_ivy_held_at(500, 0) == 1187);
    for (int i = 1; i < 60; i++) assert(pe_re2_ivy_held_at(i, 2271) <= pe_re2_ivy_held_at(i - 1, 2271));
    /* thrown off her: the pair's for 7 frames, slower after, and down on the 23rd but for one roll in 16 */
    for (int stands = 0; stands < 2; stands++) {
        PeRe2Thrown t = {.on = 1};
        int slower;
        s_roll = stands ? 0x28 : 0;                          /* the first byte, and the shift from the second */
        for (int i = 0; i < 0x16; i++) assert(pe_re2_thrown_step(&t, &slower, 58, rnd, NULL) == i && slower == (i < 7 ? 0 : 30) && t.on);
        s_first = stands ? 4 : 0, s_roll = stands;           /* 4 >> 1 is 2: the one that stays up */
        const int shown = pe_re2_thrown_step(&t, &slower, 58, rnd, NULL);
        assert(stands ? shown == 0x16 && t.on : shown == PE_RE2_THROWN_FALLS && !t.on);
        while (t.on) pe_re2_thrown_step(&t, &slower, 58, rnd, NULL);
        assert(t.frame == (stands ? 58 : 0x17));
    }
    puts("enemy pair: ok");
    return 0;
}
