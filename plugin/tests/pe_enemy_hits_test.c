/* What a hit leaves on RE2's enemies for some frames (enemy/pe_enemy_hits_re2.c), and the adult G's arm
 * (enemy/pe_enemy_adult_arm_re2.c). RE-Play's own test. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "pe_enemy_adult_arm_re2.h"
#include "pe_enemy_hits_re2.h"

enum { ON, BY, HER };
typedef struct { int how, dir, from; unsigned part; uint32_t effect; int ofs[3]; } Seen;
static Seen s_seen[256];
static int s_count, s_roll, s_lost = -1;
static int rnd(void *ctx) { (void)ctx; return s_roll; }
static int has(void *ctx, unsigned part) { (void)ctx; return (int)part != s_lost; }
static void add(int how, uint32_t effect, int dir, unsigned part, int from, int x, int y, int z) {
    assert(s_count < 256);
    s_seen[s_count++] = (Seen){how, dir, from, part, effect, {x, y, z}};
}
static void on(void *ctx, uint32_t e, int dir, unsigned part, const int16_t o[3]) { (void)ctx; add(ON, e, dir, part, 0, o[0], o[1], o[2]); }
static void by(void *ctx, uint32_t e, int dir, unsigned part, int from, const int o[3]) { (void)ctx; add(BY, e, dir, part, from, o[0], o[1], o[2]); }
static void her(void *ctx, uint32_t e, int dir, const int o[3]) { (void)ctx; add(HER, e, dir, 0, 0, o[0], o[1], o[2]); }
static const PeRe2HitHost k_host = {NULL, rnd, has, on, by, her};
static int step(PeRe2Hits *h, int kind) { s_count = 0; pe_re2_hits_step(h, kind, &k_host); return s_count; }
static unsigned hit(PeRe2Hits *h, int kind, int weapon, int dead) { s_count = 0; return pe_re2_hit(h, kind, weapon, dead, 0, &k_host); }

/* Dm_eff_spark (by Set_esp_s) of EM22.C, EM24.C, EM23.C, EM2A.C and EM2B.C: which frames spark, the first spark, and the last */
static void sparks(void) {
    static const struct { int kind, count, size, first, part, x, last; } k[] = {
        {0x22, 5, 0x1000, 5, 6, 0, 16}, {0x24, 5, 0x1000, 5, 6, 0, 16}, {0x23, 8, 0x1800, 1, 0, 3100, 21},
        {0x2A, 8, 0x1000, 3, 0, -500, 23}, {0x2B, 8, 0x1400, 3, 5, 600, 21}};
    for (unsigned i = 0; i < sizeof k / sizeof *k; i++) {
        PeRe2Hits h = {0};
        int count = 0, first = 0, last = 0;
        s_roll = 7;
        assert(hit(&h, k[i].kind, 14, 0) & PE_RE2_HIT_ELEMENT);
        for (int f = 1; f < 60; f++) {
            if (!step(&h, k[i].kind)) continue;
            assert(s_count == 1 && s_seen[0].effect == (0x6000000u | (uint32_t)(k[i].size + 14)) && !s_seen[0].dir);
            if (!first) { first = f; assert((int)s_seen[0].part == k[i].part && s_seen[0].ofs[0] == k[i].x); }
            count++, last = f;
        }
        assert(count == k[i].count && first == k[i].first && last == k[i].last && !h.runs);
        /* another hit as they go has them start over */
        hit(&h, k[i].kind, 14, 0);
        for (int f = 0; f < 3; f++) step(&h, k[i].kind);
        hit(&h, k[i].kind, 2, 0);
        for (int f = 1; f < k[i].first; f++) assert(!step(&h, k[i].kind));
        assert(step(&h, k[i].kind) == 1);
    }
    PeRe2Hits h = {0};
    assert(!hit(&h, 0x2A, 2, 0) && !step(&h, 0x2A));          /* Mr. X: no other weapon's */
}

/* Color_chg: what greys them, and how far */
static void grey(void) {
    PeRe2Hits h = {0};
    hit(&h, 0x22, 2, 0); assert(!h.grey);
    hit(&h, 0x22, 11, 0); assert(h.grey == 0x58);
    hit(&h, 0x22, 16, 0); assert(h.grey == 0x48);
    hit(&h, 0x22, 11, 0); assert(h.grey == 0x48);             /* never lighter again */
    memset(&h, 0, sizeof h), hit(&h, 0x23, 9, 0), assert(h.grey == 0x60);
}

/* EM23.C Dm_eff: Dm_eff_blood, Dm_eff_3handgun, Dm_eff_shotgun, Dm_eff_Frame */
static void alligator(void) {
    PeRe2Hits h = {0};
    s_roll = 9;                                               /* 9 % 8: the second point; dir -2500 + 9 * 16 */
    hit(&h, 0x23, 2, 0);
    assert(s_count == 1 && s_seen[0].effect == 0x62800 && s_seen[0].part == 7 && s_seen[0].ofs[0] == 1900 && s_seen[0].dir == -2500 + 144);
    hit(&h, 0x23, 18, 0); assert(s_count == 4);
    hit(&h, 0x23, 1, 0); assert(!s_count);
    hit(&h, 0x23, 7, 0); assert(!s_count);                    /* the shotgun: two a frame for 4 frames, the Custom's 6 */
    s_roll = 15;
    for (int f = 0; f < 4; f++) assert(step(&h, 0x23) == 2 && s_seen[0].effect == 0x63000 && s_seen[0].ofs[0] == 3800);
    assert(!step(&h, 0x23));
    hit(&h, 0x23, 8, 0);
    for (int f = 0; f < 6; f++) assert(step(&h, 0x23) == 2);
    assert(!step(&h, 0x23));
    /* a burst keeps its point while its rounds come within 4 frames */
    s_roll = 2, hit(&h, 0x23, 4, 0);
    assert(s_seen[0].ofs[0] == 1200 + 4 - 0x7F && s_seen[0].dir == -2500);
    step(&h, 0x23), step(&h, 0x23), s_roll = 0, hit(&h, 0x23, 4, 0);
    assert(s_seen[0].ofs[0] == 1200 - 0x7F);
    for (int f = 0; f < 4; f++) step(&h, 0x23);
    hit(&h, 0x23, 4, 0);
    assert(s_seen[0].ofs[0] == 2300 - 0x7F);
    s_roll = 0xFF, hit(&h, 0x23, 9, 0);                       /* a signed roll: -1 */
    assert(s_count == 4 && s_seen[0].effect == 0x5042000 && s_seen[3].effect == 0x5042800 && s_seen[0].dir == -16 && s_seen[0].ofs[0] == -2);
    hit(&h, 0x23, 11, 0);
    assert(s_count == 4 && s_seen[0].effect == 0x4092000);
    /* Bite_blood: one on her each of 3 frames */
    memset(&h, 0, sizeof h), s_roll = 1, pe_re2_hits_bite(&h, 1000);
    for (int f = 0; f < 3; f++)
        assert(step(&h, 0x23) == 1 && s_seen[0].how == HER && s_seen[0].effect == 0x12000 && s_seen[0].dir == 1016 && s_seen[0].ofs[1] == -799);
    assert(!step(&h, 0x23));
}

/* EM2B.C Em2b_damage_ck with Dm_eff_blood, Set_esp_w and Dm_eff_0f */
static void tyrant(void) {
    PeRe2Hits h = {0};
    PeRe2HitHost host = k_host;
    host.facing = 100;
#define HIT(weapon) (s_count = 0, pe_re2_hit(&h, 0x2B, weapon, 0, 0, &host))
#define STEP() (s_count = 0, pe_re2_hits_step(&h, 0x2B, &host), s_count)
    static const struct { int weapon, count; uint32_t first, last; } k[] = {
        {2, 1, 0x62000, 0x62000}, {6, 1, 0x62000, 0x62000}, {13, 1, 0x62000, 0x62000}, {7, 6, 0x62400, 0x62300}, {8, 8, 0x62600, 0x62500},
        {9, 3, 0x4061100, 0x4061100}, {10, 5, 0x4061100, 0x4061100}, {11, 3, 0x4091100, 0x4091100}, {12, 0, 0, 0}, {16, 0, 0, 0}};
    s_roll = 7;                                               /* the second of a place's six, the eighth of a side's 18 */
    for (unsigned i = 0; i < sizeof k / sizeof *k; i++) {
        assert(HIT(k[i].weapon) == (PE_RE2_HIT_BLOOD | PE_RE2_HIT_ELEMENT) && s_count == k[i].count);
        if (s_count) assert(s_seen[0].effect == k[i].first && s_seen[s_count - 1].effect == k[i].last && s_seen[0].part == 2 && s_seen[0].dir == 400);
        if (k[i].weapon == 7) assert(s_seen[5].part == 18 && s_seen[5].ofs[1] == 100);
        assert(!STEP());
    }
    /* where it bleeds: by its last flinch, and its back's own as she faces its way */
    pe_re2_hits_flinched(&h, PE_RE2_FLINCH_FRONT), HIT(2);
    assert(s_seen[0].part == 7 && s_seen[0].ofs[2] == 100 && s_seen[0].dir == 100 - 400);
    HIT(2), assert(s_seen[0].part == 2);                      /* (that flinch is over) */
    host.along = 1, HIT(2);
    assert(s_seen[0].part == 2 && s_seen[0].ofs[0] == -200 && s_seen[0].dir == 100 + 2601);
    /* the SMG and the Gatling: again as its count comes to 4, 7 and 10 (the hit's own frame is 1) as she fires on, at the same place */
    host.along = 0, host.fires = 1;
    for (int w = 15; w <= 18; w += 3) {
        pe_re2_hits_flinched(&h, PE_RE2_FLINCH_BEHIND), HIT(w);
        assert(s_count == 1 && s_seen[0].effect == 0x62000 && s_seen[0].part == 18);
        for (int f = 1; f < 20; f++) {
            assert(STEP() == (f == 3 || f == 6 || f == 9));
            if (s_count) assert(s_seen[0].effect == 0x61800 && s_seen[0].part == 18);
        }
    }
    /* she stops: no more; another hit starts over, and another gun's has it bleed as a round's does */
    HIT(15);
    for (int f = 1; f < 20; f++) host.fires = f < 5, assert(STEP() == (f == 3));
    host.fires = 1, HIT(15), STEP(), STEP(), HIT(15);
    for (int f = 1; f < 3; f++) assert(!STEP());
    assert(STEP() == 1);
    HIT(2), assert(s_count == 1);
    assert(STEP() == 1 && s_seen[0].effect == 0x62000);
    for (int f = 1; f < 20; f++) assert(STEP() == (f == 3 || f == 6 || f == 9));
#undef HIT
#undef STEP
}

/* EM25_S0.C Em25_spark_move */
static void spider(void) {
    PeRe2Hits h = {0};
    s_roll = 3;
    assert(hit(&h, 0x25, 14, 0) == PE_RE2_HIT_ELEMENT && s_count == 1 && s_seen[0].effect == 0x40C1000);
    int frames = 0, count = 0;
    while (h.sparks) count += step(&h, 0x25), frames++;
    assert(frames == 20 && count == 30 && s_lost == -1);
    hit(&h, 0x25, 14, 1); assert(!s_count && h.sparks == 30);
    s_lost = 9; while (h.sparks) assert(!step(&h, 0x25));     /* not where a leg has gone */
    s_lost = -1;
}

/* Em30_mgdm, Em31_mgdm, Em33_magdmg, Em34_mgdm and Em28_mgdm */
static void magnum(void) {
    static const struct { int kind; unsigned part; } k[] = {{0x30, 2}, {0x31, 2}, {0x33, 9}, {0x34, 9}};
    s_roll = 0x80;
    for (unsigned i = 0; i < 4; i++) {
        PeRe2Hits h = {0};
        hit(&h, k[i].kind, 5, 0);
        assert(step(&h, k[i].kind) == 10);                    /* 8, and two more at the first */
        assert(s_seen[0].effect == (0x10000u | (0x65C - 0x80)) && s_seen[0].part == k[i].part && s_seen[0].from == PE_RE2_BY_BODY);
        assert(s_seen[0].ofs[0] == 0 && s_seen[0].ofs[1] == 200);
        assert(s_seen[2].effect == 0x217D0 && s_seen[3].effect == 0x20C18 && s_seen[2].dir == 0x800);
        assert(s_seen[1].ofs[0] == -100 && s_seen[4].ofs[0] == -200 && s_seen[9].ofs[0] == -700);          /* away from her, who is at direction 0 */
        assert((s_seen[9].effect & 0xFFFF) == 0x65C - 7 * 30 - 0x80);
        assert(step(&h, k[i].kind) == 8 && s_seen[0].ofs[0] == -800);
        assert(step(&h, k[i].kind) == 8 && s_seen[7].ofs[0] == -2300 && !step(&h, k[i].kind));
        hit(&h, k[i].kind, 2, 0);
        assert(!step(&h, k[i].kind));                         /* a handgun draws none */
    }
    PeRe2Hits h = {0};
    hit(&h, 0x28, 6, 0);
    assert(step(&h, 0x28) == 5 && s_seen[0].ofs[0] == -200 && s_seen[2].effect == 0xA1000);
    hit(&h, 0x28, 6, 0);                                      /* the adult's isn't begun again */
    assert(h.along == 4 && step(&h, 0x28) == 4 && step(&h, 0x28) == 4 && step(&h, 0x28) == 4 && !step(&h, 0x28));
}

/* EM33.C Set_blood_ofs */
static void third(void) {
    PeRe2Hits h = {0};
    assert(hit(&h, 0x33, 2, 0) == PE_RE2_HIT_BLOOD && s_count == 2 && s_seen[0].effect == 0x11800 && s_seen[0].ofs[0] == 300 && s_seen[1].ofs[0] == -100);
    hit(&h, 0x33, 7, 0); assert(s_seen[0].effect == 0x12000 && s_seen[0].from == PE_RE2_BY_PART);
    hit(&h, 0x33, 10, 0); assert(s_seen[0].how == ON && s_seen[0].effect == 0x5041800);
    hit(&h, 0x33, 1, 0); assert(!s_count);
    assert(!hit(&h, 0x33, 2, 1) && !s_count);
}

/* PLDAMEGE_EM, Em10_water */
static void splashes(void) {
    s_roll = 2;
    for (int f = 0; f < 32; f++) {
        s_count = 0, pe_re2_hold_splashes(f, 300, 0, &k_host);
        assert(s_count == (f == 1 || f == 17 ? 4 : 0));
        if (!s_count) continue;
        assert(s_seen[0].effect == 0x1A000C08 && s_seen[0].ofs[0] == 300 && s_seen[0].ofs[1] == -300 && s_seen[2].ofs[0] == 0);
        assert(s_seen[0].dir == -8 && s_seen[3].dir == 0xC00 - 8 && s_seen[0].from == PE_RE2_BY_FEET);
    }
    s_count = 0, pe_re2_hold_splashes(1, 0, 0, &k_host);
    assert(!s_count);                                         /* no water, or under it */
}

/* EM3A.C Em3a_Wing, Wing_fast_main, Em3a_dmg_fire20 */
static void wings(void) {
    static const int beat[4] = {0x100, 0x300, 0x100, -0x100};
    PeRe2Wings w = {0};
    assert(!pe_re2_wings_hit(&w, 2) && !w.flaps && pe_re2_wings_hit(&w, 7));
    for (int f = 0; f < 12; f++) assert(!pe_re2_wings_step(&w, 0, &k_host) && w.angle == beat[f & 3]);
    assert(!pe_re2_wings_step(&w, 0, &k_host) && !w.angle);
    s_roll = 1, s_count = 0, pe_re2_wings_burn(&w, 1);
    int frames = 0;
    while (!pe_re2_wings_step(&w, 0x100, &k_host)) { assert(w.size == 0xFFF - 0x80 * ++frames && w.angle); assert(frames < 60); }
    assert(frames == PE_RE2_WINGS_BURN && s_count >= 12 && s_seen[0].effect == 0x5041000 && s_seen[0].part == 3 && s_seen[0].ofs[2] == -1400);
    assert(!w.burns && !w.size && !w.angle);
    pe_re2_wings_burn(&w, 0);                                 /* it flaps them out, and keeps them */
    for (int f = 0; f < 60; f++) assert(!pe_re2_wings_step(&w, 0, &k_host) && !w.size);
    assert(!w.burns && !w.fire);
    s_count = 0, pe_re2_wings_touched(&w, 0, &k_host), pe_re2_wings_touched(&w, 0, &k_host);
    assert(s_count == 1);
}

/* EM28.C Em28_ude */
static int s_bleeds;
static void bleeds(void *ctx, uint32_t effect, int turn, int segment, const int16_t ofs[3]) {
    (void)ctx, (void)turn;
    assert(effect && segment >= -1 && segment < PE_RE2_ADULT_ARM_PARTS);
    for (int k = 0; k < 3; k++) assert(ofs[k] <= 0x80 && ofs[k] > -0x80);
    s_bleeds++;
}
static int stays(PeRe2Arm *a) {
    const int stage = a->stage;
    int frames = 0;
    while (a->stage == stage) { pe_re2_arm_step(a, 2000, rnd, bleeds, NULL); assert(++frames < 1000); }
    return frames;
}
static void arm(void) {
    PeRe2Arm a = {0};
    s_roll = 0x21;
    pe_re2_arm_step(&a, 2000, rnd, bleeds, NULL); pe_re2_arm_due(&a);
    assert(!a.stage && !a.due && !s_bleeds);                  /* nothing until it gives out */
    pe_re2_arm_drops(&a);
    pe_re2_arm_step(&a, 2000, rnd, bleeds, NULL);
    assert(a.down == 130 && a.speed == 130 && s_bleeds == 1);
    stays(&a);
    assert(a.stage == PE_RE2_ARM_MELTS && a.down == 1800);    /* it lies 200 over the floor */
    const int melts = stays(&a);
    assert(melts == 102 && a.stage == PE_RE2_ARM_FADES && a.size[0][0] == 0x1000 + 20 * 102 && a.size[3][1] == 0x1000 - 40 * 102);
    assert(a.rgb[0] == 0x80 - 102 && a.rgb[1] == 0x80);
    assert(stays(&a) == 97 && a.stage == PE_RE2_ARM_GONE && !a.rgb[0] && !a.rgb[1]);
    for (int f = 0; f < 50; f++) pe_re2_arm_step(&a, 2000, rnd, bleeds, NULL);
    assert(a.stage == PE_RE2_ARM_GONE);                       /* none grows until its pose is over */
    pe_re2_arm_due(&a), stays(&a);
    assert(a.stage == PE_RE2_ARM_GROWS && a.grows == 3 && !a.size[0][1] && a.size[3][0] == 0x1000 && a.rgb[0] == 0x50);
    int was = 3;
    while (a.stage == PE_RE2_ARM_GROWS) {                     /* hand first */
        for (int i = 0; i < a.grows; i++) assert(!a.size[i][1]);
        assert(a.grows <= was), was = a.grows;
        pe_re2_arm_step(&a, 2000, rnd, bleeds, NULL);
    }
    assert(a.stage == PE_RE2_ARM_ON && !was);
    /* due while it still melts: the next waits for the last to go */
    pe_re2_arm_drops(&a), pe_re2_arm_due(&a);
    while (a.stage != PE_RE2_ARM_GROWS) pe_re2_arm_step(&a, 2000, rnd, bleeds, NULL);
}

int main(void) {
    sparks(), grey(), alligator(), tyrant(), spider(), magnum(), third(), splashes(), wings(), arm();
    puts("enemy hits ok");
    return 0;
}
