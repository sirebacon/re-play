/* RE2's enemies fight as they did in RE2: RE-Play's controller on the game's enemy_control service
 * (pe_enemy_control.h). As an imported enemy whose pack comes from RE2 joins a battle, this takes it,
 * and each battle frame decides for it from its kind's habit: when it walks up, which of its attacks
 * it starts and when, how a blow lands (RE2's own tests on its body parts, RE2's damage as a share of
 * the player's 200 life), its holds, its flinches and its leaps. The game still plays its clips' frames
 * and sounds, keeps Aya's aim on it and runs its death.
 *
 * The numbers are read from the RE2 decompilation (the routines themselves aren't copied); the habits
 * came from RE-Play's branch of the game (mods/pe_enemy_import/hosts/pe1/pe_enemy_battle.c), and the
 * blow and jump rules (enemy/) are game-neutral. Distances there are RE2 units: `per` RE2 units to a
 * field unit. A hit bleeds RE2's own blood (RE-Play's effect pool), or flecks where that can't run; foes walk
 * around each other, and RE-Play's room enemies keep its gap between attacks. Each battle frame it also
 * works out how Aya stands (held, let go, struck, killed while held,
 * killed) and tells RE-Play, which shows her in RE2's own clips for it (battle_player_state), and runs
 * RE2's poison on her. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pe_enemy_control.h"
#include "pe_enemy_blows_re2.h"
#include "pe_enemy_damage.h"
#include "pe_enemy_damage_re2.h"
#include "pe_enemy_jump_re2.h"
#include "pe_enemy_perch.h"
#include "pe_enemy_perch_re2.h"
#include "pe_mod_api.h"
#include "pe_game.h"
#include "re_play_api.h"
#include "pe_hooks.h"
#include "pe_re_enemy_rules.h"
#include "pe_re_area_re2.h"
#include "pe_re_shot.h"
#include "pe_re_stage.h"
#include "pe_re_shape_re2.h"
#include "pe_re_shapes.h"
#include "pe_enemy_scene_re2.h"
#include "pe_enemy_arm_re2.h"
#include "pe_enemy_stage.h"
#include "pe_re_clips.h"
#include "pe_re_battle_rules.h"
#include "pe_crowd.h"
#include "pe_re_director.h"
#include "pe_enemy_battle_api.h"
#include "pe_imp.h"
#include "pe_imp_enemy.h"

#define MOD_ID "pe_re_play"
#define PE_PI 3.14159265358979323846
#define TURN_STEP 0x60              /* turning a frame, 4096 a turn (PE's own rule's) */
#define FOES 32

typedef struct Foe Foe;

#define PE_RE2_PLAYER_WIDTH 450      /* PLAYER.C: Leon's and Claire's Atd[0].At_w, 0x1C2 */
/* PeHabit.during's answers besides a move to go on into */
enum { PE_GO_ON = -1, PE_STOP = -2 };
struct PeHabit;

/* An attack with no clip of its own in RE2 (a morph or an effect from a still pose): it plays the idle
 * clip once and lands half way through it. */
typedef struct {
    int least, reach;                /* it starts it with Aya between these */
    int cone;                        /* ... and within this turn of its facing */
    int land;                        /* it lands with her within this */
    int damage, poison;              /* as PeBlow */
} PeStill;

/* Keys that count as struggling in a hold: Gacha_ch's (RE2's aim, run, fire and the d-pad, on Aya's
 * buttons: R1, Cross, Circle and the d-pad), or any button (the roaches read G.Padd1_trg). */
enum { PE_KEYS_GACHA = 1, PE_KEYS_ANY };
#define PE_PAD_GACHA (0x08u | 0x10u | 0x20u | 0x40u | 0x200u | 0x400u | 0x08000000u | 0x20000000u | 0x40000000u)

/* When a licker leaps (EM22.C Em22_mv0a, EM24.C the same with its own moves): its choosing routine
 * (Em22's and Em24_mv0f) sorts Aya by distance (bands at 2500, 4500 and 6500, and none past 10000) and by
 * her bearing off its facing either way (0x100, 0x200, 0x600); in a band and bearing listed here it
 * leaps `chance8` times in 8 while her life is `split` or more of 200, `chance8_low` in 8 below. A
 * `least` of 0 ends the list. The jump's own numbers are its habit's PeJump (pe_enemy_jump.h). */
typedef struct {
    int least, most, cone_lo, cone_hi, chance8, chance8_low, split;
} PeLeap;

typedef struct PeHabit {
    const char *name;
    int reach;                       /* it starts its attack within this distance of Aya */
    int walk_to;                     /* it walks until this close to her (0: a little inside its shortest reach) */
    int cone;                        /* ... and with her within this turn of its facing (4096 a turn) */
    int damage;                      /* a landed blow takes this share of 200 from Aya's life */
    const PeBlow *blows;             /* or, per attack clip, its own (NULL: every clip takes `damage`) */
    PeStill still;                   /* an attack without a clip (reach 0: none) */
    int mouth;                       /* ... whose reach is its mouth's own, a change of shape (step_shape) */
    /* a landed blow is a hold: its timer starts at `hold` (plus up to `hold_spread` at random), falls
     * `hold_fall` a frame and `hold_press` more on a frame she presses one of `hold_keys` */
    int hold, hold_spread, hold_fall, hold_press, hold_keys;
    int bite_frame, bite_damage;     /* ... biting at this frame of each round of its attack clip */
    /* ... or, with bite_every, first on frame bite_first of the hold and then every bite_every; and
     * letting go on frame hold_max (0: only when the timer runs out) */
    int bite_first, bite_every, hold_max;
    int cling;                       /* ... holding on to her where she stands (the roaches): see pe_step_hold */
    int bleed;                       /* flecks per hit (RE-Play's own), where `blood` is 0 */
    uint32_t blood;                  /* RE2's blood effect for a hit (Esp_call's bit), started in RE-Play's
                                      * effect pool when it runs in the battle; 0: flecks */
    /* When a hit makes it flinch (PE_FLINCH_*), and which clip: a hit from behind plays hurt_back where
     * the pack has it, one from the front hurt; `flinch_alt16` in 16 play hurt_alt instead (from the
     * front, or from either side with `flinch_alt_any`). */
    int flinch, flinch_alt16, flinch_alt_any;
    const unsigned char *flinch_by_weapon; /* PE_FLINCH_WEAPON: per RE2 weapon number, 0 none, 1 hurt_alt, 2 a side's */
    /* PE_FLINCH_COUNT: a hit adds flinch_add[weapon - 1] (flinch_add_low below flinch_low of its RE2 life
     * flinch_life); it flinches at flinch_need and starts again from 0. The count falls 1 every
     * flinch_decay frames (0: it doesn't). flinch_low_force: going below flinch_low flinches it once;
     * flinch_low_alt: below it, a flinch plays hurt_alt. */
    int flinch_need, flinch_decay, flinch_life, flinch_low, flinch_low_force, flinch_low_alt;
    const unsigned char *flinch_add, *flinch_add_low;
    int young;                       /* the kind it gives birth to, which doesn't stand in its way (0: none) */
    const PeLeap *leap;              /* NULL: it doesn't leap */
    const PeJump *jump;              /* ... and the leap itself, as data */
    /* Its own choice of attack, as its RE2 routine makes it (NULL: the clips in turn, within reach):
     * the RE2 move to use now, or -1; given Aya's distance (RE2 units), her bearing off its facing and
     * her life of 200. `during` runs each frame of an attack (PE_GO_ON, PE_STOP, or a move to go on
     * into), `landed` when one lands and `ended` when one ends. */
    int (*choose)(Foe *f, int dist, int bearing, int life);
    int (*during)(Foe *f, int move, int count, int dist, int bearing, int life);
    void (*landed)(Foe *f, int move);
    void (*ended)(Foe *f, int move);
} PeHabit;

enum { PE_FLINCH_EVERY, PE_FLINCH_NONE, PE_FLINCH_WEAPON, PE_FLINCH_COUNT };

/* EM10.C: grabs within 1200 when Aya is within 0x100 of its facing either side; the hold's timer starts
 * at 148 and falls 2 a frame, 5 more when Gacha_ch sees a key; it bites on frame 16 for 20. Its blood is
 * Esp_call(0x17D0) at the part hit. */
static const PeHabit k_zombie = {"zombie", .reach = 1200, .cone = 0x100, .hold = 148, .hold_fall = 2, .hold_press = 5,
                                 .hold_keys = PE_KEYS_GACHA, .bite_frame = 16, .bite_damage = 20, .bleed = 10, .blood = 0x17D0};
/* EM20.C: every bite takes 20; a hit plays move 17 (Em20_Dmg_nml00) and bleeds blood_id_tbl[0] (id 0,
 * type 1, zoom 0x1000) */
static const PeHabit k_dog = {"dog", .damage = 20, .bleed = 8, .blood = 0x11000};
/* EM21.C: its peck (move 5) takes 5; a hit plays move 9 and Em_21_blood_call's Esp_call(0x12800) */
static const PeHabit k_crow = {"crow", .damage = 5, .bleed = 4, .blood = 0x12800};
/* EM22.C: its claw (move 21) takes 15, its tongue (move 7, after 6) 25; it attacks within 2000 */
static const PeBlow k_licker_blows[] = {{21, 15}, {7, 25}, PE_BLOWS_END};
/* Em22_damage_ck: by RE2 weapon, no flinch (the handguns 1-3, 13, 16, 18, 19), its small one (move 8: 4,
 * 10, 12, 14, 15, 17), or one by side (5-9, 11: from behind move 10, from the front move 9), 5 in 16 of
 * those its small one instead. Its blood for a handgun's hit is Wep_blood_tbl[2]: id 0, type 6, 0x2000. */
static const unsigned char k_licker_flinch[20] = {0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 1, 2, 1, 0, 1, 1, 0, 1, 0, 0};
/* Em22's choosing: facing her (within 0x100), 3 in 8 from 2500 to 4500 and 5 in 8 from 4500 to 6500;
 * from 6500 to 10000 within 0x600, 5 in 8; 2 in 8 in each once her life is below 100 */
static const PeLeap k_licker_leap[] = {{2500, 4500, 0, 0x100, 3, 2, 100}, {4500, 6500, 0, 0x100, 5, 2, 100},
                                       {6500, 10000, 0, 0x600, 5, 2, 100}, {0}};
static const PeHabit k_licker = {"licker", .reach = 2000, .blows = k_licker_blows, .bleed = 12, .blood = 0x62000,
                                 .flinch = PE_FLINCH_WEAPON, .flinch_by_weapon = k_licker_flinch,
                                 .flinch_alt16 = 5, .flinch_alt_any = 1, .leap = k_licker_leap,
                                 .jump = &pe_re2_licker_jump};
/* EM24.C: the same, its claw being move 15 */
static const PeBlow k_licker2_blows[] = {{15, 15}, {7, 25}, PE_BLOWS_END};
/* Em24_damage_ck: the same by weapon, without the 5 in 16 */
/* Em24_mv0f: from 4500 to 6500, 3 in 8 facing her (half the time, then 6 in 8), and 3 in 8 within 0x100
 * to 0x200 once her life is 100 or less (3 in 4, then half); from 6500 to 10000 within 0x600, 5 in 8 */
static const PeLeap k_licker2_leap[] = {{4500, 6500, 0, 0x100, 3, 3, 0}, {4500, 6500, 0x100, 0x200, 0, 3, 101},
                                        {6500, 10000, 0, 0x600, 5, 5, 0}, {0}};
static const PeHabit k_licker2 = {"licker", .reach = 2000, .blows = k_licker2_blows, .bleed = 12, .blood = 0x62000,
                                  .flinch = PE_FLINCH_WEAPON, .flinch_by_weapon = k_licker_flinch,
                                  .leap = k_licker2_leap, .jump = &pe_re2_licker_jump};
/* EM23.C: its bite (move 4) takes 60; Dm_eff_blood(1, id 0, type 6, zoom 0x2800) */
static const PeBlow k_alligator_blows[] = {{4, 60}, PE_BLOWS_END};
static const PeHabit k_alligator = {"Alligator", .blows = k_alligator_blows, .bleed = 10, .blood = 0x62800};
/* EM25.C: its strike (move 7) takes 20 within 1500; from 1000 to 6000 out it may spit (move 11), which
 * takes no life and poisons (Set_poison 0x88/0x89: ESP_R.C sets the poison when it hits) */
static const PeBlow k_spider_blows[] = {{7, 20}, {11, 0, 1, 6000, 1000}, PE_BLOWS_END};
/* a hit plays move 1 (Em25_dm_nml00) and bleeds blood_id_tbl[0]: id 0, type 25, zoom 8192; dies into EM26 */
static const PeHabit k_spider = {"spider", .reach = 1500, .blows = k_spider_blows, .bleed = 8, .blood = 0x192000,
                                 .young = 0x26};
/* EM26.C: its leap takes 1; a handgun's hit kills it with blood_id_tbl[0] (id 0, type 25, zoom 4096) */
static const PeHabit k_small_spider = {"small spider", .damage = 1, .bleed = 2, .blood = 0x191000};
/* EM27.C: within 700, 10; a hit kills it with Esp_call(0x817D0) (Em27_die00) */
static const PeHabit k_embryo = {"G young", .reach = 700, .damage = 10, .bleed = 6, .blood = 0x817D0};
/* EM28.C: its swipe (Em28_mv03, move 4) from within 3500, 30, landing with its hand (part 12) within 800
 * of her or its forearm (part 10) within 1000 on frames 54 to 75; a hit bleeds
 * Esp_call(0x91FA0 + Rnd() * 8) (Em28_Damage). With her within 2000 it
 * backs off (g_adult_back_off). */
static int pe_g_adult_choose(Foe *f, int dist, int bearing, int life);
static int pe_g_adult_during(Foe *f, int move, int count, int dist, int bearing, int life);
static void pe_g_adult_ended(Foe *f, int move);
static const PeBlow k_g_adult_blows[] = {
    {4, 30, .test = PE_TEST_NEAR, .part = 12, .part2 = 10, .from = 54, .to = 75, .near = 800, .near2 = 1000},
    PE_BLOWS_END};
static const PeHabit k_g_adult = {"G adult", .reach = 3500, .blows = k_g_adult_blows, .bleed = 14, .blood = 0x91FA0,
                                 .young = 0x27, .choose = pe_g_adult_choose, .during = pe_g_adult_during,
                                 .ended = pe_g_adult_ended};
/* EM29.C: a roach clings (no life): its hold lasts 90 + Rnd()/16 frames, falling 1 a frame, 8 on a frame
 * any button is pressed */
static const PeHabit k_roach = {"roaches", .damage = -1, .hold = 90, .hold_spread = 15, .hold_fall = 1, .hold_press = 7,
                                .hold_keys = PE_KEYS_ANY, .cling = 1, .bleed = 2,
                                .blood = 0x101000};   /* a handgun's hit: Dm_eff_disp(id 0, type 16, 0x1000) */
static int pe_mr_x_choose(Foe *f, int dist, int bearing, int life);
static int pe_mr_x_during(Foe *f, int move, int count, int dist, int bearing, int life);
static void pe_mr_x_ended(Foe *f, int move);
static int pe_tyrant_choose(Foe *f, int dist, int bearing, int life);
static int pe_tyrant_during(Foe *f, int move, int count, int dist, int bearing, int life);
static void pe_tyrant_landed(Foe *f, int move);
/* EM2A.C, each blow as its routine tests it, part 12 his right hand and 15 his left: the right punch
 * (Em2a_att2_r, move 6) and the left (att2_l, move 7) 20 on frames 5 to 14 within 0x258 of their swing
 * and twice her width; the swing (att_w, move 12) 40 with his hand within 0x226 on frames 0x2F to 0x32;
 * the long punch (att_cf, move 3) 30 within 0x2EE on 0x15 to 0x19; and the swing at a weakened Aya
 * (att_c, move 2) 50 within 0x352 on 0x38 to 0x3B, which in RE2 grabs her only when it kills. Its
 * blood, Dm_eff_blood(1, id 0, type 6, zoom 0x1000) for a handgun's hit. (att_t, move 15, two blows of
 * 10, is in EM2A.C but nothing chooses it.) */
static const PeBlow k_mr_x_blows[] = {
    {6, 20, .test = PE_TEST_ARC, .part = 12, .from = 5, .to = 14, .near = 0x258, .width = 2, .behind = 2, .turn = 8},
    {7, 20, .test = PE_TEST_ARC, .part = 15, .from = 5, .to = 14, .near = 0x258, .width = 2, .behind = 2, .turn = 8},
    {12, 40, .test = PE_TEST_NEAR, .part = 12, .from = 0x2F, .to = 0x32, .near = 0x226, .behind = 2, .turn = 8},
    {3, 30, .test = PE_TEST_NEAR, .part = 12, .from = 0x15, .to = 0x19, .near = 0x2EE, .behind = 2, .turn = 0x18},
    {2, 50, .test = PE_TEST_NEAR, .part = 12, .from = 0x38, .to = 0x3B, .near = 0x352, .behind = 2, .turn = 4, .clip = "grab"},
    PE_BLOWS_END};
static const PeHabit k_mr_x = {"Mr. X", .reach = 2200, .walk_to = 0x640, .blows = k_mr_x_blows, .bleed = 4, .blood = 0x61000,
                               .flinch_alt16 = 8, .choose = pe_mr_x_choose, .during = pe_mr_x_during,
                               .ended = pe_mr_x_ended};
/* EM2B.C, part 10 its right hand and 16 its left: the swing (Em2a_att_t, move 2) 15 on frames 14 to 19
 * within 200 of its swing and her width; a second swing (att_t2, move 9) 10 on 6 to 10, the same; the
 * two-handed blow (att_w, move 4) 25 on 15 to 19 within 170 and three times her width; the dash
 * (Em2b_dash, move 8) 30 on 27 to 33 within 400 and twice her width. Its choice is pe_tyrant_choose. */
static const PeBlow k_super_tyrant_blows[] = {
    {2, 15, .test = PE_TEST_ARC, .part = 10, .from = 14, .to = 19, .near = 200, .width = 1, .behind = 1, .turn = 0x10},
    {4, 25, .test = PE_TEST_ARC, .part = 10, .part2 = 16, .from = 15, .to = 19, .near = 170, .width = 3, .behind = 1, .turn = 8},
    {8, 30, .test = PE_TEST_ARC, .part = 10, .from = 27, .to = 33, .near = 400, .width = 2, .behind = 2, .turn = 0x10},
    {9, 10, .test = PE_TEST_ARC, .part = 10, .from = 6, .to = 10, .near = 200, .width = 1, .behind = 1, .turn = 0x20},
    PE_BLOWS_END};
/* its blood for a handgun's hit: Dm_eff_blood(1, id 0, type 6, zoom 0x2000) */
static const PeHabit k_super_tyrant = {"Super Tyrant", .reach = 2300, .blows = k_super_tyrant_blows, .bleed = 6,
                                       .blood = 0x62000, .flinch_alt16 = 8, .choose = pe_tyrant_choose,
                                       .during = pe_tyrant_during, .landed = pe_tyrant_landed};
/* EM2E.C: its arm strike (move 2) 15, its catch (move 9) a hold */
static const PeBlow k_ivy_blows[] = {{2, 15}, {9, 20, .hold = 1}, PE_BLOWS_END};
/* a hit doesn't stop it (Em2e_dmg_nml: no move of its own) and bleeds blood_id_tbl[1]: id 0, type 1, 0x1000.
 * Its catch (Em2e_Mv_catch00 to 20) holds her: a timer of 30 that falls 1 a frame Gacha_ch sees a key; it
 * squeezes for 20 at 45 frames and then 25 frames after each squeeze (three bites 4 frames apart, the life
 * on the third: frames 54 and 88), and lets go when the third round would start (frame 113). RE-Play counts
 * from the catch landing; RE2 from the end of its pull (move 8). */
#define PE_IVY_HOLD .hold = 30, .hold_press = 1, .hold_keys = PE_KEYS_GACHA, .bite_damage = 20, .bite_first = 54, \
                    .bite_every = 34, .hold_max = 113
/* EM2E.C for 0x2E: also breathes non-poisonous gas from 4000 to 9000 out within 0x100 of its facing (10 dmg). */
static const PeHabit k_ivy = {"plant", .blows = k_ivy_blows, .bleed = 8, .blood = 0x11000, .flinch = PE_FLINCH_NONE,
                              PE_IVY_HOLD,
                              .still = {.least = 4000, .reach = 9000, .cone = 0x100, .land = 9000, .damage = 10}};
/* EM2E.C for 0x39: the same, and its breath from 4000 to 9000 out within 0x100 of its facing, a cloud
 * whose type has 8 added for this kind (Em2e_Mv_poison00), so it poisons (ESP_R.C); 0x2E's doesn't */
static const PeHabit k_poison_ivy = {"poison plant", .blows = k_ivy_blows, .bleed = 8, .blood = 0x11000,
                                     .flinch = PE_FLINCH_NONE, PE_IVY_HOLD,
                                     .still = {.least = 4000, .reach = 9000, .cone = 0x100, .land = 9000, .poison = 1}};
static const PeBlow k_vine_blows[] = {{4, 5}, PE_BLOWS_END};          /* EM2F.C: its strike (move 4), 5 */
/* a hit plays move 5 and bleeds blood_id_tbl[1]: id 0, type 17, 0x800 (Em2f_dmg_fall); also gives off gas */
static const PeHabit k_vine = {"vine", .blows = k_vine_blows, .bleed = 4, .blood = 0x110800,
                               .still = {.least = 0, .reach = 2600, .cone = 0x200, .land = 2600, .poison = 1}};
/* EM30.C: its blows are pe_re2_g1_blows. A hit adds Em30_Dm_cnt[weapon - 1], which falls 1 every 15 frames; at 12 it flinches, from behind
 * move 9, from the front move 10; below 200 of its 500 life the count jumps to 50 once. Its blood is
 * Esp_call(0x117D0 + Rnd() * 8). */
static const unsigned char k_g1_flinch[18] = {1, 4, 4, 4, 10, 20, 6, 7, 10, 10, 20, 6, 4, 20, 1, 0, 20, 2};
static const PeHabit k_g1 = {"G first form", .blows = pe_re2_g1_blows, .bleed = 14, .blood = 0x117D0,
                             .flinch = PE_FLINCH_COUNT, .flinch_add = k_g1_flinch, .flinch_need = 12,
                             .flinch_decay = 15, .flinch_life = 500, .flinch_low = 200, .flinch_low_force = 1};
/* EM31.C: its blows are pe_re2_g2_blows; the same with Em31_Dm_cnt, from behind move 3, from the front move 4, life 700 */
static const unsigned char k_g2_flinch[18] = {1, 4, 4, 3, 10, 20, 6, 10, 8, 20, 8, 3, 2, 20, 1, 0, 20, 2};
static const PeHabit k_g2 = {"G second form", .blows = pe_re2_g2_blows, .bleed = 14, .blood = 0x117D0,
                             .flinch = PE_FLINCH_COUNT, .flinch_add = k_g2_flinch, .flinch_need = 12,
                             .flinch_decay = 15, .flinch_life = 700, .flinch_low = 200, .flinch_low_force = 1};
static const PeBlow k_g3_blows[] = {{7, 20}, {9, 10}, PE_BLOWS_END};  /* EM33.C: its arm (move 7) 20, a combo (move 9) 10 */
/* EM33.C (Em33_dmg_nml00): a hit takes yoro_tbl00[weapon - 1] from 40 while its life is 600 or more of
 * 900, yoro_tbl01 below; at 0 it staggers (move 4), below 600 it roars (move 6). Its blood is
 * blood_id_tbl[dieblood_type_tbl[1]]: id 0, type 1, 6144. */
static const unsigned char k_g3_flinch[20] = {10, 10, 10, 10, 20, 10, 10, 10, 10, 40, 10, 10, 10, 20, 4, 4, 40, 4, 10, 10};
static const unsigned char k_g3_flinch_low[20] = {10, 10, 10, 10, 20, 10, 20, 40, 20, 40, 40, 10, 10, 40, 10, 20, 40, 4, 10, 10};
static const PeHabit k_g3 = {"G third form", .blows = k_g3_blows, .bleed = 14, .blood = 0x11800,
                             .flinch = PE_FLINCH_COUNT, .flinch_add = k_g3_flinch, .flinch_add_low = k_g3_flinch_low,
                             .flinch_need = 40, .flinch_life = 900, .flinch_low = 600, .flinch_low_alt = 1};
/* EM34.C: its blows are pe_re2_g4_blows (its swipe, lunge, claws and bite); its blood Esp_call(0x17D0 +
 * Rnd() * 8). Moves 6, 13, 14 and 15 are its jump (Em34_mv05), below, not blows of their own. */
/* It jumps when Aya is more than 3000 out and within 712 of its facing, its 90-frame rest over. */
static const PeLeap k_g4_leap[] = {{3000, 1 << 30, 0, 712, 8, 8, 0}, {0}};
/* a hit doesn't stop it (Em34_Damage_34 only counts it) */
static const PeHabit k_g4 = {"G fourth form", .blows = pe_re2_g4_blows, .bleed = 14, .blood = 0x17D0, .flinch = PE_FLINCH_NONE,
                             .leap = k_g4_leap, .jump = &pe_re2_g4_jump};
/* Upright, before it changes (Type 0), Em34_mv01_br has only its claws; the rest are Em34_mv03_br's, after. */
static int pe_g4_upright_during(Foe *f, int move, int count, int dist, int bearing, int life);
static void pe_g4_upright_ended(Foe *f, int move);
static const PeHabit k_g4_upright = {"G fourth form, upright", .blows = pe_re2_g4_upright_blows, .bleed = 14, .blood = 0x17D0,
                                     .flinch = PE_FLINCH_NONE, .during = pe_g4_upright_during, .ended = pe_g4_upright_ended};
/* EM36.C: its mouth reaches out (a morph, no clip) when Aya is within 6000 and 0x80 of its facing, and
 * takes 40 within 1500 of the mouth, which reaches 3700 out (Em37_K_mv01); its swallow is a death scene */
/* EM36.C: a hit adds Em36_Dm_cnt[weapon - 1], falling 1 every 15 frames; at 15 it recoils (move 8). Its
 * blood is Esp_call(0x11FA0 + Rnd() * 8). */
static const unsigned char k_g5_flinch[18] = {5, 5, 5, 5, 14, 20, 14, 20, 14, 14, 14, 5, 5, 20, 1, 1, 20, 1};
static const PeHabit k_g5 = {"G last form", .bleed = 14, .blood = 0x11FA0,
                             .flinch = PE_FLINCH_COUNT, .flinch_add = k_g5_flinch, .flinch_need = 15, .flinch_decay = 15,
                             .still = {.reach = 6000, .cone = 0x80, .land = 3700 + 1500, .damage = 40}, .mouth = 1};
/* EM37.C: G's arm, whose rules are its own (pe_enemy_arm_re2.h, step_arm). A blow of it lands with Aya touching
 * one of the boxes along it (Em37_ob_at1: its bodies, below); it doesn't aim its sweep at her. */
static const PeHabit k_g_arm = {"G's arm", .bleed = 6};
/* EM3A.C Bodyatck_ck: its flight (move 4) takes 20 once a pass when its body comes within 0x73A of Aya
 * with her within 0x180 of its facing, on any frame of the flight */
static const PeBlow k_moth_blows[] = {
    {4, 20, .test = PE_TEST_TOUCH, .from = 0, .to = 0x7FFF, .near = 0x73A, .cone = 0x180}, PE_BLOWS_END};
/* a hit doesn't stop it (only its last one does) and bleeds blood_id_tbl[0]: id 0, type 1, 0x2000 */
static const PeHabit k_moth = {"moth", .reach = 0x73A, .cone = 0x180, .blows = k_moth_blows, .bleed = 4, .blood = 0x12000,
                               .flinch = PE_FLINCH_NONE};

/* 0x2D, 0x3B and the scene-only kinds take no life in a blow of their own. */
static const PeHabit *pe_habit_of(int kind) {
    switch (kind) {
    case 0x20: return &k_dog;
    case 0x21: return &k_crow;
    case 0x22: return &k_licker;
    case 0x24: return &k_licker2;
    case 0x23: return &k_alligator;
    case 0x25: return &k_spider;
    case 0x26: return &k_small_spider;
    case 0x27: return &k_embryo;
    case 0x28: return &k_g_adult;
    case 0x29: return &k_roach;
    case 0x2A: return &k_mr_x;
    case 0x2B: return &k_super_tyrant;
    case 0x2E: return &k_ivy;
    case 0x39: return &k_poison_ivy;
    case 0x2F: return &k_vine;
    case 0x30: return &k_g1;
    case 0x31: return &k_g2;
    case 0x33: return &k_g3;
    case 0x34: return &k_g4;
    case 0x36: return &k_g5;
    case 0x37: return &k_g_arm;
    case 0x3A: return &k_moth;
    default: return kind >= 0x10 && kind <= 0x1F ? &k_zombie : NULL;
    }
}


/* ---- the bodies ---- */

/* RE2 keeps bodies apart (OBA.C Oba_ck_hit): a character is up to three upright cylinders, `w` wide each
 * way and `h` high each way from a centre `y` up or down (-y up) and `x` out along its facing, and each
 * frame, after its own move, it is put out of the others by as much as it is in them. Each enemy's as its
 * routine sets them (EMxx.C, Atd[].At_w, At_h and Ofs), with hers Leon's and Claire's (PLAYER.C). A dog's
 * width is the one it stores beside its first body: EM20.C writes it into the second by mistake.
 * G's arms have theirs at their joints (EM37.C Em37_ob_at1, the enemy of Type 8 each arm makes for them):
 * she is put out of them, and nothing else meets them. Not here: RE2's one case of a body that comes down
 * through another's top. BODY_MID_PART is half way from its part to the next. */
enum { BODY_AT_FEET, BODY_AT_PART, BODY_AT_PART_XZ, BODY_ALONG_PART, BODY_MID_PART, BODIES = 4 };
enum { GIVES_NEVER, GIVES_WALKING, GIVES };   /* whether it gives way to Aya, or she to it alone */
typedef struct { signed char at, part; short x, y, w, h; } PeBodyBox;
typedef struct { unsigned char first, last, gives; PeBodyBox box[BODIES]; } PeBody;
static const PeBodyBox k_aya_body = {BODY_AT_FEET, 0, 0, -1530, PE_RE2_PLAYER_WIDTH, 1530};
static const PeBody k_bodies[] = {
    {0x10, 0x1F, GIVES, {{BODY_AT_FEET, 0, 0, -1500, 500, 1500}}},
    {0x20, 0x20, GIVES, {{BODY_AT_FEET, 0, 500, -1000, 600, 1000}}},
    {0x21, 0x21, GIVES, {{BODY_AT_FEET, 0, 0, -350, 350, 530}}},
    {0x22, 0x22, GIVES, {{BODY_AT_PART, 0, 672, 0, 592, 600}, {BODY_AT_PART, 0, -96, -384, 384, 384}}},
    {0x23, 0x23, GIVES_NEVER, {{BODY_ALONG_PART, 7, 3000, 0, 600, 2000}, {BODY_ALONG_PART, 7, 450, 0, 1450, 2000},
                               {BODY_ALONG_PART, 7, 1900, 0, 950, 2000}}},
    {0x24, 0x24, GIVES, {{BODY_AT_PART, 0, 672, 0, 592, 600}, {BODY_AT_PART, 0, -96, -384, 384, 384}}},
    {0x25, 0x25, GIVES, {{BODY_AT_FEET, 0, 0, -1400, 1000, 1400}}},
    {0x26, 0x26, GIVES, {{BODY_AT_FEET, 0, 0, -10, 10, 10}}},
    {0x27, 0x27, GIVES_NEVER, {{BODY_AT_FEET, 0, 0, -200, 200, 200}}},
    {0x28, 0x28, GIVES, {{BODY_AT_FEET, 0, 0, -1500, 1300, 1500}, {BODY_AT_PART_XZ, 3, 0, -1500, 800, 1500},
                         {BODY_AT_PART_XZ, 18, 0, -1500, 800, 1500}}},
    {0x29, 0x29, GIVES_NEVER, {{BODY_AT_FEET, 0, 0, 0, 1, 100}}},
    {0x2A, 0x2A, GIVES, {{BODY_AT_FEET, 0, 0, -1700, 700, 1700}}},
    {0x2B, 0x2B, GIVES, {{BODY_AT_FEET, 0, 0, -1800, 1000, 1800}}},
    {0x2E, 0x2E, GIVES_WALKING, {{BODY_AT_FEET, 0, 800, -1500, 700, 1500}}},
    {0x2F, 0x2F, GIVES, {{BODY_AT_FEET, 0, 0, -500, 500, 500}}},
    {0x30, 0x30, GIVES, {{BODY_AT_FEET, 0, 0, -1500, 800, 1500}}},
    {0x31, 0x31, GIVES, {{BODY_AT_FEET, 0, 0, -1500, 900, 1500}}},
    {0x33, 0x33, GIVES, {{BODY_AT_FEET, 0, 0, -2000, 1100, 2000}}},
    {0x34, 0x34, GIVES, {{BODY_AT_FEET, 0, 400, -2000, 1100, 2000}, {BODY_AT_PART_XZ, 26, 0, -2000, 1000, 2000}}},
    {0x36, 0x36, GIVES, {{BODY_AT_FEET, 0, -2000, -1500, 6000, 1500}, {BODY_AT_FEET, 0, 2200, -1500, 1300, 1500}}},
    {0x37, 0x37, GIVES_NEVER, {{BODY_AT_PART, 3, 0, 0, 800, 500}, {BODY_AT_PART, 2, 0, 0, 600, 500},
                               {BODY_AT_PART, 1, 0, 0, 600, 500}, {BODY_MID_PART, 1, 0, 0, 600, 500}}},
    {0x39, 0x39, GIVES_WALKING, {{BODY_AT_FEET, 0, 100, -1500, 1000, 1500}}},
    {0x3A, 0x3A, GIVES, {{BODY_AT_FEET, 0, 0, -800, 800, 1000}}},
};
static const PeBody *body_of(int kind) {
    for (unsigned i = 0; i < sizeof k_bodies / sizeof *k_bodies; i++)
        if (kind >= k_bodies[i].first && kind <= k_bodies[i].last) return &k_bodies[i];
    return NULL;
}

/* ---- one foe ---- */

enum { ST_IDLE, ST_WALK, ST_ATTACK, ST_STAGGER, ST_STILL, ST_LEAP, ST_ENTER, ST_SUMMON, ST_BACK_OFF, ST_ABOUT };
#define ATTACK_NAMED 100            /* Foe.attack for a named clip (PeBlow.clip) */

struct Foe {
    int used;
    const PeEnemyPack *pack;
    const PeHabit *habit;
    int kind;                        /* RE2's enemy kind (0x10 a zombie), -1 not known */
    double per;                      /* RE2 units per field unit */
    int state, anim, attack;         /* attack: the pack's attack + 1, ATTACK_NAMED, 0 none */
    const PeBlow *blow;              /* the habit's numbers for the attack under way, or NULL */
    PeReShape shape;                 /* its body now, and what moves it (pe_re_shape_re2.h) */
    PeReShapeMotion shaping;
    int shaped_attacks;              /* attacks_started as its shape last saw it: a new attack can move it */
    int cried, bite, mouth_rest;     /* its mouth's step (PE_RE2_G5_*), and frames before it bites again */
    int lane, lane_left, lane_quiet, lane_at, lane_speed;   /* what it does in its tunnel (step_lane) */
    int reach_out;                   /* how far ahead of it its mouth is (Atd[1].Ofs_x) */
    int g5, g5_due, g5_at, g5_move;  /* the scene it plays (G5_*), a death to start, the frame of its clip, and its move */
    PeStageRun g5_run;
    PeBlow own_blow;                 /* a still attack's or a leap bite's */
    int move, blow_done;
    double part_at[2][4][2];         /* where its blow's parts stood, the latest frame first */
    int part_frames;                 /* ... and on how many frames of this attack */
    int holding, hold, hold_frame;
    int flinch_count, flinch_timer, flinch_low_done;
    int leap_rest, leap_rolled;
    PeJumpState jump;
    int wait[4], tally, memo, every_left, attacks_started;
    int travel_at;
    double frame, prev_frame;
    int facing;
    unsigned frames;
    double x, z;                     /* where it stood at its last think */
    int slot;                        /* its room slot (the view's), -1 none */
    int lift, height;                /* drawn this far up; its model's height (field units) */
    int hp;                          /* its life at its last think */
    const PeReMount *mount;          /* it rides on another's body (RE2's G arms), else NULL */
    int seat_at;                     /* the battle frame its parent last placed its seat, -1 none */
    double seat[3];                  /* there: x, z, and its lift */
    int parent;                      /* the foe it rides on, -1 none */
    const FieldActor *actor;         /* its actor, as the game's damage hook names it */
    double radius;                   /* its pack's, kept for its flecks once it is gone */
    int gone;                        /* released (beaten, or it left): its flecks still fall */
    int death_born;                  /* already spawned its death offspring (EM25 -> EM26, EM28 -> EM27) */
    int finish_last;                 /* its finishing clip was on its last frame at the think before */
    int enter_frames;                /* a room move it goes on with: frames left, 0 none */
    double go_x, go_z;               /* how far it moves this think: asked for once, so the game checks all of it */
    int touched;                     /* Aya was in one of its bodies as this think began, and was put out */
    int back_left, back_count;       /* backing off: frames left, and gone by */
    int aside;                       /* how long she has been to its side or behind it (Re_timer) */
    PeGArm limb;                     /* G's arm: what it does (step_arm) */
    int row;                         /* G: the row it picks its arms' attacks from (lane_sends) */
    double box[BODIES][3];           /* its bodies' centres after its last think (field x, height, field z) */
    const PeDamageProfile *dmg_prof; /* fire/acid/spark & limb-loss profile for this kind (NULL for bosses) */
    PeDamageState dmg;               /* active elemental reaction & severed body parts */
    const PePerchProfile *perch_prof; /* wall/ceiling/ledge & sound-hunting profile (NULL for floor-only) */
    PePerchState perch;
    uint8_t perch_walk_pct, perch_no_leap;
    int cry_cd, step_sound_cd;       /* rate-limiters for warning/pain cries and walking cues */
    int vine_cut, mr_x_downed;       /* Vine upper-segment cut; Mr. X knee-drop stagger (Em2a_dm_down) */
};

/* Blood from a hit where RE2's own effect can't run: small red flecks thrown from the wound that fall
 * and fade (RE-Play's own), drawn with the foe */
enum { BLOOD_MAX = 48, BLOOD_LIFE = 18 };
typedef struct { RenderNativeTag tag; u32 color, xy0, xy1, xy2; } Flat3;
typedef struct { double x, y, z, vx, vy, vz; int life; } Fleck;
static Fleck s_fleck[FOES][BLOOD_MAX];          /* offsets from the foe's feet */
static Flat3 s_fleck_prim[FOES][2][BLOOD_MAX];
static PeAttackPace s_pace;                     /* RE-Play's gap between its room enemies' attacks */

static const PeEnemyControlApi *s_ctl;
static Foe s_foe[FOES];
static int s_cur;                    /* the foe thinking now */
static const PeEnemyFoeView *s_v;    /* and what the game shows of it */
static unsigned s_seed = 0x2545F491u;

/* How Aya stands, worked out each battle frame (step_reaction) and told to RE-Play */
static struct {
    int active;                      /* a battle with a foe of ours is on */
    int state, foe, behind, frames, shown;
    int blow;                        /* the move of the blow that struck or killed her, -1 unknown */
    unsigned hits, presses;          /* blows landed this battle; frames this state with a struggle key */
    int strike, strike_blow;         /* a blow she lives through landed this frame: its foe, -1 none */
    int killer, killer_blow;         /* the blow that took the last of her life: its foe, -1 none */
    int last, last_blow;             /* the foe that landed last, and its move */
    int pin_x, pin_z;                /* where she stands while she is knocked about (16.16): where she stood
                                      * as it struck, moved by the game's slide */
    int slide_x, slide_z;            /* the slide's last step (16.16), 0 0: none */
    int wall;                        /* a wall stopped that step short */
    int poisoned, poison_frames;     /* RE2's poison on her */
    unsigned loud_until;             /* battle frame until which gunfire alerts sound-hunters */
} s_re;

/* RE2's finishing moves, once Aya is down: the crows (EM21) land on her and feed, the Alligator (EM23),
 * Mr. X's move 2 (EM2A) and the Super Tyrant's move 4 (EM2B) play their "finish" on her. They run while
 * the game asks the defeat to wait (PE_HOOK_PLAYER_DEFEAT), at most 300 frames. */
static struct {
    int foe;                         /* the one that took the last of her life, if it finishes her; -1 none */
    int crow;                        /* it is a crow: the flock near her comes down with it */
    int decided;                     /* who it is was worked out (at the first think with her down) */
    int asked;                       /* the frames the game has asked the defeat to wait so far */
    int over;                        /* done: the defeat goes on */
} s_fin = {.foe = -1};
static void finish_reset(void) { memset(&s_fin, 0, sizeof s_fin), s_fin.foe = -1; }

/* It moves by this much this frame */
static void go(double dx, double dz) { s_foe[s_cur].go_x += dx, s_foe[s_cur].go_z += dz; }

static double rnd(void) {            /* 0..1, a private sequence: the game's own isn't touched */
    s_seed = s_seed * 1664525u + 1013904223u;
    return (s_seed >> 8) / 16777216.0;
}

static const PeRePlayApi *re_api(void) { return pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION); }

static int turn_diff(int from, int to) { return ((to - from + 0x800) & 0xFFF) - 0x800; }

static int pack_anim(const PeEnemyPack *pack, const char *name) {
    for (int i = 0; name && i < pack->anims; i++)
        if (!strcmp(pack->anim[i].name, name)) return i;
    return -1;
}

static int life200(void) { return s_v->aya_hp_max ? (int)(s_v->aya_hp * 200L / s_v->aya_hp_max) : 200; }
static int hp_of200(int life) { return (int)lround((double)life * s_v->aya_hp_max / 200.0); }
static int want_facing(void) { return (s_v->facing + s_v->aya_bearing) & 0xFFF; }

static void play(Foe *f, int anim, int loop) {
    if (anim < 0 || f->anim == anim) return;
    if (!s_ctl->play(s_cur, anim, loop)) f->anim = anim, f->frame = 0, f->travel_at = -1;
}
static void restart(Foe *f, int anim, int loop) {   /* from frame 0 even if it plays already */
    if (anim >= 0 && !s_ctl->play(s_cur, anim, loop)) f->anim = anim, f->frame = 0, f->travel_at = -1;
}
static void idle(Foe *f) { f->state = ST_IDLE, f->attack = 0, f->move = -1, f->blow = NULL; play(f, f->pack->role[PE_ANIM_IDLE], 1); }

static void turn_by(Foe *f, int want, int step) {
    const int d = turn_diff(f->facing, want);
    f->facing = (f->facing + (d > step ? step : d < -step ? -step : d)) & 0xFFF;
    s_ctl->face(s_cur, f->facing);
}

static void step_along(Foe *f, double step) {
    const double ang = f->facing * 2 * PE_PI / 4096.0;
    go(sin(ang) * step, cos(ang) * step);
}

/* The clip's own travel since the last frame taken (pack v3), turned by its facing */
static void step_travel(Foe *f) {
    const PeEnemyAnim *an = f->anim >= 0 ? &f->pack->anim[f->anim] : NULL;
    const int k = (int)f->frame;
    if (!an || !an->travel || k <= f->travel_at || k >= an->frames) return;
    double dx = an->travel[3 * k], dz = an->travel[3 * k + 2];
    if (f->travel_at >= 0) dx -= an->travel[3 * f->travel_at], dz -= an->travel[3 * f->travel_at + 2];
    f->travel_at = k;
    const double yaw = ((f->facing + f->pack->yaw) & 0xFFF) * 2 * PE_PI / 4096.0, cy = cos(yaw), sy = sin(yaw);
    go(cy * dx + sy * dz, -sy * dx + cy * dz);
}

/* Where body part `part` (the pack's bone) stands now in the field (x, z), or the point `out_re2`
 * out along its own x axis */
static int part_xz(Foe *f, int part, int out_re2, double out[2]) {
    const double local[3] = {out_re2 && f->per > 0 ? out_re2 / f->per : 0, 0, 0};
    double p[3];
    if (s_ctl->bone_point(s_cur, part, local, p)) return -1;
    out[0] = p[0], out[1] = p[2];
    return 0;
}
static int dir_xz(double fx, double fz, double tx, double tz) {
    return (int)lrint(atan2(tx - fx, tz - fz) * 4096.0 / (2 * PE_PI)) & 0xFFF;
}

/* A blow the game did not take, as while Aya can't be hurt just after she is revived, is over: it takes
 * one before the enemies think, and refuses this enemy's next while the last still waits. */
static void drop_missed_blow(const Foe *f) {
    EnemyCombatant *core = f->actor ? (EnemyCombatant *)f->actor->state : NULL;
    if (!core || !(core->coreFlags & 0x80000000u)) return;
    core->coreFlags &= 0x7FFFFFFFu;
}

/* A blow lands: RE2's damage (a share of her 200), none (-1), or the game's own rule (0, from power) */
static int land(Foe *f, int damage200, int floor200, int power) {
    const int loss = damage200 > 0 ? hp_of200(damage200) : damage200 < 0 ? 0 : -1;
    const int r = s_ctl->strike(s_cur, power > 0 ? power : 1, loss, floor200 > 0 ? hp_of200(floor200) : 0);
    if (r != 1) return 0;
    pe_mod_log(MOD_ID, "battle: %s lands move %d (%d of 200)", f->pack->name, f->move, damage200);
    s_re.hits++;
    s_re.last = s_cur, s_re.last_blow = f->move;
    if (!f->holding && damage200 >= 0) s_re.strike = s_cur, s_re.strike_blow = f->move;   /* one taking no life doesn't move her */
    if (loss >= 0 && loss >= s_v->aya_hp && s_v->aya_hp > 0) s_re.killer = s_cur, s_re.killer_blow = f->move;
    return 1;
}

/* What a landed blow takes: the attack's own numbers, else the habit's */
static void hit_with(Foe *f, int power) {
    const PeBlow *b = f->blow;
    if (b && b->poison && !s_re.poisoned) s_re.poisoned = 1, pe_mod_log(MOD_ID, "battle: Aya is poisoned");
    int damage = b ? (b->damage ? b->damage : -1) : f->habit->damage;
    if (b && b->damage > 0) damage = pe_blow_damage(b, life200());
    land(f, damage, 0, power);
}

/* ---- blood ---- */

/* RE2's blood for a hit, in RE-Play's effect pool at its chest: 1, or 0 when that can't run */
static int blood(Foe *f) {
    const PeRePlayApi *api = re_api();
    if (!f->habit->blood || !api || api->struct_size < offsetof(PeRePlayApi, battle_effect) + sizeof api->battle_effect ||
        !api->battle_effect)
        return 0;
    /* thrown away from Aya, the way the shot went (RE2's turn: 0 faces +x, 4096 a turn) */
    const double away = atan2(s_v->z - s_v->aya_z, s_v->x - s_v->aya_x);
    const int dir = (int)lround(-away * 2048 / PE_PI) & 4095;
    const double up = (f->height * 0.7 + f->lift) * f->per;
    return api->battle_effect(s_v->x, s_v->z, up, f->habit->blood, dir) == 0;
}

static void bleed(Foe *f, int count) {
    Fleck *fl = s_fleck[s_cur];
    const double mid = -f->height * 0.6, r = f->pack->radius * 0.4;
    const double away = atan2(s_v->x - s_v->aya_x, s_v->z - s_v->aya_z);
    for (int i = 0, made = 0; i < BLOOD_MAX && made < count; i++) {
        if (fl[i].life > 0) continue;
        const double a = away + (rnd() - 0.5) * 2.0, speed = 6.0 + rnd() * 10.0;
        fl[i] = (Fleck){(rnd() - 0.5) * r, mid - f->lift + (rnd() - 0.5) * r, (rnd() - 0.5) * r,
                        sin(a) * speed, -6.0 - rnd() * 8.0, cos(a) * speed, BLOOD_LIFE};
        made++;
    }
}

static void step_flecks(int foe) {
    Fleck *fl = s_fleck[foe];
    for (int i = 0; i < BLOOD_MAX; i++) {
        if (fl[i].life <= 0) continue;
        fl[i].x += fl[i].vx, fl[i].y += fl[i].vy, fl[i].z += fl[i].vz;
        fl[i].vy += 1.6;                             /* falls (y grows downward) */
        fl[i].vx *= 0.9, fl[i].vz *= 0.9;
        if (fl[i].y > 0) fl[i].y = 0, fl[i].vy = 0, fl[i].vx = fl[i].vz = 0;   /* settles on the floor */
        fl[i].life--;
    }
}

/* The flecks into the game's ordering table, with the foe: `view` places world points, (x, y, z) its feet */
static void draw_flecks(int foe, const GteMatrix *view, double x, double y, double z) {
    Fleck *fl = s_fleck[foe];
    Flat3 *prims = s_fleck_prim[foe][g_ActiveDrawSlot & 1];
    GteMatrix at;
    for (int r = 0; r < 3; ++r) {
        const double t[3] = {x, y, z};
        double tr = view->t[r];
        for (int c = 0; c < 3; ++c) at.m[r][c] = view->m[r][c], tr += view->m[r][c] * t[c] / 4096.0;
        at.t[r] = (s32)lrint(tr);
    }
    SetRotMatrix(&at);
    SetTransMatrix(&at);
    for (int i = 0, n = 0; i < BLOOD_MAX; i++) {
        if (fl[i].life <= 0) continue;
        const int size = 10, p = (int)fl[i].x, q = (int)fl[i].y, w = (int)fl[i].z;
        const GteShortVector v[3] = {{(s16)(p - size), (s16)q, (s16)w, 0}, {(s16)(p + size), (s16)q, (s16)w, 0},
                                     {(s16)p, (s16)(q - size * 2), (s16)w, 0}};
        int sxy[3], zz = 0, pp, flag, k;
        for (k = 0; k < 3; k++) {
            const int d = (int)RotTransPers(&v[k], &sxy[k], &pp, &flag);
            if (d <= 0) break;
            zz += d;
        }
        if (k < 3) continue;
        const int otz = zz / 3 - 2;                  /* just in front of the body it comes from */
        if (otz <= 0 || otz >= 0x1000) continue;
        const int fade = 0x30 + 0x50 * fl[i].life / BLOOD_LIFE;
        Flat3 *prim = &prims[n++];
        RenderNativeTag *entry = &D_800B0E38.ordering[g_ActiveDrawSlot][otz];
        prim->tag.length = 4;
        prim->color = (u32)(fade * 0xC0 >> 7) | (u32)(fade * 0x10 >> 7) << 8 | 0x20u << 24;   /* flat, red */
        prim->xy0 = (u32)sxy[0], prim->xy1 = (u32)sxy[1], prim->xy2 = (u32)sxy[2];
        prim->tag.address = entry->address;
        entry->address = (uintptr_t)&prim->tag;
    }
}

/* ---- G's arms, drawn ---- */

/* The room's units and axes for a place in the battle (its own scale and origin where no room is held), y up
 * from the floor there and down in the room. G's arms live in them. */
static void to_room(const Foe *f, double x, double z, double up, int32_t out[3]) {
    double rx, rz;
    if (pe_re_stage_battle_point(1, x, z, &rx, &rz)) rx = x * f->per, rz = z * f->per;
    out[0] = (int32_t)lround(rx), out[1] = (int32_t)lround(-up * f->per), out[2] = (int32_t)lround(rz);
}
static void from_room(const Foe *f, const int32_t at[3], double out[3]) {
    if (pe_re_stage_battle_point(0, at[0], at[2], &out[0], &out[2])) out[0] = at[0] / f->per, out[2] = at[2] / f->per;
    out[1] = at[1] / f->per;
}
/* `rel` RE2 units from its root, in the field from where its root is: turned as PE turns its pack */
static void arm_out(const Foe *f, const double rel[3], double out[3]) {
    const double y = ((f->facing + f->pack->yaw) & 0xFFF) * 2 * PE_PI / 4096.0;
    out[0] = (cos(y) * rel[0] + sin(y) * rel[2]) / f->per;
    out[1] = rel[1] / f->per;
    out[2] = (-sin(y) * rel[0] + cos(y) * rel[2]) / f->per;
}

/* The arms share one pack, whose skin PE hangs stiffly on one bone. RE2 bends it, a pose for each arm, so an
 * arm's own is written over the pack's corners just before PE draws it; `rest` keeps them as built. */
static struct {
    PeEnemyPack *pack;
    PeEnemyVertex *rest;
} s_arm_skin;

static void arm_skin_off(void) {
    if (!s_arm_skin.rest) return;
    memcpy(s_arm_skin.pack->vertex, s_arm_skin.rest, (size_t)s_arm_skin.pack->vertices * sizeof *s_arm_skin.rest);
    free(s_arm_skin.rest);
    memset(&s_arm_skin, 0, sizeof s_arm_skin);
}
static void arm_skin_on(const PeEnemyPack *pack) {
    if (s_arm_skin.pack == pack) return;
    arm_skin_off();
    const size_t size = (size_t)pack->vertices * sizeof *pack->vertex;
    if (size && (s_arm_skin.rest = malloc(size)))
        memcpy(s_arm_skin.rest, pack->vertex, size), s_arm_skin.pack = (PeEnemyPack *)(uintptr_t)pack;
}

/* its corners as RE2 poses them, in the pack's frame; PE then turns them by its bone 0 on the clip's first
 * frame, so that is taken off first */
static void pose_arm(const Foe *f, const FieldActor *a) {
    PeEnemyPack *p = s_arm_skin.pack;
    const int idle = p ? p->role[PE_ANIM_IDLE] : -1;
    if (!p || p != f->pack || idle < 0 || f->per <= 0) return;
    const int16_t *d = p->anim[idle].data;
    const double x = d[3] * PE_PI / 2048, y = d[4] * PE_PI / 2048, z = d[5] * PE_PI / 2048;
    const double cx = cos(x), sx = sin(x), cy = cos(y), sy = sin(y), cz = cos(z), sz = sin(z);
    const double m[3][3] = {{cy * cz, -cy * sz, sy},
                            {cx * sz + sx * sy * cz, cx * cz - sx * sy * sz, -sx * cy},
                            {sx * sz - cx * sy * cz, sx * cz + cx * sy * sz, cx * cy}};
    const double yaw = ((f->facing + p->yaw) & 0xFFF) * 2 * PE_PI / 4096.0;
    double at[3], off[3];
    from_room(f, f->limb.pos, at);             /* the game may have stopped its actor short of there */
    at[0] -= a->pos_x / 65536.0, at[1] += f->lift, at[2] -= a->pos_z / 65536.0;
    off[0] = cos(yaw) * at[0] - sin(yaw) * at[2], off[1] = at[1], off[2] = sin(yaw) * at[0] + cos(yaw) * at[2];
    PeGArmJoint j[PE_G_ARM_JOINTS];
    pe_g_arm_joints(&f->limb, j);
    for (int i = 0; i < p->vertices; i++) {
        const PeEnemyVertex *r = &s_arm_skin.rest[i];
        const double rest[3] = {r->x * f->per, r->y * f->per, r->z * f->per};
        double to[3] = {0, 0, 0}, q[3];
        if (f->limb.size[0] > 0) pe_g_arm_skin(&f->limb, j, rest, to);
        for (int k = 0; k < 3; k++) q[k] = to[k] / f->per + off[k] - d[k];
        p->vertex[i] = (PeEnemyVertex){(int16_t)lround(m[0][0] * q[0] + m[1][0] * q[1] + m[2][0] * q[2] + p->bone[0].x),
                                       (int16_t)lround(m[0][1] * q[0] + m[1][1] * q[1] + m[2][1] * q[2] + p->bone[0].y),
                                       (int16_t)lround(m[0][2] * q[0] + m[1][2] * q[1] + m[2][2] * q[2] + p->bone[0].z),
                                       0, PE_ENEMY_NO_BONE};
    }
}

/* PE lights an enemy in greys only. An arm that darkens (Poly_rgb) has its colours put into what PE drew of it:
 * its triangles are those that came before the heads the drawing lists had until then. */
static struct {
    int on, slot;
    s32 frame;
    uint8_t rgb[3];
    uintptr_t head[0x1000];
} s_tint;
static void tint_begin(const Foe *f) {
    if (f->limb.size[0] <= 0 || (f->limb.rgb[0] == 0x80 && f->limb.rgb[1] == 0x80 && f->limb.rgb[2] == 0x80)) return;
    s_tint.on = 1, s_tint.slot = g_ActiveDrawSlot, s_tint.frame = g_BattleFrameCounter;
    memcpy(s_tint.rgb, f->limb.rgb, sizeof s_tint.rgb);
    for (int z = 0; z < 0x1000; z++) s_tint.head[z] = D_800B0E38.ordering[s_tint.slot][z].address;
}
static void tint_end(void) {
    if (!s_tint.on) return;
    s_tint.on = 0;
    if (s_tint.slot != g_ActiveDrawSlot || s_tint.frame != g_BattleFrameCounter) return;   /* that list is gone */
    for (int z = 0; z < 0x1000; z++) {
        uintptr_t at = D_800B0E38.ordering[s_tint.slot][z].address;
        for (int n = 0; at && at != s_tint.head[z] && n < PE_ENEMY_MAX_TRIANGLES; n++) {
            Flat3 *t = (Flat3 *)at;            /* a textured triangle starts as a flat one does: tag, colour */
            if (t->tag.length == 7 && t->color >> 24 == 0x24) {
                u32 c = 0x24u << 24;
                for (int k = 0; k < 3; k++) c |= ((t->color >> 8 * k & 0xFF) * s_tint.rgb[k] / 0x80) << 8 * k;
                t->color = c;
            }
            at = t->tag.address;
        }
    }
}
static int on_actors_drawn(void *ctx, void *user) { (void)ctx, (void)user; tint_end(); return 0; }

/* An imported enemy's actor is drawn: its flecks with it. Ours is the one standing nearest the actor. */
static int on_actor_render(void *ctx, void *user) {
    (void)user;
    PeHookActorDraw *d = ctx;
    const FieldActor *a = d ? d->actor : NULL;
    tint_end();
    if (!a || a->type_id != 0xEE) return 0;   /* PE's imported enemies' actor type */
    const double x = a->pos_x / 65536.0, z = a->pos_z / 65536.0;
    int best = -1;
    double near = 0;
    for (int i = 0; i < FOES; i++) {
        if (!s_foe[i].used && !s_foe[i].gone) continue;
        const double dist = hypot(s_foe[i].x - x, s_foe[i].z - z);
        if (dist <= s_foe[i].radius * 2 && (best < 0 || dist < near)) best = i, near = dist;
    }
    if (best >= 0) draw_flecks(best, (const GteMatrix *)d->view, x, a->pos_y / 65536.0, z);
    for (int i = 0; i < FOES; i++)
        if (s_foe[i].used && s_foe[i].habit == &k_g_arm && s_foe[i].actor == a && s_foe[i].pack) {
            pose_arm(&s_foe[i], a);
            tint_begin(&s_foe[i]);
            break;
        }
    return 0;   /* PE draws the body */
}

/* ---- attacks ---- */

static const PeBlow *blow_of(const Foe *f, int c) {
    if (!f->habit->blows) return NULL;
    const int move = f->pack->attack[c].move;
    if (move < 0) return c == 0 ? &f->habit->blows[0] : NULL;
    for (const PeBlow *b = f->habit->blows; b->move >= 0; b++)
        if (b->move == move) return b;
    return NULL;
}

/* How far attack clip `c` reaches (field units): its blow's own reach, else the habit's, else what
 * the importer measured */
static double attack_reach(const Foe *f, int c) {
    const PeBlow *b = blow_of(f, c);
    if (b && b->reach) return b->reach / f->per;
    if (f->habit->reach) return f->habit->reach / f->per;
    return f->pack->attack[c].range ? f->pack->attack[c].range : f->pack->radius * 4;
}

/* ... and from how far it may start: a clip that travels starts that much further out */
static double attack_start_reach(const Foe *f, int c) {
    const PeBlow *b = blow_of(f, c);
    const double reach = attack_reach(f, c);
    if (f->habit->reach || (b && b->reach)) return reach;
    const PeEnemyAttack *atk = &f->pack->attack[c];
    const PeEnemyAnim *an = atk->anim >= 0 ? &f->pack->anim[atk->anim] : NULL;
    double advance = 0;
    if (an && an->travel && an->frames > 0) {
        const int k = atk->hit >= 0 && atk->hit < an->frames ? atk->hit : an->frames - 1;
        advance = hypot(an->travel[3 * k], an->travel[3 * k + 2]);
    }
    return fmax(f->pack->radius, reach + advance);
}

static int blow_window_now(const Foe *f, const PeBlow *b, int count) {
    if (f->anim < 0) return 0;
    const int hit = f->attack >= 1 && f->attack <= f->pack->attacks ? f->pack->attack[f->attack - 1].hit : -1;
    return pe_blow_window(b, &f->pack->anim[f->anim], (int)f->frame, count, hit);
}

/* Whether blow `b` lands now, by its own test (PeBlow.test), on RE2 frame `count` of its clip */
static int blow_test(Foe *f, const PeBlow *b, int count) {
    const double dist = s_v->aya_dist, ax = s_v->aya_x, az = s_v->aya_z, bx = s_v->x, bz = s_v->z;
    const int parts[2] = {b->part, b->part2};
    int hit = 0;
    if (b->test == PE_TEST_TOUCH)
        return !f->blow_done && life200() > 0 && blow_window_now(f, b, count) && dist * f->per < b->near &&
               abs(s_v->aya_bearing) <= b->cone;
    if (b->test == PE_TEST_BODY) return !f->blow_done && life200() > 0 && blow_window_now(f, b, count) && f->touched;
    for (int i = 0; i < 2 && (i == 0 || b->part2); i++) {
        double (*at)[2] = f->part_at[i], here[2];
        if (part_xz(f, parts[i], 0, here)) return 0;
        memmove(at[1], at[0], 3 * sizeof at[0]);
        memcpy(at[0], here, sizeof here);
        if (b->behind > f->part_frames) continue;   /* not that long in it yet */
        const double *now = at[b->behind], *old = f->part_frames > b->behind ? at[b->behind + 1] : now;
        if (hit || f->blow_done || life200() <= 0 || !blow_window_now(f, b, count)) continue;
        if (b->test == PE_TEST_NEAR) {
            hit = hypot(now[0] - ax, now[1] - az) * f->per <= (i && b->near2 ? b->near2 : b->near);
            continue;
        }
        const double reach = (hypot(now[0] - bx, now[1] - bz) + hypot(old[0] - bx, old[1] - bz)) * f->per + 500 +
                             (double)b->width * PE_RE2_PLAYER_WIDTH;
        if (dist * f->per >= reach / 2) continue;
        int d0 = dir_xz(bx, bz, old[0], old[1]), d1 = dir_xz(bx, bz, now[0], now[1]);
        if (d1 < d0) { const int t = d0; d0 = d1; d1 = t; }
        d1 = (d1 - d0) & 0xFFF;
        if (d1 >= 0x800) d0 = d1 + d0 - 0x1000, d1 = 0x1000 - d1;
        d0 -= b->near;
        d1 += b->near * 2;
        const int d2 = (dir_xz(bx, bz, ax, az) - d0) & 0xFFF;
        hit = d2 > 0 && d2 < d1;
    }
    f->part_frames++;
    return hit;
}

/* Whether blow `b` may start by its own gates: Aya within its face (else the habit's `cone`), reeling
 * or not as its `when` asks (reeling: the battle shows her struck), and its `every` count run out or
 * her life below its `low` */
static int blow_may_start(const Foe *f, const PeBlow *b, int diff, int cone, int life) {
    if (!b) return abs(diff) < cone;
    if (b->face ? abs(diff) > b->face : abs(diff) >= cone) return 0;
    const int reeling = s_re.state == PE_RE_PLAYER_STRUCK;
    if (b->when == PE_WHEN_REELING && !reeling) return 0;
    if (b->when == PE_WHEN_STEADY && (reeling || s_re.state == PE_RE_PLAYER_HELD)) return 0;
    if (b->every && f->every_left > 0 && !(b->low && life < b->low)) return 0;
    return 1;
}

static void blow_started(Foe *f, const PeBlow *b) {
    if (b && b->every) f->every_left = b->every + (int)(rnd() * (b->every_spread + 1));
    else if (f->every_left > 0) f->every_left--;
}

static void begin_attack(Foe *f, int attack, int anim, const PeBlow *b, int move) {
    blow_started(f, b);
    f->state = ST_ATTACK, f->attack = attack, f->blow = b, f->move = move;
    f->blow_done = 0, f->part_frames = 0;
    f->attacks_started++;
    restart(f, anim, 0);
    s_ctl->spend_turn(s_cur);
}

/* Starts RE2 move `move`: its attack clip, else the named clip its blow gives. 1 if it could. */
static int start_move(Foe *f, int move) {
    const PeBlow *b = f->habit->blows;
    int c;
    while (b && b->move >= 0 && b->move != move) b++;
    if (!b || b->move < 0) return 0;
    for (c = 0; c < f->pack->attacks && f->pack->attack[c].move != move; ++c) {}
    if (c < f->pack->attacks) begin_attack(f, c + 1, f->pack->attack[c].anim, b, move);
    else if (b->clip && pack_anim(f->pack, b->clip) >= 0) begin_attack(f, ATTACK_NAMED, pack_anim(f->pack, b->clip), b, move);
    else return 0;
    pe_mod_log(MOD_ID, "battle: %s uses its move %d", f->pack->name, move);
    return 1;
}

/* ---- holds ---- */

static int grab_busy(const Foe *f) {
    if (!f->habit->hold || f->habit->cling) return 0;
    for (int i = 0; i < FOES; i++)
        if (&s_foe[i] != f && s_foe[i].used && s_foe[i].holding && s_foe[i].habit && !s_foe[i].habit->cling) return 1;
    return 0;
}

static int clinging(void) {
    int n = 0;
    for (int i = 0; i < FOES; i++) n += s_foe[i].used && s_foe[i].holding && s_foe[i].habit && s_foe[i].habit->cling;
    return n;
}
static int s_cling_time;             /* EM29.C's Hold_time */

/* A landed hold: she is held in front of it (a clinging one leaves her where she stands) */
static void start_hold(Foe *f) {
    const PeHabit *h = f->habit;
    if (f->dmg.no_hold || grab_busy(f)) return;
    if (!h->cling && s_ctl->hold(s_cur, f->pack->radius * 1.6)) return;   /* another holds her */
    f->hold = h->hold + (h->hold_spread ? (int)(rnd() * (h->hold_spread + 1)) : 0);
    f->holding = 1, f->hold_frame = 0;
    if (!h->cling) land(f, -1, 0, 1);                         /* the grab itself takes no life */
    else if (s_cling_time >= 226) land(f, PE_BLOW_KILLS, 0, 1);   /* three held her too long */
    if (f->anim >= 0) restart(f, f->anim, 1);                 /* its attack clip goes round while it holds */
    pe_mod_log(MOD_ID, "battle: %s holds Aya", f->pack->name);
}

static void let_go(Foe *f) {
    if (!f->habit->cling) s_ctl->hold(s_cur, 0);
    f->holding = 0;
    idle(f);
}

/* Holding her: it bites on the habit's frame of each round of its attack clip, or on its own schedule;
 * the hold's timer falls each frame, and more on a frame she presses a key that counts */
static void step_hold(Foe *f) {
    const PeHabit *h = f->habit;
    if (s_v->aya_hp <= 0 || f->hold < 0 || (h->hold_max && f->hold_frame >= h->hold_max)) {
        if (s_v->aya_hp > 0 && f->hold < 0 && f->dmg_prof) {
            uint32_t new_parts = 0;
            const uint32_t torn = pe_enemy_damage_break_free(f->dmg_prof, &f->dmg, (unsigned)(rnd() * 100), &new_parts);
            if (torn) {
                if (new_parts) pe_re_shape_pack_fold((PeEnemyPack *)(uintptr_t)f->pack, new_parts);
                if (!blood(f)) bleed(f, f->habit->bleed + 4);
                pe_mod_log(MOD_ID, "battle: %s lost an arm as Aya broke free", f->pack->name);
            }
        }
        let_go(f);
        return;
    }
    if (h->cling) s_cling_time = clinging() >= 3 ? s_cling_time + 1 : 0;
    double bite = h->bite_frame * f->pack->fps / 30.0;
    if (f->attack > 0 && f->attack <= f->pack->attacks) bite = f->pack->attack[f->attack - 1].hit;
    const int crossed = h->bite_every ? f->hold_frame >= h->bite_first && (f->hold_frame - h->bite_first) % h->bite_every == 0 :
                        f->frame < f->prev_frame ? bite > f->prev_frame || bite <= f->frame :
                        bite > f->prev_frame && bite <= f->frame;
    if (h->bite_damage && crossed) land(f, h->bite_damage, 0, 1);
    const uint32_t keys = h->hold_keys == PE_KEYS_ANY ? 0xFFFFFFFFu : PE_PAD_GACHA;
    f->hold -= h->hold_fall + ((g_FieldPadPressed & keys) ? h->hold_press : 0);
    f->hold_frame++;
}

/* ---- flinches ---- */

/* The RE2 weapon number of the gun in Aya's hand: an RE2 gun is its own; of Aya's own guns her
 * shotguns count as RE2's shotgun (7), her launchers as its grenade launcher (9), the rest its handgun */
static int re2_weapon(void) {
    const ItemDataRecord *gun = Inv_EquippedWeaponRecord();
    const PeRePlayApi *api = re_api();
    if (gun && api && api->struct_size >= offsetof(PeRePlayApi, weapon_item) + sizeof api->weapon_item && api->weapon_item) {
        const int item = api->weapon_item(gun);
        if (item > 0 && item < 20) return item;
    }
    return gun && gun->kind == 2 ? 7 : gun && gun->kind == 5 ? 9 : 2;
}

/* A hit that took life: the clip it flinches with, or -1. Counts the hit for a PE_FLINCH_COUNT habit
 * even when it then can't flinch. */
static int flinch(Foe *f) {
    const PeHabit *h = f->habit;
    const PeEnemyPack *pack = f->pack;
    const int hurt = pack->role[PE_ANIM_HURT];
    const int back = pack_anim(pack, "hurt_back"), alt = pack_anim(pack, "hurt_alt");
    const double alt_chance = h->flinch_alt16 / 16.0;
    if (h->flinch == PE_FLINCH_NONE) return -1;
    if (h->flinch == PE_FLINCH_WEAPON) {
        const int k = h->flinch_by_weapon[re2_weapon()];
        if (!k) return -1;
        if (k == 1) return alt >= 0 ? alt : hurt;
    }
    if (h->flinch == PE_FLINCH_COUNT) {
        const int cap = s_v->hp_max;
        const int low = h->flinch_low > 0 && cap > 0 && (long long)s_v->hp * h->flinch_life < (long long)h->flinch_low * cap;
        const unsigned char *add = low && h->flinch_add_low ? h->flinch_add_low : h->flinch_add;
        const int w = re2_weapon();
        if (low && h->flinch_low_force && !f->flinch_low_done) f->flinch_low_done = 1, f->flinch_count = 50;
        f->flinch_count += w >= 1 && w <= 18 ? add[w - 1] : 0;
        if (f->flinch_timer <= 0) f->flinch_timer = h->flinch_decay;
        if (f->flinch_count < h->flinch_need) return -1;
        f->flinch_count = 0;
        if (low && h->flinch_low_alt) return alt >= 0 ? alt : hurt;
    }
    if (alt >= 0 && h->flinch_alt_any && rnd() < alt_chance) return alt;
    if (abs(s_v->aya_bearing) > 0x400) {
        if (back >= 0) return back;
    } else if (alt >= 0 && rnd() < (h->flinch_alt16 ? alt_chance : 0.5)) {
        return alt;
    }
    return hurt;
}

static void step_flinch_count(Foe *f) {
    const PeHabit *h = f->habit;
    if (h->flinch != PE_FLINCH_COUNT || !h->flinch_decay || !f->flinch_count) return;
    if (--f->flinch_timer <= 0) f->flinch_count--, f->flinch_timer = h->flinch_decay;
}

/* ---- leaps ---- */

static int leap_start(Foe *f) {
    const PeLeap *l = f->habit->leap;
    const PeJump *j = f->habit->jump;
    if (!l || !j || f->leap_rest > 0 || f->perch_no_leap) return 0;
    const double re2 = s_v->aya_dist * f->per;
    const int off = abs(s_v->aya_bearing);
    int k = 0;
    while (l[k].least && !(re2 >= l[k].least && re2 < l[k].most && off >= l[k].cone_lo && off < l[k].cone_hi)) k++;
    if (!l[k].least) { f->leap_rolled = 0; return 0; }
    if (f->leap_rolled == k + 1 || pack_anim(f->pack, pe_jump_clip_name(PE_JUMP_AIR)) < 0) return 0;
    f->leap_rolled = k + 1;
    if ((int)(rnd() * 8) >= (life200() >= l[k].split ? l[k].chance8 : l[k].chance8_low)) return 0;
    const int start = pack_anim(f->pack, pe_jump_clip_name(PE_JUMP_WINDUP));
    f->state = ST_LEAP;
    if (pe_jump_start(j, &f->jump, start >= 0, re2, rnd()) == PE_JUMP_PLAY_AIR)
        restart(f, pack_anim(f->pack, pe_jump_clip_name(PE_JUMP_AIR)), 0);
    else
        restart(f, start, 0);
    s_ctl->spend_turn(s_cur);
    pe_mod_log(MOD_ID, "battle: %s leaps", f->pack->name);
    return 1;
}

static int bite_reaches(Foe *f, const PeJumpBite *b) {
    if (life200() <= 0) return 0;
    if (b->test == PE_JUMP_TEST_PART) {
        double p[2];
        if (part_xz(f, b->part, b->out, p)) return 0;
        return hypot(p[0] - s_v->aya_x, p[1] - s_v->aya_z) * f->per < b->near;
    }
    return s_v->aya_bearing >= b->cone_lo && s_v->aya_bearing < b->cone_hi && s_v->aya_dist * f->per < b->near;
}

static void step_leap(Foe *f) {
    const PeJump *j = f->habit->jump;
    const PeEnemyPack *pack = f->pack;
    const int air = pack_anim(pack, pe_jump_clip_name(PE_JUMP_AIR));
    int play_clip = pe_jump_step(j, &f->jump, (int)(f->frame * 30.0 / pack->fps), s_v->clip_done, s_v->aya_dist * f->per, rnd());
    int clip = -1;
    if (play_clip == PE_JUMP_PLAY_AIR) clip = air;
    else if (play_clip == PE_JUMP_PLAY_FALL && (clip = pack_anim(pack, pe_jump_clip_name(PE_JUMP_FALL))) < 0) clip = air;
    else if (play_clip == PE_JUMP_PLAY_LAND && (clip = pack_anim(pack, pe_jump_clip_name(PE_JUMP_LAND))) < 0) {
        f->jump.phase = PE_JUMP_DONE;
        play_clip = PE_JUMP_PLAY_IDLE;
    }
    if (clip >= 0) restart(f, clip, 0);
    turn_by(f, want_facing(), f->jump.phase == PE_JUMP_WINDUP ? j->windup_turn : j->air_turn);
    if (f->jump.phase == PE_JUMP_FALL && j->hold_frame >= 0 && air >= 0 && f->anim == air && pack->anim[air].frames > 0) {
        const double at = j->hold_frame * pack->fps / 30.0;
        s_ctl->set_frame(s_cur, at < pack->anim[air].frames - 1 ? at : pack->anim[air].frames - 1);
    }
    if (f->jump.moved) step_along(f, f->jump.moved / f->per);
    s_ctl->set_lift(s_cur, f->jump.rise > 0 ? (int)lround(f->jump.rise / f->per) : 0);
    if (clip < 0) {
        const int k = pe_jump_bite_open(j, &f->jump, (int)(f->frame * 30.0 / pack->fps));
        if (k >= 0 && bite_reaches(f, &j->bite[k])) {
            pe_jump_bit(&f->jump, k);
            f->move = j->bite[k].move;
            land(f, pe_jump_bite_damage(&j->bite[k], life200()), j->bite[k].floor, 1);
        }
    }
    if (play_clip == PE_JUMP_PLAY_IDLE) {
        s_ctl->set_lift(s_cur, 0);
        f->leap_rest = j->rest;
        idle(f);
    }
}

/* EM34.C Em34_mv02: upright G4 can switch to the opposite claw mid-swing when Aya shifts side. */
static int pe_g4_upright_during(Foe *f, int move, int count, int dist, int bearing, int life) {
    (void)life;
    if (f->memo || count < 12 || count > 22 || dist > 4000 || abs(bearing) > 0x200) return PE_GO_ON;
    if (move == 3 && (bearing < -0x40 || dist < 2500)) { f->memo = 1; return 4; }
    if (move == 4 && bearing > 0x40) { f->memo = 1; return 3; }
    return PE_GO_ON;
}
static void pe_g4_upright_ended(Foe *f, int move) { (void)move; f->memo = 0; }

/* ---- RE2's own choices: Mr. X and the Super Tyrant ---- */

enum { X_PUNCH, X_LONG, X_SWING, X_GRAB };
static int pe_mr_x_choose(Foe *f, int dist, int bearing, int life) {
    const int b = abs(bearing);
    if (life < 0x33 && !f->wait[X_GRAB] && b < 0x2AA && dist < 0x898) return 2;
    if (f->wait[X_PUNCH] && !f->wait[X_SWING] && b < 0x2AA && dist < 0x898) return 12;
    if (life >= 0x29) {
        if (!f->wait[X_PUNCH] && dist < 0x898 && b < 0x320 && (b >= 0x24 || dist < 0x640)) return bearing > 0 ? 6 : 7;
    } else if (!f->wait[X_PUNCH] && dist < 0x7D0 && b < 0x1F4) {
        return bearing > 0 ? 6 : 7;
    }
    if (!f->wait[X_LONG] && life > 0x50 && (int)(rnd() * 32) == 8 && dist > 0xC80 && dist < 0xE74 &&
        b < 0xC8) {
        f->wait[X_LONG] = 200;
        return 3;
    }
    return -1;
}

/* Em2a_att_c: on its frames 1 to 0x33 he gives the swing up when Aya is 0x353 or more off his facing or
 * 0x1069 or further away, and tries again 30 frames later at the soonest */
static int pe_mr_x_during(Foe *f, int move, int count, int dist, int bearing, int life) {
    (void)life;
    if (move == 2 && count && count < 0x34 && (abs(bearing) >= 0x353 || dist >= 0x1069)) {
        f->wait[X_GRAB] = 30;
        return PE_STOP;
    }
    return PE_GO_ON;
}

static void pe_mr_x_ended(Foe *f, int move) {
    if (move == 6 || move == 7) f->wait[X_PUNCH] = 0x23;
    if (move == 12) f->wait[X_SWING] = 50;
}

/* Em28_mv01_br: the swipe with her within 0x338 of its facing, unless she is reeling; wait[0] its At_timer */
static int pe_g_adult_choose(Foe *f, int dist, int bearing, int life) {
    (void)life;
    if (abs(bearing) < 0x338 && dist < 3500 && !f->wait[0] && s_re.state != PE_RE_PLAYER_STRUCK) {
        f->memo = bearing < 0 ? 1 : -1;
        return 4;
    }
    return -1;
}

/* Em28_mv03: frames 6 to 29 it turns to her by 8, and gives the swipe up with her past 4500 or 0x4C8 off
 * its facing; all along it brings whichever side Aya is on, 0x200 round, to her by 4, and by 32 more as it lands */
static int pe_g_adult_during(Foe *f, int move, int count, int dist, int bearing, int life) {
    (void)move, (void)life;
    if (count > 5 && count < 30) {
        turn_by(f, want_facing(), 8);
        if (dist > 4500 || abs(bearing) > 0x4C8) return PE_STOP;
    }
    const int side = f->memo ? f->memo : -1;
    turn_by(f, want_facing() + side * 0x200, count >= 54 && count < 76 ? 36 : 4);
    return PE_GO_ON;
}

/* The clip turns its body a quarter round: it faces that way after it */
static void pe_g_adult_ended(Foe *f, int move) {
    (void)move;
    f->wait[0] = 15;
    const int side = f->memo ? f->memo : -1;
    if (s_v->clip_done) f->facing = (f->facing - side * 0x400) & 0xFFF, s_ctl->face(s_cur, f->facing);
}

/* Em28_mv02: it turns about, on move 8, unless its pack hasn't the clip */
static int g_adult_about(Foe *f) {
    int c = 0;
    while (c < f->pack->attacks && f->pack->attack[c].move != 8) c++;
    if (c == f->pack->attacks) return 0;
    f->state = ST_ABOUT, f->aside = 0;
    restart(f, f->pack->attack[c].anim, 0);
    pe_mod_log(MOD_ID, "battle: %s turns about", f->pack->name);
    return 1;
}

/* Em28_mv09, and what comes before its other choices in Em28_mv01_br: with Aya within 2000 and 0x338 of
 * its facing it walks backwards, 10 a frame and without turning, for 130 to 161 frames or until she is
 * past 3500. It may swipe in the last 30 of them, and turns about with her behind it for long enough
 * (Em28_mv09_br). `may`: an attack may start now. 1 while it does this, 2 as it starts a swipe. */
static int g_adult_back_off(Foe *f, int may) {
    const PeEnemyPack *pack = f->pack;
    const int dist = (int)(s_v->aya_dist * f->per), b = abs(s_v->aya_bearing), walk = pack->role[PE_ANIM_WALK];
    if (f->state == ST_ABOUT) {
        if (s_v->clip_done) {
            f->facing = (f->facing + 0x800) & 0xFFF, s_ctl->face(s_cur, f->facing);
            f->state = ST_IDLE;
            return 1;
        }
        turn_by(f, want_facing() + 0x800, 32);
        step_travel(f);
        return 1;
    }
    if (f->state != ST_BACK_OFF) {
        if (walk < 0 || b >= 0x338 || dist >= 2000) return 0;
        f->state = ST_BACK_OFF, f->back_left = 130 + (int)(rnd() * 32), f->back_count = 0;
        restart(f, walk, 1);
        pe_mod_log(MOD_ID, "battle: %s backs off (Aya at %d)", pack->name, dist);
    } else {
        if (b >= 0x400) f->aside += 2;
        if (dist > 3500) {
            f->state = ST_IDLE;
            return 0;
        }
        if (may && f->back_left < 30 && pe_g_adult_choose(f, dist, s_v->aya_bearing, life200()) == 4 && start_move(f, 4))
            return 2;
        if (b >= 0x5F4 && dist < 5000 && f->aside > 90 && g_adult_about(f)) return 1;
    }
    const int frames = pack->anim[walk].frames, at = (int)(f->back_count++ * pack->fps / 30.0) % frames;
    s_ctl->set_frame(s_cur, frames - 1 - at);
    step_along(f, -10 / f->per);
    if (f->back_left-- <= 0) f->state = ST_IDLE;   /* next frame it chooses again */
    return 1;
}

/* Em28_mv01: it never stands still. It walks as its clip does, turning by up to 8 a frame where the clip
 * moves 11 or more and 16 where it moves 16 or more, and turns about once she has been to its side or
 * behind it for 60 frames. Not here: it hurries by 50 a frame while RE2's camera doesn't show it. */
static void g_adult_walk(Foe *f) {
    const int walk = f->pack->role[PE_ANIM_WALK], b = abs(s_v->aya_bearing);
    if (walk < 0) { f->state = ST_IDLE; return; }
    if (b >= 0x400) f->aside++;
    if (b >= 0x4C8 && s_v->aya_dist * f->per < 6000 && f->aside > 60 && g_adult_about(f)) return;
    if (f->state != ST_WALK) restart(f, walk, 1);   /* from its first frame after anything else */
    f->state = ST_WALK;
    const PeEnemyAnim *an = &f->pack->anim[walk];
    const int k = (int)f->frame, a = k > 2 ? k - 2 : 0, z = k + 2 < an->frames ? k + 2 : an->frames - 1;
    if (k < f->travel_at) f->travel_at = -1;   /* the clip went round */
    if (an->travel && a < z) {   /* over a few frames: the pack keeps travel in whole units */
        const double step = hypot(an->travel[3 * z] - an->travel[3 * a], an->travel[3 * z + 2] - an->travel[3 * a + 2]) *
                            f->per / (z - a);
        turn_by(f, want_facing(), step >= 16 ? 16 : step >= 11 ? 8 : 0);
    }
    step_travel(f);
}

/* EM2B.C Em2b_walk, as the Super Tyrant chooses each frame: wait[0] its pause after a blow (At_wait, read
 * as a signed byte), `tally` the frames since it last hit Aya or was hit (Escape_cnt), `memo` her bearing
 * the frame before (Old_dir, read back as a signed byte as RE2 does). */
static int pe_tyrant_choose(Foe *f, int dist, int bearing, int life) {
    const int b = abs(bearing), old = (signed char)(f->memo & 0xFF);
    int near, far;
    f->memo = bearing;
    if (f->tally > 220 && b < 300 && dist > 3500) {
        f->tally = 0;
        return 8;
    }
    if ((signed char)f->wait[0]) return -1;
    near = (int)(rnd() * 64) == 1 ? 0xA28 : 0x8FC;
    if (life < 81) near = 0x76C;
    if (dist < near) {
        if (life < 41) return 4;
        if (b < 400) {
            if (old < bearing && (int)(rnd() * 4) < 3) return 4;
            return bearing < 140 && (int)(rnd() * 4) < 3 ? 2 : 4;
        }
    }
    far = (int)(rnd() * 64) == 0x17 ? 0x157C : 0x1964;
    return far < dist && dist < 7500 && b < 300 ? 8 : -1;
}

/* Em2a_att_t: a swing that landed goes on into the second (move 9) at frame 20 when Aya is from -150 to
 * 300 off its facing and within 1800; att_t2 ends at frame 15 with a pause of 30. att_w ends early on
 * frames 10 to 12 when she has more than 80 and is beyond 2900, and at 30 when it hasn't landed. The dash
 * turns toward her by up to 0x40 a frame before its frame 20 (0x10 after) and goes straight to its blow
 * (frame 27) once she is 700 or more off its facing. */


static int pe_tyrant_during(Foe *f, int move, int count, int dist, int bearing, int life) {
    if (move == 2 && count == 20 && f->blow_done && life > 0 && bearing > -150 && bearing < 300 && dist < 1800)
        return 9;
    if (move == 9 && count >= 15) {
        f->wait[0] = 30;
        return PE_STOP;
    }
    if (move == 4 && ((life > 80 && count >= 10 && count < 13 && dist > 2900) || (count >= 30 && !f->blow_done)))
        return PE_STOP;
    if (move == 8 && count < 27) {
        if (bearing >= 700 || bearing < -700) {
            const double at = 27 * f->pack->fps / 30.0;
            s_ctl->set_frame(s_cur, at);
            f->frame = at, f->travel_at = (int)at;
        } else if (count < 20) {
            turn_by(f, want_facing(), 0x30);
        }
    }
    return PE_GO_ON;
}

static void pe_tyrant_landed(Foe *f, int move) {
    f->tally = 0;
    if (move == 2) f->wait[0] = 30;
    if (move == 4) f->wait[0] = 48;
}

/* ---- the frame ---- */

/* The attack under way, a frame: its blow's test, its turn, its habit's own rule. 1 while it goes on. */
static int step_attack(Foe *f) {
    const PeEnemyPack *pack = f->pack;
    const PeEnemyAttack *atk = f->attack >= 1 && f->attack <= pack->attacks ? &pack->attack[f->attack - 1] : NULL;
    const PeBlow *bl = f->blow;
    const int count = (int)(f->frame * 30.0 / pack->fps);   /* RE2's Move_cnt */
    int done = s_v->clip_done;
    if (bl && bl->test != PE_TEST_CLIP) {
        if (blow_test(f, bl, count)) {
            f->blow_done = 1;
            if (f->habit->hold && bl->hold && !f->dmg.no_hold) start_hold(f);
            else hit_with(f, atk ? atk->power : 1);
            if (f->habit->landed) f->habit->landed(f, bl->move);
        }
    } else if (atk && !f->blow_done && f->frame >= atk->hit) {
        f->blow_done = 1;
        if (s_v->aya_hp > 0 && s_v->aya_dist <= attack_reach(f, f->attack - 1) * 1.15 && abs(s_v->aya_bearing) < 0x300) {
            /* a hold (every blow of a habit without a list, else the blows marked): its bites take the
             * life, not the grab; a legless crawling zombie bites her ankle for 5 */
            if (f->dmg.crawling && f->habit == &k_zombie) land(f, 5, 0, 1);
            else if (f->habit->hold && !f->dmg.no_hold && (!f->habit->blows || (bl && bl->hold))) start_hold(f);
            else hit_with(f, atk->power);
        }
    }
    if (f->holding) return 1;
    if (bl && bl->turn) turn_by(f, want_facing(), bl->turn);
    if (f->habit->during) {
        const int next = f->habit->during(f, f->move, count, (int)(s_v->aya_dist * f->per), s_v->aya_bearing, life200());
        if (next == PE_STOP) done = 1;
        else if (next >= 0) {
            if (f->habit->ended) f->habit->ended(f, f->move);
            if (start_move(f, next)) return 1;
            done = 1;
        }
    }
    if (!done) return 1;
    if (f->habit->ended) f->habit->ended(f, f->move);
    idle(f);
    return 0;
}

/* Its next attack, its time bar full: its own RE2 choice where its habit has one (and the pack knows
 * its clips' moves), else its clips in turn within reach, else its clipless attack. 1 if it started one. */
static int choose_attack(Foe *f) {
    const PeEnemyPack *pack = f->pack;
    const int diff = s_v->aya_bearing, life = life200();
    const double dist = s_v->aya_dist;
    if (s_v->aya_hp <= 0) return 0;
    if (leap_start(f)) return 1;
    if (f->habit->choose && pack->attacks && pack->attack[0].move >= 0) {
        const int move = f->habit->choose(f, (int)(dist * f->per), diff, life);
        return move >= 0 && start_move(f, move);
    }
    if (pack->attacks) {
        const int cone = f->habit->cone ? f->habit->cone : 0x200;
        const PeBlow *named[PE_ENEMY_MAX_ANIMS];
        int nn = 0;
        for (const PeBlow *b = f->habit->blows; b && b->move >= 0 && nn < PE_ENEMY_MAX_ANIMS; b++) {
            int c = 0;
            while (c < pack->attacks && pack->attack[c].move != b->move) c++;
            if (b->clip && b->reach && c == pack->attacks && pack_anim(pack, b->clip) >= 0) named[nn++] = b;
        }
        const int n = pack->attacks + nn;
        /* a blow kept for while she reels is tried first, as RE2 turns to it whatever else it was doing */
        for (int k = 0; k < 2 * n; ++k) {
            const int c = (f->attacks_started + k) % n;
            const PeBlow *b = c < pack->attacks ? blow_of(f, c) : named[c - pack->attacks];
            if (f->habit->blows && !b) continue;   /* a clip RE2's move isn't known for */
            if (k < n && (!b || b->when != PE_WHEN_REELING)) continue;
            if (!blow_may_start(f, b, diff, cone, life)) continue;
            const double least = b && b->least ? b->least / f->per : 0;
            const double reach = c < pack->attacks ? attack_start_reach(f, c) : b->reach / f->per;
            if (dist > reach || dist < least) continue;
            if (c >= pack->attacks) {
                if (start_move(f, b->move)) return 1;
                continue;
            }
            begin_attack(f, c + 1, pack->attack[c].anim, b, b ? b->move : pack->attack[c].move);
            return 1;
        }
    }
    const PeStill *st = &f->habit->still;
    if (st->reach && abs(diff) <= st->cone && dist * f->per <= st->reach && dist * f->per >= st->least &&
        pack->role[PE_ANIM_IDLE] >= 0) {
        if (f->habit->mouth && f->shape.on) {              /* Em37_K_mv00: its rest over (Kuchi_at_timer) */
            if (f->mouth_rest) return 0;
            pe_re2_shape_g5_bite(&f->shaping), f->bite = PE_RE2_G5_REARS;
        }
        f->state = ST_STILL, f->blow_done = 0;
        restart(f, pack->role[PE_ANIM_IDLE], f->bite != PE_RE2_G5_SWAYS);
        s_ctl->spend_turn(s_cur);
        return 1;
    }
    return 0;
}

/* Its clipless attack: it lands half way through its still clip, or, with a mouth that reaches out
 * (Em37_K_mv01), on the first frame of its reach that finds her, with its cry as the reach ends */
static int step_still(Foe *f) {
    const PeStill *st = &f->habit->still;
    const PeEnemyAnim *an = &f->pack->anim[f->anim];
    const int mouth = f->habit->mouth && f->shape.on, reaches = mouth && f->bite == PE_RE2_G5_REACHES;
    if (mouth && f->bite == PE_RE2_G5_SHAKES && !f->cried) f->cried = 1, s_ctl->sound(s_cur, f->pack->attack_sound);
    if (!f->blow_done && (mouth ? reaches : f->frame >= (an->frames - 1) / 2.0)) {
        if (!mouth) f->blow_done = 1, s_ctl->sound(s_cur, f->pack->attack_sound);   /* no clip to carry its cue */
        if (s_v->aya_hp > 0 && s_v->aya_dist * f->per <= st->land && abs(s_v->aya_bearing) <= st->cone) {
            f->blow_done = 1;
            f->own_blow = (PeBlow){0, st->damage, st->poison, 0, 0};
            f->blow = &f->own_blow;
            hit_with(f, 1);
        }
    }
    if (mouth ? f->bite != PE_RE2_G5_SWAYS : !s_v->clip_done) return 1;
    f->cried = 0;
    idle(f);
    return 0;
}

/* A step forward, else one of two short diagonals, that keeps it out of the other foes' way. The
 * spacing is at most `stop`, the distance it stops at: at that spacing six can ring Aya, so wide bodies
 * can't box each other out of reach. One that gives birth doesn't count its young. 1 if it stepped. */
static int walk_clear(Foe *f, double step, double stop) {
    const double ang = f->facing * 2 * PE_PI / 4096.0, dx = sin(ang) * step, dz = cos(ang) * step;
    for (int side = 0; side < 3; ++side) {
        const double turn = !side ? 0 : (side == 1 ? 0.8 : -0.8);
        const double sx = side ? 0.6 * dx - turn * dz : dx;
        const double sz = side ? 0.6 * dz + turn * dx : dz;
        int clear = 1;
        for (int i = 0; i < FOES && clear; ++i) {
            const Foe *o = &s_foe[i];
            if (o == f || !o->used || o->lift) continue;
            if (f->habit->young && o->kind == f->habit->young) continue;
            double gap = f->pack->radius + o->pack->radius;
            if (stop > 0 && gap > stop) gap = stop;
            clear = pe_crowd_clear(s_v->x, s_v->z, sx, sz, o->x, o->z, gap);
        }
        if (!clear) continue;
        go(sx, sz);
        return 1;
    }
    return 0;
}

/* Walks to Aya, stopping a little inside its shortest reach */
static void walk(Foe *f) {
    const PeEnemyPack *pack = f->pack;
    double reach = 0;
    for (int k = 0; k < pack->attacks; ++k) {
        if (f->habit->blows && !blow_of(f, k)) continue;
        const double r = attack_start_reach(f, k);
        if (!reach || r < reach) reach = r;
    }
    if (!reach && f->habit->still.reach) reach = f->habit->still.reach / f->per;
    if (!reach) reach = pack->radius * 3;
    if (f->habit->walk_to) reach = f->habit->walk_to / f->per;
    const int moving = f->state == ST_WALK;   /* it starts a little further out than it stops */
    const double dist = s_v->aya_dist;
    if (s_v->aya_hp > 0 && dist > reach * (moving ? 0.8 : 0.9) && dist - reach * 0.8 >= 1.0 && abs(s_v->aya_bearing) < 0x400) {
        const PeRePlayApi *api = re_api();
        const double own = s_v->slot >= 0 && api && api->enemy_walk_speed ? api->enemy_walk_speed((uint8_t)s_v->slot) / f->per : 0;
        const double scale = f->dmg.speed_scale_pct ? f->dmg.speed_scale_pct / 100.0 : 1.0;
        const double pscale = f->perch_walk_pct && f->perch_walk_pct < 100 ? f->perch_walk_pct / 100.0 : 1.0;
        const double speed = (own > 0 ? own : pack->speed) * scale * pscale;
        const double left = dist - reach * 0.8;
        if (speed > 0 && walk_clear(f, speed < left ? speed : left, reach * 0.8)) {
            f->state = ST_WALK;
            const int crawl = f->dmg.crawling ? pack_anim(pack, "crawl") : -1;
            const int anim = crawl >= 0 ? crawl : pack->role[PE_ANIM_WALK] >= 0 ? pack->role[PE_ANIM_WALK] : pack->role[PE_ANIM_IDLE];
            play(f, anim, 1);
            return;
        }
    }
    f->state = ST_IDLE;
    play(f, pack->role[PE_ANIM_IDLE], 1);
}

/* ---- Aya ---- */

/* ---- G's last form in its tunnel ---- */

static const char *import_store(void) {
    static char store[1100];
    if (!store[0] && pe_mod_path(store, sizeof store, "import/store")) store[0] = 0;
    return store;
}

/* RE2 units between Aya and its mouth, 900 past its second body (Em37_K_mv01) */
static double mouth_from_aya(const Foe *f) {
    const double a = f->facing * 2 * PE_PI / 4096.0, out = (f->reach_out + 900) / f->per;
    return hypot(f->x + sin(a) * out - s_v->aya_x, f->z + cos(a) * out - s_v->aya_z) * f->per;
}

/* EM36.C: it faces up the tunnel (its Cdir_y stays 0) and never turns. It lunges (Em36_mv01: move 5, half as far
 * again as the move goes, up to x 12000, then move 2 to frame 85), rests while its arms swing (Em36_mv00), and
 * then lunges again or backs off (Em36_mv03). Its mouth bites by itself, whatever the body does (Em37_K). */
enum { LANE_NONE, LANE_ARRIVES, LANE_RESTS, LANE_LUNGES, LANE_REARS, LANE_BACKS_OFF };
enum { LANE_END = 12000, LANE_FACING = 1024 };         /* the room's +x, as the battle's angles go */

static int in_room(const Foe *f, double *x) {
    double z;
    return !pe_re_stage_battle_point(1, f->x + f->go_x, f->z + f->go_z, x, &z);
}
/* ---- G's arms ---- */

static unsigned arm_rnd(void *ctx) { (void)ctx; return (unsigned)(rnd() * 256); }
static void arm_sound(void *ctx, int n) {              /* G's set, which its arms use too (EM36.C, EM37.C) */
    const PeRePlayApi *api = re_api();
    (void)ctx;
    if (n >= 0 && api && api->struct_size >= offsetof(PeRePlayApi, battle_sound) + sizeof api->battle_sound && api->battle_sound)
        api->battle_sound(0x36, (unsigned)n);
}
static void arm_shake(void *ctx, int motor, int frames, int from, int to, int delay) {
    const PeRePlayApi *api = re_api();
    (void)ctx;
    if (api && api->struct_size >= offsetof(PeRePlayApi, battle_shake) + sizeof api->battle_shake && api->battle_shake)
        api->battle_shake(motor, frames, from, to, delay);
}
static void arm_blood(void *ctx, uint32_t bit, int dir, int joint, const int16_t ofs[3]) {
    const Foe *f = ctx;
    const PeRePlayApi *api = re_api();
    if (!api || api->struct_size < offsetof(PeRePlayApi, battle_effect) + sizeof api->battle_effect || !api->battle_effect) return;
    PeGArmJoint j[PE_G_ARM_JOINTS];
    double rel[3], to[3], at[3];
    pe_g_arm_joints(&f->limb, j);
    for (int r = 0; r < 3; r++)
        rel[r] = j[joint].t[r] + j[joint].m[r][0] * ofs[0] + j[joint].m[r][1] * ofs[1] + j[joint].m[r][2] * ofs[2];
    arm_out(f, rel, to);
    from_room(f, f->limb.pos, at);
    api->battle_effect(at[0] + to[0], at[2] + to[2], -(at[1] + to[1]) * f->per, bit, dir);
}
static PeGArmHost arm_host(Foe *f) { return (PeGArmHost){f, arm_rnd, arm_sound, arm_blood, arm_shake}; }

/* the arms on G's body, by their number; how many of them it has sent that aren't back */
static int arms_of(const Foe *g, PeGArm *arm[PE_G_ARMS]) {
    int out = 0;
    memset(arm, 0, PE_G_ARMS * sizeof *arm);
    for (int i = 0; i < FOES; i++) {
        Foe *a = &s_foe[i];
        if (a->used && a->habit == &k_g_arm && a->parent >= 0 && &s_foe[a->parent] == g) arm[a->limb.no] = &a->limb, out += a->limb.busy;
    }
    return out;
}
static int arms_out(const Foe *g) {
    PeGArm *arm[PE_G_ARMS];
    return arms_of(g, arm);
}
/* It sends one of its arms (Em36_set_em37_1set), with RE-Play's gap kept between one attack and the next */
static void lane_sends(Foe *f, double dist) {
    static const char *const how[] = {[PE_G_ARM_SWEEPS] = "sweep", [PE_G_ARM_STABS] = "stab"};
    const unsigned now = (unsigned)g_BattleFrameCounter;
    if (s_v->aya_hp <= 0 || grab_busy(f) || !pe_attack_ready(&s_pace, now)) return;
    PeGArm *arm[PE_G_ARMS];
    const PeGArmHost h = arm_host(f);
    arms_of(f, arm);
    if (dist < 7000) f->row = 0;
    const int n = pe_g_arms_send(arm, f->row, (int)dist, &h);
    if (n < 0) return;
    pe_attack_started(&s_pace, now);
    pe_mod_log(MOD_ID, "battle: %s sends arm %d to %s", f->pack->name, n, how[arm[n]->act]);
}

static void lane_clip(Foe *f, int lane, const char *name) {
    const int clip = name ? pack_anim(f->pack, name) : -1;
    f->lane = lane, f->lane_at = f->lane_left = f->lane_speed = f->lane_quiet = 0;
    restart(f, clip >= 0 ? clip : f->pack->role[PE_ANIM_IDLE], !name);
}

/* Its own moves, from the disc */
static const PeImpAnimation *g5_moves(unsigned move) {
    char why[120];
    const PeImpAnimation *a = pe_re_clips(import_store(), "re2:enemy/em36/own", why, sizeof why);
    return a && move < a->moves && a->move[move].frames ? a : NULL;
}
/* How far move `move` has carried it by its frame n */
static int move_travel(unsigned move, int n) {
    const PeImpAnimation *a = g5_moves(move);
    if (!a || !a->move[move].speed) return 0;
    const int last = (int)a->move[move].frames - 1;
    return n < 0 ? 0 : a->move[move].speed[3 * (n < last ? n : last)];
}
static int lunge_travel(int n) { return move_travel(5, n); }
/* How low its root is on frame n of move `move` (+ down; Pos_y of its part 0), 0 when it can't be read */
static int root_y(unsigned move, int n) {
    const PeImpAnimation *a = g5_moves(move);
    if (!a || !a->move[move].data) return 0;
    const int last = (int)a->move[move].frames - 1;
    return a->move[move].data[(size_t)(n < 0 ? 0 : n < last ? n : last) * (3 + 3 * (size_t)a->bones) + 1];
}

static void step_lane(Foe *f, int may) {
    double x = 0;
    in_room(f, &x);
    const double dist = s_v->aya_dist * f->per;
    const PeGArmHost arms = arm_host(f);
    f->facing = LANE_FACING, s_ctl->face(s_cur, f->facing);
    if (f->bite == PE_RE2_G5_SWAYS && !f->mouth_rest && !f->shaping.mode && may && s_v->aya_hp > 0 &&
        dist < f->habit->still.reach && abs(s_v->aya_bearing) < f->habit->still.cone) {
        pe_re2_shape_g5_bite(&f->shaping), f->blow_done = f->cried = 0;
        pe_attack_started(&s_pace, (unsigned)g_BattleFrameCounter);
        s_ctl->spend_turn(s_cur);
    }
    switch (f->lane) {
    case LANE_ARRIVES:
        lane_clip(f, LANE_RESTS, NULL);
        f->lane_left = 120 + (int)(rnd() * 32);
        if (x < 8000 || dist > 11000) {
            if (!arms_out(f)) { lane_clip(f, LANE_LUNGES, "lunge"); break; }
            f->lane_left = 10, f->lane_quiet = 1;
        }
        f->row = pe_g_arms_row((int)dist, &arms); /* fall through */
    case LANE_RESTS: {
        if (!(f->lane_left & 0xF) && !f->lane_quiet) lane_sends(f, dist);
        if (f->lane_left && --f->lane_left) break;
        f->lane_quiet = 1;
        if (arms_out(f)) break;
        int lunges = 0;
        if (rnd() < 0.75 && x < 10000) lunges = 1;
        if (dist > 10000) lunges = 1;
        if (x > 9000 && rnd() < 0.5) lunges = 0;
        if (x < 7000 && rnd() < 0.5) lunges = 1;
        if (lunges) lane_clip(f, LANE_LUNGES, "lunge");
        else lane_clip(f, LANE_BACKS_OFF, "rear"), f->row = pe_g_arms_row(7000, &arms);
        break;
    }
    case LANE_LUNGES: {
        const int step = lunge_travel(f->lane_at) - lunge_travel(f->lane_at - 1);
        if (x < LANE_END) step_along(f, (step + (step >> 1)) / f->per);
        f->lane_at++;
        if (s_v->clip_done) lane_clip(f, LANE_REARS, "rear");
        break;
    }
    case LANE_REARS:
        if (++f->lane_at >= 85) f->lane = LANE_ARRIVES;
        break;
    case LANE_BACKS_OFF:                                   /* it gathers pace for 50 frames, and loses it */
        if (!f->lane_quiet && ++f->lane_speed == 50) f->lane_quiet = 1;
        if (f->lane_quiet == 1 && !--f->lane_speed) f->lane_quiet = 2;
        if (x > 4000) step_along(f, -f->lane_speed / f->per);
        if (!(f->lane_at++ & 0x1F)) lane_sends(f, dist);
        if (s_v->clip_done) f->lane = LANE_ARRIVES;
        break;
    }
}

/* Its mouth's bite, each frame: as it reaches, the body goes with it, and it lands within 1500 of her */
static void lane_bite(Foe *f) {
    if (f->bite == PE_RE2_G5_REACHES) {
        double x;
        const int lean = (f->shaping.t0 - 0x100) >> 3;
        if (in_room(f, &x) && x + lean <= LANE_END) step_along(f, lean / f->per);
        f->reach_out = f->reach_out + 500 > 3700 ? 3700 : f->reach_out + 500;
        if (!f->blow_done && s_v->aya_hp > 0 && mouth_from_aya(f) < 1500) {
            f->blow_done = 1;
            f->own_blow = (PeBlow){0, f->habit->still.damage, f->habit->still.poison, 0, 0};
            f->blow = &f->own_blow;
            hit_with(f, 1);
            f->blow = NULL;
        }
    } else if (f->bite == PE_RE2_G5_DRAWS_BACK) f->reach_out = f->reach_out - 15 < 2200 ? 2200 : f->reach_out - 15;
    else if (f->bite == PE_RE2_G5_SHAKES && !f->cried) f->cried = 1, s_ctl->sound(s_cur, f->pack->attack_sound);
}

/* ---- G's last form: its scenes (pe_enemy_scene_re2.h) ---- */

/* G5_FIGHT: none; the rest play to their ends, but for G5_GONE, which is over */
enum { G5_FIGHT, G5_ENTERS, G5_TAKES, G5_DIES, G5_GONE };
enum { G5_START_X = -9000, G5_START_Z = -23400 };   /* the room's (Em36_mv02's Pos) */

static void step_shape(Foe *f);
static int leaves_for_scene(void);

/* its own sound n (Snd_se_enem: its set's), and its blood */
static void g5_cry(void *ctx, int n) {
    const Foe *f = ctx;
    if (n >= 0 && n < f->pack->sounds && f->pack->sound[n].pcm) s_ctl->sound(s_cur, n);
}
static void g5_burst(void *ctx, uint32_t bit, int dir, unsigned part, const int16_t ofs[3]) {
    (void)bit, (void)dir, (void)part, (void)ofs;
    if ((Foe *)ctx == &s_foe[s_cur]) bleed(ctx, 1);
}

/* the scene's clips are all in its pack (the battle adds them from its moves) */
static int g5_can(const Foe *f, const PeStage *list, int n) {
    if (f->kind != 0x36 || !f->shape.on) return 0;
    for (int i = 0; i < n; i++)
        if ((list[i].clip && pack_anim(f->pack, list[i].clip) < 0) || (list[i].again_clip && pack_anim(f->pack, list[i].again_clip) < 0) ||
            (list[i].alt_clip && pack_anim(f->pack, list[i].alt_clip) < 0))
            return 0;
    return 1;
}
static unsigned g5_move_of(const char *clip) {
    for (int i = 0; clip && i < pe_g5_scene_clip_count; i++)
        if (!strcmp(pe_g5_scene_clips[i].name, clip)) return pe_g5_scene_clips[i].move;
    return 0;
}

static void g5_begin(Foe *f, int scene) {
    f->g5 = scene, f->g5_at = 0, f->lane = LANE_NONE, f->state = ST_IDLE;
    pe_stage_begin(&f->g5_run);
    pe_mod_log(MOD_ID, "battle: %s %s", f->pack->name, scene == G5_ENTERS ? "comes in" : scene == G5_TAKES ? "takes Aya" : "dies");
}

/* A frame of the scene it plays: 1 while it goes on */
static int g5_stage(Foe *f, const PeStage *list, int n) {
    PeStageDo d;
    if (!pe_stage_step(list, n, &f->g5_run, s_v->clip_done, rnd(), &d)) return 0;
    const PeStage *st = d.stage;
    if (d.start) {
        restart(f, d.clip ? pack_anim(f->pack, d.clip) : f->pack->role[d.role], d.loop);
        f->g5_at = 0, f->g5_move = (int)g5_move_of(d.clip);
    } else f->g5_at++;
    if (st->hold) s_ctl->set_frame(s_cur, 0);
    if (st->mark == PE_G5_MARK_SLOW) s_ctl->set_frame(s_cur, f->g5_at / 2.0);   /* (JointMove every other frame) */
    if (st->travel) {                                                            /* Spd_get, Add_speedXZ */
        const int step = move_travel((unsigned)f->g5_move, f->g5_at) - move_travel((unsigned)f->g5_move, f->g5_at - 1);
        step_along(f, step / f->per);
    }
    for (int c = 0; c < d.fired; c++) {
        const PeStageCue *q = d.cue[c];
        if (q->what == PE_CUE_SOUND) g5_cry(f, q->value);
        if (q->what == PE_CUE_MOUTH) pe_re2_shape_g5_mouth(&f->shaping, q->value);
        if (q->what == PE_CUE_EYES) pe_re2_shape_g5_hold_eyes(&f->shaping);
    }
    PeGArm *arm[PE_G_ARMS];                                /* and what it has its arms do */
    arms_of(f, arm);
    if (list == pe_g5_entrance) pe_g_arms_enter(arm, f->g5_run.at, f->g5_run.frame - 1);
    if (list == pe_g5_death && f->g5_run.at < 2) {         /* (its Move_cnt, once its clip has moved on) */
        const PeGArmHost h = arm_host(f);
        const int n = pe_g_arms_die(arm, f->g5_at + 1, &h);
        if (n >= 0) pe_mod_log(MOD_ID, "battle: arm %d of %s dies", n, f->pack->name);
    }
    int16_t *rise = &f->shape.weight[2][1];
    if (st->mark == PE_G5_MARK_RISE)   /* how far its root has gone since it started to come in */
        *rise = pe_re2_shape_g5_rise(root_y((unsigned)f->g5_move, f->g5_at) - root_y(1, 0)), pe_re_shape_move(&f->shape, 2);
    if (st->mark == PE_G5_MARK_FLAT) *rise = 0, pe_re_shape_move(&f->shape, 2);
    if (st->mark == PE_G5_MARK_SINK) {
        if (pe_re2_shape_g5_sink(&f->shape)) pe_stage_next(&f->g5_run);
        s_ctl->set_lift(s_cur, (int)lround(-pe_re2_shape_g5_sunk(&f->shape) / f->per));   /* its body goes down */
    }
    return 1;
}

/* Its scene for this frame: 1 while one has it (its own rules wait) */
static int g5_step(Foe *f) {
    if (f->g5_due && f->g5 != G5_DIES && f->g5 != G5_GONE) f->g5_due = 0, g5_begin(f, G5_DIES);
    if (f->g5 == G5_ENTERS && !g5_stage(f, pe_g5_entrance, pe_g5_entrance_stages)) {
        f->g5 = G5_FIGHT, f->lane = LANE_ARRIVES;
        idle(f);
    }
    if (f->g5 == G5_DIES && !g5_stage(f, pe_g5_death, pe_g5_death_stages)) {
        f->g5 = G5_GONE;
        leaves_for_scene();   /* its sunk pose holds for the fade */
    }
    return f->g5 != G5_FIGHT;
}

/* Em36_mv00_br: Aya down within 6000 in front of it, up the tunnel (x past 9000), and it isn't dying */
static int g5_takes(const Foe *f) {
    double x;
    return f->used && f->hp > 0 && !f->g5 && f->per > 0 && g5_can(f, pe_g5_swallow, pe_g5_swallow_stages) &&
           in_room(f, &x) && x > 9000 && hypot(s_v->aya_x - f->x, s_v->aya_z - f->z) * f->per < 6000 &&
           abs(turn_diff(f->facing, dir_xz(f->x, f->z, s_v->aya_x, s_v->aya_z))) <= 128;
}

/* mv04: it takes her (she goes where its mouth is) and chews, until its mouth is open less than 6000 */
static int g5_swallow(Foe *f) {
    if (f->g5 != G5_TAKES) g5_begin(f, G5_TAKES);
    step_shape(f);
    if (!g5_stage(f, pe_g5_swallow, pe_g5_swallow_stages)) {
        if (f->shape.weight[2][0] < 6000) pe_re2_shape_g5_mouth(&f->shaping, PE_RE2_G5_MOUTH_SWAYS);
        s_fin.over = 1;
        return PE_CONTROL_DONE;
    }
    double pos[2];
    FieldActor *aya = g_PlayerEntity;
    if (f->g5_run.at == 0 && f->g5_at >= 16 && f->g5_at < 30) bleed(f, 1);
    if (aya && !part_xz(f, 2, 0, pos))   /* she is in its mouth */
        aya->pos_x = (s32)lround(pos[0] * 65536), aya->pos_z = (s32)lround(pos[1] * 65536);
    return PE_CONTROL_DONE;
}

/* A blow that would kill it plays its death instead, which leaves it alive until it has sunk */
static int g5_lives(Foe *f, int damage, int hp) {
    if (f->g5 == G5_GONE || !g5_can(f, pe_g5_death, pe_g5_death_stages)) return 0;
    if (damage >= hp) f->g5_due = 1;
    return 1;
}

static int angle_to(double fx, double fz, double tx, double tz, int same) {
    if (fx == tx && fz == tz) return same & 0xFFF;
    return dir_xz(fx, fz, tx, tz);
}

/* RE2's poison (ESP_R.C sets it, PLAYER.C runs it): no life when it lands, then 1 of 200 every 30
 * frames while she has more than 1, until she's cured; here until the battle ends */
static void step_poison(Combatant *ayc) {
    if (!s_re.poisoned || ayc->curHP <= 1 || g_BattleModeState != 0 || (g_GameStateFlags & (4 | 0x100))) return;
    if (++s_re.poison_frames < 30) return;
    s_re.poison_frames = 0;
    long loss = ayc->maxHP ? lround(ayc->maxHP / 200.0) : 1;
    if (loss < 1) loss = 1;
    ayc->curHP = (u16)(ayc->curHP - loss < 1 ? 1 : ayc->curHP - loss);
}

static int life1000(const Combatant *ayc) { return ayc->maxHP ? (int)(ayc->curHP * 1000L / ayc->maxHP) : 1000; }

static void tell(const PeRePlayerState *st) {
    const PeRePlayApi *api = re_api();
    s_re.shown = api && api->struct_size >= offsetof(PeRePlayApi, battle_player_state) + sizeof api->battle_player_state &&
                 api->battle_player_state && api->battle_player_state(st);
}
static void tell_free(const Combatant *ayc) {
    const PeRePlayerState st = {sizeof st, PE_RE_PLAYER_FREE, -1, 0, 0, -1, s_re.hits, ayc ? life1000(ayc) : 1000, 0};
    tell(&st);
    s_re.shown = 0;
}

/* Knocked about, she slides as the game's clip says (battle_player_slide): along her own facing, or the
 * foe's; the game keeps her out of the walls as it keeps her steps, after this */
static void slide(const FieldActor *aya, const Foe *f) {
    const PeRePlayApi *api = re_api();
    s_re.slide_x = s_re.slide_z = 0;
    if (!api || api->struct_size < offsetof(PeRePlayApi, battle_player_slide) + sizeof api->battle_player_slide ||
        !api->battle_player_slide)
        return;
    int by_foe = 0;
    const double v = api->battle_player_slide(&by_foe);
    if (!v || !isfinite(v)) return;
    const int facing = by_foe && f ? f->facing : aya->rot_y;
    const double a = (facing & 0xFFF) * 2 * PE_PI / 4096.0;
    s_re.slide_x = (int)lround(sin(a) * v * 65536), s_re.slide_z = (int)lround(cos(a) * v * 65536);
    s_re.pin_x += s_re.slide_x, s_re.pin_z += s_re.slide_z;
}

/* Where the last slide's step left her, once the game has kept her out of the walls: a wall stopped it
 * when she came less than half of it (RE2's Sca_info SCA_HIT_SOLID, read the frame after); she stays there */
static void slide_stopped(const FieldActor *aya) {
    if (s_re.state != PE_RE_PLAYER_STRUCK || !s_re.shown || (!s_re.slide_x && !s_re.slide_z)) return;
    const double sx = s_re.slide_x, sz = s_re.slide_z, len2 = sx * sx + sz * sz;
    const double ox = s_re.pin_x - sx, oz = s_re.pin_z - sz;   /* where she was before it */
    const double came = ((aya->pos_x - ox) * sx + (aya->pos_z - oz) * sz) / len2;
    if (came < 0.5) s_re.wall = 1;
    s_re.pin_x = aya->pos_x, s_re.pin_z = aya->pos_z;
    s_re.slide_x = s_re.slide_z = 0;
}

/* Each battle frame: Aya held (by one that holds her up, or ones clinging to her), let go, struck by a
 * blow she lives through, killed while held or killed. One clinging foe taking over from another goes
 * on with the same clip. While the game shows her held up she faces her holder, or away from it when it
 * took her from behind; struck, she stays where she stood while the game shows it, and is free once it
 * no longer does. */
static void step_reaction(FieldActor *aya, Combatant *ayc) {
    int held = -1;
    for (int i = 0; i < FOES && held < 0; i++)
        if (s_foe[i].used && s_foe[i].holding) held = i;
    int state = s_re.state, foe = s_re.foe, fresh = 0;
    const int strike = s_re.strike, strike_blow = s_re.strike_blow;
    s_re.strike = -1;
    if (ayc->curHP) s_re.killer = s_re.killer_blow = -1;   /* alive, or revived */
    if (!ayc->curHP) {
        if (state != PE_RE_PLAYER_DIED && state != PE_RE_PLAYER_DIED_HELD) {
            state = state == PE_RE_PLAYER_HELD ? PE_RE_PLAYER_DIED_HELD : PE_RE_PLAYER_DIED;
            if (state == PE_RE_PLAYER_DIED) {
                /* the blow that took the last of her life: known as it landed, else the game's own
                 * damage rule took it, from the foe that landed last */
                foe = s_re.killer >= 0 ? s_re.killer : s_re.last;
                s_re.blow = s_re.killer >= 0 ? s_re.killer_blow : s_re.last_blow;
            }
        }
    } else if (held >= 0) {
        state = PE_RE_PLAYER_HELD, foe = held;
    } else if (state == PE_RE_PLAYER_HELD) {
        state = PE_RE_PLAYER_LET_GO;
    } else if (strike >= 0 && !(state == PE_RE_PLAYER_STRUCK && s_re.shown)) {
        state = PE_RE_PLAYER_STRUCK, foe = strike, fresh = 1;   /* a new blow starts her reaction again */
        s_re.blow = strike_blow;
    } else if (state != PE_RE_PLAYER_LET_GO && state != PE_RE_PLAYER_STRUCK) {
        state = PE_RE_PLAYER_FREE;   /* back on her feet (revived) */
    }
    if (state == PE_RE_PLAYER_HELD && s_re.state == PE_RE_PLAYER_HELD && foe != s_re.foe && s_re.foe >= 0 &&
        s_foe[s_re.foe].used && s_foe[s_re.foe].habit->cling && s_foe[foe].habit->cling)
        s_re.foe = foe;
    const Foe *f = foe >= 0 && foe < FOES && s_foe[foe].used ? &s_foe[foe] : NULL;
    const double ax = aya->pos_x / 65536.0, az = aya->pos_z / 65536.0;
    slide_stopped(aya);
    if (state != s_re.state || foe != s_re.foe || fresh) {
        if ((state == PE_RE_PLAYER_HELD || state == PE_RE_PLAYER_STRUCK) && f)   /* one clinging to her has no side */
            s_re.behind = !f->habit->cling && abs(turn_diff(aya->rot_y & 0xFFF, angle_to(ax, az, f->x, f->z, aya->rot_y))) > 0x400;
        if (state == PE_RE_PLAYER_STRUCK) s_re.pin_x = aya->pos_x, s_re.pin_z = aya->pos_z;
        s_re.slide_x = s_re.slide_z = s_re.wall = 0;
        if (state != PE_RE_PLAYER_STRUCK && state != PE_RE_PLAYER_DIED) s_re.blow = -1;
        s_re.state = state, s_re.foe = foe, s_re.frames = 0, s_re.presses = 0;
    }
    if (g_FieldPadPressed & PE_PAD_GACHA) s_re.presses++;
    if (state == PE_RE_PLAYER_FREE) {
        if (s_re.shown) tell_free(ayc);
        return;
    }
    const PeRePlayerState st = {sizeof st, state, f ? f->slot : -1, s_re.behind, (unsigned)s_re.frames,
                                s_re.blow, s_re.hits, life1000(ayc), s_re.presses, s_re.wall};
    tell(&st);
    s_re.wall = 0;
    if (!s_re.shown && (state == PE_RE_PLAYER_LET_GO || state == PE_RE_PLAYER_STRUCK)) {
        s_re.state = PE_RE_PLAYER_FREE;   /* its clip is over, or the game shows none: she is free */
        tell_free(ayc);
    }
    if (s_re.shown && state == PE_RE_PLAYER_STRUCK) {
        slide(aya, f);
        aya->pos_x = s_re.pin_x, aya->pos_z = s_re.pin_z;
    }
    if (s_re.shown && state == PE_RE_PLAYER_HELD && f && !f->habit->cling)
        aya->rot_y = (short)((angle_to(ax, az, f->x, f->z, aya->rot_y) + (s_re.behind ? 0x800 : 0)) & 0xFFF);
    s_re.frames++;
}

/* the Flamethrower's burst (step_flames) */
static struct {
    int left, frame;                 /* frames of flames to come; the burst's own count */
    int damage;                      /* what a unit of fuel does, from PE's last hit with it */
    const void *aimed;               /* that hit's actor */
} s_flames;
static int s_shot_said;                 /* the hidden shot is logged once */
static void step_flames(const FieldActor *aya);

/* After the battle's enemies have thought (PE's handler runs early) */
static int on_battle_update(void *ctx, void *user) {
    (void)ctx, (void)user;
    FieldActor *aya = g_PlayerEntity;
    Combatant *ayc = aya ? (Combatant *)aya->state : NULL;
    if (!s_re.active || !ayc) return 0;
    step_poison(ayc);
    step_reaction(aya, ayc);
    step_flames(aya);
    if (ayc->curHP) finish_reset();   /* alive, or revived */
    for (int i = 0; i < FOES; i++) {
        if (!s_foe[i].gone) continue;
        step_flecks(i);
        int live = 0;
        for (int k = 0; k < BLOOD_MAX; k++) live |= s_fleck[i][k].life > 0;
        s_foe[i].gone = live;
    }
    return 0;
}

static const void *s_spared;         /* an enemy the game's rocket is hitting, out of RE2's reach (area_hit) */
static const void *s_target;         /* the enemy last picked: its render object, inside its actor */

/* The battle is over: she is free, her poison gone */
static int on_frame(void *ctx, void *user) {
    (void)ctx, (void)user;
    if (!s_re.active || pe_in_battle()) return 0;
    const FieldActor *aya = g_PlayerEntity;
    tell_free(aya ? (const Combatant *)aya->state : NULL);
    memset(&s_re, 0, sizeof s_re);
    memset(s_foe, 0, sizeof s_foe);
    memset(&s_pace, 0, sizeof s_pace);
    s_target = s_spared = NULL;
    memset(&s_flames, 0, sizeof s_flames);
    finish_reset();
    return 0;
}

/* ---- riders and the battle ---- */

static struct {
    int effect;                      /* the scripted boss's finish, PE_RE_BOSS_* */
    int detonated;                   /* the canister went up */
    int count;
    PeReEnemyPlacement placed[PE_RE_BATTLE_MAX_FOES * 2];   /* the room's placements, for starts and riders */
    int summon_slot;                 /* the adult G that gives birth this battle (its room slot), -1 none */
    int born;                        /* it has */
    struct { int foe, angle; double out; } births[8]; /* newborns waiting for their first think to step out */
    int canister;                    /* the Alligator has the gas canister in its mouth: a shot sets it off */
    int launcher;                    /* the Super Tyrant's rocket launcher (LAUNCHER_*) */
    int wears_down;                  /* its first fight: worn down it isn't dead, the room goes on with it */
    unsigned lasted;                 /* its first fight's frames */
} s_battle = {.summon_slot = -1};
enum { LAUNCHER_NONE, LAUNCHER_DROPPED, LAUNCHER_HELD, LAUNCHER_FIRED };
#define BATTLE_SQUARE 0x2000u       /* Square after Boot_BuildRenderFlagTable maps the pad */
#define CHARGE_FULL 0x2328          /* the battle's full time bar */

void pe_re_enemy_rules_battle(const PeReRoomEvent *room, int boss_effect) {
    memset(&s_battle, 0, sizeof s_battle);
    s_battle.effect = boss_effect;
    s_battle.summon_slot = -1;
    for (int i = 0; i < (int)(sizeof s_battle.births / sizeof *s_battle.births); i++) s_battle.births[i].foe = -1;
    s_battle.canister = boss_effect == PE_RE_BOSS_CANISTER;
    s_battle.launcher = boss_effect == PE_RE_BOSS_LAUNCHER ? LAUNCHER_DROPPED : LAUNCHER_NONE;
    s_battle.wears_down = boss_effect == PE_RE_BOSS_WEARS_DOWN;
    for (int i = 0; room && i < room->count && s_battle.count < (int)(sizeof s_battle.placed / sizeof *s_battle.placed); i++) {
        const PeReEnemyPlacement *e = &room->enemies[i];
        s_battle.placed[s_battle.count++] = *e;
        /* EM28.C: the first adult G (Type 0) uses move 5 to produce EM27 offspring */
        if (room->game && !strcmp(room->game, "re2") && e->kind == 0x28 && e->behaviour == 0 && s_battle.summon_slot < 0)
            s_battle.summon_slot = e->slot;
    }
}

static const PeReEnemyPlacement *placed_at(int slot) {
    for (int i = 0; slot >= 0 && i < s_battle.count; i++)
        if (s_battle.placed[i].slot == slot) return &s_battle.placed[i];
    return NULL;
}

/* The game's enemy_battle: newborns join through it, and an unhurt rider's life is kept full */
static const PeEnemyBattleApi *battle_api(void) {
    const PeEnemyBattleApi *b = pe_service_get(PE_ENEMY_BATTLE, PE_ENEMY_BATTLE_VERSION);
    return b && b->struct_size >= sizeof *b ? b : NULL;
}

/* The actor standing at x, z: an imported enemy's (PE's actor type 0xEE) */
static const FieldActor *actor_at(double x, double z) {
    for (const FieldActor *a = g_FieldActorListHead; a; a = a->next)
        if (a->type_id == 0xEE && fabs(a->pos_x / 65536.0 - x) < 0.01 && fabs(a->pos_z / 65536.0 - z) < 0.01) return a;
    return NULL;
}

/* A parent places each of its riders' seats where its part puts them on its frame now (in the part's
 * own axes); the rider stands there in its own think, which comes after (riders follow their parent in
 * the room's list, and so in the battle) */
static void place_riders(Foe *f) {
    const FieldActor *a = NULL;
    for (int i = 0; i < FOES; i++) {
        Foe *r = &s_foe[i];
        if (!r->used || !r->mount || r->mount->parent != (unsigned)f->kind || r->slot < 0 || f->slot < 0) continue;
        const PeReEnemyPlacement *e = placed_at(r->slot);
        const int seat = e ? pe_re_mount_seat("re2", r->kind, e->behaviour, r->slot, f->kind, f->slot) : -1;
        if (seat < 0) continue;
        if (!a && !(a = actor_at(s_v->x, s_v->z))) return;
        int at[3] = {r->mount->seat[seat][0], r->mount->seat[seat][1], r->mount->seat[seat][2]};
        if (r->habit == &k_g_arm) {
            if (r->parent < 0) {                           /* Em37_Init: it comes in with G */
                pe_g_arm_begin(&r->limb, seat);
                if (f->g5 == G5_ENTERS) pe_g_arm_do(&r->limb, PE_G_ARM_BURSTS, 0);
            }
            pe_g_arm_seat(&r->limb, r->mount->seat[seat], at);
        }
        const double local[3] = {at[0] / f->per, at[1] / f->per, at[2] / f->per};
        double p[3];
        if (s_ctl->bone_point(s_cur, r->mount->part, local, p)) continue;
        r->seat[0] = p[0], r->seat[1] = p[2], r->seat[2] = a->pos_y / 65536.0 - p[1];   /* y grows down */
        r->seat_at = (int)g_BattleFrameCounter, r->parent = s_cur;
    }
}

/* Its source gives it no life to lose (EM37.C: Life -1): nothing of Aya's aims at it or hurts it */
static int unhurt(const Foe *f) { return f->mount && f->mount->unhurt && f->parent >= 0; }
int pe_re_enemy_rules_unhurt(int foe) { return foe >= 0 && foe < FOES && s_foe[foe].used && unhurt(&s_foe[foe]); }

/* A rider at its seat; when its parent is beaten an unhurt one goes with it, as nothing to beat. 1 while
 * it rides (it doesn't walk), -1 once it has left. */
static int ride(Foe *f) {
    if (!f->mount || f->parent < 0) return 0;
    const Foe *p = &s_foe[f->parent];
    if (!p->used || p->hp <= 0) {
        if (!f->mount->unhurt) return 0;
        pe_mod_log(MOD_ID, "battle: room slot %d goes with room slot %d", f->slot, p->slot);   /* EM37.C */
        s_ctl->leave(s_cur);
        return -1;
    }
    if (f->habit == &k_g_arm) {                            /* step_arm puts it there */
        if (f->seat_at == (int)g_BattleFrameCounter && f->limb.seat != PE_G_ARM_STAYS)
            to_room(f, f->seat[0], f->seat[1], f->seat[2], f->limb.pos);
    } else {
        if (f->seat_at != (int)g_BattleFrameCounter) return 1;
        go(f->seat[0] - s_v->x, f->seat[1] - s_v->z);
        f->lift = (int)lround(f->seat[2]);
        s_ctl->set_lift(s_cur, f->lift);
    }
    if (unhurt(f) && f->actor) ((FieldActor *)(uintptr_t)f->actor)->flags |= 0x4000;   /* the game's own "not a target" */
    const PeEnemyBattleApi *b = unhurt(f) ? battle_api() : NULL;
    if (b && s_v->hp > 0 && s_v->hp < s_v->hp_max) b->set_stats(s_cur, s_v->hp_max, f->pack->exp);
    return 1;
}

/* The adult G gives birth once a battle, on its first full charge: move 5, its young born halfway through
 * beside it */
static int summon_starts(Foe *f) {
    if (s_battle.born || f->slot < 0 || f->slot != s_battle.summon_slot || !s_v->ready) return 0;
    const int clip = pack_anim(f->pack, "summon");
    if (clip < 0) return 0;
    f->state = ST_SUMMON;
    restart(f, clip, 0);
    s_ctl->spend_turn(s_cur);
    return 1;
}

static void enqueue_birth(int foe, int angle, double out) {
    for (int i = 0; i < (int)(sizeof s_battle.births / sizeof *s_battle.births); i++)
        if (s_battle.births[i].foe < 0) {
            s_battle.births[i].foe = foe, s_battle.births[i].angle = angle & 0xFFF, s_battle.births[i].out = out;
            return;
        }
}

static int take_birth(int foe, int *angle, double *out) {
    for (int i = 0; i < (int)(sizeof s_battle.births / sizeof *s_battle.births); i++)
        if (s_battle.births[i].foe == foe) {
            *angle = s_battle.births[i].angle, *out = s_battle.births[i].out;
            s_battle.births[i].foe = -1;
            return 1;
        }
    return 0;
}

/* EM25.C Em25_Set_child (giant spider -> 3 small spiders) and EM28.C (adult G -> up to 3 G young at death). */
static void spawn_death_young(Foe *f) {
    if (!f || f->death_born) return;
    unsigned child_kind = 0;
    int count = 0;
    static const int k_spider_angles[3] = {-900, 0, 900};
    static const int k_adult_angles[3] = {-1024, 0, 1024};
    const int *angles = NULL;
    if (f->kind == 0x25) child_kind = 0x26, count = 3, angles = k_spider_angles;
    else if (f->kind == 0x28) child_kind = 0x27, count = 3, angles = k_adult_angles;
    else return;
    f->death_born = 1;
    const PeEnemyBattleApi *b = battle_api();
    char pack[64];
    if (!b || !b->active() || pe_re_director_pack(child_kind, pack)) return;
    int spawned = 0;
    for (int i = 0; i < count; i++) {
        const int born = b->join(pack, -1, f->x, f->z);
        if (born < 0 || born >= FOES) break;
        enqueue_birth(born, f->facing + angles[i], f->radius);
        spawned++;
    }
    if (spawned)
        pe_mod_log(MOD_ID, "battle: %s spawned %d young (kind 0x%02x) at death", f->pack->name, spawned, child_kind);
}

static void step_summon(Foe *f) {
    if (!s_battle.born && s_v->frame >= (s_v->frames - 1) / 2.0) {
        s_battle.born = 1;
        const PeEnemyBattleApi *b = battle_api();
        char pack[64];
        const int born = b && !pe_re_director_pack(0x27, pack) ? b->join(pack, -1, s_v->x, s_v->z) : -1;
        if (born >= 0 && born < FOES) {
            /* out beside it, as far as their bodies need, once it's in */
            enqueue_birth(born, s_v->facing + 768, f->pack->radius);
            pe_mod_log(MOD_ID, "battle: %s gave birth", f->pack->name);
        } else {
            pe_mod_log(MOD_ID, "battle: %s's young couldn't join", f->pack->name);
        }
    }
    if (s_v->clip_done) idle(f);
}

/* Its first frame: the newborn steps out from its parent; a room enemy RE2 placed lying, eating or
 * hiding starts with the clip the room gives it (the importer's starts) */
/* A clip added for the fight (add_clip) comes with its root as high as the source has it, in the source's units:
 * put it in the pack's, from the set it was read from. The same again if it is already right. */
static void seat_clip(const Foe *f, int anim, const char *asset, unsigned move) {
    char why[120];
    const PeImpAnimation *a = anim >= 0 ? pe_re_clips(import_store(), asset, why, sizeof why) : NULL;
    if (!a || move >= a->moves || (int)a->bones != f->pack->bones || f->pack->source_scale <= 0) return;
    const PeEnemyAnim *to = &f->pack->anim[anim];
    const size_t words = 3 + 3 * (size_t)f->pack->bones;
    for (int i = 0; i < to->frames && i < (int)a->move[move].frames; i++)
        to->data[i * words + 1] = (int16_t)lround(a->move[move].data[i * words + 1] * f->pack->source_scale);
}
/* ... and those its kind always gets (PeReBattleRules.battle_clips) */
static void seat_clips(const Foe *f) {
    char asset[PE_IMP_ID_MAX], moves[PE_IMP_ID_MAX];
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    unsigned n = 0;
    const PeReBattleClip *clip = rules && rules->battle_clips ? rules->battle_clips((unsigned)f->kind, &n) : NULL;
    if (!clip || pe_imp_enemy_kind_asset("re2", (unsigned)f->kind, asset, sizeof asset) ||
        snprintf(moves, sizeof moves, "%s/own", asset) >= (int)sizeof moves) return;
    for (unsigned i = 0; i < n; i++) seat_clip(f, pack_anim(f->pack, clip[i].name), moves, clip[i].move);
}

static int start_clip(Foe *f) {
    int birth_angle = 0;
    double birth_out = 0;
    if (take_birth(s_cur, &birth_angle, &birth_out)) {
        const double out = birth_out + f->pack->radius, a = birth_angle * 2 * PE_PI / 4096.0;
        go(sin(a) * out, cos(a) * out);
        return 0;
    }
    const PeReEnemyPlacement *e = placed_at(f->slot);
    char asset[PE_IMP_ID_MAX];
    if (!e || pe_imp_enemy_kind_asset("re2", e->kind, asset, sizeof asset)) return 0;
    /* a zombie busy at something in the room (the director loaded it: "feeding_<move>") goes on with it,
     * 90 frames or until it's hit */
    const PeRePlayApi *api = re_api();
    char move[PE_IMP_ID_MAX], name[24];
    if (f->habit == &k_zombie && (e->behaviour & 0x3f) == 10 && api &&
        api->struct_size >= offsetof(PeRePlayApi, enemy_room_move) + sizeof api->enemy_room_move && api->enemy_room_move &&
        !api->enemy_room_move(e->slot, move, sizeof move) && strrchr(move, '/')) {
        snprintf(name, sizeof name, "feeding_%s", strrchr(move, '/') + 1);
        const int busy = pack_anim(f->pack, name);
        if (busy >= 0) {
            seat_clip(f, busy, move, 0);
            f->state = ST_ENTER, f->enter_frames = 90;
            restart(f, busy, 1);
            return 1;
        }
    }
    const PeImpEnemyStart *start = pe_imp_enemy_starts(asset);
    while (start && start->name && (e->behaviour & start->mask) != start->value) start++;
    const int clip = start && start->name ? pack_anim(f->pack, start->name) : -1;
    if (clip < 0) return 0;
    f->state = ST_ENTER;
    restart(f, clip, 0);
    return 1;
}

int pe_re_enemy_rules_canister_detonated(void) { return s_battle.detonated; }

/* RE-Play's combat preset (per-stage life and EXP) and Easy's share of life, once, as it comes in */
static void tune_life(Foe *f) {
    const PeRePlayApi *api = re_api();
    const PeEnemyBattleApi *b = battle_api();
    if (f->slot < 0 || !api || !b) return;
    int hp = s_v->hp_max, exp = f->pack->exp;
    if (api->struct_size >= offsetof(PeRePlayApi, battle_foe_tuning) + sizeof api->battle_foe_tuning && api->battle_foe_tuning) {
        int th = hp, te = exp;
        api->battle_foe_tuning((uint8_t)f->slot, hp, exp, &th, &te);
        if (th > 0) hp = th;
        if (te > 0) exp = te;
    }
    if (api->struct_size >= offsetof(PeRePlayApi, battle_foe_life_percent) + sizeof api->battle_foe_life_percent &&
        api->battle_foe_life_percent) {
        const int pct = api->battle_foe_life_percent((uint8_t)f->slot);
        if (pct > 0 && pct != 100) hp = (int)(((long long)hp * pct + 50) / 100);
        if (hp < 1) hp = 1;
    }
    if (hp != s_v->hp_max) pe_mod_log(MOD_ID, "battle: %s has %d life here, %d on the disc", f->pack->name, hp, s_v->hp_max);
    if (hp != s_v->hp_max || exp != f->pack->exp) b->set_stats(s_cur, hp, exp);
}

/* RE-Play's weapon class for a headshot: its own bowgun, else by the gun's kind */
static int headshot_class(const PeRePlayApi *api, const ItemDataRecord *gun) {
    if (!gun || (api->struct_size >= offsetof(PeRePlayApi, weapon_role) + sizeof api->weapon_role && api->weapon_role &&
                 api->weapon_role(gun) == PE_RE_WEAPON_FLAMES)) return -1;   /* flames take no heads off */
    if (api->struct_size >= offsetof(PeRePlayApi, weapon_item) + sizeof api->weapon_item && api->weapon_item &&
        api->weapon_item(gun) == 0x0C) return 7;   /* PE_RE_WCLASS_BOWGUN */
    switch (gun->kind) {
    case 0: return 6;   /* club */
    case 1: return 0;   /* handgun */
    case 2: return 1;   /* shotgun */
    case 3: return 2;   /* SMG */
    case 4: return 3;   /* rifle, magnum */
    case 5: return 4;   /* grenade */
    case 6: return 5;   /* rocket */
    default: return -1;
    }
}

static Foe *foe_of_actor(const void *actor) {
    for (int i = 0; actor && i < FOES; i++)
        if (s_foe[i].used && s_foe[i].actor == actor) return &s_foe[i];
    return NULL;
}

/* An imported weapon's area, on the hit Aya aimed: who else RE2's own rules (pe_re_area_re2.h) have that
 * shot hit, hurt here, so no more ammo and no more hit hooks. Distances are RE2 units.
 *
 * One shell is one shot: PE's shotguns hit several foes a command, a few frames apart. The command's
 * first hit, the aimed one, alone decides the area; its other hits keep their own damage. */
enum { SHOT_FRAMES = 10, HURT_FRAMES = 15 };   /* HURT_FRAMES: Damage_cnt, before a weapon can hurt it again (most) */
static const void *s_shot_action;
static int s_shot_frame = -1000;
static struct { int frame, safe; } s_hurt[FOES];   /* the last such hit on each foe, and how long it is safe after */
static void hurt_now(int i, int safe) { s_hurt[i].frame = (int)g_BattleFrameCounter, s_hurt[i].safe = safe; }
static int still_safe(int i) {
    const int since = (int)g_BattleFrameCounter - s_hurt[i].frame;
    return since >= 0 && since < s_hurt[i].safe;
}
static int s_fire_damage;            /* the flame round's own damage, behind the fire it left */

static int room_zombie(const Foe *f) { return f->slot >= 0 && f->kind >= 0x10 && f->kind <= 0x1f; }

/* Where RE2's weapons look for it: its first body's centre at its last think, else where it stands */
static void hit_centre(const Foe *f, double at[2]) {
    const int body = f->box[0][0] != 0 || f->box[0][2] != 0;
    at[0] = body ? f->box[0][0] : f->actor->pos_x / 65536.0;
    at[1] = body ? f->box[0][2] : f->actor->pos_z / 65536.0;
}

/* EM2B.C: only the launcher's rocket ends the Super Tyrant (its Life never goes under 10000) */
static int tyrant_stands(const Foe *f) {
    return f->habit == &k_super_tyrant &&
           (s_battle.wears_down || (s_battle.launcher != LAUNCHER_NONE && s_battle.launcher < LAUNCHER_FIRED));
}

static EnemyCombatant *standing(const Foe *f) {
    EnemyCombatant *core = f->used && f->actor ? (EnemyCombatant *)f->actor->state : NULL;
    if (!core || core->hpAlive <= 0) return NULL;
    if (tyrant_stands(f)) return NULL;   /* it stays alive for the launcher */
    return core;
}

/* As the game takes a hook's `spread` from another foe, which carries two at most: its life, and its hit
 * reaction (Battle_ApplyDamage) */
static int g5_lives(Foe *f, int damage, int hp);
static void hurt(EnemyCombatant *core, int damage) {
    for (int i = 0; i < FOES; i++)   /* G's last form plays its death */
        if (s_foe[i].used && s_foe[i].actor && s_foe[i].actor->state == (void *)core &&
            g5_lives(&s_foe[i], damage, core->hpAlive) && damage >= core->hpAlive)
            damage = core->hpAlive - 1;
    core->hpAlive -= damage;
    core->coreFlags = (core->coreFlags & ~0x6000) | 0x4000;
}

/* Pos_em_at_ck for a flame there: the first foe in its box that can be hurt again, or -1. `reach` is a floor
 * fire's box; 0 the Flamethrower's */
static int foe_in_flame(double x, double z, double up, int dir, int reach) {
    const PeRePlayApi *api = re_api();
    const double scale = api && api->units_per_pe_unit ? api->units_per_pe_unit() : 0, a = dir * PE_PI / 2048;
    if (scale <= 0) return -1;
    for (int i = 0; i < FOES; i++) {
        const Foe *f = &s_foe[i];
        const PeBody *b = standing(f) ? body_of(f->kind) : NULL;
        if (!b || still_safe(i)) continue;
        double at[2];
        hit_centre(f, at);
        const double dx = (at[0] - x) * scale, dz = (at[1] - z) * scale;
        const double centre = -f->box[0][1] * f->per;   /* above its floor */
        const double ahead = dx * cos(a) - dz * sin(a), side = dx * sin(a) + dz * cos(a);
        if (fabs(up - centre) <= b->box[0].h + 100 &&
            (reach ? pe_re_area_in_box(f->kind, ahead, side, reach) : pe_re_area_in_flame(f->kind, ahead, side))) return i;
    }
    return -1;
}

static int shot_element(int shot, int flames) {
    if (shot == PE_RE_SHOT_FLAME || flames) return PE_ELEM_FIRE;
    if (shot == PE_RE_SHOT_ACID) return PE_ELEM_ACID;
    if (shot == PE_RE_SHOT_SPARK) return PE_ELEM_SPARK;
    return PE_ELEM_NONE;
}

static int shot_heavy(int shot, const ItemDataRecord *gun) {
    return shot >= 0 || (gun && (gun->kind == 2 || gun->kind == 5 || gun->kind == 6));
}

static void apply_element_and_limbs(Foe *f, int elem, int heavy, int decap, int hp_after, int hp_max) {
    if (!f || !f->dmg_prof) return;
    uint32_t new_parts = 0;
    const uint32_t lost = pe_enemy_damage_hit(f->dmg_prof, &f->dmg, elem, heavy, decap, hp_after, hp_max,
                                              (unsigned)(rnd() * 100), &new_parts);
    if (new_parts) pe_re_shape_pack_fold((PeEnemyPack *)(uintptr_t)f->pack, new_parts);
    if (lost) {
        if (!blood(f)) bleed(f, f->habit->bleed + 4);
        pe_mod_log(MOD_ID, "battle: %s lost limb mask 0x%x (crawl=%d ground=%d no_hold=%d)",
                   f->pack->name, lost, f->dmg.crawling, f->dmg.grounded, f->dmg.no_hold);
    }
}

static int fire_burns(double x, double z, double up, int dir, int reach) {
    const int i = foe_in_flame(x, z, up, dir, reach);
    if (i < 0) return 0;
    Foe *f = &s_foe[i];
    EnemyCombatant *core = standing(f);
    const int damage = pe_re_area_damage(PE_RE_SHOT_FLAME, f->kind, PE_RE_AREA_FAR, s_fire_damage, PE_RE_AREA_DIRECT);
    hurt_now(i, HURT_FRAMES);
    pe_mod_log(MOD_ID, "battle: fire burns %s (life %d, damage %d)", f->pack->name, core->hpAlive, damage);
    hurt(core, damage);
    apply_element_and_limbs(f, PE_ELEM_FIRE, 1, 0, core->hpAlive, core->hpAliveCap);
    return 1;
}

/* The Flamethrower: each round PE's gun fires is a unit of fuel, PE_RE_FUEL_FRAMES of RE2's flames. PE's own
 * hit hurts the aimed foe; the flames hurt the others they meet, as much for as long. */

static int flames_in_hand(const PeRePlayApi *api, const ItemDataRecord *gun) {
    return gun && api && api->struct_size >= offsetof(PeRePlayApi, weapon_role) + sizeof api->weapon_role &&
           api->weapon_role && api->weapon_role(gun) == PE_RE_WEAPON_FLAMES;
}

static int flame_burns(double x, double z, double up, int dir) {
    const int i = foe_in_flame(x, z, up, dir, 0);
    if (i < 0) return 0;
    Foe *f = &s_foe[i];
    hurt_now(i, pe_re_area_flame_safe(f->kind));
    if (f->actor == s_flames.aimed || !s_flames.damage) return 1;
    EnemyCombatant *core = standing(f);
    const int damage = pe_re_area_flame_damage(f->kind, s_flames.damage);
    pe_mod_log(MOD_ID, "battle: flame burns %s (life %d, damage %d)", f->pack->name, core->hpAlive, damage);
    hurt(core, damage);
    apply_element_and_limbs(f, PE_ELEM_FIRE, 1, 0, core->hpAlive, core->hpAliveCap);
    return 1;
}

static const Foe *foe_aimed_at(const Foe *struck) {
    for (int i = 0; s_target && i < FOES; i++) {
        const uintptr_t actor = (uintptr_t)s_foe[i].actor, at = (uintptr_t)s_target;
        if (standing(&s_foe[i]) && at >= actor && at - actor < sizeof *s_foe[i].actor) return &s_foe[i];
    }
    return struck;
}

/* A round of a gun whose shot RE-Play draws itself: the game's flash, gunfire and sparks are left out
 * (pe_re_shot.c), as long as RE-Play can draw it */
static int on_weapon_shot(void *ctx, void *user) {
    (void)user;
    PeHookWeaponShot *shot = ctx;
    const PeRePlayApi *api = re_api();
    if (!shot || !s_re.active || !api || api->struct_size < offsetof(PeRePlayApi, weapon_role) + sizeof api->weapon_role ||
        !api->weapon_role)
        return 0;
    const ItemDataRecord *gun = Inv_EquippedWeaponRecord();
    const int drawn = api->struct_size >= offsetof(PeRePlayApi, battle_flames) + sizeof api->battle_flames &&
                      api->battle_flames && api->units_per_pe_unit && api->units_per_pe_unit() > 0;
    const int part = shot->part == PE_SHOT_HIT ? PE_RE_SHOT_PART_HIT : PE_RE_SHOT_PART_ROUND;
    if (gun && pe_re_shot_shown(api->weapon_role(gun), part, drawn, &shot->effect, &shot->sound) && part == PE_RE_SHOT_PART_ROUND &&
        !s_shot_said++)
        pe_mod_log(MOD_ID, "battle: the game's shot is hidden for this gun; RE-Play draws its own");
    return 0;
}

static int on_weapon_fired(void *ctx, void *user) {
    (void)ctx, (void)user;
    if (s_re.active) {
        s_re.loud_until = (unsigned)g_BattleFrameCounter + 150u;
        if (flames_in_hand(re_api(), Inv_EquippedWeaponRecord())) s_flames.left += PE_RE_FUEL_FRAMES;
    }
    return 0;
}

/* A frame of the burst, from where Aya stands to the foe she aims at, level if that is high enough */
static void step_flames(const FieldActor *aya) {
    if (s_flames.left <= 0 || g_BattleModeState != 0 || (g_GameStateFlags & (4 | 0x100))) return;
    const PeRePlayApi *api = re_api();
    const double scale = api && api->units_per_pe_unit ? api->units_per_pe_unit() : 0;
    if (scale <= 0 || api->struct_size < offsetof(PeRePlayApi, battle_flames) + sizeof api->battle_flames || !api->battle_flames) {
        s_flames.left = 0;
        return;
    }
    const double x = aya->pos_x / 65536.0, z = aya->pos_z / 65536.0;
    const Foe *foe = foe_aimed_at(foe_of_actor(s_flames.aimed));
    const PeReFlameNozzle *n = pe_re_flame_nozzle;
    double c = 0, s = 0;
    if (foe && foe->actor) {
        double at[2];
        hit_centre(foe, at);
        const double dx = at[0] - x, dz = at[1] - z, d = hypot(dx, dz);
        if (d > 0) c = dx / d, s = dz / d;
        const PeBody *b = body_of(foe->kind);
        const double centre = -foe->box[0][1] * foe->per;
        for (int k = 0; b && k < 3; k++) {
            const PeReFlameNozzle *m = &pe_re_flame_nozzle[k];
            const double on = d * scale - m->ahead;
            const double up = m->up + (on > 0 ? on * m->rise / sqrt(4096.0 * 4096.0 - (double)m->rise * m->rise) : 0);
            if (fabs(up - centre) <= b->box[0].h + 100) { n = m; break; }
        }
    }
    if (!c && !s) {
        s_flames.left = 0;
        return;
    }
    s_flames.left--;
    if (api->battle_flames(++s_flames.frame, x + (n->ahead * c - n->side * s) / scale, z + (n->ahead * s + n->side * c) / scale,
                           n->up, (int)lround(-atan2(s, c) * 2048 / PE_PI) & 4095, n->rise, flame_burns) && s_flames.frame == 1)
        pe_mod_log(MOD_ID, "battle: no flames from the Flamethrower (no room for them, or no art)");
    if (!s_flames.left) s_flames.frame = 0;
}

/* Which of RE2's area rules the gun in hand has, or -1 */
static int area_shot(const PeRePlayApi *api, const ItemDataRecord *gun) {
    const int item = api->struct_size >= offsetof(PeRePlayApi, weapon_item) + sizeof api->weapon_item && api->weapon_item
                         ? api->weapon_item(gun) : 0;
    switch (api->weapon_role(gun)) {
    case PE_RE_WEAPON_CLOSE_SHOTGUN: return item == 8 ? PE_RE_SHOT_CUSTOM_SHOTGUN : PE_RE_SHOT_SHOTGUN;
    case PE_RE_WEAPON_SPARK_BEAM: return PE_RE_SHOT_SPARK;
    case PE_RE_WEAPON_PIERCING: return PE_RE_SHOT_CUSTOM_MAGNUM;
    case PE_RE_WEAPON_ROCKET: return PE_RE_SHOT_ROCKET;
    case PE_RE_WEAPON_GRENADE_SPLASH: {
        const char *round = pe_re_weapon_ammo_type(gun);
        return round && !strcmp(round, "re2.flame") ? PE_RE_SHOT_FLAME
             : round && !strcmp(round, "re2.acid") ? PE_RE_SHOT_ACID : PE_RE_SHOT_EXPLOSIVE;
    }
    default: return -1;
    }
}

/* PE's rocket (action 6) hits every enemy on the field (Battle_ResolveHitOnTimer), the aimed one and the rest
 * in the field's order; RE2's only those by where it bursts. The others' hits still to come are taken back,
 * and `s_spared`'s own, under way, once the game has run it (on_enemy_hit_end). */
enum { PE_ROCKET = 6, HIT_BITS = 0x6000, HIT_TO_COME = 0x2000 };
static int on_target_preview(void *ctx, void *user) {
    (void)user;
    const PeHookTargetPreview *p = ctx;
    if (p && p->object) s_target = p->object;
    return 0;
}
static int on_enemy_hit_end(void *ctx, void *user) {
    (void)user;
    const Foe *f = s_spared && ctx == s_spared ? foe_of_actor(ctx) : NULL;
    if (f && f->actor->state) ((EnemyCombatant *)f->actor->state)->coreFlags &= ~HIT_BITS;
    if (f) s_spared = NULL;
    return 0;
}

/* The held room's walls for an area weapon, by the game's own tests (PeRePlayApi.battle_shot_blocked and
 * battle_round_inside): 1 in the way, 0 not, -1 not known */
static int walls_shot(const PeRePlayApi *api, const double me[2], const double at[2], double up) {
    if (api->struct_size < offsetof(PeRePlayApi, battle_shot_blocked) + sizeof api->battle_shot_blocked ||
        !api->battle_shot_blocked)
        return -1;
    const double from = -k_aya_body.y;   /* her body's middle */
    return api->battle_shot_blocked(me[0], me[1], from, at[0], at[1], up);
}
typedef struct { const PeRePlayApi *api; double me[2], c, s, scale; } AreaWalls;
static int round_walled(void *ctx, double ahead, double side, double up) {
    const AreaWalls *w = ctx;
    if (w->api->struct_size < offsetof(PeRePlayApi, battle_round_inside) + sizeof w->api->battle_round_inside ||
        !w->api->battle_round_inside)
        return 0;
    const double x = w->me[0] + (ahead * w->c - side * w->s) / w->scale, z = w->me[1] + (ahead * w->s + side * w->c) / w->scale;
    return w->api->battle_round_inside(x, z, up, 2) == 1;   /* Esp_0f's Sca_get_ground, 2 wide */
}

static void area_hit(PeHookEnemyDamage *hit, const Foe *struck, const EnemyCombatant *core) {
    const Foe *primary = struck;
    if (!hit->ordinary || !g_PlayerEntity || hit->source != g_PlayerEntity->state || !primary->actor) return;
    const Combatant *aya = hit->source;
    const ItemDataRecord *gun = Inv_EquippedWeaponRecord();
    /* a shot from the gun in hand: Aya's action id is the fired weapon's kind (2 shotgun, 5 launcher) */
    if (!gun || !aya->action || aya->action->actionCode.actionId != gun->kind) return;
    const PeRePlayApi *api = re_api();
    if (!api || api->struct_size < offsetof(PeRePlayApi, weapon_role) + sizeof api->weapon_role || !api->weapon_role ||
        !api->units_per_pe_unit)
        return;
    const int shot = area_shot(api, gun);
    if (shot < 0) return;
    const int now = (int)g_BattleFrameCounter, since = now - s_shot_frame;
    if (aya->action == s_shot_action && since >= 0 && since < SHOT_FRAMES) return;
    s_shot_action = aya->action;
    s_shot_frame = now;
    const int rocket = gun->kind == PE_ROCKET;
    if (rocket) primary = foe_aimed_at(struck);
    const double scale = api->units_per_pe_unit();   /* RE2 units to a field unit */
    if (scale <= 0) return;
    const double me[2] = {g_PlayerEntity->pos_x / 65536.0, g_PlayerEntity->pos_z / 65536.0};
    double at[2];
    hit_centre(primary, at);
    const double dx = (at[0] - me[0]) * scale, dz = (at[1] - me[1]) * scale, distance = hypot(dx, dz);
    if (distance <= 0) return;

    PeReAreaFoe foes[FOES];
    int index[FOES], count = 0, aimed = -1;
    for (int i = 0; i < FOES; i++) {
        const Foe *foe = &s_foe[i];
        if (foe != primary && (!standing(foe) || unhurt(foe))) continue;
        hit_centre(foe, at);
        const double x = (at[0] - me[0]) * scale, z = (at[1] - me[1]) * scale;
        const PeBody *body = body_of(foe->kind);
        if (foe == primary) aimed = count;
        const double centre = -foe->box[0][1] * foe->per;   /* above her floor */
        foes[count] = (PeReAreaFoe){foe->kind, (x * dx + z * dz) / distance, (z * dx - x * dz) / distance,
                                    body ? body->box[0].w : 0, 0, foe->lift * foe->per, centre,
                                    body ? body->box[0].h : 0, 0};
        /* the room's walls in the line of fire, from her body's middle to its (RE2 aims neck to neck) */
        foes[count].walled = foe != primary && walls_shot(api, me, at, centre) == 1;
        index[count++] = i;
    }
    if (aimed < 0) return;
    PeReAreaBurst burst = {0, 0, 0};
    AreaWalls walls = {api, {me[0], me[1]}, dx / distance, dz / distance, scale};
    pe_re_area_shot_walls(shot, foes, count, aimed, rnd, &burst, round_walled, &walls);

    /* The shotguns' near hit is death to RE2's zombies, which PE's shotgun isn't on its own */
    const int shell = shot == PE_RE_SHOT_SHOTGUN || shot == PE_RE_SHOT_CUSTOM_SHOTGUN, base = *hit->damage;
    const int as = foes[aimed].hit ? foes[aimed].hit : PE_RE_AREA_DIRECT;
    if (shell && room_zombie(primary) && pe_re_area_kills(shot, primary->kind, as) && base < core->hpAlive)
        *hit->damage = core->hpAlive;
    hurt_now(index[aimed], HURT_FRAMES);

    static const char *const k_shot[] = {"explosive round", "flame round", "acid round", "Sparkshot", "rocket",
                                         "shotgun shell", "Custom Shotgun shell", "Custom Magnum round"};
    char others[160] = "";
    int hits = 1;
    /* the Sparkshot's arcs, to the aimed foe and from it to the others */
    const int bolts = shot == PE_RE_SHOT_SPARK &&
                      api->struct_size >= offsetof(PeRePlayApi, battle_bolt) + sizeof api->battle_bolt && api->battle_bolt;
    const double px = primary->actor->pos_x / 65536.0, pz = primary->actor->pos_z / 65536.0;
    if (bolts) api->battle_bolt(me[0], me[1], px, pz, 18);
    for (int k = 0; k < count; k++) {
        const Foe *foe = &s_foe[index[k]];
        EnemyCombatant *other = (EnemyCombatant *)foe->actor->state;
        if (rocket && k != aimed && !foes[k].hit) {
            if (foe == struck) *hit->damage = 0, s_spared = foe->actor;
            else if ((other->coreFlags & HIT_BITS) == HIT_TO_COME) other->coreFlags &= ~HIT_BITS;
        }
        if (k == aimed || !foes[k].hit) continue;
        if (foe == struck || (rocket && (other->coreFlags & HIT_BITS) == HIT_TO_COME)) {   /* the game hurts it itself */
            hits++, hurt_now(index[k], HURT_FRAMES);
            continue;
        }
        int damage = pe_re_area_damage(shot, foe->kind, foes[k].hit, base, as);
        if (shell && room_zombie(foe) && pe_re_area_kills(shot, foe->kind, foes[k].hit) && damage < other->hpAlive)
            damage = other->hpAlive;
        const size_t n = strlen(others);
        snprintf(others + n, sizeof others - n, " %d for %d of %d", index[k], damage, other->hpAlive);
        hurt(other, damage);
        apply_element_and_limbs(&s_foe[index[k]], shot_element(shot, 0), 1, 0, other->hpAlive, other->hpAliveCap);
        hurt_now(index[k], HURT_FRAMES), hits++;
        if (bolts) api->battle_bolt(px, pz, foe->actor->pos_x / 65536.0, foe->actor->pos_z / 65536.0, 18);
    }
    pe_mod_log(MOD_ID, "battle: %s hit %d (%s at %.0f, life %d, damage %d; others%s)", k_shot[shot], hits, primary->pack->name,
               distance, primary == struck ? core->hpAlive : standing(primary)->hpAlive, primary == struck ? *hit->damage : base,
               *others ? others : " none");

    /* the flame round's burst and the fire it leaves */
    if (shot == PE_RE_SHOT_FLAME &&
        api->struct_size >= offsetof(PeRePlayApi, battle_fire) + sizeof api->battle_fire && api->battle_fire) {
        const double c = dx / distance, s = dz / distance;
        s_fire_damage = base;
        if (api->battle_fire(me[0] + (burst.ahead * c - burst.side * s) / scale, me[1] + (burst.ahead * s + burst.side * c) / scale,
                             burst.up, (int)lround(-atan2(dz, dx) * 2048 / PE_PI) & 4095, fire_burns))
            pe_mod_log(MOD_ID, "battle: no fire from the flame round (no room for it, or no art)");
    }
}

/* A hit Aya lands on one of ours: RE-Play's headshot rule, an area weapon's other foes, the Alligator's
 * canister, and the Super Tyrant kept alive for the launcher */
static int on_enemy_damage(void *ctx, void *user) {
    (void)user;
    PeHookEnemyDamage *hit = ctx;
    Foe *f = hit && *hit->damage > 0 ? foe_of_actor(hit->target) : NULL;
    EnemyCombatant *core = f && f->actor ? (EnemyCombatant *)f->actor->state : NULL;
    if (!core || core->hpAlive <= 0) return 0;
    if (unhurt(f)) { *hit->damage = 0, core->coreFlags &= ~0x400u; return 0; }
    const int aya = g_PlayerEntity && hit->source == g_PlayerEntity->state;
    const PeRePlayApi *api = re_api();
    const ItemDataRecord *gun = Inv_EquippedWeaponRecord();
    int decap = 0;
    if (aya && hit->ordinary && f->slot >= 0 && api &&
        api->struct_size >= offsetof(PeRePlayApi, battle_headshot) + sizeof api->battle_headshot && api->battle_headshot) {
        const int wclass = headshot_class(api, gun);
        int hs = 0;
        const int next = wclass < 0 ? 0 : api->battle_headshot((uint8_t)f->slot, wclass, core->hpAlive, core->hpAliveCap,
                                                               *hit->damage, &hs, &decap);
        if (hs) {
            *hit->damage = next;
            pe_mod_log(MOD_ID, "battle: %s on %s (class %d, %d of %d)", decap ? "headshot, decapitated" : "headshot",
                       f->pack->name, wclass, next, core->hpAlive);
            pe_toast(decap ? "Headshot! Decapitated!" : "Headshot!");
        }
    }
    const int flames = aya && hit->ordinary && flames_in_hand(api, gun);
    if (flames) s_flames.damage = *hit->damage, s_flames.aimed = f->actor;
    area_hit(hit, f, core);
    if (aya && hit->ordinary) {
        const int shot = gun && api && api->struct_size >= offsetof(PeRePlayApi, weapon_role) + sizeof api->weapon_role &&
                                 api->weapon_role
                             ? area_shot(api, gun)
                             : -1;
        apply_element_and_limbs(f, shot_element(shot, flames), shot_heavy(shot, gun), decap,
                                core->hpAlive - *hit->damage, core->hpAliveCap);
    }
    if (tyrant_stands(f) || g5_lives(f, *hit->damage, core->hpAlive)) {
        /* EM2B.C: it stays alive until the launcher's shot (the game's instant death too); EM36.C: G's last form
         * until its death is over */
        core->coreFlags &= ~0x400u;
        if (*hit->damage >= core->hpAlive) *hit->damage = core->hpAlive - 1;
    }
    /* EM23.C: a shot at the canister in its mouth sets it off (not a punch, not the game's action 8) */
    if (f->habit == &k_alligator && s_battle.canister && aya && hit->ordinary && gun && gun->kind >= 1 && gun->kind < 8 &&
        ((const Combatant *)hit->source)->action && ((const Combatant *)hit->source)->action->actionCode.actionId != 8) {
        if (*hit->damage < core->hpAlive) *hit->damage = core->hpAlive;
        s_battle.canister = 0, s_battle.detonated = 1;
        const int blast = pack_anim(f->pack, "canister");   /* its head blown apart, its own death */
        if (blast >= 0) s_ctl->set_death((int)(f - s_foe), blast);
        pe_toast("The gas canister exploded.");
        pe_mod_log(MOD_ID, "battle: Aya shot the Alligator's gas canister%s", blast >= 0 ? "" : " (its pack has no \"canister\" clip)");
    }
    if (*hit->damage >= core->hpAlive && (f->kind == 0x25 || f->kind == 0x28))
        spawn_death_young(f);
    return 0;
}

/* The Super Tyrant's two fights in 7-02. The first ends once it is worn down (EM2B.C: Life under 20000), or after
 * 1800 frames (the room's proc 10), and the room shows the launcher thrown to her. The second starts with it at her
 * feet: Square picks it up, and with a full time bar Square fires it; the room shows the rest (pe_re_scd.c boss_end). */
#define WEARS_DOWN_FRAMES 1800u
static int leaves_for_scene(void) {
    s_ctl->set_death_pose(s_cur, 1);
    s_ctl->defeat(s_cur);
    return 1;
}
static int step_launcher(Foe *f) {
    if (!tyrant_stands(f)) return 0;
    EnemyCombatant *core = f->actor ? (EnemyCombatant *)f->actor->state : NULL;
    Combatant *aya = g_PlayerEntity ? (Combatant *)g_PlayerEntity->state : NULL;
    if (!core || core->hpAlive <= 0 || !aya || !aya->curHP) return 0;
    if (s_battle.wears_down) {
        if (core->hpAlive > 1 && ++s_battle.lasted < WEARS_DOWN_FRAMES) return 0;
        s_battle.wears_down = 0;
        pe_mod_log(MOD_ID, "battle: the Tyrant is %s: the room throws her the launcher", core->hpAlive > 1 ? "still up after a minute" : "worn down");
        return leaves_for_scene();
    }
    if (f->frames == 1) pe_toast("The rocket launcher is here. Square to pick it up.");
    if (g_BattleModeState != 0 || (g_GameStateFlags & 0x100) || !(g_FieldPadPressed & BATTLE_SQUARE)) return 0;
    g_FieldPadPressed &= ~BATTLE_SQUARE;
    if (s_battle.launcher == LAUNCHER_DROPPED) {
        s_battle.launcher = LAUNCHER_HELD;
        pe_toast("Rocket launcher ready. At full ATB, press Square to fire.");
        pe_mod_log(MOD_ID, "battle: Aya picked up the Tyrant's rocket launcher");
    } else if (aya->atb >= CHARGE_FULL) {
        s_battle.launcher = LAUNCHER_FIRED;
        aya->atb = 0;
        pe_mod_log(MOD_ID, "battle: Aya fired the rocket launcher");
        return leaves_for_scene();
    } else {
        pe_toast("Wait for full ATB, then press Square to fire.");
    }
    return 0;
}

/* A kind that finishes her, by the move that took the last of her life */
static int finisher_kind(const Foe *f) {
    return f->habit == &k_crow || f->habit == &k_alligator || f->habit == &k_mr_x || f->habit == &k_super_tyrant ||
           f->habit == &k_ivy || f->habit == &k_poison_ivy || g5_can(f, pe_g5_swallow, pe_g5_swallow_stages);
}
static int finishes(const Foe *f, int move) {
    return f->habit == &k_crow || f->habit == &k_alligator || f->habit == &k_ivy || f->habit == &k_poison_ivy ||
           (f->habit == &k_mr_x && move == 2) || (f->habit == &k_super_tyrant && move == 4);
}

static void lift_toward(Foe *f, int target, int step) {
    const int delta = target - f->lift;
    s_ctl->set_lift(s_cur, f->lift + (delta < -step ? -step : delta > step ? step : delta));
}

/* Its think with Aya down: PE_CONTROL_DONE, or -1 while its own rules go on (her fall plays, or it isn't
 * one finishing her; once the game stops the battle's time, that one stands). The game asks the defeat
 * to wait after its own step, so the finish's frame `age` is the one it asked for the frame before. */
static int finish(Foe *f) {
    if (!s_fin.decided) {
        s_fin.decided = 1;
        /* the blow that took the last of her life: known as it landed, else the foe that landed last */
        const int k = s_re.killer >= 0 ? s_re.killer : s_re.last;
        const int move = s_re.killer >= 0 ? s_re.killer_blow : s_re.last_blow;
        if (k >= 0 && k < FOES && s_foe[k].used && finishes(&s_foe[k], move)) {
            s_fin.foe = k, s_fin.crow = s_foe[k].habit == &k_crow;
            pe_mod_log(MOD_ID, "battle: %s finishes Aya (move %d)", s_foe[k].pack->name, move);
        }
        /* G's last form takes her, whatever brought her down (Em36_mv00_br) */
        for (int i = 0; i < FOES && s_fin.foe < 0; i++)
            if (g5_takes(&s_foe[i])) s_fin.foe = i, pe_mod_log(MOD_ID, "battle: %s takes Aya", s_foe[i].pack->name);
    }
    const int in = s_fin.foe == s_cur ||
                   (s_fin.foe >= 0 && s_fin.crow && f->habit == &k_crow && f->per > 0 && s_v->aya_dist * f->per < 1800);
    if (!in || s_fin.over) {
        s_ctl->think_after_aya(s_cur, 0);
        return -1;
    }
    if (!s_fin.asked) return -1;
    step_flecks(s_cur);
    if (f->kind == 0x36 && f->shape.on) return g5_swallow(f);
    const PeEnemyPack *p = f->pack;
    const int age = s_fin.asked - 1;
    if (s_fin.crow && age < 120) {   /* EM21: the flock waits 120 frames before landing near the body */
        lift_toward(f, p->altitude, 12);
        turn_by(f, want_facing(), 0x90);
        if (f->anim != p->role[PE_ANIM_WALK]) play(f, p->role[PE_ANIM_WALK], 1);
        return PE_CONTROL_DONE;
    }
    if (s_fin.crow) lift_toward(f, 0, 30);
    const int land = s_fin.crow ? pack_anim(p, "land") : -1;
    const int landing = land >= 0 && age - 120 < p->anim[land].frames * 30.0 / p->fps;
    const int clip = landing ? land : pack_anim(p, s_fin.crow ? "feed" : "finish");
    if (clip < 0) {   /* nothing to play: the killer's finish is over; another stands */
        if (s_fin.foe == s_cur) s_fin.over = 1;
        else s_ctl->think_after_aya(s_cur, 0);
        return PE_CONTROL_DONE;
    }
    if (f->anim != clip) {
        play(f, clip, s_fin.crow);   /* a crow's land and feed go round; a finish plays once */
        f->finish_last = 0;
        return PE_CONTROL_DONE;
    }
    if (!s_fin.crow && f->finish_last) {   /* its last frame was shown: the defeat goes on */
        s_fin.over = 1;
        return PE_CONTROL_DONE;
    }
    f->finish_last = s_v->clip_done;
    if (!s_fin.crow) {
        step_travel(f);
        double pos[2];
        FieldActor *aya = g_PlayerEntity;
        if (aya && f->habit != &k_alligator && f->habit != &k_ivy && f->habit != &k_poison_ivy &&
            !part_xz(f, f->habit == &k_mr_x ? 12 : 10, 0, pos)) {
            aya->pos_x = (s32)lround(pos[0] * 65536);   /* she goes where its hand has her */
            aya->pos_z = (s32)lround(pos[1] * 65536);
        }
    }
    return PE_CONTROL_DONE;
}

/* The game asks whether the defeat waits: while a finish plays */
static int on_player_defeat(void *ctx, void *user) {
    (void)ctx, (void)user;
    if (s_fin.foe < 0 || s_fin.over) return 0;
    const Foe *f = &s_foe[s_fin.foe];
    if (!f->used || f->hp <= 0 || s_fin.asked >= 300) {
        s_fin.over = 1;
        return 0;
    }
    s_fin.asked++;
    return 1;
}

/* ---- the controller ---- */

/* RE2's kind from the pack's source in the store ("re2:enemy/em10..." is kind 0x10) */
static int kind_of_source(const char *source) {
    unsigned kind;
    return source && !strncmp(source, "re2:enemy/em", 12) && sscanf(source + 12, "%2x", &kind) == 1 ? (int)kind : -1;
}

/* RE2 units to a field unit: the played room's scale, else the pack's own */
static double units(const PeEnemyPack *pack) {
    const PeRePlayApi *api = re_api();
    const double per = api && api->units_per_pe_unit ? api->units_per_pe_unit() : 0;
    return per > 0 ? per : pack->source_scale > 0 ? 1.0 / pack->source_scale : 0;
}

/* ---- bodies that change shape ---- */

static const PeReShapes *shapes_of(const Foe *f) {
    return pe_re_shapes_of(import_store(), "re2", (unsigned)f->kind);
}

/* The pack is drawn, and its bones measured, by the game as this controller's to fight with; the service hands
 * it over to read, and a changed body is written into it in place (its numbers only; pe_re_shape_pack puts all
 * of it back from the disc's own). */
static void wear_shape(const Foe *f, const PeReShape *shape) {
    const PeReShapes *shapes = shapes_of(f);
    if (shapes && f->pack) pe_re_shape_pack((PeEnemyPack *)(uintptr_t)f->pack, shapes, shape);
}

/* An importer guesses a pack's size from how tall its idle pose stands, a few hundredths off the room it is
 * fought in. The room's scale is exact, and what RE2 measures (a reach, a body's box) is in it, so the pack is
 * put in that. Once: its scale then says so. */
static void fit_size(const Foe *f) {
    PeEnemyPack *p = (PeEnemyPack *)(uintptr_t)f->pack;
    const double k = p->source_scale > 0 && f->per > 0 ? 1.0 / (f->per * p->source_scale) : 1;
    if (fabs(k - 1) < 1e-4 || k < 0.5 || k > 2) return;
    for (int i = 0; i < p->bones; i++) {
        PeEnemyBone *b = &p->bone[i];
        b->x = (int16_t)lround(b->x * k), b->y = (int16_t)lround(b->y * k), b->z = (int16_t)lround(b->z * k);
    }
    for (int i = 0; i < p->vertices; i++) {
        PeEnemyVertex *v = &p->vertex[i];
        v->x = (int16_t)lround(v->x * k), v->y = (int16_t)lround(v->y * k), v->z = (int16_t)lround(v->z * k);
    }
    for (int a = 0; a < p->anims; a++)
        for (int i = 0; i < p->anim[a].frames; i++)
            for (int c = 0; c < 3; c++) {
                int16_t *at = &p->anim[a].data[i * (3 + 3 * p->bones) + c];
                *at = (int16_t)lround(*at * k);
                if (p->anim[a].travel) p->anim[a].travel[3 * i + c] = (int16_t)lround(p->anim[a].travel[3 * i + c] * k);
            }
    p->source_scale *= k;
}

/* Its body as the fight begins: G's fourth form upright or on all fours, its last form's mouth */
static void begin_shape(Foe *f) {
    const int licker = f->kind == 0x22 || f->kind == 0x24;
    if (!shapes_of(f)) {   /* nothing to grow it with: its tongue stays in, as when it isn't out */
        if (licker) pe_re_shape_pack_fold((PeEnemyPack *)(uintptr_t)f->pack, 1u << PE_RE2_LICKER_TONGUE);
        return;
    }
    f->shaped_attacks = f->attacks_started;
    if (licker) pe_re2_shape_licker(&f->shape, &f->shaping);
    else if (f->kind == 0x28) pe_re2_shape_adult_g(&f->shape, &f->shaping);
    else if (f->kind == 0x2B) pe_re2_shape_tyrant(&f->shape, &f->shaping);
    else if (f->kind == 0x30) pe_re2_shape_g1(&f->shape, &f->shaping);
    else if (f->kind == 0x31) pe_re2_shape_g2(&f->shape, &f->shaping);
    else if (f->kind == 0x33) pe_re2_shape_g3(&f->shape, &f->shaping);
    else if (f->kind == 0x36) pe_re2_shape_g5(&f->shape, &f->shaping), f->reach_out = 2200;
    else if (f->habit == &k_g4_upright) pe_re2_shape_g4_upright(&f->shape, &f->shaping);
    else if (f->kind == 0x34) pe_re2_shape_g4_beast(&f->shape, &f->shaping);
    else return;
    wear_shape(f, &f->shape);
}

/* Its move made a sound in the frames it played since the last: a frame the clip marks with one */
static int move_sounded(const Foe *f) {
    const PeEnemyPack *p = f->pack;
    if (!p || f->anim < 0 || f->anim >= p->anims || !p->anim[f->anim].event || p->anim[f->anim].frames <= 0) return 0;
    const int n = p->anim[f->anim].frames, to = (int)f->frame, from = (int)f->prev_frame;
    if (to == from) return 0;
    for (int i = from + 1, k = 0; k < n; i++, k++) {
        const int at = ((i % n) + n) % n;
        if (p->anim[f->anim].event[at] & PE_ENEMY_EVENT_SOUND) return 1;
        if (at == ((to % n) + n) % n) break;
    }
    return 0;
}

static unsigned shape_rnd(void *ctx) { (void)ctx; return (unsigned)(rnd() * 256); }

/* A frame of what moves by itself: the fourth form's jaws, the last form's mouth */
static void step_shape(Foe *f) {
    static const PeReShapeHost h = {NULL, shape_rnd, NULL, NULL};
    if (!f->shape.on) return;
    if (f->kind == 0x36) {   /* its mouth, then its eyes (Em36_core_me_mv, its Move_cnt) */
        const PeReShapeHost g5 = {f, shape_rnd, g5_burst, g5_cry};
        const int was = f->bite;
        if (f->mouth_rest) f->mouth_rest--;
        f->shaping.facing = (int16_t)f->facing;
        f->bite = pe_re2_shape_g5_step(&f->shape, &f->shaping, &g5, mouth_from_aya(f) < 3000);
        pe_re2_shape_g5_eyes(&f->shape, &f->shaping, &g5, (unsigned)f->frames);
        if (was != PE_RE2_G5_SWAYS && f->bite == PE_RE2_G5_SWAYS) f->mouth_rest = 5;
    } else if (f->kind == 0x28) {                       /* its breath, and its eye as its move makes a sound */
        pe_re2_shape_adult_g_step(&f->shape, &f->shaping, &h, shapes_of(f), move_sounded(f));
    } else if (f->kind == 0x30) {                       /* its eye opens wide when hit, flutters dying */
        if (f->hp <= 0) pe_re2_shape_g2_dies(&f->shaping);
        else if (s_v->hurt) pe_re2_shape_g2_hurt(&f->shaping);
        pe_re2_shape_g1_step(&f->shape, &f->shaping, &h);
    } else if (f->kind == 0x31) {                       /* its roar fills it out; its eye blinks when hit */
        if (f->hp <= 0 && f->shaping.mode == 2 && s_v->clip_done) pe_re2_shape_g2_dead(&f->shaping);
        else if (f->hp <= 0 && f->shaping.mode != 2) pe_re2_shape_g2_dies(&f->shaping);
        else if (s_v->hurt) pe_re2_shape_g2_hurt(&f->shaping);
        if (f->move == 7 && f->anim >= 0) pe_re2_shape_g2_roar(&f->shape, &f->shaping, shapes_of(f), (int)f->frame);
        pe_re2_shape_g2_step(&f->shape, &f->shaping, &h);
    } else if (f->kind == 0x33) {                       /* its heart beats; its eye looks at Aya, blinks when hit */
        const int holds = (s_re.state == PE_RE_PLAYER_HELD || s_re.state == PE_RE_PLAYER_DIED_HELD) &&
                          s_re.foe == (int)(f - s_foe);
        if (s_v->hurt && f->hp > 0) pe_re2_shape_g3_hurt(&f->shaping);
        pe_re2_shape_g3_twitch(&f->shaping, holds);
        pe_re2_shape_g3_step(&f->shape, &f->shaping, &h, f->state != ST_ENTER, s_v->aya_bearing);
    } else if (f->kind == 0x2B) {                       /* its heart beats while it lives */
        if (f->hp <= 0) return;
        pe_re2_shape_tyrant_step(&f->shape, &f->shaping);
    } else if (f->kind == 0x22 || f->kind == 0x24) {   /* the tongue lashes out as its tongue attack starts */
        if (f->attacks_started != f->shaped_attacks && f->state == ST_ATTACK && f->move == 7)
            pe_re2_shape_licker_tongue(&f->shaping);
        f->shaped_attacks = f->attacks_started;
        if (!pe_re2_shape_licker_step(&f->shape, &f->shaping)) return;
    } else if (f->kind == 0x34) {                       /* its jaws, and its three eyes looking about */
        if (f->shaping.mouth) pe_re2_shape_g4_mouth(&f->shape, &f->shaping, &h);
        pe_re2_shape_g4_eyes(&f->shape, &f->shaping, &h, f->anim >= 0 ? (int)f->frame : 0, f->hp <= 0 && s_v->clip_done);
    } else if (f->shaping.mouth) pe_re2_shape_g4_mouth(&f->shape, &f->shaping, &h);
    else return;
    wear_shape(f, &f->shape);
}

static int claim(void *user, int foe, const PeEnemyPack *pack) {
    (void)user;
    const int kind = kind_of_source(pack->source);
    if (foe < 0 || foe >= FOES || !pe_habit_of(kind) || units(pack) <= 0) return 0;
    Foe *f = &s_foe[foe];
    memset(f, 0, sizeof *f);
    f->used = 1, f->pack = pack, f->kind = kind, f->habit = pe_habit_of(kind), f->per = units(pack);
    f->anim = -1, f->move = -1, f->travel_at = -1, f->slot = -1, f->parent = -1, f->seat_at = -1;
    f->mount = pe_re_mount_of("re2", (unsigned)kind);
    pe_enemy_damage_init(&f->dmg);
    f->dmg_prof = pe_re2_damage_profile(kind);
    f->perch_prof = pe_re2_perch_profile(kind);
    pe_enemy_perch_init(&f->perch, f->perch_prof);
    f->perch_walk_pct = 100;
    fit_size(f);
    if (f->habit == &k_g_arm) pe_g_arm_begin(&f->limb, 0), arm_skin_on(pack);
    seat_clips(f);
    wear_shape(f, NULL);                                       /* as built, whatever a fight before left */
    for (int i = 0; i < pack->vertices; i++)
        if (-pack->vertex[i].y > f->height) f->height = -pack->vertex[i].y;   /* floor y 0, -y up */
    memset(s_fleck[foe], 0, sizeof s_fleck[foe]);
    if (!s_re.active) {
        memset(&s_re, 0, sizeof s_re);
        s_re.active = 1, s_re.foe = s_re.blow = s_re.strike = s_re.killer = s_re.last = -1;
    }
    pe_mod_log(MOD_ID, "battle: %s fights as RE2's %s", pack->name, f->habit->name);
    return 1;
}

static void release(void *user, int foe) {
    (void)user;
    if (foe < 0 || foe >= FOES || !s_foe[foe].used) return;
    if ((s_foe[foe].kind == 0x25 || s_foe[foe].kind == 0x28) && !s_foe[foe].death_born) {
        const EnemyCombatant *core = s_foe[foe].actor ? (const EnemyCombatant *)s_foe[foe].actor->state : NULL;
        if (core && core->hpAlive <= 0) spawn_death_young(&s_foe[foe]);
    }
    if (s_foe[foe].slot >= 0) pe_re_stage_battle_parts_off((unsigned)s_foe[foe].slot);
    s_foe[foe].used = 0, s_foe[foe].gone = 1;
    int left = 0;
    for (int i = 0; i < FOES; i++) left += s_foe[i].used && s_foe[i].pack == s_arm_skin.pack;
    if (!left) arm_skin_off();             /* the pack as built, for whatever has it next */
}

/* A frame of G's arm: its own rules (pe_enemy_arm_re2.h), on RE2's own moves. One on its own, on PE's Fights
 * page, which RE2 hasn't, waves about and sweeps when Aya is as near as its tip goes. */
static void step_arm(Foe *f) {
    enum { TIP = 9366 };
    PeGArm *a = &f->limb;
    char why[120];
    const PeImpAnimation *moves = pe_re_clips(import_store(), "re2:enemy/em37/own", why, sizeof why);
    const Foe *g = f->parent >= 0 ? &s_foe[f->parent] : NULL;
    if (f->frames == 1) restart(f, f->pack->role[PE_ANIM_IDLE], 0);
    s_ctl->set_frame(s_cur, 0);                            /* its pose is its own (pose_arm) */
    if (g && g->g5 == G5_DIES) f->g5 = G5_DIES;            /* it dies with G: nothing left to fight */
    if (g) f->facing = g->facing, s_ctl->face(s_cur, f->facing);
    else if (f->slot >= 0) return;                         /* G hasn't placed it yet */
    else {
        const unsigned now = (unsigned)g_BattleFrameCounter;
        to_room(f, f->x, f->z, 0, a->pos);
        if (a->act == PE_G_ARM_IN) pe_g_arm_do(a, PE_G_ARM_WAVES, 0);
        if (a->act == PE_G_ARM_WAVES && a->step > 2) {
            turn_by(f, want_facing(), TURN_STEP);
            if (s_v->ready && s_v->aya_hp > 0 && s_v->aya_dist * f->per < TIP && pe_attack_ready(&s_pace, now))
                pe_g_arm_do(a, PE_G_ARM_SWEEPS, 0), pe_attack_started(&s_pace, now), s_ctl->spend_turn(s_cur);
        }
    }
    int32_t aya[3];
    to_room(f, s_v->aya_x, s_v->aya_z, 0, aya);
    const PeGArmView v = {aya[0], aya[2], f->touched, s_re.state == PE_RE_PLAYER_STRUCK || s_re.state == PE_RE_PLAYER_HELD,
                          s_v->aya_hp > 0, !g || (g->hp > 0 && g->g5 != G5_DIES)};
    const PeGArmHost h = arm_host(f);
    const int hit = pe_g_arm_step(a, moves, &v, &h);
    if (hit) {
        f->move = a->move;
        f->own_blow = (PeBlow){.move = a->move, .damage = hit};
        f->blow = &f->own_blow;
        hit_with(f, f->pack->attacks ? f->pack->attack[0].power : 1);
        f->blow = NULL;
    }
    double at[3];
    from_room(f, a->pos, at);
    go(at[0] - s_v->x, at[2] - s_v->z);
    f->lift = (int)lround(-at[1]);
    s_ctl->set_lift(s_cur, f->lift);
}

/* Wall, ceiling, and ledge combat (lickers, giant spider, giant moth, G fourth form).
 * Returns 1 while the enemy is off the ground and handled by the vertical surface state machine. */
static int step_perch(Foe *f, int may) {
    if (!f->perch_prof) return 0;
    const int loud = pe_re_stage_player_running() || s_re.loud_until > (unsigned)g_BattleFrameCounter;
    const int base_speed = (int)lround(f->pack->speed * f->per);
    const int can_climb = may && f->state != ST_ATTACK && f->state != ST_LEAP && f->state != ST_STAGGER && !f->holding;
    PePerchOut out;
    const int aloft = pe_enemy_perch_step(f->perch_prof, &f->perch, (int)(s_v->aya_dist * f->per), base_speed, loud,
                                          s_v->hurt != 0, can_climb, (unsigned)(rnd() * 100), &out);
    f->perch_walk_pct = out.walk_speed_pct;
    f->perch_no_leap = out.suppress_leap;
    if (out.events & PE_PERCH_EVT_CLIMBED) {
        s_ctl->spend_turn(s_cur);
        pe_mod_log(MOD_ID, "battle: %s climbs to surface %d", f->pack->name, f->perch_prof->surface);
    }
    if (out.events & PE_PERCH_EVT_HOPPED) pe_mod_log(MOD_ID, "battle: %s leaps to another ledge", f->pack->name);
    if (out.events & PE_PERCH_EVT_DRIP) {
        f->own_blow = (PeBlow){11, 0, 1, 0, 0};
        f->blow = &f->own_blow;
        hit_with(f, 1);
        pe_mod_log(MOD_ID, "battle: %s drips poison from above", f->pack->name);
    }
    if (out.events & PE_PERCH_EVT_DROP_HIT) {
        land(f, out.damage, 0, 1);
        pe_mod_log(MOD_ID, "battle: %s drops on Aya for %d", f->pack->name, out.damage);
    }
    if (out.events & PE_PERCH_EVT_LANDED) {
        s_ctl->set_lift(s_cur, 0);
        const int land_clip = pack_anim(f->pack, "leap_land");
        if (land_clip >= 0) restart(f, land_clip, 0);
        else idle(f);
    }
    if (!aloft) return 0;
    turn_by(f, want_facing(), TURN_STEP);
    s_ctl->set_lift(s_cur, out.lift > 0 ? (int)lround(out.lift / f->per) : 0);
    if (out.move_fwd) step_along(f, out.move_fwd / f->per);
    if (out.move_side) {
        const double ang = f->facing * 2 * PE_PI / 4096.0;
        go(cos(ang) * out.move_side / f->per, -sin(ang) * out.move_side / f->per);
    }
    int clip = -1;
    if (f->perch.phase == PE_PERCH_LEAP_LEDGE) clip = pack_anim(f->pack, "leap");
    else if (f->perch.phase == PE_PERCH_DROP) clip = pack_anim(f->pack, "leap_fall");
    if (clip < 0) {
        const int walk_c = f->pack->role[PE_ANIM_WALK], idle_c = f->pack->role[PE_ANIM_IDLE];
        clip = (out.move_fwd || f->perch.phase == PE_PERCH_CLIMB) && walk_c >= 0 ? walk_c : idle_c;
    }
    if (clip >= 0) play(f, clip, 1);
    return 1;
}

/* Rate-limited enemy battle cries: pain on hurt, warning on approach/entry, and walk cues. */
static void step_enemy_cries(Foe *f, const PeEnemyFoeView *v) {
    const PeEnemyPack *pack = f->pack;
    if (!pack || !pack->sounds) return;
    if (f->cry_cd > 0) f->cry_cd--;
    if (f->step_sound_cd > 0) f->step_sound_cd--;
    if (v->hurt && !f->cry_cd) {
        const int s = pack->hurt_sound >= 0 ? pack->hurt_sound : pack->attack_sound;
        if (s >= 0 && s < pack->sounds && pack->sound[s].pcm) s_ctl->sound(s_cur, s), f->cry_cd = 18;
    } else if (f->frames == 1 && pack->attack_sound >= 0 && pack->attack_sound < pack->sounds &&
               pack->sound[pack->attack_sound].pcm) {
        s_ctl->sound(s_cur, pack->attack_sound);
        f->cry_cd = 30;
    } else if (f->state == ST_WALK && !f->step_sound_cd && pack->attack_sound >= 0 &&
               pack->attack_sound < pack->sounds && pack->sound[pack->attack_sound].pcm) {
        s_ctl->sound(s_cur, pack->attack_sound);
        f->step_sound_cd = 55;
    }
}

static int step(void *user, int foe, const PeEnemyFoeView *v) {
    (void)user;
    if (foe < 0 || foe >= FOES || !s_foe[foe].used) return PE_CONTROL_OWN;
    Foe *f = &s_foe[foe];
    s_cur = foe, s_v = v;
    /* a room enemy RE-Play's own battle placed: its kind is the room's */
    if (!f->frames && v->slot >= 0) {
        const PeRePlayApi *api = re_api();
        const int kind = api && api->battle_foe_kind ? api->battle_foe_kind((uint8_t)v->slot) : -1;
        if (pe_habit_of(kind)) f->kind = kind, f->habit = pe_habit_of(kind);
        f->dmg_prof = pe_re2_damage_profile(f->kind);
        const PeReEnemyPlacement *e = kind == 0x34 ? placed_at(v->slot) : NULL;
        if (e && !(e->behaviour & 0x3f)) f->habit = &k_g4_upright;
        f->perch_prof = f->habit == &k_g4_upright ? NULL : pe_re2_perch_profile(f->kind);
        pe_enemy_perch_init(&f->perch, f->perch_prof);
    }
    f->frames++;
    f->prev_frame = f->frame;
    f->pack = v->pack, f->anim = v->anim, f->frame = v->frame, f->facing = v->facing;
    f->x = v->x, f->z = v->z, f->slot = v->slot, f->lift = v->lift, f->hp = v->hp;
    f->actor = actor_at(v->x, v->z);   /* the view's place is its actor's */
    drop_missed_blow(f);
    f->radius = v->pack->radius;
    if (v->aya_hp > 0 && finisher_kind(f)) s_ctl->think_after_aya(s_cur, 1);   /* it may finish her */
    if (f->frames == 1) {
        tune_life(f);
        begin_shape(f);
        double at;
        if (f->kind == 0x36 && f->shape.on && v->slot >= 0 && in_room(f, &at)) {
            f->facing = LANE_FACING, s_ctl->face(s_cur, f->facing);
            if (g5_can(f, pe_g5_entrance, pe_g5_entrance_stages)) {   /* mv02: its mouth's weights from 0 */
                double sx, sz;   /* where mv02 starts it: up the tunnel, out of sight */
                memset(f->shape.weight[2], 0, sizeof f->shape.weight[2]), pe_re_shape_move(&f->shape, 2);
                if (!pe_re_stage_battle_point(0, G5_START_X, G5_START_Z, &sx, &sz)) go(sx - f->x, sz - f->z);
                g5_begin(f, G5_ENTERS);
            } else f->lane = LANE_ARRIVES;
        }
        if (f->habit == &k_alligator && s_battle.canister) pe_toast("The Alligator has the canister. Shoot it.");
        if (f->habit == &k_vine) s_ctl->set_lift(s_cur, (int)lround(2200.0 / f->per));   /* EM2F.C: drops from ceiling */
        if (start_clip(f)) return PE_CONTROL_DONE;
    }
    if (f->habit == &k_vine && f->lift > 0) {
        const int drop = (int)lround(140.0 / f->per);
        const int next = f->lift - (drop > 0 ? drop : 1);
        s_ctl->set_lift(s_cur, next > 0 ? next : 0);
        if (next > 0) return PE_CONTROL_DONE;
    }
    if (f->habit == &k_vine && !f->vine_cut && v->hp_max > 0 && v->hp * 2 <= v->hp_max) {
        f->vine_cut = 1;
        pe_re_shape_pack_fold((PeEnemyPack *)(uintptr_t)f->pack, 0x38u);   /* upper vine segments cut off */
        if (!blood(f)) bleed(f, 8);
        pe_mod_log(MOD_ID, "battle: %s cut into parts", f->pack->name);
    }
    if (f->habit == &k_mr_x && !f->mr_x_downed && v->hurt && v->hp_max > 0 && v->hp * 100 <= v->hp_max * 35) {
        /* EM2A.C Em2a_dm_down: drops to a knee when heavily worn, then rises back up */
        f->mr_x_downed = 1;
        const int down = pack_anim(f->pack, "hurt_alt") >= 0 ? pack_anim(f->pack, "hurt_alt") : f->pack->role[PE_ANIM_HURT];
        if (down >= 0) {
            f->state = ST_STAGGER;
            restart(f, down, 0);
            pe_mod_log(MOD_ID, "battle: %s drops to one knee (Em2a_dm_down)", f->pack->name);
            return PE_CONTROL_DONE;
        }
    }
    if (v->aya_hp <= 0) {
        const int r = finish(f);
        if (r >= 0) return r;
    }
    /* EM26.C: Aya crushes a small spider by walking over it on the ground. */
    if (f->habit == &k_small_spider && f->hp > 0 && f->lift == 0 && f->frames >= 2 && v->aya_hp > 0 &&
        v->aya_dist * f->per <= PE_RE2_PLAYER_WIDTH + 200) {
        pe_mod_log(MOD_ID, "battle: Aya crushed %s", f->pack->name);
        if (!blood(f)) bleed(f, f->habit->bleed);
        s_ctl->defeat(s_cur);
        return PE_CONTROL_DONE;
    }
    /* EM23.C Em23_Chit: running into the Alligator's body crushes Aya. */
    if (f->habit == &k_alligator && f->touched && f->hp > 0 && f->frames > 15 && v->aya_hp > 0 && !s_battle.detonated) {
        land(f, PE_BLOW_KILLS, 0, 1);
        return PE_CONTROL_DONE;
    }
    step_shape(f);
    if (f->lane) lane_bite(f);
    if (step_launcher(f)) return PE_CONTROL_DONE;
    place_riders(f);
    const int riding = ride(f);
    if (riding < 0) return PE_CONTROL_DONE;   /* it left with its parent */
    step_flecks(foe);
    if (f->dmg_prof) {
        int dot = 0, jitter = 0;
        const int active_elem = pe_enemy_damage_tick(f->dmg_prof, &f->dmg, v->hp_max, &dot, &jitter);
        if (dot > 0 && f->actor && f->actor->state) {
            EnemyCombatant *core = (EnemyCombatant *)f->actor->state;
            if (core->hpAlive > 0) {
                hurt(core, dot);
                if (!blood(f)) bleed(f, 4);
            }
        }
        if (f->dmg.grounded && f->lift > 0) s_ctl->set_lift(s_cur, 0);
        if (active_elem == PE_ELEM_SPARK && jitter != 0) {
            const double ang = f->facing * 2 * PE_PI / 4096.0;
            go(cos(ang) * jitter / f->per, -sin(ang) * jitter / f->per);
            return PE_CONTROL_DONE;
        }
    }
    step_enemy_cries(f, v);
    if (v->hurt && !blood(f)) bleed(f, f->habit->bleed);
    if (f->habit == &k_g_arm) { step_arm(f); return PE_CONTROL_DONE; }
    if (g5_step(f)) return PE_CONTROL_DONE;
    for (int i = 0; i < 4; i++) if (f->wait[i] > 0) f->wait[i]--;
    f->tally++;
    if (f->leap_rest > 0 && f->state != ST_LEAP) f->leap_rest--;
    step_flinch_count(f);

    if (f->holding) { step_hold(f); return PE_CONTROL_DONE; }
    /* (Etc_flg: a hit as it lunges or backs off isn't counted) */
    if (v->hurt && (!f->lane || f->lane == LANE_RESTS || f->lane == LANE_ARRIVES)) {
        f->tally = 0;   /* (the Super Tyrant's Escape_cnt starts again when it's hit) */
        if (f->pack->stagger && f->pack->role[PE_ANIM_HURT] >= 0) {
            const int c = flinch(f);
            if (c >= 0 && f->state != ST_ATTACK && f->state != ST_STILL && f->state != ST_LEAP && f->state != ST_ABOUT) {
                f->state = ST_STAGGER;
                restart(f, c, 0);
                return PE_CONTROL_DONE;
            }
        }
    }
    switch (f->state) {
    case ST_STAGGER:
        if (!v->clip_done) { step_travel(f); return PE_CONTROL_DONE; }
        idle(f);
        if (f->lane) f->lane = LANE_ARRIVES;
        break;
    case ST_LEAP: step_leap(f); return PE_CONTROL_DONE;
    case ST_ENTER:
        if (f->enter_frames ? !v->hurt && --f->enter_frames > 0 : !v->clip_done) return PE_CONTROL_DONE;
        f->enter_frames = 0;
        idle(f);
        break;
    case ST_SUMMON: step_summon(f); return PE_CONTROL_DONE;
    case ST_STILL: if (step_still(f)) return PE_CONTROL_DONE; break;
    case ST_ATTACK:
        step_travel(f);
        if (step_attack(f)) return PE_CONTROL_DONE;
        break;
    }
    /* RE-Play's room enemies keep its gap between one attack starting and the next */
    const PeRePlayApi *api = re_api();
    s_pace.gap = v->slot >= 0 && api && api->struct_size >= offsetof(PeRePlayApi, battle_attack_gap) + sizeof api->battle_attack_gap &&
                 api->battle_attack_gap ? api->battle_attack_gap() : 0;
    const unsigned now = (unsigned)g_BattleFrameCounter;
    const int busy = grab_busy(f);
    if (busy) pe_attack_started(&s_pace, now);   /* the others' gap runs from when she's let go, not from the grab */
    const int may = v->ready && !busy && pe_attack_ready(&s_pace, now);
    if (f->perch.phase != PE_PERCH_GROUND || (may && f->perch_prof)) {
        if (step_perch(f, may)) {
            if (f->perch.phase == PE_PERCH_CLIMB) pe_attack_started(&s_pace, now);
            return PE_CONTROL_DONE;
        }
    } else if (f->perch_prof) {
        /* Still tick sound-hunter and ground cooldown while on the floor. */
        step_perch(f, 0);
    }
    const int adult = f->habit == &k_g_adult && v->aya_hp > 0, back = adult ? g_adult_back_off(f, may) : 0;
    if (back == 2) pe_attack_started(&s_pace, now);
    if (back) return PE_CONTROL_DONE;
    if (f->lane) { step_lane(f, may); return PE_CONTROL_DONE; }
    if (!riding && !adult) turn_by(f, want_facing(), TURN_STEP);   /* a rider turns as its seat does */
    if (summon_starts(f)) return PE_CONTROL_DONE;
    if (may && choose_attack(f)) {
        pe_attack_started(&s_pace, now);
        return PE_CONTROL_DONE;
    }
    if (adult) g_adult_walk(f);
    else if (!riding) walk(f);
    return PE_CONTROL_DONE;
}

/* Where the foe thinking now has its bodies, its move counted in */
static void place_bodies(Foe *f, const PeBody *b) {
    const double ang = f->facing * 2 * PE_PI / 4096.0;
    PeGArmJoint j[PE_G_ARM_JOINTS];
    if (f->habit == &k_g_arm) {                            /* as RE2 poses it, not as its pack stands */
        double at[3];
        pe_g_arm_joints(&f->limb, j);
        from_room(f, f->limb.pos, at);
        for (int i = 0; i < BODIES && b->box[i].w; i++) {
            const int part = b->box[i].part, next = part + (b->box[i].at == BODY_MID_PART);
            double rel[3];
            for (int k = 0; k < 3; k++) rel[k] = (j[part].t[k] + j[next].t[k]) / 2;
            arm_out(f, rel, f->box[i]);
            for (int k = 0; k < 3; k++) f->box[i][k] += at[k];
            f->box[i][1] += b->box[i].y / f->per;
        }
        return;
    }
    for (int i = 0; i < BODIES && b->box[i].w; i++) {
        const PeBodyBox *c = &b->box[i];
        const int along = c->at == BODY_ALONG_PART, mid = c->at == BODY_MID_PART;
        const double local[3] = {along ? c->x / f->per : 0, 0, 0}, out = along ? 0 : c->x / f->per;
        double at[3] = {s_v->x, 0, s_v->z}, p[3], q[3];
        double y = -f->lift;
        if (c->at != BODY_AT_FEET && !s_ctl->bone_point(s_cur, c->part, local, p) &&
            (!mid || !s_ctl->bone_point(s_cur, c->part + 1, local, q))) {
            for (int k = 0; mid && k < 3; k++) p[k] = (p[k] + q[k]) / 2;
            at[0] = p[0], at[2] = p[2];
            if (c->at != BODY_AT_PART_XZ && f->actor) y = p[1] - f->actor->pos_y / 65536.0;
        }
        f->box[i][0] = at[0] + f->go_x + sin(ang) * out;
        f->box[i][1] = y + c->y / f->per;
        f->box[i][2] = at[2] + f->go_z + cos(ang) * out;
    }
}

/* Oba_ck_hit: how far body 2 is put out of body 1, straight away from its centre */
static int body_push(const double a[3], double wa, double ha, const double b[3], double wb, double hb, double push[2]) {
    const double x = b[0] - a[0], z = b[2] - a[2], d = sqrt(x * x + z * z), in = wa + wb - d;
    if (in <= 0 || fabs(b[1] - a[1]) >= ha + hb || d <= 0) return 0;
    push[0] = x * in / d, push[1] = z * in / d;
    return 1;
}

/* RE2 units to a field unit for Aya herself: the played room's scale, else Leon's 3060 to her 530 (on
 * PE's Fights page each pack has a size of its own) */
static double aya_per(void) {
    const PeRePlayApi *api = re_api();
    const double per = api && api->units_per_pe_unit ? api->units_per_pe_unit() : 0;
    return per > 0 ? per : 3060.0 / 530.0;
}
static void aya_box(double out[3], double per) {
    out[0] = g_PlayerEntity->pos_x / 65536.0, out[1] = k_aya_body.y / per, out[2] = g_PlayerEntity->pos_z / 65536.0;
}

/* Bodies pass through each other while one holds the other or she is down (EM_BE_GRAPPLE_OK, _DYING) */
static int bodies_meet(const Foe *f) { return g_PlayerEntity && s_v->aya_hp > 0 && !f->holding && f->per > 0; }

/* Her own step is put out of it, where it still stands from its last think: RE2 moves her after them */
static void push_aya(Foe *f, const PeBody *b) {
    f->touched = 0;
    if (f->habit == &k_g_arm && (!f->limb.size[0] || f->limb.no_body)) return;   /* in, or dying: it isn't there */
    if (f->habit == &k_small_spider) return;            /* EM26.C: Aya walks over it to crush it */
    if (f->frames < 2 || !bodies_meet(f)) return;
    double aya[3], push[2];
    const double hers = aya_per();
    aya_box(aya, hers);
    for (int i = 0; i < BODIES && b->box[i].w; i++) {
        if (!body_push(f->box[i], b->box[i].w / f->per, b->box[i].h / f->per, aya, k_aya_body.w / hers,
                       k_aya_body.h / hers, push)) continue;
        f->touched = 1;
        if (f->habit == &k_g_arm && f->limb.gentle) {      /* OBA.C: Be_flg 0x100000, its slip in x and all */
            const double most = 100 / hers;
            if (push[0] < -most) push[0] = -most;
            else if (push[0] > most) push[1] = most;
            if (fabs(push[1]) > most) push[1] = push[1] < 0 ? -most : most;
        }
        aya[0] += push[0], aya[2] += push[1];
        g_PlayerEntity->pos_x += (s32)lround(push[0] * 65536);   /* the game checks her whole step for walls next */
        g_PlayerEntity->pos_z += (s32)lround(push[1] * 65536);
    }
}

/* Its step is put out of her and of the others */
static void give_way(Foe *f, const PeBody *b) {
    if (b->gives == GIVES_NEVER || f->state == ST_LEAP || f->per <= 0) return;   /* EM_BE_FALLING: a leap */
    double aya[3], push[2];
    const int her = bodies_meet(f) && (b->gives == GIVES || f->state == ST_WALK);
    const double hers = aya_per();
    if (her) aya_box(aya, hers);
    for (int k = her ? -1 : 0; k < FOES; k++) {
        const Foe *o = k < 0 ? NULL : &s_foe[k];
        const PeBody *ob = o && o->used && o != f && !o->mount && o->frames && o->per > 0 && o->hp > 0 ? body_of(o->kind) : NULL;
        if (o && !ob) continue;
        for (int j = 0; j < (o ? BODIES : 1) && (!o || ob->box[j].w); j++) {
            const PeBodyBox *c = o ? &ob->box[j] : &k_aya_body;
            const double per = o ? o->per : hers;
            for (int i = 0; i < BODIES && b->box[i].w; i++) {
                if (!body_push(o ? o->box[j] : aya, c->w / per, c->h / per, f->box[i], b->box[i].w / f->per,
                               b->box[i].h / f->per, push)) continue;
                go(push[0], push[1]);
                f->box[i][0] += push[0], f->box[i][2] += push[1];
            }
        }
    }
}

/* A think: what she walked into, its own step, and that step put out of the other bodies */
/* Where the parts an effect burns on are now, for the stage to draw it there */
static void place_effects(const Foe *f) {
    enum { ARM = 512 };
    if (f->slot < 0) return;
    const uint32_t parts = f->hp > 0 ? pe_re_stage_battle_parts((unsigned)f->slot) : 0;
    if (!parts) { pe_re_stage_battle_parts_off((unsigned)f->slot); return; }
    for (int part = 0; part < f->pack->bones && part < 32; part++) {
        static const double none[3] = {0, 0, 0};
        double at[3], end[3][3];
        if (!(parts >> part & 1) || s_ctl->bone_point(s_cur, part, none, at)) continue;
        int known = 1;
        for (int c = 0; c < 3 && known; c++) {
            const double local[3] = {c == 0 ? ARM : 0, c == 1 ? ARM : 0, c == 2 ? ARM : 0};
            known = !s_ctl->bone_point(s_cur, part, local, end[c]);
            end[c][0] += f->go_x, end[c][2] += f->go_z;
        }
        at[0] += f->go_x, at[2] += f->go_z;
        if (known) pe_re_stage_battle_part((unsigned)f->slot, (unsigned)part, at, end, ARM);
    }
}

static int think(void *user, int foe, const PeEnemyFoeView *v) {
    if (foe < 0 || foe >= FOES || !s_foe[foe].used) return PE_CONTROL_OWN;
    Foe *f = &s_foe[foe];
    s_cur = foe, s_v = v;
    f->go_x = f->go_z = 0;
    const PeBody *b = body_of(f->kind);
    if (b) push_aya(f, b);
    const int done = step(user, foe, v);
    if (f->used && b && done == PE_CONTROL_DONE) {
        b = body_of(f->kind);   /* a room's enemy learns its kind in its first step */
        if (b) place_bodies(f, b), give_way(f, b);
    }
    if (f->used) place_effects(f);
    if (f->go_x || f->go_z) s_ctl->move(foe, f->go_x, f->go_z);
    return done;
}

static const PeEnemyController k_controller = {"RE2's enemies", NULL, claim, think, release};

/* Assist: what any loss in RE-Play's battle takes from Aya, a blow, a touch or poison. After the battle's own
 * handler (early), which puts in the blow's exact number, and before the game's challenges and cheats (late). */
static int on_hp_loss(void *ctx, void *user) {
    PeHookHpLoss *h = ctx;
    const PeRePlayApi *api = re_api();
    (void)user;
    if (h && h->loss && g_PlayerEntity && h->actor == g_PlayerEntity->state && api &&
        api->struct_size >= offsetof(PeRePlayApi, battle_player_loss) + sizeof api->battle_player_loss && api->battle_player_loss) {
        const int whole = *h->loss;
        *h->loss = api->battle_player_loss(whole);
        if (*h->loss != whole) pe_mod_log(MOD_ID, "battle: Aya loses %d life, not %d (Assist)", *h->loss, whole);
    }
    return 0;
}

int pe_re_enemy_rules_install(void) {
    s_ctl = pe_service_get(PE_ENEMY_CONTROL, PE_ENEMY_CONTROL_VERSION);
    if (!s_ctl || s_ctl->struct_size < sizeof *s_ctl) return -1;
    if (s_ctl->add_controller(&k_controller)) return -1;
    pe_hook_add(PE_HOOK_BATTLE_UPDATE, on_battle_update, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_FRAME, on_frame, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_ACTOR_RENDER, on_actor_render, NULL, PE_PRIORITY_EARLY, MOD_ID);
    pe_hook_add(PE_HOOK_FIELD_FOREGROUND, on_actors_drawn, NULL, PE_PRIORITY_EARLY, MOD_ID);
    pe_hook_add(PE_HOOK_WEAPON_FIRED, on_weapon_fired, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_WEAPON_SHOT, on_weapon_shot, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_TARGET_PREVIEW, on_target_preview, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_ENEMY_HIT_END, on_enemy_hit_end, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_ENEMY_DAMAGE, on_enemy_damage, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_HP_LOSS, on_hp_loss, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_PLAYER_DEFEAT, on_player_defeat, NULL, PE_PRIORITY_EARLY, MOD_ID);
    return 0;
}
