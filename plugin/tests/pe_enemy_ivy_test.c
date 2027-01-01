/* The plant and its tentacles: EM2E.C, EM2F.C (pe_enemy_ivy_re2.h). */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "pe_enemy_ivy_re2.h"

enum { LONG = 80, HELD_FROM = 7 };
static int s_rnd, s_sway;
static int rnd(void *ctx) { (void)ctx; return s_rnd; }
static int16_t s_speed[3 * LONG];
static int frames_of(int move, void *ctx) { (void)ctx; return move % 13 == 8 ? HELD_FROM : move % 13 == 6 ? 40 : LONG; }
static const int16_t *speed_of(int move, void *ctx) { (void)move, (void)ctx; return s_speed; }
static int sway_of(int move, int frame, void *ctx) { (void)move, (void)frame, (void)ctx; return s_sway; }
static PeRe2IvyView at(double dist, int bearing) {
    return (PeRe2IvyView){.dist = dist, .bearing = bearing, .way = bearing, .alive = 1, .open = 1, .may = 1, .flower_dist = 9999,
                          .moved = 1, .frames = frames_of, .speed = speed_of, .sway = sway_of};
}
static PeRe2IvyStep goes(PeRe2Ivy *p, const PeRe2IvyView *v) { PeRe2IvyStep s; pe_re2_ivy_step(p, v, &s, rnd, NULL); return s; }
static PeRe2Ivy fresh(void) { PeRe2Ivy p; pe_re2_ivy_begin(&p); return p; }

static void walks(void) {
    PeRe2Ivy p = fresh();
    PeRe2IvyView v = at(9500, 0x300);
    PeRe2IvyStep s = goes(&p, &v);
    assert(s.move == 1 && !s.frame && s.turn == 6 && !s.go && s.arms == PE_RE2_ARMS_IDLE && s.side == PE_RE2_ARMS_BOTH);
    s = goes(&p, &v);
    assert(s.frame == 1 && s.go == 10 && s.arms == PE_RE2_ARMS_NOTHING && p.neck == 24);
    v.way = v.bearing = -0x300;
    assert(goes(&p, &v).turn == -6 && p.neck == 12);
    v.way = 5;
    assert(!goes(&p, &v).turn);
    for (int i = 0; i < 90; i++) goes(&p, &v);
    assert(p.neck == -0x200);
    /* it gets nowhere: it turns away from her by a quarter */
    v = at(9500, 0x300), v.moved = 0, p = fresh();
    int n = 0, by = 0;
    while (goes(&p, &v), p.does == PE_RE2_IVY_WALKS) assert(++n < 200);
    assert(n == 121 && p.does == PE_RE2_IVY_TURNS);
    while (p.does == PE_RE2_IVY_TURNS) by += goes(&p, &v).turn;
    assert(by == -171 * 6);
}

/* Em2e_Mv_rev00 */
static void reverses(void) {
    PeRe2Ivy p = fresh();
    PeRe2IvyView v = at(2999, 0x800);
    assert(goes(&p, &v).move == 1 && p.does == PE_RE2_IVY_REVERSES);
    int go = 0, n = 0;
    PeRe2IvyStep s;
    while (s = goes(&p, &v), go += s.go, p.does == PE_RE2_IVY_REVERSES) assert(s.move == 7 && !s.turn && ++n < 99);
    assert(n == LONG - 1 && go == 10 * (LONG - 1) && s.turn == 0x800 && p.back && p.no_reverse == 60 && s.move == 14);
    /* its front is its back now, and its moves go the other way about */
    v = at(9500, 0);
    s_speed[3] = -10;
    s = goes(&p, &v), assert(s.move == 14 && !s.frame);
    s = goes(&p, &v), assert(s.go == 10);
    s_speed[3] = 10;
    /* no sooner than 60 frames after */
    v = at(2000, 0x800);
    for (n = 0; p.does == PE_RE2_IVY_WALKS; n++) goes(&p, &v);
    assert(p.does == PE_RE2_IVY_REVERSES && n == 58);
    /* thrown back behind it, she is spat at as it comes round, by the dice */
    for (int roll = 0; roll < 16; roll++) {
        p = fresh(), v = at(2000, 0x800), v.down = 1, s_rnd = roll;
        while (s = goes(&p, &v), !p.back) {}
        assert(s.spit_again == (0xBD0 >> roll & 1) && (p.does == PE_RE2_IVY_SPITS) == s.spit_again);
    }
    s_rnd = 0;
    p = fresh(), v = at(3000, 0x800), goes(&p, &v), assert(p.does == PE_RE2_IVY_WALKS);
    p = fresh(), v = at(2000, 0x5F0), goes(&p, &v), assert(p.does == PE_RE2_IVY_WALKS);
}

static void strikes(void) {
    PeRe2Ivy p = fresh();
    PeRe2IvyView v = at(4000, 0xF0);
    PeRe2IvyStep s = goes(&p, &v);
    assert(p.does == PE_RE2_IVY_STRIKES);
    int hits = 0;
    for (int i = 0; i < LONG; i++) {
        s = goes(&p, &v);
        assert(s.move == 2 && s.frame == i && s.hits == (i >= 55 && i <= 62));
        hits += s.hits;
    }
    assert(hits == 8 && p.does == PE_RE2_IVY_WALKS && p.no_strike == 15 && p.no_spit == 45 && !p.no_catch);
    /* it lands once, and doesn't catch at once after */
    p = fresh(), goes(&p, &v);
    while (p.does == PE_RE2_IVY_STRIKES) if (goes(&p, &v).hits) p.hit++;
    assert(p.hit == 1 && p.no_catch == 15);
    /* an arm in the scenery: it goes on into another */
    p = fresh(), goes(&p, &v);
    for (int i = 0; i < 55; i++) goes(&p, &v);
    v.walled = 1, goes(&p, &v);
    for (int i = 0; i < 40; i++) s = goes(&p, &v), assert(s.move == 6 && s.frame == i && s.hits == (i <= 3));
    assert(p.does == PE_RE2_IVY_WALKS);
    /* who has stood close for 90 frames is struck whatever rest it was to have */
    p = fresh(), v = at(1400, 0), p.no_strike = 9999, v.may = 0;
    int n = 0;
    while (goes(&p, &v), p.no_strike) assert(++n < 200);
    assert(n == 91);
    p = fresh(), v = at(3999, 0x110), goes(&p, &v), assert(p.does == PE_RE2_IVY_WALKS);
    s_sway = 0x20, goes(&p, &v), assert(p.does == PE_RE2_IVY_STRIKES), s_sway = 0;
    p = fresh(), v = at(3000, 0), v.open = 0, goes(&p, &v), assert(p.does == PE_RE2_IVY_WALKS);
    p = fresh(), v = at(3000, 0), v.others = 1, goes(&p, &v), assert(p.does == PE_RE2_IVY_WALKS);
}

static void spits(void) {
    PeRe2Ivy p = fresh();
    PeRe2IvyView v = at(9001, 0);
    goes(&p, &v), assert(p.does == PE_RE2_IVY_WALKS);
    v.dist = 9000, goes(&p, &v), assert(p.does == PE_RE2_IVY_SPITS);
    PeRe2IvyStep s = goes(&p, &v);
    assert(s.spits && s.move == 0);
    s_rnd = 1, pe_re2_ivy_spat(&p, rnd, NULL), s_rnd = 0;
    assert(p.no_spit == 75 && p.does == PE_RE2_IVY_WALKS);
    goes(&p, &v), assert(p.does == PE_RE2_IVY_WALKS && p.no_spit == 74);
}

static void catches(void) {
    PeRe2Ivy p = fresh();
    PeRe2IvyView v = at(1800, 0);
    v.flower_dist = 1500, v.flower_bearing = 0x100;
    PeRe2IvyStep s = goes(&p, &v);
    assert(s.catches && p.does == PE_RE2_IVY_HOLDS);
    int cries = 0, puffs = 0;
    for (int i = 0; i < 119; i++) {
        pe_re2_ivy_holds(&p, &v, &s, i);
        assert(s.move == (i < HELD_FROM ? 8 : 9) && !s.go && !s.turn);
        if (!i) assert(s.cries == 13 && s.arms == PE_RE2_ARMS_FOLD);
        cries += s.cries == 3, puffs += pe_re2_ivy_puffs(i);
    }
    assert(cries == 2 && puffs == 6 && pe_re2_ivy_puffs(52) && pe_re2_ivy_puffs(60) && pe_re2_ivy_puffs(94) && !pe_re2_ivy_puffs(53));
    pe_re2_ivy_lets_go(&p);
    for (int i = 0; i < LONG; i++) s = goes(&p, &v), assert(s.move == 11);
    assert(p.does == PE_RE2_IVY_WALKS && p.no_strike == 30 && p.no_spit == 30 && p.no_catch == 45);
    /* only on the side its neck hangs over */
    p = fresh(), s_sway = -0x40, assert(!goes(&p, &v).catches);
    p = fresh(), v.flower_bearing = -0x100, assert(goes(&p, &v).catches);
    p = fresh(), v.flower_bearing = -0x210, assert(!goes(&p, &v).catches);
    s_sway = 0;
}

static void reels(void) {
    assert(pe_re2_ivy_heavy(17) && pe_re2_ivy_heavy(19) && !pe_re2_ivy_heavy(2) && !pe_re2_ivy_heavy(18));
    PeRe2Ivy p = fresh();
    PeRe2IvyView v = at(9500, 0);
    static const int k_move[2][2] = {{3, 4}, {17, 16}};      /* [reversed][hit from behind] */
    for (int back = 0; back < 2; back++)
        for (int behind = 0; behind < 2; behind++) {
            p = fresh(), p.back = back;
            pe_re2_ivy_reels(&p, behind ? 0x700 : 0x100);
            const PeRe2IvyStep s = goes(&p, &v);
            assert(s.move == k_move[back][behind] && s.arms == PE_RE2_ARMS_HURT && s.cries == 11 && !s.go);
            int go = 0;
            while (p.does == PE_RE2_IVY_REELS) go += goes(&p, &v).go;
            assert(go == (back ? -1 : 1) * 10 * (LONG - 2));
        }
    int at_frame;
    assert(pe_re2_ivy_devours(&v, 0, 0, &at_frame) == 8 && pe_re2_ivy_devours(&v, 0, 7, &at_frame) == 9 && !at_frame);
    assert(pe_re2_ivy_devours(&v, 0, 7 + LONG + 3, &at_frame) == 10 && at_frame == 3 && pe_re2_ivy_devours(&v, 0, 7 + 2 * LONG, &at_frame) == -1);
    assert(pe_re2_ivy_devours(&v, 1, 3, &at_frame) == PE_RE2_IVY_KILLS && at_frame == 3 && pe_re2_ivy_devours(&v, 1, LONG, &at_frame) == -1);
    int turn, comes;
    assert(!pe_re2_ivy_pulls(0x300, 1501, &turn, &comes) && turn == 0x100 && comes == 100);
    assert(!pe_re2_ivy_pulls(-0x300, 1500, &turn, &comes) && turn == -0x100 && !comes);
    assert(!pe_re2_ivy_pulls(0, 1501, &turn, &comes) && !turn && pe_re2_ivy_pulls(-0x100, 1500, &turn, &comes) && !turn && !comes);
    p = fresh(), goes(&p, &v);
    assert(pe_re2_ivy_eases(&p) == 0x3F * 0x40 && pe_re2_ivy_eases(&p) == 0x3E * 0x40);
}

/* ---- its tentacles ---- */

static void lashes(void) {
    PeRe2Ivy p = fresh();
    PeRe2IvyView v = at(1500, 0x300);
    v.may = 0;
    int n = 0;
    while (goes(&p, &v).arms != PE_RE2_ARMS_LASH) assert(++n < 200);
    assert(n == 90);
    PeRe2IvyStep s;
    for (n = 1; s = goes(&p, &v), s.arms != PE_RE2_ARMS_LASH; n++) {}
    assert(n == 15 && s.side == PE_RE2_ARMS_RIGHT);
    v.bearing = -0x300, s = goes(&p, &v), assert(s.arms == PE_RE2_ARMS_LASH && s.side == PE_RE2_ARMS_LEFT);
    v.dist = 1501, goes(&p, &v), assert(p.close == 90);
}

static int arm_frames(int move, void *ctx) { static const int k[] = {40, 30, 60, 67, 30, 15, 10}; (void)ctx; return k[move]; }
static void tentacles(void) {
    PeRe2Tentacle t[PE_RE2_TENTACLES];
    static const int k_part[4][4] = {{20, 21, 5, 9}, {14, 15, 1, 10}, {14, 21, 9, 10}, {15, 20, 9, 10}};
    for (s_rnd = 0; s_rnd < 4; s_rnd++) {
        assert(pe_re2_tentacles_grow(t, 0, rnd, NULL) == 4);
        for (int i = 0; i < 4; i++) assert(t[i].part == k_part[s_rnd][i] && t[i].side == (t[i].part == 20 || t[i].part == 21 || t[i].part == 5 || t[i].part == 10 ? 1 : 2));
    }
    s_rnd = 0;
    assert(pe_re2_tentacles_grow(t, 1, rnd, NULL) == 3);
    PeRe2TentacleView v = {.body = 0x200, .bearing = 0x300, .own_bearing = 0x300, .frames = arm_frames};
    PeRe2Tentacle *a = &t[1];
    a->base = 0x40, a->side = PE_RE2_ARMS_LEFT;
    int lands, sounds, hits = 0, heard = 0, n = 0;
#define STEP() pe_re2_tentacle_step(a, &v, &lands, &sounds, rnd, NULL)
    STEP();
    assert(a->dir == 0x40 && a->move == 0 && a->frame == 5 && pe_re2_tentacle_eases(a) == 0xE00);
    pe_re2_tentacle_told(a, PE_RE2_ARMS_LASH, PE_RE2_ARMS_RIGHT), assert(a->does == PE_RE2_ARMS_LIE);
    pe_re2_tentacle_told(a, PE_RE2_ARMS_LASH, PE_RE2_ARMS_LEFT), assert(a->does == PE_RE2_ARMS_LASH);
    while (a->move != 4) STEP(), assert(!lands && ++n < 9);
    assert(n == 4);                                          /* one for it to be told, then 2 and 1 */
    v.body += 0x10;                                          /* it keeps to where it aimed as the plant turns */
    int most = 0;
    for (n = 0; a->does == PE_RE2_ARMS_LASH; n++) {
        STEP();
        assert(a->does != PE_RE2_ARMS_LASH || a->dir == -0x400 + 0x100 - 0x10);
        assert(lands == (n >= 3 && n <= 14)), hits += lands, heard += sounds;
        if (a->tilt < most) most = a->tilt;
    }
    assert(n == 30 && hits == 12 && heard == 1 && most == -300 && !a->tilt && a->does == PE_RE2_ARMS_IDLE);
    pe_re2_tentacle_told(a, PE_RE2_ARMS_LASH, 3);
    while (a->does == PE_RE2_ARMS_LASH) { STEP(); if (lands) pe_re2_tentacle_hit(a), hits = 1; }
    STEP();
    assert(hits == 1 && a->move == 2);
    /* folded over her, and let out again */
    pe_re2_tentacle_told(a, PE_RE2_ARMS_FOLD, 3);
    for (n = 0; n < 9; n++) STEP();
    assert(a->tilt == -0x400 && a->step == 2 && a->dir == 0x300 + 0x40);
    pe_re2_tentacle_told(a, PE_RE2_ARMS_HURT, 3), STEP(), assert(a->move == 5 && !a->tilt && a->dir == 0x40);
    for (n = 1; a->does == PE_RE2_ARMS_HURT; n++) STEP();
    assert(n == 15);
    /* the plant is dead: they sink to the floor and lie there */
    pe_re2_tentacle_told(a, PE_RE2_ARMS_DROOP, 3);
    for (n = 0; a->step < 2; n++) STEP();
    assert(n == 43 && a->tilt == -43 * 24);
    STEP(), assert(a->step == 2 && a->tilt == -43 * 24 + 8);
    v.below = 1;
    for (n = 0; a->step < 5; n++) STEP(), assert(n < 200);
    pe_re2_tentacle_told(a, PE_RE2_ARMS_LASH, 3), STEP();
    assert(a->does == PE_RE2_ARMS_DROOP && a->move == 3 && a->frame == 66);
}

/* Once the plant is dead: one of the four lashes on, acid shrivels one, a blast takes one off, a fire darkens them */
static void last_lashes(void) {
    PeRe2Tentacle t[PE_RE2_TENTACLES], *a = &t[0];
    PeRe2TentacleView v = {.below = 1, .dist = 5000, .frames = arm_frames};
    int lands, sounds, n = 0;
    s_rnd = 0;
    assert(pe_re2_tentacles_grow(t, 0, rnd, NULL) == 4 && t[0].active && !t[1].active && a->size == 0x1000 && a->rgb[1] == 0x80);
#define STEPS(p) pe_re2_tentacle_step((p), &v, &lands, &sounds, rnd, NULL)
    pe_re2_tentacle_told(a, PE_RE2_ARMS_DROOP, 3), pe_re2_tentacle_told(&t[1], PE_RE2_ARMS_DROOP, 3);
    assert(pe_re2_tentacle_threatens(a) && !pe_re2_tentacle_threatens(&t[1]));
    for (; a->does == PE_RE2_ARMS_DROOP; n++) assert(n < 999), STEPS(a), STEPS(&t[1]);
    assert(a->does == PE_RE2_ARMS_LAST && t[1].does == PE_RE2_ARMS_DROOP && a->keep == 2);
    pe_re2_tentacle_told(a, PE_RE2_ARMS_IDLE, 3), assert(a->does == PE_RE2_ARMS_LAST);
    for (int i = 0; i < 300; i++) STEPS(a), assert(!lands && !a->step);
    /* she comes close: up and over, and back to how it lay; again 60 frames later; then no more */
    const int lay = a->tilt;
    v.dist = 999;
    int hits = 0, lashes = 0;
    for (int i = 0; i < 999 && pe_re2_tentacle_threatens(a); i++) {
        const int was = a->step;
        STEPS(a), hits += lands, lashes += !was && a->step == 1;
        while (pe_re2_tentacle_eases(a) < 0) {}
        if (!a->step) assert(a->tilt == lay);
    }
    assert(lashes == 2 && hits == 24 && !pe_re2_tentacle_threatens(a));
    for (int i = 0; i < 300; i++) STEPS(a), assert(!lands);
    /* one that hits is done */
    a->step = 0, a->keep = 2, a->rest = 0, a->part_way = 0, lashes = 0;
    for (int i = 0; i < 999 && pe_re2_tentacle_threatens(a); i++) {
        const int was = a->step;
        STEPS(a), lashes += !was && a->step == 1;
        if (lands) pe_re2_tentacle_hit(a);
        pe_re2_tentacle_eases(a);
    }
    assert(lashes == 1 && a->step == 2);
    /* acid: 5/8 of its size in 48 frames, off 30 later */
    PeRe2Tentacle *b = &t[2];
    pe_re2_tentacle_told(b, PE_RE2_ARMS_MELT, 3);
    for (n = 1; STEPS(b), !b->apart; n++) assert(n < 200);
    assert(n == 79 && b->apart == PE_RE2_TENTACLE_DROPS && b->size == 0xA00 && b->rgb[0] == 0x5F && b->rgb[1] == 0x2F && b->rgb[2] == 0x3F);
    STEPS(b), assert(!b->apart), pe_re2_tentacle_told(b, PE_RE2_ARMS_DROOP, 3), assert(b->does == PE_RE2_ARMS_MELT);
    /* a blast: off at once */
    b = &t[3], pe_re2_tentacle_told(b, PE_RE2_ARMS_CUT, 3), STEPS(b), assert(b->apart == PE_RE2_TENTACLE_FLIES && b->rgb[1] == 0x40);
    STEPS(b), assert(!b->apart);
    /* a fire: a step darker each frame, and it doesn't lash after */
    assert(pe_re2_tentacles_grow(t, 0, rnd, NULL) == 4);
    pe_re2_tentacle_told(a, PE_RE2_ARMS_DARKEN, 3), v.fades = 1;
    for (int i = 0; i < 11; i++) STEPS(a);
    assert(a->dark && a->rgb[0] == 0x80 - 10 && a->does == PE_RE2_ARMS_IDLE);
    pe_re2_tentacle_told(a, PE_RE2_ARMS_DROOP, 3), assert(!pe_re2_tentacle_threatens(a));
    for (int i = 0; i < 999; i++) STEPS(a);
    assert(a->does == PE_RE2_ARMS_DROOP && a->step == 5 && !a->rgb[0]);
#undef STEPS
}

/* In its hole: it lashes at who is near, rests, and burns away when lit */
static void holes(void) {
    PeRe2Hole h = {0}, hangs = {0};
    PeRe2HoleView v = {.type = 0x2020, .dist = 2000, .frames = arm_frames};
    s_rnd = 0;
    for (int i = 0; i < 200; i++) {
        const PeRe2HoleStep d = pe_re2_hole_step(&h, &v, rnd, NULL);
        assert(!d.lands && !d.burns && h.dir == 0x800 && (h.move == 1 || h.move == 2));
    }
    v.dist = 1999;
    int lashes = 0, lands = 0, rests = 0;
    for (int i = 0; i < 400; i++) {
        const int was = h.lashes;
        const PeRe2HoleStep d = pe_re2_hole_step(&h, &v, rnd, NULL);
        lashes += !was && h.lashes, lands += d.lands;
        if (h.lashes) assert(h.move == 4 && h.dir == 0x400);
        if (was && !h.lashes) assert(h.rest >= 30 && h.rest <= 45 && h.dir == 0x800), rests++;
        const PeRe2HoleView hung = {.type = 0x2021, .dist = 10, .frames = arm_frames};
        assert(!pe_re2_hole_step(&hangs, &hung, rnd, NULL).lands && !hangs.lashes);
    }
    assert(lashes > 3 && rests >= lashes - 1 && lands >= 12 * rests);
    v.lit = 1;
    assert(pe_re2_hole_step(&h, &v, rnd, NULL).burns && (h.move == 5 || h.move == 6));
    int frames = 0, big = 0, small = 0;
    for (PeRe2HoleStep d = {0}; !d.over; frames++) assert(frames < 200), d = pe_re2_hole_step(&h, &v, rnd, NULL), big += d.smokes == 1, small += d.smokes == 2;
    assert(frames == 129 && big == 6 && small == 5 && !h.rgb && !h.size);
    assert(!pe_re2_hole_step(&h, &v, rnd, NULL).over);
}

/* Fire, acid and sparks on it, by the weapon */
static void scorches(void) {
    PeRe2IvyScorch k = {0};
    s_rnd = 0;
    PeRe2IvyMarks m = pe_re2_ivy_marked(&k, 10, 0, rnd, NULL);
    assert(m.n == 7 && !m.mark[0].part && m.mark[2].part == 9 && m.mark[5].effect == 0x5041000 && m.mark[5].follows);
    assert(m.mark[6].effect == 0x111000 && m.mark[6].part == 3 && !m.mark[6].follows);
    /* the Flamethrower's hits come faster than it lights again */
    int lit = 0;
    for (int i = 0; i < 121; i++) lit += pe_re2_ivy_marked(&k, 16, 0, rnd, NULL).n == 7, pe_re2_ivy_scorches(&k, rnd, NULL);
    assert(lit == 3);
    s_rnd = 0xFF;
    assert(pe_re2_ivy_marked(&k, 11, 0, rnd, NULL).mark[1].part == 17 && pe_re2_ivy_marked(&k, 11, 1, rnd, NULL).n == 4);
    assert(!pe_re2_ivy_marked(&k, 1, 0, rnd, NULL).n && !pe_re2_ivy_marked(&k, 1, 1, rnd, NULL).n);
    assert(pe_re2_ivy_marked(&k, 10, 1, rnd, NULL).n == 12 && pe_re2_ivy_marked(&k, 9, 1, rnd, NULL).mark[1].effect == 0x5011000);
    assert(pe_re2_ivy_marked(&k, 17, 0, rnd, NULL).mark[0].effect == 0x111800 && pe_re2_ivy_marked(&k, 2, 0, rnd, NULL).mark[0].part == 7);
    assert(pe_re2_ivy_marked(&k, 14, 0, rnd, NULL).n == 3);
    int sparks = 0;
    for (int i = 0; i < 99; i++) sparks += pe_re2_ivy_scorches(&k, rnd, NULL).n;
    assert(sparks == 15);
    pe_re2_ivy_marked(&k, 14, 1, rnd, NULL), sparks = 0;
    for (int i = 0; i < 99; i++) sparks += pe_re2_ivy_scorches(&k, rnd, NULL).n;
    assert(sparks == 45);
}

int main(void) {
    for (int i = 0; i < LONG; i++) s_speed[3 * i] = (int16_t)(10 * i);
    walks(), reverses(), strikes(), spits(), catches(), reels(), lashes(), tentacles(), last_lashes(), holes(), scorches();
    puts("ok: the plant walks, turns itself about, strikes, spits, catches and reels, and its tentacles lash, as RE2's");
    return 0;
}
