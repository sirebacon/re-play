/* RE2's Alligator's bite, and its G in its second and third forms (enemy/pe_enemy_alligator_re2.c,
 * pe_enemy_g2_re2.c, pe_enemy_g3_re2.c): what each does by where the
 * player is, its pauses, the frames its blows are open and what they take, and the third form's jump. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "pe_enemy_alligator_re2.h"
#include "pe_enemy_blows_re2.h"
#include "pe_enemy_g2_re2.h"
#include "pe_enemy_g3_re2.h"
#include "pe_re_battle_rules.h"
#include "re_host.h"

const ReHost *re_host(void) { return NULL; }   /* the session the battle rules bring in */

static int s_fail;
#define CHECK(c)                                                                                                       \
    do {                                                                                                               \
        if (!(c)) fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c), s_fail++;                                    \
    } while (0)

static double low(void) { return 0; }
static double high(void) { return 0.999; }

static PeG2Sees g2_at(int dist, int bearing) { return (PeG2Sees){dist, bearing, 200, 0, 0}; }

static void test_g2_first(void) {
    PeG2 g;
    pe_g2_begin(&g);
    PeG2Sees s = g2_at(3000, 0);
    CHECK(pe_g2_choose(&g, &s, 1, high) == PE_G2_SWING);
    CHECK(pe_g2_choose(&g, &s, 0, high) == PE_G2_WALKS);
    s = g2_at(2000, 0);
    CHECK(pe_g2_choose(&g, &s, 1, high) == PE_G2_GRAB);
    s = g2_at(1000, 0);
    CHECK(pe_g2_choose(&g, &s, 0, high) == PE_G2_BACKS);
    s = g2_at(3000, 0x600);
    CHECK(pe_g2_choose(&g, &s, 1, high) == PE_G2_WALKS);
    s = g2_at(4000, 0);
    CHECK(pe_g2_choose(&g, &s, 1, high) == PE_G2_WALKS);
    /* it lunges only while it waits, at a run it hears */
    s = g2_at(3000, 0), s.runs = 1;
    CHECK(pe_g2_choose(&g, &s, 1, low) == PE_G2_SWING);
    g.pause = 20;
    CHECK(pe_g2_choose(&g, &s, 1, low) == PE_G2_REARS && g.pause == 19);
    CHECK(pe_g2_choose(&g, &s, 1, high) == PE_G2_WALKS && g.pause == 18);
    CHECK(pe_g2_choose(&g, &s, 0, low) == PE_G2_WALKS && g.pause == 18);   /* the pause waits for its turn too */
    /* a weak player it threatens twice, then attacks */
    g.pause = 0, s = g2_at(3000, 0), s.life = 40;
    CHECK(pe_g2_choose(&g, &s, 1, high) == PE_G2_THREAT && pe_g2_choose(&g, &s, 1, high) == PE_G2_THREAT);
    CHECK(pe_g2_choose(&g, &s, 1, high) == PE_G2_SWING && !g.threats);
    s.reeling = 1;
    CHECK(pe_g2_choose(&g, &s, 1, high) == PE_G2_WALKS);
    CHECK(pe_g2_turn(&g, 0) == 0x20 && pe_g2_turn(&g, 0x400) == 0x50);
}

static void test_g2_threat(void) {
    PeG2 g;
    int feint;
    pe_g2_begin(&g);
    PeG2Sees s = g2_at(1200, 0);
    CHECK(pe_g2_threat(&g, &s, 11, 0, 1, &feint, high) == PE_G2_GRAB);
    CHECK(pe_g2_threat(&g, &s, 10, 0, 1, &feint, high) == PE_G2_THREAT);
    s.dist = 3000;
    CHECK(pe_g2_threat(&g, &s, 30, 1, 0, &feint, low) == PE_G2_SWING && feint);
    CHECK(pe_g2_threat(&g, &s, 30, 1, 0, &feint, high) == PE_G2_SWING && !feint);
    s.dist = 5001;
    CHECK(pe_g2_threat(&g, &s, 25, 0, 0, &feint, high) == PE_G2_THREAT);
    CHECK(pe_g2_threat(&g, &s, 26, 0, 0, &feint, high) == PE_G2_WALKS && g.pause == 10);
}

static void test_g2_roar(void) {
    PeG2 g;
    pe_g2_begin(&g);
    CHECK(!pe_g2_roars(&g, 100) && pe_g2_roars(&g, 99));
    /* it mends under 500, but its time runs then, and it roars when that is out */
    int life = 400, frames = 0;
    while (!pe_g2_roars(&g, life) && frames < 5000) life += pe_g2_mends(&g, life, 0), frames++;
    CHECK(frames == 2000 && life == 500);
    CHECK(pe_g2_roared(&g, life) == 100 && g.stage == PE_G2_LAST);
    CHECK(!pe_g2_roars(&g, 50) && !pe_g2_mends(&g, 50, 0));
    pe_g2_begin(&g);
    for (int i = 0; i < 100; i++) CHECK(!pe_g2_mends(&g, 400, 1));   /* never on easy */
    CHECK(pe_g2_roared(&g, 60) == 60);
    /* from then on only its claws, a slower turn */
    g.pause = 0;
    PeG2Sees s = g2_at(2900, 0);
    CHECK(pe_g2_choose(&g, &s, 1, low) == PE_G2_CLAWS && pe_g2_choose(&g, &s, 1, high) == PE_G2_CLAWS_ALT);
    s = g2_at(3000, 0);
    CHECK(pe_g2_choose(&g, &s, 1, low) == PE_G2_WALKS);
    CHECK(pe_g2_turn(&g, 0) == 8 && pe_g2_turn(&g, -0x400) == 0x18);
}

/* EM31.C Em31_die00: it can't die until the roar has shown its core; then move 10 with its blood and cry (PLAN 37) */
static void test_g2_death(void) {
    PeG2 g;
    pe_g2_begin(&g);
    CHECK(pe_g2_keeps(&g) == PE_G2_KEEPS);
    CHECK(pe_g2_roars(&g, PE_G2_KEEPS));              /* left with 10, it roars next */
    g.stage = PE_G2_ROARS;
    CHECK(pe_g2_keeps(&g) == PE_G2_KEEPS);             /* not yet as it roars */
    pe_g2_roared(&g, PE_G2_KEEPS);
    CHECK(pe_g2_keeps(&g) == 0);
    int cries = 0, core = 0, gush = 0;
    for (int frame = 0; frame < 150; frame++) {
        const unsigned n = pe_g2_death_frame(frame);
        cries += !!(n & PE_G2_DEATH_CRIES), core += !!(n & PE_G2_DEATH_CORE_BLEEDS), gush += !!(n & PE_G2_DEATH_GUSHES);
        if (n & PE_G2_DEATH_CRIES) CHECK(frame == 81);
    }
    CHECK(cries == 1 && core == 15 && gush == 28);
}

static void test_g2_claws(void) {
    static const struct { int move, damage, from, to; } k[] = {
        {PE_G2_SWING, 20, 27, 34}, {PE_G2_SWING_AGAIN, 20, 11, 21}, {PE_G2_LUNGE, 30, 0, 13},
        {PE_G2_CLAWS, 10, 27, 34}, {PE_G2_CLAWS_ALT, 10, 26, 43},
        {PE_G2_CEIL_STAB, 10, 8, 20}, {PE_G2_CEIL_SWEEP, 7, 21, 33}};
    for (size_t i = 0; i < sizeof k / sizeof *k; i++) {
        const PeG2Claw *c = pe_g2_claw(k[i].move);
        CHECK(c && c->damage == k[i].damage);
        if (!c) continue;
        CHECK(pe_g2_claw_open(c, k[i].from) && pe_g2_claw_open(c, k[i].to));
        CHECK(!pe_g2_claw_open(c, k[i].from - 1) && !pe_g2_claw_open(c, k[i].to + 1));
    }
    const PeG2Claw *rears = pe_g2_claw(PE_G2_REARS);
    for (int n = 0; rears && n < 60; n++) CHECK(!pe_g2_claw_open(rears, n));
    CHECK(!pe_g2_claw(PE_G2_ROAR) && !pe_g2_claw(PE_G2_GRAB));
    PeG2 g;
    pe_g2_begin(&g);
    pe_g2_attacked(&g, PE_G2_SWING, 0); CHECK(g.pause == 20);
    pe_g2_attacked(&g, PE_G2_SWING, 1); CHECK(g.pause == 10);
    pe_g2_attacked(&g, PE_G2_CLAWS, 0); CHECK(g.pause == 20);
    pe_g2_attacked(&g, PE_G2_LUNGE, 0); CHECK(g.pause == 10);
}

static void test_g3_attacks(void) {
    PeG3 g;
    pe_g3_begin(&g);
    PeG3Sees s = {3500, 10, 200, 0};
    CHECK(pe_g3_choose(&g, &s, high) == PE_G3_ARM);
    s.bearing = -10;
    CHECK(pe_g3_choose(&g, &s, high) == PE_G3_WALKS);           /* its left arm reaches less far */
    s.dist = 2900;
    CHECK(pe_g3_choose(&g, &s, high) == PE_G3_ARM_LEFT);
    g.roused = 1;
    CHECK(pe_g3_choose(&g, &s, high) == PE_G3_COMBO);
    /* a player under 20 who faces it, it finishes; from behind it can't */
    s.life = 19;
    CHECK(pe_g3_kills(&s) && pe_g3_choose(&g, &s, high) == PE_G3_AIMS);
    s.same_way = 1;
    CHECK(!pe_g3_kills(&s) && pe_g3_choose(&g, &s, high) == PE_G3_COMBO);
    s.same_way = 0, s.life = 20;
    CHECK(!pe_g3_kills(&s));
    /* both arms waiting: it thinks better of one of the waits */
    pe_g3_begin(&g);
    g.pause[0] = g.pause[1] = 20;
    CHECK(pe_g3_choose(&g, &s, high) == PE_G3_WALKS && !g.pause[0] != !g.pause[1]);
    /* one strike, then the other arm's */
    pe_g3_begin(&g);
    pe_g3_arm_begins(&g, low);
    CHECK(g.both && !pe_g3_arm_next(&g, PE_G3_ARM, 30, &s, low));
    CHECK(pe_g3_arm_next(&g, PE_G3_ARM, 31, &s, low) == PE_G3_ARM_LEFT);
    CHECK(!pe_g3_arm_next(&g, PE_G3_ARM_LEFT, 18, &s, low));
    pe_g3_arm_ends(&g, PE_G3_ARM_LEFT, low);
    CHECK(g.pause[1] == 10 && !g.pause[0] && g.no_jump == 60);
    g.hit = 1;
    pe_g3_arm_ends(&g, PE_G3_ARM, low);
    CHECK(g.pause[0] == 25 && g.no_jump == 120);
}

static void test_g3_combo(void) {
    PeG3 g;
    pe_g3_begin(&g);
    /* its blows in turn, 10, 10, 20 and 20 */
    int seen = 0, total = 0;
    for (int n = 0; n < 60; n++) {
        const int blow = pe_g3_combo_open(&g, n);
        if (!blow) continue;
        if (n < PE_G3_COMBO_MISS) CHECK(blow == 4);
        CHECK(blow == 4 - seen);
        g.hit = blow, seen++, total += pe_g3_combo_damage(blow);
    }
    CHECK(seen == 4 && total == 60);
    CHECK(pe_g3_combo_damage(4) == 10 && pe_g3_combo_damage(3) == 10 && pe_g3_combo_damage(2) == 20 && pe_g3_combo_damage(1) == 20);
    CHECK(pe_g3_combo_carries(14) == 9 && pe_g3_combo_carries(28) == 6 && pe_g3_combo_carries(40) == -1);
}

/* Arm_spark_ck, Ck_schit: the marked frames, the part, and where */
static void test_g3_scrapes(void) {
    PeG3 g = {0};
    CHECK(pe_g3_scrapes(&g, PE_G3_ARM, 21) == -1 && pe_g3_scrapes(&g, PE_G3_ARM, 22) == 14 && pe_g3_scrapes(&g, PE_G3_ARM, 32) == 14 &&
          pe_g3_scrapes(&g, PE_G3_ARM, 33) == -1);
    CHECK(pe_g3_scrapes(&g, PE_G3_ARM_LEFT, 10) == -1 && pe_g3_scrapes(&g, PE_G3_ARM_LEFT, 11) == 20 && pe_g3_scrapes(&g, PE_G3_ARM_LEFT, 20) == -1);
    static const int part[] = {7, 20, 7, 10, 7};
    for (g.hit = 0; g.hit < 5; g.hit++)
        CHECK(pe_g3_scrapes(&g, PE_G3_COMBO, 33) == part[g.hit] && pe_g3_scrapes(&g, PE_G3_COMBO, 46) == part[g.hit] &&
              pe_g3_scrapes(&g, PE_G3_COMBO, 45) == -1);
    g.hit = 0;
    CHECK(pe_g3_scrapes(&g, PE_G3_CATCH, 22) == -1 && pe_g3_scrape_arm(PE_G3_ARM) == 14 && pe_g3_scrape_arm(PE_G3_ARM_LEFT) == 20);
    CHECK(pe_g3_scrapes_at(-3699, -11001) && !pe_g3_scrapes_at(-3700, -11001) && !pe_g3_scrapes_at(15400, -12000) &&
          !pe_g3_scrapes_at(0, -11000) && !pe_g3_scrapes_at(0, -22000) && pe_g3_scrapes_at(15399, -21999));
}

static void test_g3_turns(void) {
    PeG3 g;
    pe_g3_begin(&g);
    PeG3Sees s = {3000, 0x600, 200, 0};
    CHECK(pe_g3_turns(&g, &s, low) && !pe_g3_turns(&g, &s, high));
    s.dist = 4500;
    CHECK(!pe_g3_turns(&g, &s, low));
    s.dist = 3000;
    /* the third the same way running goes the other way round */
    CHECK(pe_g3_turn_begins(&g, &s) == 0x40 && pe_g3_turn_begins(&g, &s) == 0x40);
    int back = 0;
    for (int i = 0; i < 4 && !back; i++) back = pe_g3_turn_begins(&g, &s) == -0x40;
    CHECK(back);
    s.bearing = 0;
    CHECK(pe_g3_turn_begins(&g, &s) == 0);
}

static void test_g3_jump(void) {
    PeG3 g;
    pe_g3_begin(&g);
    CHECK(!pe_g3_out_of_reach(0, 0, 0) && pe_g3_out_of_reach(0, 5, 0));
    CHECK(!pe_g3_out_of_reach(2, 3, 0) && pe_g3_out_of_reach(2, 3, 1));   /* readier to when it is low */
    CHECK(!pe_g3_out_of_reach(-1, 5, 0) && !pe_g3_out_of_reach(0, 11, 0));
    CHECK(pe_g3_jumps(&g, 0, 5, 0, low) && !pe_g3_jumps(&g, 0, 5, 0, high));
    g.no_jump = 1;
    CHECK(!pe_g3_jumps(&g, 0, 5, 0, low));
    CHECK(pe_g3_lands_in(3) == 10 && pe_g3_lands_in(-1) == -1 && pe_g3_lands_in(11) == -1);

    PeG3Jump j;
    pe_g3_jump_begins(&j, 9000, -10000);
    int phases = 0, count = 0, turned = 0, frames = 0, last = j.phase;
    double top = 0;
    while (j.phase != PE_G3_LANDED && frames < 2000) {
        const int changed = pe_g3_jump_step(&j, count++, 60, 4000, -9000, 3000, -8000);
        CHECK(changed == (j.phase != last));
        if (changed) {
            CHECK(j.phase == last + 1);
            phases++, count = 0;
        }
        if (j.phase == PE_G3_ON_ROOF) CHECK(j.x == PE_G3_ROOF_X && j.y == PE_G3_ROOF_Y && j.z == PE_G3_ROOF_Z);
        CHECK(pe_g3_jump_aloft(&j) == (j.phase != PE_G3_CROUCHES && j.phase != PE_G3_LANDED));
        if (j.y < top) top = j.y;
        turned += j.turns_to_her, last = j.phase, frames++;
    }
    CHECK(phases == 5 && turned == 1 && top < PE_G3_ROOF_Y);
    CHECK(j.x == 3000 && j.y == 0 && j.z == -8000 && frames < 400);
    pe_g3_jump_ends(&g, low);
    CHECK(g.no_jump == 120);
    pe_g3_jump_ends(&g, high);
    CHECK(g.no_jump == 60);
}

/* EM28.C Em28_dm00, Em28_dm01 and Em28_dm02. */
static void test_adult_reactions(void) {
    PeAdultReaction r = {0};
    CHECK(pe_adult_reaction(&r, 2, 0) == 6 && r.arm == 5);
    CHECK(pe_adult_recover(&r, 0) == 6 && pe_adult_recover(&r, 1) == 0);
    CHECK(pe_adult_reaction(&r, 11, 0) == 6 && r.arm == 5);
    CHECK(pe_adult_recover(&r, 1) == 10 && pe_adult_recover(&r, 1) == 0);
    CHECK(pe_adult_reaction(&r, 5, 0x23E) == 6 && r.arm == 2);
    CHECK(pe_adult_recover(&r, 1) == 0);
    CHECK(pe_adult_reaction(&r, 2, 0x23E) == 2);
    CHECK(pe_adult_recover(&r, 1) == 9 && r.wait == 180);
    for (int i = 0; i < 179; ++i) CHECK(pe_adult_recover(&r, 1) == 9);
    CHECK(pe_adult_recover(&r, 1) == 11);
    CHECK(pe_adult_recover(&r, 1) == 3 && pe_adult_recover(&r, 1) == 0);
    CHECK(pe_adult_reaction(&r, 1, 0) == 6 && r.arm == 3);
}

/* EM30.C Em30_die00: both starting directions lead into the same turn and swipe. */
static void test_g1_death(void) {
    for (int same = 0; same <= 1; ++same) {
        PeG1Death d;
        pe_g1_death_begin(&d, same);
        CHECK(d.move == (same ? 9 : 10));
        for (int i = 0; i < 25; ++i) CHECK(!pe_g1_death_step(&d));
        CHECK(d.move == 17 && !d.frame);
        for (int i = 0; i < 40; ++i) CHECK(!pe_g1_death_step(&d));
        CHECK(d.move == 4 && d.frame == 33);
        for (int i = 0; i < 13; ++i) CHECK(!pe_g1_death_step(&d));
        CHECK(d.move == 8 && !d.frame);
        for (int i = 0; i < 40; ++i) CHECK(pe_g1_death_step(&d) == (i == 39));
    }
}

/* EM33.C Em33_Die, Die_move_rot. The marks, not the ends of the clips, start the climb and jump. */
static void test_g3_death(void) {
    const int moves[] = {4, 2, 17, 18, 19, 15, 20};
    const int lengths[] = {40, 82, 54, 30, 18, 6, 20};
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    unsigned count = 0;
    const PeReBattleClip *clips = rules->battle_clips(0x33, -1, &count);
    for (int i = 0; i < 7; ++i) {
        int found = 0;
        for (unsigned j = 0; j < count; ++j)
            if (clips[j].move == (unsigned)moves[i] && !strncmp(clips[j].name, "death_", 6)) found++;
        CHECK(found == 1);
    }
    for (int diagonal = 0; diagonal < 2; ++diagonal) {
        PeG3Death d;
        pe_g3_death_begin(&d, diagonal ? 1 : 0, 0);
        CHECK(d.direction == (diagonal ? 2560 : 2048));
        int facing = (d.direction + 256) & 0xFFF, phase = 0, done = 0, ticks = 0, peak = 0;
        int sounds[16] = {0};
        while (!done && ticks++ < 500) {
            CHECK(d.move == moves[phase] && d.frame >= 0 && d.frame < lengths[phase]);
            const int frame = d.frame;
            const PeG3DeathFrame out = pe_g3_death_step(&d, facing, phase == 1 && frame >= 40);
            facing = (facing + out.turn) & 0xFFF;
            if (out.sound >= 0) sounds[out.sound]++;
            if (d.lift > peak) peak = d.lift;
            if (out.restart) {
                CHECK(phase < 6 && d.move == moves[phase + 1] && !d.frame);
                if (phase == 0) CHECK(frame == 39);
                if (phase == 1) CHECK(frame == 40 && out.sound == 12);
                if (phase == 2) CHECK(frame == 30);
                if (phase == 3) CHECK(frame == 20 && d.passes == 2);
                if (phase == 4) CHECK(d.lift == (diagonal ? 1500 : 1600) && out.sound == (diagonal ? 9 : 8));
                if (phase == 5) CHECK(frame == 5 && out.sound == 6);
                ++phase;
            }
            if (d.move == 19 && d.airborne && !d.lift) CHECK(d.frame == 12);
            done = out.finished;
        }
        CHECK(done && phase == 6 && d.lift > 13000 && peak > 13000);
        CHECK(sounds[8] == (diagonal ? 2 : 3) && sounds[9] == diagonal);
        CHECK(sounds[12] == 1 && sounds[6] == 1 && sounds[14] == 1);
    }
    /* A battle without the room collision map still finishes after two runs. */
    PeG3Death d;
    pe_g3_death_begin(&d, -1, 4090);
    int facing = 10, done = 0;
    for (int n = 0; !done && n < 500; ++n) {
        const PeG3DeathFrame out = pe_g3_death_step(&d, facing, 0);
        facing = (facing + out.turn) & 0xFFF;
        done = out.finished;
    }
    CHECK(done && d.runs == 2);
}

/* The battle's list names the moves the rules start, and adds a clip for each one a pack may lack */
static void test_blows(void) {
    /* Em31_hand_left: the grab is the left hand's (its part 11), within 800 */
    for (const PeBlow *b = pe_re2_g2_blows; b->move >= 0; b++) if (b->move == PE_G2_GRAB) CHECK(b->part == 11 && b->near == 800);
    static const int g2[] = {PE_G2_GRAB, PE_G2_SWING, PE_G2_SWING_AGAIN, PE_G2_REARS, PE_G2_LUNGE, PE_G2_CLAWS,
                             PE_G2_CLAWS_ALT, PE_G2_ROAR, PE_G2_THREAT};
    static const int g3[] = {PE_G3_ARM, PE_G3_ARM_LEFT, PE_G3_COMBO, PE_G3_AIMS, PE_G3_CATCH, PE_G3_MISSED,
                             PE_G3_GLOATS, PE_G3_RESTS};
    static const char *const in_pack[] = {"grab", "hurt_alt", "idle"};
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    for (int form = 0; form < 2; form++) {
        const PeBlow *blows = form ? pe_re2_g3_blows : pe_re2_g2_blows;
        const int *move = form ? g3 : g2;
        const int moves = form ? (int)(sizeof g3 / sizeof *g3) : (int)(sizeof g2 / sizeof *g2);
        unsigned clips = 0;
        const PeReBattleClip *clip = rules->battle_clips(form ? 0x33 : 0x31, -1, &clips);
        CHECK(clip && clips);
        for (int i = 0; i < moves; i++) {
            const PeBlow *b = blows;
            while (b->move >= 0 && b->move != move[i]) b++;
            CHECK(b->move == move[i]);
            int found = !b->clip;
            for (int k = 0; b->clip && k < 3; k++) found |= !strcmp(b->clip, in_pack[k]);
            for (unsigned k = 0; b->clip && k < clips; k++)
                if (!strcmp(b->clip, clip[k].name)) {
                    found = 1;
                    CHECK((int)clip[k].move == (move[i] & 0xFF));
                }
            CHECK(found);
        }
    }
}

/* The Alligator's jaws: open by frame 7 (200 of 4096), shut again by the bite's end */
static void test_alligator(void) {
    int neck, jaw, was = 0;
    for (int n = 0; n < PE_ALLIGATOR_BITE_ENDS; n++) {
        pe_alligator_jaws(n, &neck, &jaw);
        CHECK(n < PE_ALLIGATOR_SHUTS ? jaw < was : jaw > was);
        was = jaw;
        if (n == 0) CHECK(neck == 1 && jaw == -6);
        if (n == 3) CHECK(neck == 20 && jaw == -100);
        if (n == 4) CHECK(neck == 29 && jaw == -144);
        if (n == 7) CHECK(neck == 40 && jaw == -200);
    }
    CHECK(!neck && !jaw);
    pe_alligator_jaws(40, &neck, &jaw);
    CHECK(!neck && !jaw);
}

int main(void) {
    test_alligator();
    test_g2_first();
    test_g2_threat();
    test_g2_roar();
    test_g2_death();
    test_g2_claws();
    test_g3_attacks();
    test_g3_combo();
    test_g3_turns();
    test_g3_scrapes();
    test_g3_jump();
    test_adult_reactions();
    test_g1_death();
    test_g3_death();
    test_blows();
    if (s_fail) fprintf(stderr, "%d failed\n", s_fail);
    return s_fail != 0;
}
