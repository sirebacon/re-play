/* The arms of G's last form (pe_enemy_arm_re2.c), against EM37.C's, EM36.C's and JOINT.C's own numbers, on made-up
 * moves. */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "pe_enemy_arm_re2.h"
#include "pe_enemy_g5_re2.h"

/* ---- what the arm asks for ---- */
static unsigned s_byte, s_step;          /* the next random byte, and how it goes on */
static int s_sound[16], s_shakes[2], s_blood[3];
static uint32_t s_bits_or;
static unsigned roll(void *c) { (void)c; const unsigned r = s_byte & 0xFF; s_byte += s_step; return r; }
static void sound(void *c, int n) { (void)c; s_sound[n]++; }
static void blood(void *c, uint32_t bit, int dir, int joint, const int16_t ofs[3]) {
    (void)c, (void)dir;
    s_blood[joint]++, s_bits_or |= bit >> 16;
    assert(abs(ofs[0]) <= 128 && (bit & 0xFFFF) >= 0x1FA0 && (bit & 0xFFFF) <= 0x2770 + 255 * 8);
}
static void shake(void *c, int motor, int frames, int from, int to, int delay) {
    (void)c, (void)from, (void)to, (void)delay;
    assert(frames > 0), s_shakes[motor]++;
}
static const PeGArmHost k_host = {NULL, roll, sound, blood, shake};
static void fresh(void) {
    memset(s_sound, 0, sizeof s_sound), memset(s_shakes, 0, sizeof s_shakes), memset(s_blood, 0, sizeof s_blood);
    s_bits_or = 0, s_byte = 0, s_step = 0;
}

/* ---- moves as long as RE2's, each standing still at joint 3's turn 100 * its number ---- */
static PeImpMove s_move[24];
static PeImpAnimation s_moves = {.moves = 24, .bones = 4, .fps = 30, .move = s_move};
static void make_moves(void) {
    static const unsigned char frames[24] = {1, 1, 1, 1, 1, 1, 1, 100, 100, 100, 140, 120, 60, 120, 30, 30, 30, 50, 50, 50, 40, 75, 30, 75};
    for (int m = 0; m < 24; m++) {
        s_move[m].frames = frames[m];
        s_move[m].data = calloc((size_t)frames[m] * 15, sizeof *s_move[m].data);
        assert(s_move[m].data);
        for (int f = 0; f < frames[m]; f++) s_move[m].data[f * 15 + 12] = (int16_t)(100 * m);
    }
}
static const PeGArmView k_away = {3000, -23000, 0, 0, 1, 1};
static int go(PeGArm *a, int frames, const PeGArmView *v) {
    int hits = 0;
    for (int i = 0; i < frames; i++) hits += pe_g_arm_step(a, &s_moves, v, &k_host);
    return hits;
}
static int until(PeGArm *a, int step, const PeGArmView *v) {      /* frames until it is on that step */
    int n = 0;
    while (a->step != step && n < 2000) go(a, 1, v), n++;
    return n;
}

static void test_blend(void) {
    PeGArm a;
    pe_g_arm_begin(&a, 0);
    a.joint[0][0] = 700, a.joint[3][0] = 0xF80;
    s_move[1].data[3] = 300, s_move[1].data[12] = 0x100;
    a.move = 1, a.blend = 31, a.act = PE_G_ARM_WAVES, a.step = 3, a.t0 = 50;
    go(&a, 1, &k_away);                    /* late 0x40: 0x7C0 of 0x1000 the old */
    assert(a.blend == 30 && a.joint[0][0] == ((700 * 0x7C0 >> 12 << 12) + 300 * (0x1000 - 0x7C0)) >> 12);
    assert(a.joint[3][0] == ((0xF80 * 0x7C0 >> 12 << 12) + 0x1100 * (0x1000 - 0x7C0)) >> 12);    /* the short way */
    a.blend = 0;
    go(&a, 1, &k_away);
    assert(a.joint[0][0] == 300);
    s_move[1].data[3] = 0, s_move[1].data[12] = 100;
}

/* mv03: 49 frames out from in, then the sweep, its dips and its blow, and 65 back in */
static void test_sweep(void) {
    static const short rolls[4] = {896, 1088, 2976, 3200};
    for (int no = 0; no < 4; no++) {
        PeGArm a;
        fresh();
        s_byte = (unsigned)(no & 1);
        pe_g_arm_begin(&a, no);
        pe_g_arm_do(&a, PE_G_ARM_SWEEPS, 0);
        PeGArmView v = k_away;
        v.touched = 1;
        go(&a, 1, &v);
        assert(a.busy && a.turn[0] == rolls[no] && a.turn[2] == -0x240 && a.size[0] == 0x40 && s_sound[0] == 1);
        assert(until(&a, 2, &v) == 48 && a.size[0] == 0xC40 && a.move == 7 + (no & 1) && a.turn[2] == -0x240 + 18 * 32);
        int hits = 0, first = -1, last = -1, tilt = a.turn[2];
        while (a.step < 4) {
            const int h = pe_g_arm_step(&a, &s_moves, &v, &k_host);
            if (h) { assert(h == 15), hits++, last = a.count; if (first < 0) first = a.count; }
        }
        /* it lands on any frame between the numbers while she isn't reeling: the host's strike then has her reel */
        assert(first == (no & 1 ? 53 : 61) && last == (no & 1 ? 59 : 69) && hits == last - first + 1);
        assert(a.turn[2] - tilt == (no & 1 ? 11 * 8 + 7 * 4 : 24 * 8 + 9 * 4));
        assert(a.size[0] == 0x1000);
        assert(until(&a, 0, &v) == 65 && a.act == PE_G_ARM_IN && !a.busy && !a.size[0]);
    }
    /* none while she reels, nor once G is dying */
    for (int k = 0; k < 2; k++) {
        PeGArm a;
        PeGArmView v = k_away;
        v.touched = 1, v.aya_hurt = !k, v.parent_alive = !k;
        pe_g_arm_begin(&a, 0);
        pe_g_arm_do(&a, PE_G_ARM_SWEEPS, 0);
        assert(!go(&a, 300, &v));
    }
}

/* mv0d: it turns to her by 0x10 a frame, stabs with its own move, and lands from frame 26 to 32 */
static void test_stab(void) {
    for (int no = 0; no < 4; no++) {
        PeGArm a;
        fresh();
        pe_g_arm_begin(&a, no);
        a.pos[0] = 0, a.pos[2] = -23000;
        PeGArmView v = {0, -20000, 0, 0, 1, 1};           /* a quarter to its side: +z, a facing of -0x400 */
        pe_g_arm_do(&a, PE_G_ARM_STABS, 0);
        go(&a, 1, &v);
        const int start = no == 0 || no == 3 ? -0x80 : -0x100;
        assert(a.gentle && a.busy && !a.turn[0] && a.turn[1] == 0x1000 - 0x20 && a.turn[2] == start - 8);
        assert(until(&a, 2, &v) == 55 && a.size[0] == 0xE00 && a.move == (no == 0 || no == 3 ? 0x17 : 0x15));
        assert(a.turn[1] == 0x1000 - 0x10 * 57 && a.turn[2] == start - 8 * 56);
        v.touched = 1, v.aya_hurt = no & 1;
        int landed = 0, on = 0;
        while (a.step < 4) {
            const int at = a.count, h = pe_g_arm_step(&a, &s_moves, &v, &k_host);
            if (h) {
                assert(at >= 26 && at <= 32);
                if (!landed) on = at, landed = h;
                v.aya_hurt = 1;                            /* she reels from it: no second one */
            }
        }
        assert(on == 26 && landed == (no & 1 ? 10 : 15) && a.turn[2] == 0);
        assert(until(&a, 0, &v) == 33 && !a.busy && !a.gentle && a.act == PE_G_ARM_IN);
    }
}

/* mv08 to mv06: what G has them do as it comes in */
static void test_entrance(void) {
    static const int length[9] = {90, 60, 90, 110, 60, 85, 110, 85, 61};
    PeGArm arm[4], *p[4];
    fresh();
    s_step = 7;
    for (int i = 0; i < 4; i++) pe_g_arm_begin(&arm[i], i), p[i] = &arm[i];
    const int seat[3] = {1615, -706, -2440};
    int at[3];
    for (int stage = 0; stage < 9; stage++)
        for (int f = 0; f < length[stage]; f++) {
            pe_g_arms_enter(p, stage, f);
            for (int i = 0; i < 4; i++) {
                if (arm[i].seat != PE_G_ARM_STAYS) arm[i].pos[0] = 0, arm[i].pos[1] = -2500, arm[i].pos[2] = -23400;
                go(&arm[i], 1, &k_away);
            }
            if (stage == 0 && f == 5) {                    /* the second waits lower down, unseen */
                assert(arm[1].seat == PE_G_ARM_SEATED_LOW && arm[0].seat == PE_G_ARM_SEATED);
                pe_g_arm_seat(&arm[1], seat, at);
                assert(at[0] == 1615 && at[1] == -353 - 1500 && at[2] == -1220);
                pe_g_arm_seat(&arm[0], seat, at);
                assert(at[0] == 1615 && at[1] == -706 && at[2] == -2440);
            }
            if (stage == 0 && f == 9) assert(!arm[0].size[0]);
            if (stage == 0 && f == 10) assert(arm[0].size[0] == 0x100 && arm[0].seat == PE_G_ARM_STAYS && arm[0].move == 14);
            if (stage == 0 && f == 41) assert(arm[0].step == 4 && s_sound[2] == 1 && arm[2].move == 16 && arm[3].move == 15);
            if (stage == 0 && f == 89) assert(!arm[1].size[0] && arm[0].size[0] == 0x1000);
            if (stage == 1 && f == 0) assert(arm[0].step == 6 && arm[3].step == 6);
            if (stage == 2 && f == 65) assert(!arm[0].size[0] && arm[0].step == 9 && arm[0].turn[1] < 0 && arm[3].turn[1] > 0);
            if (stage == 3 && f == 20) assert(arm[0].act == PE_G_ARM_GRIPS && arm[0].turn[0] == 2304 && arm[1].act == PE_G_ARM_BURSTS);
            if (stage == 3 && f == 108) assert(arm[0].step >= 5 && arm[0].seat == PE_G_ARM_STAYS);
            if (stage == 4 && f == 0) assert(arm[0].step == 7 && arm[3].step == 7);
            if (stage == 5 && f == 60) assert(arm[0].step == 10 && !arm[0].size[0]);
            if (stage == 6 && f == 109) assert(arm[0].act == PE_G_ARM_WAVES && arm[0].size[0] == 0x1000 && arm[0].seat == PE_G_ARM_SEATED);
            if (stage == 7 && f == 0) assert(arm[0].step == 5 && arm[2].step == 5 && arm[1].step < 4 && arm[0].move >= 7 && arm[0].move <= 8);
        }
    for (int i = 0; i < 4; i++) go(&arm[i], 4, &k_away);     /* 0x1000 by 0x40, and one more */
    for (int i = 0; i < 4; i++) assert(arm[i].act == PE_G_ARM_IN && !arm[i].size[0] && !arm[i].busy);
}

/* EM36.C Em36_mv00: the row by a chance that favours the first, and only sweeps with her near */
static void test_sends(void) {
    PeGArm arm[4], *p[4];
    for (int i = 0; i < 4; i++) pe_g_arm_begin(&arm[i], i), p[i] = &arm[i];
    fresh();
    s_byte = 0x3D, s_step = 0;                             /* 0x3D >> 1 & 7 = 6; & 1 = 0 */
    assert(pe_g_arms_row(8000, &k_host) == 6 && pe_g_arms_row(6999, &k_host) == 0);
    int n = pe_g_arms_send(p, 6, 8000, &k_host);
    assert(n == 0x3D % 4 && arm[n].act == PE_G_ARM_STABS);
    arm[n].busy = 1;
    n = pe_g_arms_send(p, 6, 6999, &k_host);
    assert(n >= 0 && arm[n].act == PE_G_ARM_SWEEPS);
    static const char want[8][3] = {"WW", "TT", "WW", "TW", "TW", "TT", "TT", "WT"};
    for (int row = 0; row < 8; row++)
        for (int second = 0; second < 2; second++) {
            for (int i = 0; i < 4; i++) arm[i].busy = i != 2, arm[i].act = PE_G_ARM_IN;
            s_byte = second ? 4 : 0;                       /* 4 >> (4 & 3) & 1 = 0 */
            if (second) s_byte = 0xFF;
            assert(pe_g_arms_send(p, row, 9000, &k_host) == 2);
            assert(arm[2].act == (want[row][second] == 'W' ? PE_G_ARM_SWEEPS : PE_G_ARM_STABS));
        }
    for (int i = 0; i < 4; i++) arm[i].busy = 1;
    assert(pe_g_arms_send(p, 0, 9000, &k_host) == -1);
}

/* mv0e: one arm on each fourth frame, never one twice; it falls, bounces and shrivels away dark blue */
static void test_deaths(void) {
    PeGArm arm[4], *p[4];
    for (int i = 0; i < 4; i++) pe_g_arm_begin(&arm[i], i), p[i] = &arm[i], arm[i].pos[1] = -3000;
    fresh();
    s_byte = 5, s_step = 77;
    int died = 0;
    unsigned who = 0;
    for (int f = 1; f < 700; f++) {
        const int n = pe_g_arms_die(p, f, &k_host);
        if (n >= 0) assert(f % 4 == 0 && died < 4 && !(who >> n & 1)), who |= 1u << n, died++;
        for (int i = 0; i < 4; i++) {
            const int was = arm[i].step;
            assert(!go(&arm[i], 1, &(PeGArmView){0, 0, 1, 0, 1, 0}));
            assert(arm[i].pos[1] <= 0);
            if (was == 3 && arm[i].step == 4) assert(arm[i].seat == PE_G_ARM_STAYS && arm[i].move >= 0x13);
            if (was == 5 && arm[i].step == 6) assert(arm[i].rgb[0] == 0x80 - 38 && arm[i].rgb[0] == arm[i].rgb[2]);
        }
        if (f == 16) assert(died == 4);
    }
    assert(who == 15 && s_sound[1] == 4 * 4);                      /* four landings each */
    for (int i = 0; i < 4; i++) {
        assert(arm[i].act == PE_G_ARM_DIES && arm[i].step == 7 && arm[i].busy && arm[i].no_body);
        assert(arm[i].rgb[0] == 0x20 && arm[i].rgb[1] == 0x80 - 38 - 63 && arm[i].rgb[2] == 0x30);
        assert(arm[i].size[1] == 0x1000 - 63 * 0x20 && arm[i].size[2] == 0x1000 + 63 * 0x10);
    }
    assert(s_blood[0] && s_blood[1] == 16 && s_blood[2] == 16 && s_bits_or == 0x11 && s_shakes[0] == 4 + 16);
}

/* EM36.C Em36_mv01, EM37.C mv0b: the arms lash out in turn as G lunges, hold on, shorten as it comes up to where
 * they hold, and let go as it rears */
static void test_lunge(void) {
    static const unsigned char order[4][4] = {{0, 2, 1, 3}, {1, 2, 3, 0}, {3, 0, 2, 1}, {3, 1, 2, 0}};
    for (int row = 0; row < 4; row++) {
        PeGArm arm[4], *p[4];
        fresh();
        s_byte = (unsigned)row << 2, s_step = 0;           /* >> (0 & 3) & 3 = 0, whatever the row */
        assert(pe_g_arms_order(&k_host) == 0);
        s_byte = (unsigned)row;
        for (int i = 0; i < 4; i++) pe_g_arm_begin(&arm[i], i), p[i] = &arm[i];
        int held = 0;
        for (int rears = 0; rears < 2; rears++)
            for (int f = rears; f < (rears ? 86 : 100); f++) {
                pe_g_arms_lunge(p, row, rears, f);
                for (int i = 0; i < 4; i++) {
                    PeGArm *a = &arm[i];
                    if (a->step != 7) a->pos[1] = -2500, a->pos[2] = -23400;
                    a->pos[0] = rears ? 4900 : f < 50 ? 0 : (f - 50) * 100;
                    const int was = a->step, hold = a->held;
                    assert(!go(a, 1, &k_away) && !a->busy && a->seat == PE_G_ARM_SEATED);
                    if (a->held) {                         /* its length is a share of what it was: what is left to go */
                        held |= 1 << i;
                        if (a->step >= 6 && a->step <= 8 && was >= 6 && was != 7)
                            assert(a->size[0] == ((a->hold_x - a->pos[0]) * 256 / 0x2000 * a->hold_size) >> 8);
                    }
                    if (hold && !a->held) assert(was == 9 && a->step == 10 && a->size[0] == a->hold_size);
                }
                if (!rears && f == 0) for (int i = 0; i < 4; i++) assert(arm[i].act == PE_G_ARM_HAULS && arm[i].step == 1);
                if (!rears && f == 10) assert(arm[order[row][0]].size[0] > arm[order[row][1]].size[0] && !arm[order[row][2]].size[0]);
                if (!rears && f == 55) assert(arm[order[row][0]].step == 7 && arm[order[row][2]].step == 7 && arm[order[row][1]].step != 7);
                if (!rears && f == 61) assert(arm[order[row][1]].step == 7 && arm[order[row][3]].step == 7);
                if (rears && f == 15) assert(arm[order[row][1]].step >= 9 && arm[order[row][0]].step < 9);
            }
        for (int i = 0; i < 4; i++) go(&arm[i], 60, &k_away);   /* they draw in on their own as it rests */
        for (int i = 0; i < 4; i++) assert(arm[i].act == PE_G_ARM_IN && !arm[i].size[0] && !arm[i].held);
        assert(held == 15);
    }
    /* its blow, while it lashes about and she isn't reeling */
    PeGArm a;
    PeGArmView v = k_away;
    fresh();
    pe_g_arm_begin(&a, 0);
    pe_g_arm_do(&a, PE_G_ARM_HAULS, 0);
    a.pos[1] = -2500, a.pos[2] = -23400, v.touched = 1;
    int n = 0;
    while (a.step < 4) {
        const int was = a.step, h = pe_g_arm_step(&a, &s_moves, &v, &k_host);
        assert(h == (was == 2 || was == 3 ? 15 : 0)), n += h > 0;
    }
    assert(n > 0);
    /* held, its skin is sized along the room's x, not its own */
    PeGArmJoint j[4];
    double whole[3], half[3];
    pe_g_arm_begin(&a, 0);
    a.turn[2] = 512, a.held = 1, a.hold_size = a.size[0] = 0x1000;
    pe_g_arm_joints(&a, j), pe_g_arm_skin(&a, j, (double[3]){6000, 100, 50}, whole);
    a.size[0] = 0x800;
    pe_g_arm_joints(&a, j), pe_g_arm_skin(&a, j, (double[3]){6000, 100, 50}, half);
    assert(fabs(half[0] - whole[0] / 2) < 1e-6 && fabs(half[1] - whole[1]) < 1e-6 && fabs(half[2] - whole[2]) < 1e-6);
}

/* straight, its rings are where the model has them; half as long, its skin is a quarter as long (its joints
 * draw in, and the whole of it is then sized again) */
static void test_skin(void) {
    PeGArm a;
    PeGArmJoint j[4];
    double out[3];
    pe_g_arm_begin(&a, 0);
    a.size[0] = 0x1000;
    pe_g_arm_joints(&a, j);
    assert(j[1].t[0] == 3750 && j[2].t[0] == 6753 && j[3].t[0] == 8261);
    static const short x[] = {0, 1123, 2091, 3000, 3750, 4500, 5250, 6000, 6750, 7500, 8250, 9000, 9253, 9366};
    for (int i = 0; i < 14; i++) {
        pe_g_arm_skin(&a, j, (double[3]){x[i], 100, -50}, out);
        assert(fabs(out[0] - x[i]) < 1e-6 && fabs(out[1] - 100) < 1e-6 && fabs(out[2] + 50) < 1e-6);
    }
    a.joint[1][2] = 1024;                                  /* bent up a quarter at joint 1 */
    pe_g_arm_joints(&a, j);
    pe_g_arm_skin(&a, j, (double[3]){3750, 0, 0}, out);    /* on the joint itself: it doesn't move */
    assert(fabs(out[0] - 3750) < 1e-6 && fabs(out[1]) < 1e-6);
    pe_g_arm_skin(&a, j, (double[3]){3000, 0, 0}, out);    /* 1600 of 4096 on joint 0, the rest on joint 1 */
    assert(fabs(out[0] - (3000 * 1600 / 4096.0 + 3750 * 2496 / 4096.0)) < 1e-6 && fabs(out[1] + 750 * 2496 / 4096.0) < 1e-6);
    pe_g_arm_skin(&a, j, (double[3]){4500, 0, 0}, out);
    assert(fabs(out[0] - 3750) < 1e-6 && fabs(out[1] - 750) < 1e-6);
    a.joint[1][2] = 0, a.size[0] = 0x800, a.size[1] = 0x800;
    pe_g_arm_joints(&a, j);
    assert(j[3].t[0] == 8261 / 2.0);
    pe_g_arm_skin(&a, j, (double[3]){9366, 100, 0}, out);
    assert(fabs(out[0] - (8261 / 2.0 + 1105) / 2) < 1e-6 && fabs(out[1] - 50) < 1e-6);
}

/* EM36.C Em36_die_wait: killed mid-move, G's last form finishes it, bleeding (PLAN 37) */
static void test_g5_dies_after(void) {
    assert(pe_g5_finishes_first(1, 0, 0) && pe_g5_finishes_first(0, 1, 0) && pe_g5_finishes_first(0, 0, 1));
    assert(!pe_g5_finishes_first(0, 0, 0));                    /* at rest it dies at once */
    PeG5Burst b[PE_G5_BURSTS_MOST];
    int all = 0, far = 0;
    for (int frame = 0; frame < 16; frame++) {
        const int n = pe_g5_dying_bursts(frame, b);
        all += n;
        for (int i = 0; i < n; i++) far += b[i].part == 1 && b[i].ofs[0] == 1200 && b[i].ofs[1] == 400;
        if (frame == 0) assert(n == 3 && b[0].part == 0 && b[1].part == 4 && b[2].part == 5);
        if (frame == 4) assert(n == 2 && b[0].part == 6);
    }
    assert(all == 10 && far == 2);
}

int main(void) {
    test_g5_dies_after();
    make_moves();
    test_blend();
    test_sweep();
    test_stab();
    test_entrance();
    test_sends();
    test_deaths();
    test_lunge();
    test_skin();
    return 0;
}
