/* RE2's enemy habit tables, body boxes, and boss AI choices (Mr. X, Super Tyrant, Adult G, G4 upright).
 * Split from pe_re_enemy_rules.c so RE2-specific enemy definitions stay isolated from the core combat loop. */
#include <math.h>
#include <stdlib.h>
#include "pe_enemy_blows_re2.h"
#include "pe_enemy_grip_re2.h"
#include "pe_enemy_jump_re2.h"
#include "pe_mod_api.h"
#include "re_play_api.h"
#include "pe_enemy_alligator_re2.h"
#include "pe_enemy_flinch_re2.h"
#include "pe_re_enemy_internal.h"

static int pe_g_adult_choose(Foe *f, int dist, int bearing, int life);
static int pe_g_adult_during(Foe *f, int move, int count, int dist, int bearing, int life);
static void pe_g_adult_ended(Foe *f, int move);
static int pe_mr_x_choose(Foe *f, int dist, int bearing, int life);
static int pe_mr_x_during(Foe *f, int move, int count, int dist, int bearing, int life);
static void pe_mr_x_ended(Foe *f, int move);
static int pe_tyrant_choose(Foe *f, int dist, int bearing, int life);
static int pe_tyrant_during(Foe *f, int move, int count, int dist, int bearing, int life);
static void pe_tyrant_landed(Foe *f, int move);
static int pe_g4_upright_during(Foe *f, int move, int count, int dist, int bearing, int life);
static void pe_g4_upright_ended(Foe *f, int move);

/* EM10.C: grabs within 1200 with Aya within 0x200 of its facing (pe_enemy_grab_re2.h); the hold's timer starts
 * at 148 and falls 2 a frame, 5 more when Gacha_ch sees a key; it bites on frame 16 for 20. Its blood is
 * Esp_call(0x17D0) at the part hit. */
/* Em10_mv03 with Em10_pldm00; an odd type's with Em10_pldm02, whose last (9) follows either side's */
static const PePairMoves k_grab = {{11, 12, 13, PE_PAIR_NONE}, {{0, 1, 2, PE_PAIR_NONE}, {3, 4, 5, PE_PAIR_NONE}}};
static const PePairMoves k_leg_grab = {{14, 15, 16, PE_PAIR_NONE}, {{6, 7, 8, 9}, {10, 11, 12, 9}}};
static const PeHabit k_zombie = {"zombie", .reach = 1200, .cone = 0x200, .hold = 148, .hold_fall = 2, .hold_press = 5,
                                 .hold_keys = PE_KEYS_GACHA, .bite_frame = 16, .bite_damage = 20, .bleed = 10,
                                 .blood = 0x17D0, .hold_at = 620, .pair = &k_grab};
/* kinds 0x11 and 0x17: the same, for 30 (Em10_mv03_atck) */
static const PeHabit k_strong_zombie = {"stronger zombie", .reach = 1200, .cone = 0x200, .hold = 148, .hold_fall = 2,
                                        .hold_press = 5, .hold_keys = PE_KEYS_GACHA, .bite_frame = 16, .bite_damage = 30,
                                        .bleed = 10, .blood = 0x17D0, .hold_at = 620, .pair = &k_grab};
/* An odd type is on the floor (Em10_Move_type01): with her within 1300 and 0x200 of its facing it takes her leg
 * (Em10_mv04_br; its moves 14 and 15) and bites on frame 1 of each round for 5, or 10. A bite that would be her last
 * leaves her and ends the hold. As she gets away she kicks or stamps on it, and it dies. Its move 15 keeps it 889
 * behind the place they share and hers (7) keeps her 408 before it. */
static const PeBlow k_crawler_blows[] = {
    {14, 0, .reach = 1300, .test = PE_TEST_TOUCH, .to = 9, .near = 1300, .cone = 0x200, .face = 0x200, .clip = "crawl_grab", .hold = 1},
    PE_BLOWS_END};
#define CRAWLS .reach = 1300, .cone = 0x200, .blows = k_crawler_blows, .hold = 148, .hold_fall = 2, .hold_press = 5, \
               .hold_keys = PE_KEYS_GACHA, .bite_frame = 1, .bleed = 10, .blood = 0x17D0, .crawls = 1, .hold_at = 889 + 408, .pair = &k_leg_grab
static const PeHabit k_crawler = {"zombie on the floor", CRAWLS, .bite_damage = 5};
static const PeHabit k_strong_crawler = {"stronger zombie on the floor", CRAWLS, .bite_damage = 10};
#undef CRAWLS
/* EM20.C: it bites by leaping, for 20 (pe_enemy_dog_re2.h, which plays its hits too); a hit bleeds
 * blood_id_tbl[0] (id 0, type 1, zoom 0x1000) */
static const PeHabit k_dog = {"dog", .damage = 20, .bleed = 8, .blood = 0x11000, .flinch = PE_FLINCH_NONE};
/* EM21.C: it flies at her from 900 to 7200 (Em21_attack_ck, with her within 0x100 of its facing) and holds on
 * to peck (move 5); a hit plays move 9 and Em_21_blood_call's Esp_call(0x12800) */
static const PeHabit k_crow = {"crow", .cone = 0x100, .damage = 5, .bleed = 4, .blood = 0x12800, .grip = &pe_re2_crow_grip,
                               .grip_least = 900, .grip_reach = 7200, .grip_move = 5};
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
/* Em24_mv0f: from 4500 to 6500, 3 in 8 facing her (half the time, then 6 in 8), and 3 in 8 within 0x100
 * to 0x200 once her life is 100 or less (3 in 4, then half); from 6500 to 10000 within 0x600, 5 in 8 */
static const PeLeap k_licker2_leap[] = {{4500, 6500, 0, 0x100, 3, 3, 0}, {4500, 6500, 0x100, 0x200, 0, 3, 101},
                                        {6500, 10000, 0, 0x600, 5, 5, 0}, {0}};
static const PeHabit k_licker2 = {"licker", .reach = 2000, .blows = k_licker2_blows, .bleed = 12, .blood = 0x62000,
                                  .flinch = PE_FLINCH_WEAPON, .flinch_by_weapon = k_licker_flinch,
                                  .leap = k_licker2_leap, .jump = &pe_re2_licker_jump};
/* EM23.C: its bite takes 60 (pe_enemy_alligator_re2.h; move 4 is the lunge that ends her); Dm_eff_blood(1,
 * id 0, type 6, zoom 0x2800). RE2's takes 30 once its own 300 is gone (EM23_ATTR_LOW_LIFE), which it outlives by 25000:
 * here it dies then, so it never bites that weakly. */
static const PeBlow k_alligator_blows[] = {{4, 60}, {PE_ALLIGATOR_BITES + PE_ALLIGATOR_WALKS, 60, .test = PE_TEST_OWN, .clip = "bite_slow"},
                                            {PE_ALLIGATOR_BITES + PE_ALLIGATOR_RUNS, 60, .test = PE_TEST_OWN, .clip = "bite"}, PE_BLOWS_END};
static int alligator_choose(Foe *f, int dist, int bearing, int life) {
    (void)dist, (void)bearing, (void)life;
    if (!f->touched || pe_enemy_player_state() != PE_RE_PLAYER_FREE) return -1;
    return PE_ALLIGATOR_BITES + (f->wait[0] ? PE_ALLIGATOR_WALKS : PE_ALLIGATOR_RUNS);
}
static int alligator_during(Foe *f, int move, int count, int dist, int bearing, int life) {
    (void)dist, (void)bearing;
    if (move < PE_ALLIGATOR_BITES) return PE_GO_ON;
    pe_enemy_goes_by(f, (unsigned)(move - PE_ALLIGATOR_BITES), count);
    if (count >= PE_ALLIGATOR_SHUTS && !f->blow_done && f->touched && life > 0 && pe_enemy_player_state() == PE_RE_PLAYER_FREE) {
        f->move = 4;   /* what follows if it kills her is its lunge's */
        f->blow_done = pe_enemy_land(f, 60, 0, 1);
        f->move = move;
        if (f->blow_done) f->wait[0] = PE_ALLIGATOR_SLOWS;
    }
    return count >= PE_ALLIGATOR_BITE_ENDS ? PE_STOP : PE_GO_ON;
}
/* Em23_damage_ck: one hit in 4 it flinches, then rests (pe_re2_alligator_flinch); it never turns here, which is when RE2's
 * doesn't */
static const PeHabit k_alligator = {"Alligator", .choose = alligator_choose, .during = alligator_during,
                                    .blows = k_alligator_blows, .bleed = 10, .blood = 0x62800,
                                    .flinch = PE_FLINCH_ODDS, .flinch_odds = &pe_re2_alligator_flinch};
/* EM25.C: its strike (move 7) takes 20 within 1500; from 1000 to 6000 out it may spit (move 11), which
 * takes no life and poisons (Set_poison 0x88/0x89: ESP_R.C sets the poison when it hits) */
static const PeBlow k_spider_blows[] = {{7, 20}, {11, 0, 1, 6000, 1000}, PE_BLOWS_END};
/* a hit plays move 1 (Em25_dm_nml00) and bleeds blood_id_tbl[0]: id 0, type 25, zoom 8192; dies into EM26 */
static const PeHabit k_spider = {"spider", .reach = 1500, .blows = k_spider_blows, .bleed = 8, .blood = 0x192000,
                                 .young = 0x26};
/* EM26.C Em26_Mv_jump, Em26_Pl_to_dmg: its leap takes 1 from within 1800; a handgun's hit kills it with blood_id_tbl[0] (id 0, type 25, zoom 4096) */
static const PeLeap k_small_spider_leap[] = {{400, 1800, 0x200, 180, 6, 12, 1}, {0}};
static const PeHabit k_small_spider = {"small spider", .damage = 1, .bleed = 2, .blood = 0x191000,
                                       .leap = k_small_spider_leap};
/* EM27.C: within 700 it climbs her (Em27_mv04) and bites for 10; a hit kills it with Esp_call(0x817D0)
 * (Em27_die00) */
static const PeHabit k_embryo = {"G young", .reach = 700, .damage = 10, .bleed = 6, .blood = 0x817D0,
                                 .grip = &pe_re2_embryo_grip, .grip_reach = 700, .grip_move = 8};
/* EM28.C: its swipe (Em28_mv03, move 4) from within 3500, 30, landing with its hand (part 12) within 800
 * of her or its forearm (part 10) within 1000 on frames 54 to 75; a hit bleeds
 * Esp_call(0x91FA0 + Rnd() * 8) (Em28_Damage). With her within 2000 it backs off. */
static const PeBlow k_g_adult_blows[] = {
    {4, 30, .test = PE_TEST_NEAR, .part = 12, .part2 = 10, .from = 54, .to = 75, .near = 800, .near2 = 1000},
    PE_BLOWS_END};
static const PeHabit k_g_adult = {"G adult", .reach = 3500, .blows = k_g_adult_blows, .bleed = 14, .blood = 0x91FA0,
                                  .young = 0x27, .choose = pe_g_adult_choose, .during = pe_g_adult_during,
                                  .ended = pe_g_adult_ended};
/* EM29.C Em29_Init, Em29_Dir_set, Em29_fall, Em29_run, Em29_taiki, Em29_hold: a roach clings (no life): its hold lasts 90 + Rnd()/16 frames, falling 1 a frame, 8 on a frame
 * any button is pressed */
static const PeHabit k_roach = {"roaches", .damage = -1, .hold = 90, .hold_spread = 15, .hold_fall = 1, .hold_press = 7,
                                .hold_keys = PE_KEYS_ANY, .cling = 1, .bleed = 2,
                                .blood = 0x101000};
/* EM2A.C Em2a_att2_l, Em2a_att_c, Em2a_att_cf, Em2a_brain, Get_dir_pl, each blow as its routine tests it, part 12 his right hand and 15 his left */
static const PeBlow k_mr_x_blows[] = {
    {6, 20, .test = PE_TEST_ARC, .part = 12, .from = 5, .to = 14, .near = 0x258, .width = 2, .behind = 2, .turn = 8},
    {7, 20, .test = PE_TEST_ARC, .part = 15, .from = 5, .to = 14, .near = 0x258, .width = 2, .behind = 2, .turn = 8},
    {12, 40, .test = PE_TEST_NEAR, .part = 12, .from = 0x2F, .to = 0x32, .near = 0x226, .behind = 2, .turn = 8},
    {3, 30, .test = PE_TEST_NEAR, .part = 12, .from = 0x15, .to = 0x19, .near = 0x2EE, .behind = 2, .turn = 0x18},
    {2, 50, .test = PE_TEST_NEAR, .part = 12, .from = 0x38, .to = 0x3B, .near = 0x352, .behind = 2, .turn = 4, .clip = "grab"},
    {15, 30, .test = PE_TEST_NEAR, .part = 15, .from = 14, .to = 19, .near = 0x3B6, .behind = 2, .turn = 8},   /* Em2a_att_t */
    PE_BLOWS_END};
static const PeHabit k_mr_x = {"Mr. X", .reach = 2200, .walk_to = 0x640, .blows = k_mr_x_blows, .bleed = 4, .blood = 0x61000,
                               .flinch_alt16 = 8, .choose = pe_mr_x_choose, .during = pe_mr_x_during,
                               .ended = pe_mr_x_ended};
/* EM2B.C, part 10 its right hand and 16 its left */
static const PeBlow k_super_tyrant_blows[] = {
    {2, 15, .test = PE_TEST_ARC, .part = 10, .from = 14, .to = 19, .near = 200, .width = 1, .behind = 1, .turn = 0x10},
    {4, 25, .test = PE_TEST_ARC, .part = 10, .part2 = 16, .from = 15, .to = 19, .near = 170, .width = 3, .behind = 1, .turn = 8},
    {8, 30, .test = PE_TEST_ARC, .part = 10, .from = 27, .to = 33, .near = 400, .width = 2, .behind = 2, .turn = 0x10},
    {9, 10, .test = PE_TEST_ARC, .part = 10, .from = 6, .to = 10, .near = 200, .width = 1, .behind = 1, .turn = 0x20},
    PE_BLOWS_END};
/* Em2b_damage_ck: some hits of some weapons (pe_re2_super_tyrant_flinch), never as it dashes; move 5 from the front
 * ("hurt_back" in its pack), 6 or 7 from behind */
static const PeMoveSpan k_super_tyrant_dash[] = {{PE_RE2_SUPER_TYRANT_DASH, 0, PE_RE2_SUPER_TYRANT_DASH_ENDS}, {0}};
static const PeHabit k_super_tyrant = {"Super Tyrant", .reach = 2300, .blows = k_super_tyrant_blows, .bleed = 6,
                                       .blood = 0x62000, .flinch = PE_FLINCH_ODDS, .flinch_odds = &pe_re2_super_tyrant_flinch,
                                       .flinch_not_in = k_super_tyrant_dash, .flinch_front = {"hurt_back"},
                                       .flinch_behind = {"hurt", "hurt_alt"}, .choose = pe_tyrant_choose,
                                       .during = pe_tyrant_during, .landed = pe_tyrant_landed};
/* EM2E.C: its arm strike (move 2) 15, its catch (move 9) a hold */
static const PeBlow k_ivy_blows[] = {{2, 15}, {9, 20, .hold = 1}, PE_BLOWS_END};
#define PE_IVY_HOLD .hold = 30, .hold_press = 1, .hold_keys = PE_KEYS_GACHA, .bite_damage = 20, .bite_first = 60, \
                    .bite_every = 34, .hold_max = 113
static const PeHabit k_ivy = {"plant", .blows = k_ivy_blows, .bleed = 8, .blood = 0x11000, .flinch = PE_FLINCH_NONE,
                              PE_IVY_HOLD,
                              .still = {.least = 4000, .reach = 9000, .cone = 0x100, .land = 9000, .damage = 10}};
static const PeHabit k_poison_ivy = {"poison plant", .blows = k_ivy_blows, .bleed = 8, .blood = 0x11000,
                                     .flinch = PE_FLINCH_NONE, PE_IVY_HOLD,
                                     .still = {.least = 4000, .reach = 9000, .cone = 0x100, .land = 9000, .poison = 1}};
static void pe_g1_ended(Foe *f, int move);
static const unsigned char k_g1_flinch[18] = {1, 4, 4, 4, 10, 20, 6, 7, 10, 10, 20, 6, 4, 20, 1, 0, 20, 2};
static const PeHabit k_g1 = {"G first form", .blows = pe_re2_g1_blows, .ended = pe_g1_ended, .bleed = 14,
                             .blood = 0x117D0, .flinch = PE_FLINCH_COUNT, .flinch_add = k_g1_flinch, .flinch_need = 12,
                             .flinch_decay = 15, .flinch_life = 500, .flinch_low = 200, .flinch_low_force = 1,
                             .flinch_low_stops = 1};   /* (Em30_Damage: under 200, EM30_EF_IKARI, it counts no more) */
static const unsigned char k_g2_flinch[18] = {1, 4, 4, 3, 10, 20, 6, 10, 8, 20, 8, 3, 2, 20, 1, 0, 20, 2};
/* what G does in its second and third forms is pe_re_enemy_g23_re2.c's */
static const PeHabit k_g2 = {"G second form", .during = pe_enemy_g2_during, .ended = pe_enemy_g2_ended,
                             .keeps = pe_enemy_g2_keeps,
                             .blows = pe_re2_g2_blows, .bleed = 14, .blood = 0x117D0,
                             .flinch = PE_FLINCH_COUNT, .flinch_add = k_g2_flinch, .flinch_need = 12,
                             .flinch_decay = 15, .flinch_life = 700, .flinch_low = 200, .flinch_low_force = 1};
static const unsigned char k_g3_flinch[20] = {10, 10, 10, 10, 20, 10, 10, 10, 10, 40, 10, 10, 10, 20, 4, 4, 40, 4, 10, 10};
static const unsigned char k_g3_flinch_low[20] = {10, 10, 10, 10, 20, 10, 20, 40, 20, 40, 40, 10, 10, 40, 10, 20, 40, 4, 10, 10};
static const PeHabit k_g3 = {"G third form", .during = pe_enemy_g3_during, .ended = pe_enemy_g3_ended,
                             .blows = pe_re2_g3_blows, .bleed = 14, .blood = 0x11800,
                             .flinch = PE_FLINCH_COUNT, .flinch_add = k_g3_flinch, .flinch_add_low = k_g3_flinch_low,
                             .flinch_need = 40, .flinch_life = 900, .flinch_low = 600, .flinch_low_alt = 1};
static const PeLeap k_g4_leap[] = {{3000, 1 << 30, 0, 712, 8, 8, 0}, {0}};
static const PeHabit k_g4 = {"G fourth form", .blows = pe_re2_g4_blows, .bleed = 14, .blood = 0x17D0, .flinch = PE_FLINCH_NONE,
                             .leap = k_g4_leap, .jump = &pe_re2_g4_jump};
static const PeHabit k_g4_upright = {"G fourth form, upright", .blows = pe_re2_g4_upright_blows, .bleed = 14, .blood = 0x17D0,
                                     .flinch = PE_FLINCH_NONE, .during = pe_g4_upright_during, .ended = pe_g4_upright_ended};
static const unsigned char k_g5_flinch[18] = {5, 5, 5, 5, 14, 20, 14, 20, 14, 14, 14, 5, 5, 20, 1, 1, 20, 1};
static const PeHabit k_g5 = {"G last form", .bleed = 14, .blood = 0x11FA0,
                             .flinch = PE_FLINCH_COUNT, .flinch_add = k_g5_flinch, .flinch_need = 15, .flinch_decay = 15,
                             .still = {.reach = 6000, .cone = 0x80, .land = 3700 + 1500, .damage = 40}, .mouth = 1};
static const PeHabit k_g_arm = {"G's arm", .bleed = 6};
static const PeBlow k_moth_blows[] = {
    {4, 20, .test = PE_TEST_TOUCH, .from = 0, .to = 0x7FFF, .near = 0x73A, .cone = 0x180, .hold = 1}, PE_BLOWS_END};
/* One that set off from within 6000 catches her instead (Em3a_Move_select's Catch_ok, Em3a_Move_atck), unless it has
 * caught her in the last 120 frames */
static const PeHabit k_moth = {"moth", .reach = 0x73A, .cone = 0x180, .blows = k_moth_blows, .bleed = 4, .blood = 0x12000,
                               .flinch = PE_FLINCH_NONE,
                               .grip = &pe_re2_moth_grip, .grip_from = 6001, .grip_move = 10};

/* EM3B.C: it has no blow, and its spit takes no life (pe_enemy_larva_re2.h). Any hit kills it, and bleeds
 * blood_id_tbl[0] (id 0, type 1, 8, zoom 0x1800) */
static const PeHabit k_larva = {"moth larva", .damage = -1, .bleed = 2, .blood = 0x91800, .flinch = PE_FLINCH_NONE};

const PeHabit *pe_enemy_habit_of(int kind) {
    switch (kind) {
    case 0x11:
    case 0x17: return &k_strong_zombie;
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
    case 0x30: return &k_g1;
    case 0x31: return &k_g2;
    case 0x33: return &k_g3;
    case 0x34: return &k_g4;
    case 0x36: return &k_g5;
    case 0x37: return &k_g_arm;
    case 0x3A: return &k_moth;
    case 0x3B: return &k_larva;
    default: return kind >= 0x10 && kind <= 0x1F ? &k_zombie : NULL;
    }
}

const PeHabit *pe_enemy_habit_g4_upright(void) { return &k_g4_upright; }

/* ---- the bodies ---- */

static const PeBodyBox k_aya_body = {BODY_AT_FEET, 0, 0, -1530, PE_ENEMY_PLAYER_WIDTH, 1530};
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
    {0x3B, 0x3B, GIVES, {{BODY_AT_FEET, 0, 0, -200, 100, 200}}},
};

const PeBody *pe_enemy_body_of(int kind) {
    for (unsigned i = 0; i < sizeof k_bodies / sizeof *k_bodies; i++)
        if (kind >= k_bodies[i].first && kind <= k_bodies[i].last) return &k_bodies[i];
    return NULL;
}

const PeHabit *pe_enemy_habit_on_floor(int kind) { return kind == 0x11 || kind == 0x17 ? &k_strong_crawler : &k_crawler; }

/* EM22 and EM24 Em2x_Atd_set_2: a licker that starts on a wall or ceiling is narrower to the weapons (Eff_at_r 484, not
 * 700), its body raised and narrowed, with a third ahead, until it is down on the floor (Em2x_Atd_set_1) */
static const PeBody k_licker_aloft = {0x22, 0x24, GIVES, {{BODY_AT_PART, 0, 672, -200, 384, 600},
                                                          {BODY_AT_PART, 0, -96, -384, 384, 384},
                                                          {BODY_AT_PART, 0, 1024, 112, 896, 384}}, 484};

const PeBody *pe_enemy_body_for(const Foe *f) {
    static const PeBody crawler = {0x10, 0x1F, GIVES, {{BODY_AT_FEET, 0, 0, -350, 200, 350}}};   /* Em10_Init, an odd type */
    if (f->habit && f->habit->crawls) return &crawler;
    if ((f->kind == 0x22 || f->kind == 0x24) && pe_enemy_climb_aloft(f)) return &k_licker_aloft;
    return pe_enemy_body_of(f->kind);
}

const PeBodyBox *pe_enemy_aya_body(void) { return &k_aya_body; }

/* ---- RE2's own boss choices ---- */

/* EM34.C Em34_mv02: upright G4 can switch to the opposite claw mid-swing when Aya shifts side. */
static int pe_g4_upright_during(Foe *f, int move, int count, int dist, int bearing, int life) {
    (void)life;
    if (f->memo || count < 12 || count > 22 || dist > 4000 || abs(bearing) > 0x200) return PE_GO_ON;
    if (move == 3 && (bearing < -0x40 || dist < 2500)) { f->memo = 1; return 4; }
    if (move == 4 && bearing > 0x40) { f->memo = 1; return 3; }
    return PE_GO_ON;
}
static void pe_g4_upright_ended(Foe *f, int move) {
    (void)move;
    f->memo = 0;
    f->wait[0] = 40;
}

enum { X_PUNCH, X_LONG, X_SWING, X_GRAB };
static int pe_mr_x_choose(Foe *f, int dist, int bearing, int life) {
    const int b = abs(bearing);
    if (life < 0x33 && !f->wait[X_GRAB] && b < 0x2AA && dist < 0x898) return 2;
    if (!f->wait[X_PUNCH] && dist < 0x3B6 && b < 0x100 && (int)(pe_enemy_rnd() * 4) == 0) return 15;   /* Em2a_att_t */
    if (f->wait[X_PUNCH] && !f->wait[X_SWING] && b < 0x2AA && dist < 0x898) return 12;
    if (life >= 0x29) {
        if (!f->wait[X_PUNCH] && dist < 0x898 && b < 0x320 && (b >= 0x24 || dist < 0x640)) return bearing > 0 ? 6 : 7;
    } else if (!f->wait[X_PUNCH] && dist < 0x7D0 && b < 0x1F4) {
        return bearing > 0 ? 6 : 7;
    }
    if (!f->wait[X_LONG] && life > 0x50 && (int)(pe_enemy_rnd() * 32) == 8 && dist > 0xC80 && dist < 0xE74 &&
        b < 0xC8) {
        f->wait[X_LONG] = 200;
        return 3;
    }
    return -1;
}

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

static int pe_g_adult_choose(Foe *f, int dist, int bearing, int life) {
    (void)life;
    if (abs(bearing) < 0x338 && dist < 3500 && !f->wait[0] && pe_enemy_player_state() != PE_RE_PLAYER_STRUCK) {
        f->memo = bearing < 0 ? 1 : -1;
        return 4;
    }
    return -1;
}

static int pe_g_adult_during(Foe *f, int move, int count, int dist, int bearing, int life) {
    (void)move, (void)life;
    if (count > 5 && count < 30) {
        pe_enemy_turn_by(f, pe_enemy_want_facing(), 8);
        if (dist > 4500 || abs(bearing) > 0x4C8) return PE_STOP;
    }
    const int side = f->memo ? f->memo : -1;
    pe_enemy_turn_by(f, pe_enemy_want_facing() + side * 0x200, count >= 54 && count < 76 ? 36 : 4);
    return PE_GO_ON;
}

static void pe_g_adult_ended(Foe *f, int move) {
    (void)move;
    f->wait[0] = 15;
    const int side = f->memo ? f->memo : -1;
    if (pe_enemy_cur_view()->clip_done) pe_enemy_face(f, (f->facing - side * 0x400) & 0xFFF);
}

static int g_adult_about(Foe *f) {
    int c = 0;
    while (c < f->pack->attacks && f->pack->attack[c].move != 8) c++;
    if (c == f->pack->attacks) return 0;
    f->state = ST_ABOUT, f->aside = 0;
    pe_enemy_restart(f, f->pack->attack[c].anim, 0);
    pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s turns about", f->pack->name);
    return 1;
}

/* EM28.C Em28_dm00, Em28_dm01 and Em28_dm02. The arm injury holds its hurt pose for
 * six seconds before the release and recovery clips. */
int pe_enemy_g_adult_react(Foe *f) {
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    PeAdultReaction *r = &f->adult_reaction;
    if (f->kind != 0x28 || f->g5_due || f->g5 || f->per <= 0) return 0;
    const int previous = r->move;
    if (!previous) {
        if (!v->hurt || f->state == ST_ENTER || f->state == ST_SUMMON || f->state == ST_ATTACK ||
            pe_enemy_find_anim(f->pack, "recoil") < 0 || pe_enemy_find_anim(f->pack, "reel") < 0 ||
            pe_enemy_find_anim(f->pack, "arm_hit") < 0 || pe_enemy_find_anim(f->pack, "arm_release") < 0 ||
            pe_enemy_find_anim(f->pack, "arm_recover") < 0 || f->pack->role[PE_ANIM_HURT] < 0) return 0;
        pe_adult_reaction(r, pe_enemy_weapon_on(f), v->aya_bearing);
        if (!r->move) return 0;
        f->state = ST_STAGGER;
    } else {
        if (previous == 2 || previous == 6 || previous == 10) pe_enemy_goes_by(f, previous, (int)f->frame);
        pe_adult_recover(r, v->clip_done);
    }
    if (r->move != previous) {
        if (!r->move) {
            pe_enemy_idle(f);
            return 1;
        }
        const char *name = r->move == 2 ? "arm_hit" : r->move == 3 ? "arm_recover" :
                           r->move == 6 ? "recoil" : r->move == 10 ? "reel" : "arm_release";
        const int clip = r->move == 9 ? f->pack->role[PE_ANIM_HURT] : pe_enemy_find_anim(f->pack, name);
        pe_enemy_restart(f, clip, r->move == 9);
        if (r->move == 10) pe_enemy_foe_blood(f, 0x40F17D0, 9, 0);
    }
    if (r->move == 9 && !(r->wait & 3)) pe_enemy_foe_blood(f, 0x91000, 9, 0);
    return 1;
}

/* EM28.C Em28_Move, Em28_mv02, Em28_mv04, Em28_mv05, Em28_mv07, Em28_mv09: Adult G walk, back-off, about-turn. */
int pe_enemy_g_adult_back_off(Foe *f, int may) {
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    const PeEnemyPack *pack = f->pack;
    const int dist = (int)(v->aya_dist * f->per), b = abs(v->aya_bearing), walk = pack->role[PE_ANIM_WALK];
    if (f->state == ST_ABOUT) {
        if (v->clip_done) {
            pe_enemy_face(f, (f->facing + 0x800) & 0xFFF);
            f->state = ST_IDLE;
            return 1;
        }
        pe_enemy_turn_by(f, pe_enemy_want_facing() + 0x800, 32);
        pe_enemy_step_travel(f);
        return 1;
    }
    if (f->state != ST_BACK_OFF) {
        if (walk < 0 || b >= 0x338 || dist >= 2000) return 0;
        f->state = ST_BACK_OFF, f->back_left = 130 + (int)(pe_enemy_rnd() * 32), f->back_count = 0;
        pe_enemy_restart(f, walk, 1);
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s backs off (Aya at %d)", pack->name, dist);
    } else {
        if (b >= 0x400) f->aside += 2;
        if (dist > 3500) {
            f->state = ST_IDLE;
            return 0;
        }
        if (may && f->back_left < 30 && pe_g_adult_choose(f, dist, v->aya_bearing, pe_enemy_life200()) == 4 &&
            pe_enemy_start_move(f, 4))
            return 2;
        if (b >= 0x5F4 && dist < 5000 && f->aside > 90 && g_adult_about(f)) return 1;
    }
    const int frames = pack->anim[walk].frames, at = (int)(f->back_count++ * pack->fps / 30.0) % frames;
    pe_enemy_set_frame(frames - 1 - at);
    pe_enemy_step_along(f, -10 / f->per);
    if (f->back_left-- <= 0) f->state = ST_IDLE;
    return 1;
}

void pe_enemy_g_adult_walk(Foe *f, int way) {
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    const int walk = f->pack->role[PE_ANIM_WALK], b = abs(v->aya_bearing);
    if (walk < 0) { f->state = ST_IDLE; return; }
    if (b >= 0x400) f->aside++;
    if (b >= 0x4C8 && v->aya_dist * f->per < 6000 && f->aside > 60 && g_adult_about(f)) return;
    if (f->state != ST_WALK) pe_enemy_restart(f, walk, 1);
    f->state = ST_WALK;
    const PeEnemyAnim *an = &f->pack->anim[walk];
    const int k = (int)f->frame, a = k > 2 ? k - 2 : 0, z = k + 2 < an->frames ? k + 2 : an->frames - 1;
    if (k < f->travel_at) f->travel_at = -1;
    if (an->travel && a < z) {
        const double step = hypot(an->travel[3 * z] - an->travel[3 * a], an->travel[3 * z + 2] - an->travel[3 * a + 2]) *
                            f->per / (z - a);
        pe_enemy_turn_by(f, f->facing + way, step >= 16 ? 16 : step >= 11 ? 8 : 0);
    }
    pe_enemy_step_travel(f);
}

/* EM2B.C Em12b, Em2b_Move, Em2b_walk, Em2b_dash, Em2b_taiki, Em2a_att_t2, Em2a_critical, Em2a_opening,
 * Get_dir_pl, Set_esp_w: Super Tyrant chase, punch, and charge selection. */
static int pe_tyrant_choose(Foe *f, int dist, int bearing, int life) {
    const int b = abs(bearing), old = (signed char)(f->memo & 0xFF);
    int near, far;
    f->memo = bearing;
    if (f->tally > 220 && b < 300 && dist > 3500) {
        f->tally = 0;
        return 8;
    }
    if ((signed char)f->wait[0]) return -1;
    near = (int)(pe_enemy_rnd() * 64) == 1 ? 0xA28 : 0x8FC;
    if (life < 81) near = 0x76C;
    if (dist < near) {
        if (life < 41) return 4;
        if (b < 400) {
            if (old < bearing && (int)(pe_enemy_rnd() * 4) < 3) return 4;
            return bearing < 140 && (int)(pe_enemy_rnd() * 4) < 3 ? 2 : 4;
        }
    }
    far = (int)(pe_enemy_rnd() * 64) == 0x17 ? 0x157C : 0x1964;
    return far < dist && dist < 7500 && b < 300 ? 8 : -1;
}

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
            pe_enemy_set_frame(at);
            f->frame = at, f->travel_at = (int)at;
        } else if (count < 20) {
            pe_enemy_turn_by(f, pe_enemy_want_facing(), 0x30);
        }
    }
    return PE_GO_ON;
}

static void pe_tyrant_landed(Foe *f, int move) {
    f->tally = 0;
    if (move == 2) f->wait[0] = 30;
    if (move == 4) f->wait[0] = 48;
}

/* EM30.C Em30_Move, Em30_mv00, Em30_mv01, Em30_mv05, Em30_mv06, Em30_mv07, Em30_mv08, Em30_mv0b, Em30_mv0c:
 * after a swing, G1 takes a recovery step (move 7, Em30_mv06), optionally repositions (move 14, Em30_mv08),
 * backs off in reverse while on cooldown (Em30_mv05), and uses its enraged gait (move 12, EM30_EF_IKARI, Em30_mv07)
 * once hurt below half life (Em30_mv01/05). */
static void pe_g1_ended(Foe *f, int move) {
    (void)move;
    if (pe_enemy_find_anim(f->pack, "recover_step") >= 0) f->memo = 1;
}

int pe_enemy_g1_step(Foe *f, int way, int may) {
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    if (f->kind != 0x30 || v->aya_hp <= 0 || f->per <= 0) return 0;
    const int enraged = f->flinch_low_done || (f->hp > 0 && f->hp <= 250);
    const int walk = enraged && pe_enemy_find_anim(f->pack, "enraged_walk") >= 0
                         ? pe_enemy_find_anim(f->pack, "enraged_walk")
                         : f->pack->role[PE_ANIM_WALK];
    /* Em30_mv06: post-attack recovery step (move 7), then At_timer = 40 and optional Em30_mv08 reposition (move 14). */
    if (f->memo == 1) {
        const int rec = pe_enemy_find_anim(f->pack, "recover_step");
        if (rec < 0) { f->memo = 0; return 0; }
        f->memo = 2, f->state = ST_BACK_OFF;
        pe_enemy_restart(f, rec, 0);
        return 1;
    }
    if (f->memo == 2) {
        pe_enemy_turn_by(f, pe_enemy_want_facing(), 16);
        pe_enemy_step_travel(f);
        if (!v->clip_done) return 1;
        f->wait[0] = 40;
        const int repo = pe_enemy_find_anim(f->pack, "reposition");
        if (repo >= 0 && ((int)(pe_enemy_rnd() * 2) == 0)) {
            f->memo = 3, f->back_left = 45, f->state = ST_BACK_OFF;
            pe_enemy_restart(f, repo, 1);
            return 1;
        }
        f->memo = 0, f->state = ST_IDLE;
        return 1;
    }
    if (f->memo == 3) {
        pe_enemy_turn_by(f, (pe_enemy_want_facing() + 0x800) & 0xFFF, 32);
        pe_enemy_step_travel(f);
        if (--f->back_left <= 0 || v->aya_dist * f->per > 4000) f->memo = 0, f->state = ST_IDLE;
        return 1;
    }
    /* Em30_mv05: reverse walk back-off for up to 60 frames while cooling down near Aya. */
    const int dist = (int)(v->aya_dist * f->per), b = abs(v->aya_bearing);
    if (f->memo == 4) {
        if (walk < 0 || dist > 2500 || f->back_left-- <= 0) { f->memo = 0, f->state = ST_IDLE; return 0; }
        pe_enemy_turn_by(f, pe_enemy_want_facing(), 32);
        const int frames = f->pack->anim[walk].frames, at = (int)(f->back_count++ * f->pack->fps / 30.0) % frames;
        pe_enemy_set_frame(frames - 1 - at);
        pe_enemy_step_along(f, -10 / f->per);
        return 1;
    }
    if (!may && f->wait[0] > 0 && walk >= 0 && dist < 1800 && b < 0x400) {
        f->memo = 4, f->back_left = 60, f->back_count = 0, f->state = ST_BACK_OFF;
        pe_enemy_restart(f, walk, 1);
        return 1;
    }
    /* Em30_mv01: enraged walk (move 12) when under half life and chasing Aya. */
    if (!enraged || walk < 0 || walk == f->pack->role[PE_ANIM_WALK]) return 0;
    if (may) return 0;
    if (f->state != ST_WALK || f->anim != walk) pe_enemy_restart(f, walk, 1);
    f->state = ST_WALK;
    pe_enemy_turn_by(f, f->facing + way, b >= 0x338 ? 32 : 16);
    pe_enemy_step_travel(f);
    return 1;
}

/* EM34.C Em34_Move, Em34_mv01, Em34_mv03, Em34_mv06, Em34_mv08, Em34_mv09, Em34_mv0a, Em34_mv0b, Em34_mv0c,
 * Em34_mv10, Em34_Damage, Em34_dir_spd: upright G4 chases with move 2 (Em34_mv01), backs off in reverse for 40 frames (Em34_mv08),
 * roars with move 10 (Em34_mv09), and flinches with move 8 (Em34_Damage); beast G4 roars with move 18 (Em34_mv0a),
 * high-leaps with moves 19 -> 20 (Em34_mv0b), and launches from a perch/turn with move 21 (Em34_mv0c). */
int pe_enemy_g4_step(Foe *f, int way, int may) {
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    if (f->kind != 0x34 || v->aya_hp <= 0 || f->per <= 0) return 0;
    const int upright = f->habit == pe_enemy_habit_g4_upright();
    const int dist = (int)(v->aya_dist * f->per), b = abs(v->aya_bearing);
    if (upright) {
        if (v->hurt && f->state != ST_ATTACK && f->state != ST_STAGGER) {
            const int hurt = pe_enemy_find_anim(f->pack, "upright_hurt");
            if (hurt >= 0) {
                f->memo = 0, f->state = ST_STAGGER;
                pe_enemy_restart(f, hurt, 0);
                return 1;
            }
        }
        if (f->memo == 2) {
            pe_enemy_step_travel(f);
            if (!v->clip_done) return 1;
            f->memo = 0, f->wait[1] = 180, f->state = ST_IDLE;
            return 1;
        }
        const int walk = pe_enemy_find_anim(f->pack, "upright_walk");
        if (f->memo == 3) {
            if (walk < 0 || dist > 2800 || f->back_left-- <= 0) { f->memo = 0, f->state = ST_IDLE; return 0; }
            pe_enemy_turn_by(f, pe_enemy_want_facing(), 32);
            const int frames = f->pack->anim[walk].frames, at = (int)(f->back_count++ * f->pack->fps / 30.0) % frames;
            pe_enemy_set_frame(frames - 1 - at);
            pe_enemy_step_along(f, -10 / f->per);
            return 1;
        }
        if (!may && f->wait[0] > 0 && walk >= 0 && dist < 2200) {
            f->memo = 3, f->back_left = 40, f->back_count = 0, f->state = ST_BACK_OFF;
            pe_enemy_restart(f, walk, 1);
            return 1;
        }
        if (!may && !f->wait[1] && dist > 2800) {
            const int roar = pe_enemy_find_anim(f->pack, "upright_roar");
            if (roar >= 0) {
                f->memo = 2, f->state = ST_BACK_OFF;
                pe_enemy_restart(f, roar, 0);
                return 1;
            }
        }
        if (may || walk < 0) return 0;
        /* Em34_mv02 / Em34_mv00: upright turn (9) when wide off-axis, idle (12) when halted, walk (2) otherwise. */
        const int turn = b >= 0x380 ? pe_enemy_find_anim(f->pack, "upright_turn") : -1;
        const int idle = dist < 1400 ? pe_enemy_find_anim(f->pack, "upright_idle") : -1;
        const int clip = turn >= 0 ? turn : idle >= 0 ? idle : walk;
        if (f->state != ST_WALK || f->anim != clip) pe_enemy_restart(f, clip, 1);
        f->state = ST_WALK;
        pe_enemy_turn_by(f, f->facing + way, b >= 0x338 ? 32 : 16);
        pe_enemy_step_travel(f);
        return 1;
    }
    /* Beast G4: Em34_mv0a (roar 18), Em34_mv0b (leap 19 -> 20), Em34_mv0c (perch 21), Em34_mv0d (rail 23 -> 25). */
    if (f->memo == 10) {
        pe_enemy_step_travel(f);
        if (!v->clip_done) return 1;
        f->memo = 0, f->wait[1] = 180, f->state = ST_IDLE;
        return 1;
    }
    if (f->memo == 11) {
        pe_enemy_turn_by(f, pe_enemy_want_facing(), 32);
        pe_enemy_step_along(f, 22 / f->per);
        if (!v->clip_done) return 1;
        const int land = pe_enemy_find_anim(f->pack, f->springs ? "rail_land" : "high_land");
        if (land >= 0) {
            f->memo = 12, f->state = ST_BACK_OFF;
            pe_enemy_restart(f, land, 0);
            return 1;
        }
        f->memo = 0, f->wait[2] = 240, f->state = ST_IDLE;
        return 1;
    }
    if (f->memo == 12) {
        pe_enemy_step_travel(f);
        if (!v->clip_done) return 1;
        f->wait[2] = 240;
        const int perch = pe_enemy_find_anim(f->pack, "perch_launch");
        if (perch >= 0 && b >= 0x400) {
            f->memo = 13, f->state = ST_BACK_OFF;
            pe_enemy_restart(f, perch, 0);
            return 1;
        }
        f->memo = 0, f->state = ST_IDLE;
        return 1;
    }
    if (f->memo == 13) {
        pe_enemy_turn_by(f, pe_enemy_want_facing(), 32);
        pe_enemy_step_travel(f);
        if (!v->clip_done) return 1;
        f->memo = 0, f->state = ST_IDLE;
        return 1;
    }
    if (!may && !f->wait[2] && dist >= 4800) {
        const int up = pe_enemy_find_anim(f->pack, f->springs ? "rail_leap" : "leap_up");
        if (up >= 0) {
            f->memo = 11, f->state = ST_BACK_OFF;
            pe_enemy_restart(f, up, 0);
            return 1;
        }
    }
    if (!may && !f->wait[1] && dist > 2600 && dist < 4800) {
        const int roar = pe_enemy_find_anim(f->pack, "beast_roar");
        if (roar >= 0) {
            f->memo = 10, f->state = ST_BACK_OFF;
            pe_enemy_restart(f, roar, 0);
            return 1;
        }
    }
    return 0;
}
