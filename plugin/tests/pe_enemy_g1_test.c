/* G's first form, a frame at a time (pe_enemy_g1_re2.h; EM30.C), with made-up clip lengths and a made-up player. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "pe_enemy_g1_re2.h"

static int s_rnd, s_near, s_wall, s_wall_radius, s_took, s_damage;
static int frames(void *ctx, int move) {
    static const unsigned char k[21] = {30, 68, 70, 70, 76, 56, 94, 30, 40, 25, 25, 58, 68, 46, 59, 92, 100, 40, 156, 64, 10};
    return (void)ctx, k[move];
}
static int draws(void *ctx) { return (void)ctx, s_rnd; }
static int near_her(void *ctx, int x, int near) { return (void)ctx, (void)x, s_near < near; }
static int hits(void *ctx, int damage) { return (void)ctx, s_took++, s_damage = damage, 1; }
static int in_wall(void *ctx, int x, int down, int radius) { return (void)ctx, (void)x, (void)down, s_wall_radius = radius, s_wall; }

enum { NEVER = 255, ALWAYS = 0 };      /* what Rnd() & 1 and & 3 being 0 decides */
static PeG1View at(int dist) {
    s_rnd = NEVER, s_near = 9999, s_wall = s_took = s_damage = 0;
    return (PeG1View){.dist = dist, .alive = 1, .may = 1, .frames = frames, .rnd = draws, .near_her = near_her, .hits = hits, .in_wall = in_wall};
}
static PeG1 fresh(void) { PeG1 g; pe_g1_begin(&g); return g; }
/* frames until it does something else */
static int until(PeG1 *g, const PeG1View *v, PeG1Frame *last) {
    const int does = g->does;
    for (int n = 1; n < 400; n++) { *last = pe_g1_step(g, v); if (g->does != does) return n; }
    return -1;
}

/* Em30_mv01_br: what it starts, by how far off she is */
static void chooses(void) {
    static const struct { int dist, bearing, rage, queued, pause, reeling, rnd, does; } k[] = {
        {3000, 0, 0, 0, 0, 0, NEVER, PE_G1_WALKS}, {2999, 0, 0, 0, 0, 0, NEVER, PE_G1_SWINGS},
        {2999, 0x338, 0, 0, 0, 0, NEVER, PE_G1_WALKS}, {2999, -0x338, 0, 0, 0, 0, NEVER, PE_G1_SWINGS},
        {2999, 0, 1, 0, 0, 0, NEVER, PE_G1_SWINGS_LOW}, {2999, 0, 1, 0, 0, 0, ALWAYS, PE_G1_SWINGS},
        {2999, 0, 0, 1, 0, 0, ALWAYS, PE_G1_SWINGS_LOW}, {2400, 0, 0, 0, 0, 0, ALWAYS, PE_G1_SWINGS_LOW},
        {1799, 0, 0, 0, 0, 0, NEVER, PE_G1_SWIPES}, {1800, 0, 0, 0, 0, 0, NEVER, PE_G1_WALKS},
        {1400, 0, 0, 0, 20, 0, NEVER, PE_G1_BACKS}, {1400, 0, 0, 0, 5, 0, NEVER, PE_G1_SWIPES}, {1400, 0, 0, 0, 5, 0, ALWAYS, PE_G1_BACKS},
        {2999, 0x700, 0, 0, 99, 1, NEVER, PE_G1_CATCHES}, {3000, 0, 0, 0, 0, 1, NEVER, PE_G1_WALKS}};
    for (unsigned i = 0; i < sizeof k / sizeof *k; i++) {
        PeG1View v = at(k[i].dist);
        PeG1 g = fresh();
        v.bearing = k[i].bearing, v.reeling = k[i].reeling, s_rnd = k[i].rnd;
        g.rage = k[i].rage, g.queued = k[i].queued, g.pause = k[i].pause;
        const PeG1Frame f = pe_g1_step(&g, &v);
        if (g.does != k[i].does) printf("row %u: does %d\n", i, g.does);
        assert(g.does == k[i].does && f.began == (k[i].does != PE_G1_WALKS && k[i].does != PE_G1_BACKS));
    }
    PeG1View v = at(2000);
    PeG1 g = fresh();
    v.may = 0;
    for (int n = 0; n < 200; n++) pe_g1_step(&g, &v), assert(g.does == PE_G1_WALKS);
}

/* Em30_mv01, Em30_mv05 and the back off's end (Em30_mv05_br) */
static void goes_about(void) {
    PeG1View v = at(9000);
    PeG1 g = fresh();
    PeG1Frame f = pe_g1_step(&g, &v);
    assert(f.move == PE_G1_WALK && f.half == 1 && f.to_way == 16 && !f.more);
    v.way = 0x400, v.unseen = 1;
    for (int n = 0; n < 20; n++) f = pe_g1_step(&g, &v);
    assert(!f.half && f.to_way == 48 && f.more == 40);
    g = fresh(), g.rage = 1, assert(pe_g1_step(&g, &v).move == PE_G1_RAGE_WALK);
    v = at(1000), v.may = 0, g = fresh();
    f = pe_g1_step(&g, &v);
    assert(g.does == PE_G1_BACKS && f.back && f.move == PE_G1_WALK && f.frame == 67 && f.to_her == 32);
    assert(pe_g1_step(&g, &v).frame == 66 && until(&g, &v, &f) == 59);
    g = fresh(), pe_g1_step(&g, &v), v.dist = 2501;
    assert(!pe_g1_step(&g, &v).back && g.does == PE_G1_WALKS);
}

/* Em30_mv02: the swing and the one back; its pause after; given up when she is out of its reach */
static void swings(void) {
    PeG1View v = at(2900);
    PeG1 g = fresh();
    PeG1Frame f;
    for (int n = 0; n < 46; n++) f = pe_g1_step(&g, &v), assert(f.move == PE_G1_SWING && f.frame == n && g.does == PE_G1_SWINGS);
    for (int n = 0; n < 40; n++) f = pe_g1_step(&g, &v), assert(f.move == PE_G1_SWING_BACK && f.frame == n);
    assert(g.does == PE_G1_WALKS && g.pause == 30);
    /* it lands on its marks only, once, and its rage is over; then it doesn't swing back */
    g = fresh(), g.rage = 1, s_rnd = ALWAYS, s_near = 899, pe_g1_step(&g, &v), s_rnd = NEVER;
    assert(g.does == PE_G1_SWINGS && g.frame == 34 && g.struck && !g.rage && s_took == 1 && s_damage == 30);
    v.reeling = 1;
    until(&g, &v, &f);
    assert(f.move == PE_G1_SWING && s_took == 1 && g.pause == 45);
    /* the low one goes on into the swing back only if it missed */
    v = at(2900), g = fresh(), g.queued = 1;
    for (int n = 0; n < 30; n++) f = pe_g1_step(&g, &v), assert(f.move == PE_G1_SWING_LOW && !g.queued);
    assert(pe_g1_step(&g, &v).move == PE_G1_SWING_BACK);
    for (int rages = 0; rages < 2; rages++) {
        v = at(2900), g = fresh();
        for (int n = 0; n < 10; n++) pe_g1_step(&g, &v);
        v.dist = 3801, s_rnd = rages ? ALWAYS : NEVER;
        pe_g1_step(&g, &v);
        assert(g.does == (rages ? PE_G1_TURNS : PE_G1_WALKS) && g.pause == 10);
    }
}

/* Em30_mv02, Em30_mv06: its claw in the wall, and how it is enraged half the time as it comes out */
static void strikes_the_wall(void) {
    for (int rages = 0; rages < 2; rages++) {
        PeG1View v = at(2900);
        PeG1 g = fresh();
        PeG1Frame f;
        s_wall = 1;
        assert(until(&g, &v, &f) == 1 && until(&g, &v, &f) == 32);      /* its first marked frame */
        assert(g.does == PE_G1_PULLS_OUT && f.sparks == PE_G1_SPARKS && s_wall_radius == 400 && !g.rage);
        v.bearing = 0x200, s_rnd = rages ? ALWAYS : NEVER;
        assert(until(&g, &v, &f) == 30 && f.move == PE_G1_STUCK && f.to_her == 16 && g.queued && g.pause == 40);
        assert(g.does == (rages ? PE_G1_TURNS : PE_G1_WALKS));
        f = pe_g1_step(&g, &v), assert(g.rage == rages);
        if (rages) assert(f.move == PE_G1_RAGES && f.to_her == 64 && !pe_g1_step(&g, &v).to_her);
    }
    /* or it reaches for her straight from there */
    PeG1View v = at(2900);
    PeG1 g = fresh();
    PeG1Frame f;
    g.does = PE_G1_PULLS_OUT, s_rnd = ALWAYS;
    until(&g, &v, &f);
    assert(g.does == PE_G1_CATCHES && pe_g1_step(&g, &v).move == PE_G1_CATCH);
}

/* Em30_mv03, Em30_mv04 */
static void swipes_and_catches(void) {
    PeG1View v = at(1700);
    PeG1 g = fresh();
    PeG1Frame f;
    s_near = 799, g.rage = 1;
    f = pe_g1_step(&g, &v), assert(g.does == PE_G1_SWIPES && f.frame == 10 && f.to_her == 8);
    until(&g, &v, &f);
    assert(s_damage == 20 && !g.rage && g.pause == 15);
    v = at(2500), v.reeling = 1, g = fresh();
    for (int n = 0; n < 60; n++) f = pe_g1_step(&g, &v), assert(f.back && f.move == PE_G1_WALK && f.half == 1 + (n < 11));
    f = pe_g1_step(&g, &v), assert(f.move == PE_G1_CATCH && !f.frame);
    s_near = 599, s_wall = 0;
    until(&g, &v, &f);
    assert(s_took == 1 && s_damage == PE_G1_KILLS && g.does == PE_G1_WALKS);
    /* never near enough ahead of it: after its 90 frames it gives up, half the time enraged; so does a miss */
    v = at(1900), v.reeling = 1, g = fresh(), s_rnd = ALWAYS, g.does = PE_G1_CATCHES;
    assert(until(&g, &v, &f) == 91 && g.does == PE_G1_TURNS && g.pause == 10);
    v = at(2500), v.reeling = 1, g = fresh(), pe_g1_step(&g, &v), s_rnd = ALWAYS;
    until(&g, &v, &f), assert(f.move == PE_G1_CATCH && g.does == PE_G1_TURNS && !s_took);
    /* and the catch meets a wall on its first mark */
    v = at(2500), v.reeling = 1, g = fresh(), s_wall = 1, pe_g1_step(&g, &v), until(&g, &v, &f);
    assert(g.does == PE_G1_PULLS_OUT && f.frame == 42 && s_wall_radius == 200);
}

/* Em30_Damage, Em30_dm00, Em30_mv07: three rounds of the handgun; enraged after it, when none count; low for good */
static void flinches(void) {
    PeG1View v = at(9000);
    PeG1 g = fresh();
    PeG1Frame f;
    pe_g1_step(&g, &v);
    assert(!pe_g1_hit(&g, 2, 0, 400, 0) && !pe_g1_hit(&g, 2, 0, 400, 0) && pe_g1_hit(&g, 2, 0, 400, 1));
    f = pe_g1_step(&g, &v), assert(f.move == PE_G1_HURT_BACK && !g.rage && f.sound[0] == -1);
    assert(!pe_g1_hit(&g, 6, 0, 400, 0) && until(&g, &v, &f) == 24 && g.does == PE_G1_TURNS && f.sound[0] == 7);
    assert(until(&g, &v, &f) == 40 && g.rage && g.pause == 10);
    for (int n = 0; n < 20; n++) assert(!pe_g1_hit(&g, 6, 0, 300, 0));
    assert(pe_g1_hit(&g, 11, 0, 199, 0) && g.low);                  /* (under 200 its first hit does it whatever) */
    f = pe_g1_step(&g, &v), assert(f.move == PE_G1_HURT && f.sound[0] == 0);
    until(&g, &v, &f), until(&g, &v, &f);
    g.rage = 0, pe_g1_step(&g, &v), assert(g.rage && !pe_g1_hit(&g, 6, 0, 100, 0));
    /* the tally runs down by one in 16 frames; a grenade counts half from farther off */
    g = fresh(), pe_g1_hit(&g, 2, 0, 400, 0);
    for (int n = 0; n < 15; n++) pe_g1_step(&g, &v);
    assert(g.count == 4), pe_g1_step(&g, &v), assert(g.count == 3);
    g = fresh(), pe_g1_hit(&g, 9, 1, 400, 0), assert(g.count == 5);
    g = fresh(), pe_g1_hit(&g, 9, 0, 400, 0), assert(g.count == 10);
}

/* Em30_die00, Em30_mv08: one more swing, then the run to the nearest edge and the jump */
static void dies(void) {
    for (int behind = 0; behind < 2; behind++) {
        PeG1View v = at(3000);
        PeG1 g = fresh();
        PeG1Frame f;
        pe_g1_dies(&g, behind);
        for (int n = 0; n < 25; n++) f = pe_g1_step(&g, &v), assert(f.move == (behind ? PE_G1_HURT_BACK : PE_G1_HURT) && f.frame == n);
        for (int n = 0; n < 40; n++) f = pe_g1_step(&g, &v), assert(f.move == PE_G1_RAGES && f.to_her == 16);
        s_near = 100;
        for (int n = 33; n < 46; n++) f = pe_g1_step(&g, &v), assert(f.move == PE_G1_SWING && f.frame == n);
        assert(s_damage == 30 && !pe_g1_hit(&g, 6, 0, 0, 0));
        for (int n = 0; n < 40; n++) assert(g.does == PE_G1_DIES), f = pe_g1_step(&g, &v), assert(f.move == PE_G1_SWING_BACK);
        assert(g.does == PE_G1_FLEES);
    }
    static const struct { int first, x, z, to_x, to_z, heading; } k[] = {{1, -13000, -24000, -12200, -25300, 3072}, {1, -24000, -15000, -23600, -14500, 1024},
                                                                        {1, -18000, -20000, -17800, -19700, 0}, {0, -9000, 3000, -8800, 1200, 0}};
    for (unsigned i = 0; i < sizeof k / sizeof *k; i++) {
        PeG1View v = at(3000);
        PeG1 g = fresh();
        PeG1Frame f;
        int x, z;
        pe_g1_dies(&g, 0), g.does = PE_G1_FLEES;
        pe_g1_flees_in(&g, k[i].first, k[i].x, k[i].z), pe_g1_spot(&g, &x, &z);
        assert(x == k[i].to_x && z == k[i].to_z);
        v.x = k[i].first ? -20000 : -9000, v.z = k[i].first ? -23000 : 9000, v.walled = 1;
        for (int n = 0; n < 200; n++) f = pe_g1_step(&g, &v), assert(f.move == PE_G1_RUN && f.to_way == 16 && !f.through);
        v.x = k[i].to_x, v.z = k[i].first ? k[i].to_z : 1200, v.facing = (k[i].heading + 0x200) & 0xFFF;
        pe_g1_step(&g, &v), f = pe_g1_step(&g, &v), assert(g.step == 2 && f.to_heading == 32 && g.heading == k[i].heading);
        v.facing = k[i].heading, v.walled = 0, pe_g1_step(&g, &v), assert(g.step == 2);      /* only at the wall */
        v.walled = 1, v.x = k[i].first ? v.x : -8499, pe_g1_step(&g, &v);
        for (int n = 0; n < 100; n++) assert(!g.over), f = pe_g1_step(&g, &v), assert(f.move == PE_G1_JUMP && f.frame == n && f.through);
        assert(g.over);
    }
}

int main(void) {
    chooses(), goes_about(), swings(), strikes_the_wall(), swipes_and_catches(), flinches(), dies();
    puts("G's first form swings, rages, flinches, and leaves over the edge");
    return 0;
}
