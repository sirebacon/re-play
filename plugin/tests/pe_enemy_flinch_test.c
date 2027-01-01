/* RE2's standing zombie taking hits, and the plant's flower */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "pe_enemy_flinch_re2.h"
#include "pe_enemy_room_re2.h"

static int s_roll;                                         /* every byte the same, or a run of them */
static unsigned s_seed;
static int rnd(void *ctx) { (void)ctx; return s_seed ? (int)((s_seed = s_seed * 1103515245u + 12345u) >> 16 & 0xFF) : s_roll; }
static int frames(int move, void *ctx) { (void)ctx; return move == 22 || move == 23 ? 12 : 60; }

static int hit(PeRe2Nerve *n, int weapon, int column, int life) { return pe_re2_nerve_hit(n, weapon, column, life, rnd, NULL); }

/* Em10_Damage with Em10_dm00: strong, it only ever sways; worn, its nerve runs out: a reel, and hit in that, down */
static void nerve(void) {
    PeRe2Nerve n;
    s_seed = 0, s_roll = 4;
    pe_re2_nerve_begin(&n, 0, rnd, NULL);
    assert(n.nerve == 20);
    for (int i = 0; i < 20; i++) assert(hit(&n, 2, 1, 81) == PE_RE2_SWAYS && n.nerve > 0);
    pe_re2_nerve_begin(&n, 0, rnd, NULL);
    assert(hit(&n, 2, 1, 80) == PE_RE2_SWAYS && n.nerve == 5);
    assert(hit(&n, 2, 1, 60) == PE_RE2_SWAYS && n.nerve == -10);
    assert(hit(&n, 2, 1, 40) == PE_RE2_REELS && n.gone);
    assert(hit(&n, 2, 1, 20) == PE_RE2_DROPS && !n.gone && n.nerve == 20);
    /* over its reel in peace it has its nerve back */
    n = (PeRe2Nerve){.nerve = -1};
    assert(hit(&n, 2, 1, 40) == PE_RE2_REELS);
    pe_re2_nerve_reeled(&n, rnd, NULL);
    assert(!n.gone && n.nerve == 15 && hit(&n, 2, 1, 20) == PE_RE2_SWAYS);
    /* the knife brings a worn one down at once; a magnum round has its own way */
    n = (PeRe2Nerve){.nerve = 0};
    assert(hit(&n, 1, 0, 40) == PE_RE2_DROPS);
    n = (PeRe2Nerve){.nerve = 20};
    assert(hit(&n, 5, 0, 40) == PE_RE2_OTHERS && hit(&n, 7, 1, 40) == PE_RE2_REELS && hit(&n, 7, 2, 40) == PE_RE2_SWAYS);
    assert(hit(&n, 9, 0, 40) == PE_RE2_REELS && hit(&n, 9, 1, 40) == PE_RE2_SWAYS && n.nerve == 20);
    /* a tough one (Type 0x40) gives out at 23, and is given no new nerve */
    n = (PeRe2Nerve){.nerve = 24, .tough = 1};
    assert(hit(&n, 2, 1, 200) == PE_RE2_SWAYS && n.nerve == 9 && hit(&n, 2, 1, 200) == PE_RE2_REELS && hit(&n, 2, 1, 200) == PE_RE2_DROPS);
}

/* Em10_dm04: 300, 300, 250, 150 and 0, 1000 in all */
static void driven(void) {
    static const int k_by[5] = {300, 300, 250, 150, 0};
    PeRe2Nerve n = {.nerve = 20};
    for (int column = 0; column < 3; column++) assert(hit(&n, 12, column, 100) == PE_RE2_PUSHED);
    PeRe2Push p;
    pe_re2_push_begin(&p);
    for (int i = 0; i < 5; i++) assert(p.on && pe_re2_push_step(&p) == k_by[i]);
    assert(!p.on && !pe_re2_push_step(&p));
}

/* Em10_dm08: the submachine gun's and the gatling's, in one of three moves and as often as RE2 has each */
static void jerks(void) {
    static const int k_often[3] = {4, 2, 2};
    PeRe2Nerve n = {.nerve = 20};
    for (int column = 0; column < 3; column++) assert(hit(&n, 15, column, 100) == PE_RE2_JERKS && hit(&n, 18, column, 100) == PE_RE2_JERKS);
    int seen[3] = {0};
    s_seed = 0;
    for (s_roll = 0; s_roll < 256; s_roll++) {
        PeRe2Jerk j;
        int back, aside, turn, shown = 0;
        pe_re2_jerk_begin(&j, &back, &aside, &turn, rnd, NULL);
        assert(j.move >= PE_RE2_JERK_FIRST && j.move <= PE_RE2_JERK_LAST);
        seen[j.move - PE_RE2_JERK_FIRST]++;
        assert(back == 20 + (s_roll & 63) && aside == 64 - (s_roll & 127) && turn == aside);
        for (; j.on; shown++) assert(pe_re2_jerk_step(&j, frames, NULL) == shown);
        assert(shown == 60);
    }
    for (int i = 0; i < 3; i++) assert(seen[i] == k_often[i] * 32);
}

/* Em10_dm00's Timer0 and Timer3: 0, 192, 384, 576 over, then 384 down to 0 by 24 */
static void sway(void) {
    PeRe2Sway s;
    pe_re2_sway_begin(&s, 1, 0);
    for (int i = 0; i < 4; i++) assert(pe_re2_sway_step(&s) == 192 * i);
    for (int i = 16; i >= 0; i--) assert(s.on && pe_re2_sway_step(&s) == 24 * i);
    assert(!s.on && !pe_re2_sway_step(&s));
    pe_re2_sway_begin(&s, 0, 1);                           /* from behind it goes the other way; flames hardly move it */
    pe_re2_sway_step(&s);
    assert(pe_re2_sway_step(&s) == -16);
}

/* Em10_mv06: down from the clip's 10th frame or 15th, a while on the floor, up again */
static void falls(void) {
    int seen[2] = {0, 0};
    for (unsigned seed = 1; seed < 200; seed++) {
        PeRe2Fall d;
        s_seed = seed;
        pe_re2_fall_begin(&d, rnd, NULL);
        const int back = d.back;
        int at, move, n = 0, lay = 0;
        seen[back]++;
        while ((move = pe_re2_fall_step(&d, 0, &at, frames, rnd, NULL)) == 1 + back) assert(at == 10 + 5 * back + n++);
        assert(n == 50 - 5 * back);
        for (; move == 23 - back; lay++, move = pe_re2_fall_step(&d, 0, &at, frames, rnd, NULL)) assert(at >= 0 && at < 12);
        assert(lay >= 11 && lay <= 196);
        for (n = 0; move == 8 + back; n++, move = pe_re2_fall_step(&d, 0, &at, frames, rnd, NULL)) assert(at == n);
        assert(n == 60 && move == -1 && d.stage == PE_RE2_FALL_OVER);
    }
    assert(seen[0] > 50 && seen[1] > 50);
    /* hit as it lies it gets up at once; killed there it stays, killed nearly up it drops */
    PeRe2Fall d = {.stage = PE_RE2_FALL_LYING, .back = 1, .wait = 90};
    int at;
    assert(pe_re2_fall_step(&d, 1, &at, frames, rnd, NULL) == 9 && !at && d.stage == PE_RE2_FALL_RISING);
    pe_re2_fall_dies(&d);
    assert(pe_re2_fall_step(&d, 0, &at, frames, rnd, NULL) == 22 && !at && pe_re2_fall_step(&d, 0, &at, frames, rnd, NULL) == -1);
    d = (PeRe2Fall){.stage = PE_RE2_FALL_RISING, .frame = 40};
    pe_re2_fall_dies(&d);
    int n = 0;
    while (pe_re2_fall_step(&d, 0, &at, frames, rnd, NULL) == 1) assert(at == 30 + n++);
    assert(n == 30);
}

/* Em10_dm01: move 3 for a hit from the front, 4 thrown on from behind; it ends with its move */
static void reels(void) {
    for (int front = 0; front < 2; front++) {
        PeRe2Reel r;
        int push, n = 0;
        pe_re2_reel_begin(&r, front);
        assert(r.move == (front ? 3 : 4));
        const int most = frames(r.move, NULL);
        for (; r.on; n++) assert(pe_re2_reel_step(&r, &push, frames, NULL) == n && push == (!front && !n ? -450 : 0));
        assert(n == most);
    }
}

/* Em10_mv0b: 400 a frame, 30 less each; stopped, it goes down most times, else it plays its move out */
static void shoved(void) {
    int fell[2] = {0}, stood[2] = {0};
    for (int i = 0; i < 400; i++) {
        PeRe2Shove s;
        const int back = i & 1;
        int push, at = 0, n = 0, way = 0;
        pe_re2_shove_begin(&s, back, rnd, NULL);
        assert(back ? s.move == 4 || s.move == 13 : s.move == 3);
        assert(s.move == 13 ? s.frame >= 0x14 && s.frame < 0x18 : s.frame < 4);
        while (s.on) {
            at = pe_re2_shove_step(&s, &push, frames, rnd, NULL);
            assert(push == (back ? -1 : 1) * (400 - 30 * n > 0 ? 400 - 30 * n : 0));
            way += push, n++;
        }
        if (at == PE_RE2_SHOVE_FALLS) assert(n == 14 && abs(way) == 2870), fell[back]++;
        else stood[back]++;
    }
    assert(fell[0] > stood[0] && fell[1] > stood[1] && stood[0] && stood[1]);
}

/* Em10_mv07: from its back with move 9, from its face with move 8, then it stands */
static void wakes(void) {
    for (int back = 0; back < 2; back++) {
        PeRe2Fall d;
        int at, move, n = 0;
        pe_re2_fall_wakes(&d, back, rnd, NULL);
        const int first = d.frame;
        assert(first < 16);
        while ((move = pe_re2_fall_step(&d, 0, &at, frames, rnd, NULL)) >= 0) assert(move == 8 + back && at == first + n), n++;
        assert(n == frames(8 + back, NULL) - first);
        pe_re2_fall_from(&d, back);
        assert(pe_re2_fall_step(&d, 0, &at, frames, rnd, NULL) == 1 + back && at == 10 + 5 * back);
    }
}

/* EM2E.C: open in 8 frames to spit, in 32 for good; Set_flower's turns */
static void flower(void) {
    PeRe2Flower f = {0};
    int n = 1, a[3];
    assert(!pe_re2_flower_hurt(&f, 51, 100) && pe_re2_flower_hurt(&f, 50, 100));
    f.by = PE_RE2_FLOWER_SPITS;
    while (!pe_re2_flower_step(&f)) n++, assert(f.shown);
    assert(n == 8 && f.rate == PE_RE2_FLOWER_FULL && f.shown && !pe_re2_flower_hurt(&f, 10, 100));
    f.by = -PE_RE2_FLOWER_SPITS;
    for (n = 1; !pe_re2_flower_step(&f); n++) assert(f.shown);
    assert(n == 8 && !f.rate && !f.shown);
    f.by = PE_RE2_FLOWER_HURT;
    for (n = 1; !pe_re2_flower_step(&f); n++) {}
    assert(n == 32);
    assert(pe_re2_flower_petal(0x100, 0, a) == 4 && a[2] == -0x100);
    assert(pe_re2_flower_petal(0x100, 1, a) == 6 && a[1] == 0x100 && a[2] == 0x200);
    assert(pe_re2_flower_petal(0x100, 2, a) == 6 && a[1] == -0x100 && a[2] == 0x200);
}

static int none(void) { return 0; }
/* in the room it opens in the 8 frames before it spits, and closes after */
static void in_the_room(void) {
    PeRe2Room r;
    PeRe2RoomView v = {.dist = 5000, .life = 100, .may = 1, .walk_frames = 30, .rnd = none};
    PeRe2RoomHit hit;
    int most = 0, was = 0, at = 0;
    s_seed = 0, s_roll = 0;
    pe_re2_room_begin(&r, 0x2E);
    for (int i = 0; i < 40; i++) {
        const PeRe2RoomStep s = pe_re2_room_step(&r, &v);
        assert(s.flower - was <= PE_RE2_FLOWER_SPITS && was - s.flower <= PE_RE2_FLOWER_SPITS);
        if (s.spit) at = was = s.flower;
        most = s.flower > most ? s.flower : most, was = s.flower;
        pe_re2_room_hits(&r, &v, i % 30, 0, 0, &hit);
    }
    assert(most == PE_RE2_FLOWER_FULL && at == most - PE_RE2_FLOWER_SPITS && !was);
}

static double s_draw;
static double draw(void) { return s_draw; }

/* PLAN 37: EM2B.C Em2b_damage_ck (the Super Tyrant, S_rnd's runs), EM23.C Em23_damage_ck (the Alligator, Dm_timer) and
 * EM30.C Em30_Damage (G1 counts no more once under 200) */
static void some_hits(void) {
    PeFlinchOdds t = {0};
    int runs = 0;
    for (int hit = 0; hit < 12; hit++) {
        s_draw = 0.6;                                          /* the third of each run of 4 */
        const int now = pe_flinch_odds_hit(&pe_re2_super_tyrant_flinch, &t, 5, draw);
        assert(now == (hit % 4 == 2));
        runs += now;
    }
    assert(runs == 3);
    PeFlinchOdds three = {0};
    runs = 0;
    for (int hit = 0; hit < 9; hit++) s_draw = (hit % 3) / 3.0, runs += pe_flinch_odds_hit(&pe_re2_super_tyrant_flinch, &three, 7, draw);
    assert(runs == 3);                                          /* a shotgun: one in each 3 */
    for (int w = 2; w <= 4; w++) assert(!pe_flinch_odds_hit(&pe_re2_super_tyrant_flinch, &t, w, draw));
    assert(!pe_flinch_odds_hit(&pe_re2_super_tyrant_flinch, &t, 10, draw) && !pe_flinch_odds_hit(&pe_re2_super_tyrant_flinch, &t, 15, draw));
    /* the Alligator: 1 in 4, then 120 to 183 frames of none */
    PeFlinchOdds g = {0};
    s_draw = 0.9;
    assert(!pe_flinch_odds_hit(&pe_re2_alligator_flinch, &g, 2, draw));
    s_draw = 0.1;
    assert(pe_flinch_odds_hit(&pe_re2_alligator_flinch, &g, 2, draw) && g.rest == 120 + 6);
    for (int frame = 0; frame < 125; frame++) pe_flinch_odds_frame(&g), assert(!pe_flinch_odds_hit(&pe_re2_alligator_flinch, &g, 2, draw));
    pe_flinch_odds_frame(&g);
    assert(pe_flinch_odds_hit(&pe_re2_alligator_flinch, &g, 2, draw));
    /* a tally: G1's numbers, the handgun adds 4 of 12; under 200 its first hit counts 50 and flinches, and none after */
    static const unsigned char add[18] = {1, 4, 4, 4, 10, 20, 6, 7, 10, 10, 20, 6, 4, 20, 1, 0, 20, 2};
    const PeFlinchTallyRule g1 = {add, 0, 12, 15, 1, 1}, g2 = {add, 0, 12, 15, 1, 0};
    PeFlinchTally a = {0}, b = {0};
    assert(!pe_flinch_tally_hit(&g1, &a, 2, 0, 0) && !pe_flinch_tally_hit(&g1, &a, 2, 0, 0) && pe_flinch_tally_hit(&g1, &a, 2, 0, 0));
    assert(pe_flinch_tally_hit(&g1, &a, 2, 1, 0) && a.low_done);
    for (int hit = 0; hit < 10; hit++) assert(!pe_flinch_tally_hit(&g1, &a, 6, 1, 0));
    assert(pe_flinch_tally_hit(&g2, &b, 2, 1, 0) && pe_flinch_tally_hit(&g2, &b, 6, 1, 0));   /* G2's goes on counting */
    for (int frame = 0; frame < 15; frame++) pe_flinch_tally_frame(&g2, &b);
}

int main(void) {
    some_hits();
    nerve(), driven(), jerks(), sway(), falls(), reels(), shoved(), wakes(), flower(), in_the_room();
    puts("ok: a zombie sways, reels, falls, is driven back and jerks as RE2's, and the plant's flower opens");
    return 0;
}
