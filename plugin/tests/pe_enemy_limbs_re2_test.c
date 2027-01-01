/* RE2's zombies losing an arm (enemy/pe_enemy_limbs_re2.c). */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "pe_enemy_grab_re2.h"
#include "pe_enemy_limbs_re2.h"

static int s_rolls[3], s_roll;
static int roll(void *ctx) { (void)ctx; return s_rolls[s_roll++ % 3]; }
static int torn(int lost, int a, int b, int c) {
    s_rolls[0] = a, s_rolls[1] = b, s_rolls[2] = c, s_roll = 0;
    return pe_re2_arm_torn(lost, roll, NULL);
}
static int s_wall_from;
static int wall(void *ctx, const int32_t at[3]) { (void)ctx; return at[0] <= s_wall_from; }

static void shots(void) {
    assert(pe_re2_arm_damage(1, 0) == 4 && pe_re2_arm_damage(1, 1) == 2 && pe_re2_arm_damage(1, 2) == 0);
    assert(pe_re2_arm_damage(0, 0) == 2 && pe_re2_arm_damage(0, 1) == 1 && pe_re2_arm_damage(0, 2) == 0);
    assert(pe_re2_arm_damage(1, -1) == 0 && pe_re2_arm_damage(1, 3) == 0);
    assert(pe_re2_shot_column(4200) == 0 && pe_re2_shot_column(4201) == 1 && pe_re2_shot_column(8201) == 2);
    /* four near pistol shots from its side (13 - 16 < 0) */
    int life = PE_RE2_ZOMBIE_ARM_LIFE;
    for (int i = 0; i < 3; i++) assert(!pe_re2_arm_shot(&life, 0, 4, 1024));
    assert(life == 1 && pe_re2_arm_shot(&life, 0, 4, 1024) == PE_RE2_ZOMBIE_ARM_L && life == -1);
    assert(!pe_re2_arm_shot(&life, 9, 4, 1024));                      /* one only */
    assert(pe_re2_arm_shot(&life, 0, 0, -1024) == PE_RE2_ZOMBIE_ARM_R);
    assert(!pe_re2_arm_shot(&life, 0, 4, 0) && !pe_re2_arm_shot(&life, 0, 4, -2048));   /* front and back: none */
    assert(!pe_re2_arm_shot(&life, 0, 4, 511) && pe_re2_arm_shot(&life, 0, 4, 512) == PE_RE2_ZOMBIE_ARM_L);
    assert(!pe_re2_arm_shot(&life, 0, 4, -512) && pe_re2_arm_shot(&life, 0, 4, -513) == PE_RE2_ZOMBIE_ARM_R);
}

static void tears(void) {
    assert(torn(0, 0, 0x10, 0) == PE_RE2_ZOMBIE_ARM_L && torn(0, 3, 0x80, 2) == PE_RE2_ZOMBIE_ARM_R);
    assert(!torn(0, 0, 1, 0) && !torn(0, 3, 0x08, 0) && !torn(9, 0, 0, 0));
    int n = 0;
    for (int by = 0; by < 4; by++) for (int v = 0; v < 256; v++) n += torn(0, by, v, 0) != 0;
    assert(n == 64);                                                  /* 1 in 16 */
}

static void falls(void) {
    const double as_is[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    const int32_t from[3] = {0, -1300, 0};
    PeRe2Loose l;
    pe_re2_loose_shot(&l, PE_RE2_ZOMBIE_ARM_R, 0, as_is, from);
    assert(l.state == PE_RE2_LOOSE_FALLS && l.part == 13 && l.last == 14);
    assert(pe_re2_loose_fall(&l, 0, NULL, NULL) == 1);
    assert(l.at[0] == -10 && l.at[1] == -1450 && l.at[2] == 0);       /* up first, away behind it */
    int frames = 1, landed = 0, goes;
    while ((goes = pe_re2_loose_fall(&l, 0, NULL, NULL))) {
        frames++;
        if (goes == 2) landed++, assert(l.at[1] == 0 && l.v[1] < 0);
        assert(frames < 60);
    }
    assert(landed == 1 && l.state == PE_RE2_LOOSE_NONE && frames > 12 && frames < 25);
    /* turned all the way after sixteen frames: RotMatrix(0, 0, 0x400) */
    pe_re2_loose_shot(&l, 9, 0, as_is, (const int32_t[3]){0, -90000, 0});
    for (int i = 0; i < 16; i++) pe_re2_loose_fall(&l, 0, NULL, NULL);
    assert(fabs(l.m[0][1] + 1) < 1e-9 && fabs(l.m[1][0] - 1) < 1e-9 && fabs(l.m[2][2] - 1) < 1e-9);
    /* off a wall, a quarter as fast */
    pe_re2_loose_shot(&l, 9, 0, as_is, from);
    s_wall_from = 0;
    pe_re2_loose_fall(&l, 0, wall, NULL);
    assert(l.v[0] == 3);                                              /* -10 >> 2 is -3 */
    /* torn off: hers for sixty frames, then straight down */
    pe_re2_loose_torn(&l, 12, as_is, from);
    assert(l.state == PE_RE2_LOOSE_HELD && l.hold == 60 && l.part == 12 && l.last == 14);
    assert(!pe_re2_loose_fall(&l, 0, NULL, NULL) && l.state == PE_RE2_LOOSE_HELD);
    pe_re2_loose_drop(&l, 0);
    assert(pe_re2_loose_fall(&l, 0, NULL, NULL) == 1 && l.at[0] == 0 && l.at[1] == -1290);
}

static void acid_and_legs(void) {
    const double as_is[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    const int32_t from[3] = {0, -100, 0};
    PeRe2Loose l;
    pe_re2_loose_melted(&l, 11, 0, as_is, from);
    int frames = 0;
    while (pe_re2_loose_fall(&l, 0, NULL, NULL)) assert(l.at[0] == 0 && l.at[2] == 0), frames++;
    assert(frames == 2 && l.at[1] == 0);                              /* 30, 90, 180: gone as it lands */
    pe_re2_loose_spider(&l, 6, 0, as_is, from);
    assert(pe_re2_loose_fall(&l, 0, NULL, NULL) == 1 && l.at[0] == -100 && l.at[1] == -70 && l.part == 6 && l.last == 6);
    pe_re2_loose_burst(&l, 5, 0, as_is, from);
    assert(pe_re2_loose_fall(&l, 0, NULL, NULL) == 1 && l.at[0] == -500 && l.at[1] == -210);
    for (frames = 1; pe_re2_loose_fall(&l, 0, NULL, NULL); frames++) {}
    assert(frames == 29 && l.at[0] == -1500 && l.at[1] > 0);          /* no floor stops it */

    /* a crow's (EM21.C): off by 700, 600 ... and down by 10 more a frame; or a fall that lands twice */
    pe_re2_loose_crow(&l, 9, 1, 0x800, as_is, from, roll, NULL);
    assert(pe_re2_loose_fall(&l, 0, NULL, NULL) == 1 && l.at[0] == from[0] - 700 && l.at[1] == from[1] + 10);
    for (frames = 1; pe_re2_loose_fall(&l, 0, NULL, NULL); frames++) {}
    assert(frames == 29 && l.at[0] == from[0] - 2800);
    s_rolls[0] = 0, s_rolls[1] = 0x80 | 10, s_rolls[2] = 0x40, s_roll = 0;
    pe_re2_loose_crow(&l, 3, 0, 0, as_is, from, roll, NULL);
    assert(l.part == 3 && l.last == 3 && l.v[0] == 110 && !l.v[1] && !l.v[2] && l.gravity == 20 && fabs(l.to[0][2] - 1) < 1e-9);
    int landed = 0, r;
    while ((r = pe_re2_loose_fall(&l, 0, NULL, NULL))) landed += r == 2;
    assert(landed == 1);

    /* Em10_dm02: near and with a shotgun only, the hips and both legs (1 to 7) and no arm */
    assert(pe_re2_zombie_cut(1, 0) == 0xFE && !pe_re2_zombie_cut(1, 1) && !pe_re2_zombie_cut(1, 2) && !pe_re2_zombie_cut(0, 0));
}

/* A bursting part comes apart as it goes (MD_SUB.C Bomb_tbl's first row; each part's Poly_rgb) */
static void bursts_apart(void) {
    const double as_is[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    const int32_t from[3] = {0, -100, 0};
    static const int32_t row[30] = {30, 59, 87, 114, 140, 165, 189, 212, 234, 255, 275, 294, 312, 329, 345,
                                    360, 374, 387, 399, 410, 420, 429, 437, 444, 450, 455, 459, 462, 464, 465};
    PeRe2Loose l;
    pe_re2_loose_burst(&l, 5, 0, as_is, from);                        /* EM25_S0.C Foot_break_set */
    assert(l.rgb == 0x2F2F2F && !l.frame && !pe_re2_loose_push(&l));
    int frames = 0;
    while (pe_re2_loose_fall(&l, 0, NULL, NULL)) assert(++frames == l.frame && pe_re2_loose_push(&l) == row[frames]);
    assert(frames == 29 && !pe_re2_loose_push(&l));                   /* drawn at Cnt0 1 to 29, then gone */
    pe_re2_loose_plant(&l, 2, 0, as_is, from);
    assert(l.rgb == 0x104010);                                        /* EM2E.C Break_parts */
    pe_re2_loose_tentacle(&l, 1, 0, as_is, from);
    assert(l.rgb == 0x104010 && pe_re2_loose_fall(&l, 0, NULL, NULL) && pe_re2_loose_push(&l) == 59);   /* EM2F.C Em2f_dmg_cut */
    pe_re2_loose_head(&l, 8, 0, PE_RE2_HEAD_DIE02, as_is, from);
    assert(l.rgb == 0x101030 && l.state == PE_RE2_LOOSE_BURSTS);
    pe_re2_loose_head(&l, 8, 0, PE_RE2_HEAD_DIE03, as_is, from);
    assert(l.rgb == 0x101040);
    pe_re2_loose_crow(&l, 9, 1, 0, as_is, from, roll, NULL);          /* EM21.C Em21_parts_bobm_set */
    assert(l.rgb == 0x101040);
    pe_re2_loose_crow(&l, 3, 0, 0, as_is, from, roll, NULL);          /* one that falls stays whole */
    assert(pe_re2_loose_fall(&l, 0, NULL, NULL) && !pe_re2_loose_push(&l));
    pe_re2_loose_blown(&l, 9, 0, as_is, from);
    assert(pe_re2_loose_fall(&l, 0, NULL, NULL) && !pe_re2_loose_push(&l));
}

/* EM10_S0.C Em10_Kubigoro: a crawler's head kicked off */
static int s_walled;
static int any_wall(void *ctx, const int32_t at[3]) { (void)ctx, (void)at; return s_walled; }
static int wall_once(void *ctx, const int32_t at[3]) { (void)ctx; return at[0] < -600; }
static void head_kicked(void) {
    PeRe2Loose l;
    const double as_is[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    const int32_t from[3] = {0, -500, 0};
    pe_re2_loose_kicked(&l, 8, 0, as_is, from);
    assert(l.state == PE_RE2_LOOSE_ROLLS && l.part == 8 && l.last == 8 && l.v[0] == -300 && l.v[1] == -300 && !l.v[2]);
    assert(pe_re2_loose_fall(&l, 0, NULL, NULL) == 1 && l.at[0] == -300 && l.at[1] == -800 && l.v[1] == -250);
    assert(fabs(l.m[0][0] - cos(0x80 * 3.14159265358979323846 / 2048)) < 1e-9);          /* it turns on its own axes */
    int landed = 0, frames = 1, goes;
    while ((goes = pe_re2_loose_fall(&l, 0, NULL, NULL)) != 0) {
        assert(++frames < 400 && goes != 3);
        if (goes != 2) continue;
        landed++;
        assert(l.at[1] == -200 && l.v[0] == (landed == 1 ? -150 : -75) && l.v[1] <= 0);
    }
    assert(landed == 2 && l.state == PE_RE2_LOOSE_NONE);                                 /* gone on its third */
    /* off a wall it goes back the way it came, and that counts as one */
    pe_re2_loose_kicked(&l, 8, 0, as_is, from);
    for (frames = 0; pe_re2_loose_fall(&l, 0, wall_once, NULL) != 3; frames++) assert(frames < 5);
    assert(l.v[0] == 300 && l.at[0] == -600 && l.lands == 2);
    /* shut in: gone at once, not for ever in the wall */
    pe_re2_loose_kicked(&l, 8, 0, as_is, from), s_walled = 1;
    assert(!pe_re2_loose_fall(&l, 0, any_wall, NULL) && l.state == PE_RE2_LOOSE_NONE);
}

int main(void) {
    /* where a zombie takes hold of her: on its feet, on the floor, and nobody else's rule */
    int cone = 7;
    assert(pe_re2_zombie_grab(0x10, 0, &cone) == 1200 && cone == 0x200);
    assert(pe_re2_zombie_grab(0x1F, 6, &cone) == 1200 && pe_re2_zombie_grab(0x17, 3, &cone) == 1300 && cone == 0x200);
    cone = 7;
    assert(!pe_re2_zombie_grab(0x20, 0, &cone) && !pe_re2_zombie_grab(0x0F, 1, &cone) && cone == 7);
    assert(pe_re2_zombie_takes(1199, 0x1FF, 0, 0) && pe_re2_zombie_takes(500, -0x200, 0, 0));
    assert(!pe_re2_zombie_takes(1200, 0, 0, 0) && !pe_re2_zombie_takes(500, 0x200, 0, 0) && !pe_re2_zombie_takes(500, -0x201, 0, 0));
    assert(!pe_re2_zombie_takes(500, 0x80, 1, 0) && pe_re2_zombie_takes(500, -0x80, 1, 0));    /* no right arm */
    assert(pe_re2_zombie_takes(500, 0x80, 0, 1) && !pe_re2_zombie_takes(500, -0x80, 0, 1));    /* no left arm */

    shots(), tears(), falls(), acid_and_legs(), bursts_apart(), head_kicked();
    puts("enemy limbs ok");
    return 0;
}
