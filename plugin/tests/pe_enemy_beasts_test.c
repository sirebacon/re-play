/* RE2's dog (EM20.C) and moth larvae (EM3B.C), frame by frame, against the numbers in RE2's own routines. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "pe_enemy_dog_re2.h"
#include "pe_enemy_larva_re2.h"

static int s_byte;                              /* what the game's random byte is */
static int rnd(void) { return s_byte; }
static unsigned s_seed = 1;
static int any(void) { return (int)((s_seed = s_seed * 1103515245u + 12345u) >> 16 & 0xFF); }

/* ---- larvae ---- */

static void test_larva_circles(void) {
    PeRe2Larva l;
    pe_re2_larva_begin(&l, 0x2008);
    const PeRe2LarvaView v = {300, 0, 1};       /* she stands right before it */
    int turned = 0, most = 0;
    for (int i = 0; i < 9000; i++) {
        const PeRe2LarvaStep s = pe_re2_larva_step(&l, &v, any);
        assert(!s.spits && s.ahead == 2 && abs(s.turn) == 2 && !pe_re2_larva_has_turn(&l));
        turned += s.turn;
        if (abs(turned) > most) most = abs(turned);
    }
    assert(most >= 0x1000 && most < 0x1008);    /* once round, then back the other way */
}

static void test_larva_spits(void) {
    PeRe2Larva l;
    PeRe2LarvaView v = {1700, 0, 1};
    s_byte = 2;                                 /* 0x27E4 has bit 2 */
    pe_re2_larva_begin(&l, 0x6001);
    PeRe2LarvaStep s = pe_re2_larva_step(&l, &v, rnd);
    assert(s.clip == PE_RE2_LARVA_REARS && !s.spits && pe_re2_larva_has_turn(&l));
    int spat = 0, again = 0;
    for (int i = 1; i < 400 && !again; i++) {
        s = pe_re2_larva_step(&l, &v, rnd);
        if (s.spits) assert(!spat && i == 31 && s.clip == PE_RE2_LARVA_CRAWLS), spat = i;
        if (s.clip == PE_RE2_LARVA_REARS) again = i;
    }
    assert(spat && again >= 90);                /* it rests 90 frames */
    /* out of its reach, off its facing, or while another is at it: never */
    static const PeRe2LarvaView no[] = {{1800, 0, 1}, {500, 0x180, 1}, {500, -0x180, 1}, {500, 0, 0}};
    for (int k = 0; k < 4; k++) {
        pe_re2_larva_begin(&l, 0x6001);
        for (int i = 0; i < 300; i++) assert(!pe_re2_larva_step(&l, &no[k], rnd).clip);
    }
    s_byte = 0;                                 /* ... nor when the draw says no */
    pe_re2_larva_begin(&l, 0x6001);
    for (int i = 0; i < 300; i++) assert(!pe_re2_larva_step(&l, &v, rnd).clip);
}

/* ---- the dog ---- */

static const PeRe2DogView k_far = {.dist = 6000, .head_dist = 6000, .life = 200, .her_facing = 0x800, .can_bite = 1};

static PeRe2Dog running(void) {
    PeRe2Dog d;
    s_byte = 0;
    pe_re2_dog_begin(&d, 2, rnd);
    assert(d.does == PE_RE2_DOG_RUNS);
    PeRe2DogView v = k_far;
    for (int i = 0; i < 8; i++) pe_re2_dog_step(&d, &v, rnd);
    assert(d.spd == 240);
    return d;
}

static void test_dog_runs(void) {
    PeRe2Dog d = running();
    PeRe2DogView v = k_far;
    v.bearing = v.way_bearing = 0x400;
    PeRe2DogStep s = pe_re2_dog_step(&d, &v, rnd);
    assert(s.turn == 0x60 && s.ahead == 240 && s.clip == PE_RE2_DOG_RUN_TO && s.loop);
    v.bearing = v.way_bearing = -0x400;
    s = pe_re2_dog_step(&d, &v, rnd);
    assert(s.turn == -0x60 && s.clip == PE_RE2_DOG_RUN_FRO);
    v.bearing = 0, v.way_bearing = 0x300;       /* she is ahead but behind furniture: it goes round */
    s = pe_re2_dog_step(&d, &v, rnd);
    assert(s.turn == 0x60 && d.does == PE_RE2_DOG_RUNS);
    /* passing her by, it wheels: slower, then faster, until it faces her or has gone half round */
    v.dist = 2000, v.bearing = v.way_bearing = 0x700;
    int wheeled = 0, least = 240, turned = 0;
    for (int i = 0; i < 200 && !(wheeled && d.does == PE_RE2_DOG_RUNS); i++) {
        s = pe_re2_dog_step(&d, &v, rnd);
        if (d.does == PE_RE2_DOG_WHEELS) wheeled = 1, turned += s.turn;
        if (d.spd < least) least = d.spd;
    }
    assert(wheeled && turned >= 0x700 && least < 240);
}

/* It leaps: 8 frames gathering, 7 rising. Returns the frame it bit on, or 0; checks how it comes down. */
static int leaps(PeRe2Dog *d, PeRe2DogView v, int head, int *bites) {
    v.dist = 2500, v.bearing = v.way_bearing = 0;
    PeRe2DogStep s = pe_re2_dog_step(d, &v, rnd);
    assert(d->does == PE_RE2_DOG_LEAPS && !s.leaps);
    int bit = 0, up = 0;
    *bites = 0;
    v.head_dist = head;
    for (int i = 1; i < 200; i++) {
        s = pe_re2_dog_step(d, &v, rnd);
        assert((i == 1) == s.leaps);
        if (i == 1) assert(s.clip == PE_RE2_DOG_LEAP);
        if (i < 8) assert(!s.bites && !d->rise && s.ahead == 65);
        if (i == 8) assert(s.sound == 3);
        if (i == 9 && !s.bites) assert(d->rise == 280 && s.ahead == 280);
        if (s.bites) { assert(!bit && i >= 9 && i <= 15); bit = i, *bites = s.bites; }
        if (*bites == 2) return bit;
        if (d->rise > up) up = d->rise;
        v.count = s.clip >= 0 ? 0 : v.count + 1;
        if (s.sound == 10) { assert(!d->rise); break; }
    }
    if (!bit) assert(up == 280 + 240 + 200 + 160 + 120 + 80 + 40);
    assert(!d->airborne);
    v.clip_done = 1;
    pe_re2_dog_step(d, &v, rnd);
    assert(d->does == PE_RE2_DOG_RUNS);
    return bit;
}

static void test_dog_leaps(void) {
    int bites;
    PeRe2Dog d = running();
    assert(!leaps(&d, k_far, 1000, &bites) && !d.straight);           /* its mouth didn't come near enough */
    d = running();
    assert(leaps(&d, k_far, 999, &bites) == 9 && bites == 1 && d.straight == 7);
    /* the last of her life: from the front it brings her down, from behind she just falls */
    PeRe2DogView v = k_far;
    v.life = 20;
    d = running();
    assert(leaps(&d, v, 699, &bites) == 9 && bites == 2 && !d.spd);
    d = running();
    assert(!leaps(&d, v, 700, &bites));                               /* it must come nearer then */
    v.her_facing = 0, d = running(), d.stress = 700;                                                    /* too worked up to leave her */
    assert(leaps(&d, v, 699, &bites) == 9 && bites == 1);
    /* one that can't bite now goes round her instead */
    v = k_far, v.dist = 2500, v.can_bite = 0, d = running();
    pe_re2_dog_step(&d, &v, rnd);
    assert(d.does == PE_RE2_DOG_WHEELS);
    /* one waiting for its turn runs off a while, none the more worked up; prowling, it snarls and barks */
    v.waits = 1, d = running();
    const int stress = d.stress;
    pe_re2_dog_step(&d, &v, rnd), pe_re2_dog_step(&d, &v, rnd);
    assert(d.does == PE_RE2_DOG_FLEES && d.stress == stress);
    pe_re2_dog_begin(&d, 0, rnd);
    assert(pe_re2_dog_step(&d, &v, rnd).clip == PE_RE2_DOG_WALK && d.does == PE_RE2_DOG_THREATENS);
    /* her back to it and nearly done: it leaves her a while */
    v = k_far, v.dist = 2500, v.life = 20, v.her_facing = 0, d = running();
    pe_re2_dog_step(&d, &v, rnd);
    assert(d.does == PE_RE2_DOG_FLEES && pe_re2_dog_step(&d, &v, rnd).flees);
    for (int i = 1; i < 40; i++) assert(d.does == PE_RE2_DOG_FLEES), pe_re2_dog_step(&d, &v, rnd);
    assert(d.does == PE_RE2_DOG_RUNS && d.stress >= 300);
}

static void test_dog_hurt(void) {
    for (int side = 0; side < 2; side++) {
        PeRe2Dog d = running();
        PeRe2DogView v = k_far;
        v.hit = 1, v.bearing = v.way_bearing = side ? 0x700 : 0;
        PeRe2DogStep s = pe_re2_dog_step(&d, &v, rnd);
        assert(d.does == PE_RE2_DOG_IS_HURT && s.clip == PE_RE2_DOG_HURT && s.sound == 1);
        v.hit = 0;
        int slid = 0;
        for (int i = 0; i < 24; i++) slid += pe_re2_dog_step(&d, &v, rnd).ahead;
        assert(slid == 3000 && !d.spd);                               /* 240, 230 ... 10 */
        v.clip_done = 1;
        assert(pe_re2_dog_step(&d, &v, rnd).clip == PE_RE2_DOG_LIES);
        v.kept_down = 1, assert(pe_re2_dog_step(&d, &v, rnd).clip != PE_RE2_DOG_UP), v.kept_down = 0;   /* knocked out: it lies there */
        assert(pe_re2_dog_step(&d, &v, rnd).clip == PE_RE2_DOG_UP);
        pe_re2_dog_step(&d, &v, rnd);
        assert(d.does == (side ? PE_RE2_DOG_BACKS_OFF : PE_RE2_DOG_THREATENS));
        s = pe_re2_dog_step(&d, &v, rnd);
        assert(s.clip == (side ? PE_RE2_DOG_BACK : PE_RE2_DOG_SNARL));
        if (!side) s = pe_re2_dog_step(&d, &v, rnd), assert(s.clip == PE_RE2_DOG_BARK && s.sound == 4);
        v.count = 20;
        pe_re2_dog_step(&d, &v, rnd);
        assert(d.does == PE_RE2_DOG_RUNS);
    }
}

/* Em20_Dmg_combo: shot again before it is up it goes the new shot's way; a bolt doesn't move one that lies there, and the
 * sub machine gun's rounds draw three spurts each */
static void test_dog_combo(void) {
    for (int weapon = 2; weapon <= 18; weapon++) {
        PeRe2Dog d = running();
        PeRe2DogView v = k_far;
        v.hit = 1, v.weapon = weapon;
        assert(!pe_re2_dog_step(&d, &v, rnd).spurts);
        const int first = d.away;
        v.her_facing = 0x100;
        PeRe2DogStep s = pe_re2_dog_step(&d, &v, rnd);
        assert(d.away == first - 0x700 && s.sound == 1 && !s.ahead && s.clip < 0 && s.turn == -0x80);
        assert(s.spurts == (weapon == 15 || weapon == 18 ? 3 : 0));
        v.hit = 0, v.clip_done = 1;
        assert(pe_re2_dog_step(&d, &v, rnd).clip == PE_RE2_DOG_LIES);
        v.hit = 1, v.clip_done = 0;
        s = pe_re2_dog_step(&d, &v, rnd);
        assert(s.clip == PE_RE2_DOG_LIES && s.ahead == (weapon == 12 ? 0 : 40) && s.turn == (weapon == 12 ? 0 : -0x80));
        assert(weapon == 12 || s.along == d.away - s.turn);
        assert(pe_re2_dog_step(&d, &v, rnd).clip < 0);      /* it lies already */
    }
    /* in the air: a step more that frame, near the way it is thrown (Em20_Dmg_combo10) */
    PeRe2Dog d = running();
    PeRe2DogView v = k_far;
    d.airborne = 1, d.rise = 900, v.hit = 1;
    pe_re2_dog_step(&d, &v, rnd);
    const PeRe2DogStep s = pe_re2_dog_step(&d, &v, rnd);
    assert(s.ahead == 120 && s.turn == -0x80 && s.along == d.away - 0x100 + 0x80 && d.rise == 900);
}

static void test_dog_kill(void) {
    PeRe2Dog d = running();
    PeRe2DogStep s;
    d.rise = 1000;
    assert(pe_re2_dog_kill_step(&d, 0, 0, &s) && s.clip == PE_RE2_DOG_KILL);
    for (int i = 1; i < 12; i++) assert(pe_re2_dog_kill_step(&d, i, 0, &s) && d.rise == 1000);
    for (int i = 12; i < 40; i++) assert(pe_re2_dog_kill_step(&d, i, 0, &s));
    assert(!d.rise);
    assert(pe_re2_dog_kill_step(&d, 40, 1, &s) && s.clip == 24);
    assert(pe_re2_dog_kill_step(&d, 41, 1, &s) && s.clip == 25);
    assert(pe_re2_dog_kill_step(&d, 42, 1, &s) && s.clip == 25);
    assert(!pe_re2_dog_kill_step(&d, 43, 1, &s));
}

/* Once she is dead: the others walk to her body by their way and stand facing it, or against another; the killer eats */
static void test_dog_after(void) {
    PeRe2Dog d = running();
    PeRe2DogView v = {.dist = 6000, .bearing = 0x300, .way_bearing = -0x200};
    s_byte = 0x45;
    PeRe2DogStep s = pe_re2_dog_gather_step(&d, &v, 0, rnd);
    assert(s.clip == PE_RE2_DOG_WALK && s.from == 5 && s.loop && s.ahead == 30 && s.turn == -0x10);
    v.dist = 2400;
    assert(pe_re2_dog_gather_step(&d, &v, 0, rnd).clip == -1);           /* near, but it faces away */
    v.bearing = 0x80, v.way_bearing = 0;
    s = pe_re2_dog_gather_step(&d, &v, 0, rnd);
    assert(s.clip == PE_RE2_DOG_STAND && s.loop);
    s = pe_re2_dog_gather_step(&d, &v, 0, rnd);
    assert(s.clip == -1 && !s.ahead && !s.turn);
    d = running();
    v.dist = 6000, s_byte = 0;
    assert(pe_re2_dog_gather_step(&d, &v, 1, rnd).clip == PE_RE2_DOG_STAND);
    s = pe_re2_dog_eat_step(&d, rnd);
    assert(s.clip == PE_RE2_DOG_EAT && s.loop && pe_re2_dog_eat_step(&d, rnd).clip == -1);
}

/* one whose bite landed in the room is thrown back off her as the fight opens (LEAP_RECOILS) */
static void test_dog_bit(void) {
    PeRe2Dog d;
    PeRe2DogView v = {.dist = 900};
    pe_re2_dog_begin(&d, 0, rnd);
    pe_re2_dog_bit(&d, 600, 0x118, 40);
    PeRe2DogStep s = pe_re2_dog_step(&d, &v, rnd);
    assert(s.clip == PE_RE2_DOG_RECOIL && s.ahead == 0x118 >> 2 && s.along + s.turn == 0x800 && !s.bites);
    int n = 0;
    while (d.rise > 0 && n++ < 60) pe_re2_dog_step(&d, &v, rnd);
    assert(n > 3 && n < 60);
}

int main(void) {
    test_dog_bit();
    test_larva_circles();
    test_larva_spits();
    test_dog_runs();
    test_dog_leaps();
    test_dog_hurt();
    test_dog_combo();
    test_dog_kill();
    test_dog_after();
    puts("ok: RE2's dog and larvae");
    return 0;
}
