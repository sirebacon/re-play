/* RE2's enemy blows (pe_enemy_blows_re2.h): numbers read from the decompilation as behaviour facts, in
 * RE-Play's own tables; no RE2 code is copied. */
#include "pe_enemy_blows_re2.h"
#include "pe_enemy_g3_re2.h"

/* EM30.C: move 2 20, move 8 30. Its catch (move 6, the named clip "catch"): while Aya reels within 3300
 * of it and 0x100 of its facing it lunges, and on the frames its clip marks its hand (the part chain
 * ending at part 6) catches her within 600 and kills her (PE_BLOW_KILLS). Not followed: its walk up
 * first and its hand missing in the ground. */
const PeBlow pe_re2_g1_blows[] = {{2, 20}, {8, 30},
                                  {6, PE_BLOW_KILLS, .reach = 3300, .least = 2000, .test = PE_TEST_NEAR, .part = 6,
                                   .near = 600, .marked = 1, .face = 0x100, .when = PE_WHEN_REELING, .clip = "catch"},
                                  PE_BLOWS_END};
/* EM30.C Em30_die00: G1's dying lunge/swipe (move 8 from frame 0x2E) deals 30 with its claw (part 6,
 * Sv0={500, 0x183, 0}..Sv1={0x44C, 0x183, 0}) on marked frames (0x30000). */
const PeBlow pe_re2_g1_die_blow = {8, 30, .test = PE_TEST_NEAR, .part = 6, .near = 1100, .marked = 1,
                                   .clip = "die_swipe"};
/* EM31.C: its swings, lunge, claws, threat and roar are pe_enemy_g2_re2.h's. Its grab (move 5, the named clip
 * "grab"): on the frames its clip marks, its left hand (the chain ending at part 11) within 800 holds her, and its
 * follow-up takes 15, or kills her with less than 21 of her life. RE-Play takes the hold and the strike as one
 * blow. */
const PeBlow pe_re2_g2_blows[] = {{7, 20, .test = PE_TEST_OWN},
                                  {5, 15, .test = PE_TEST_NEAR, .part = 11, .near = 800, .marked = 1,
                                   .kill_below = 21, .clip = "grab"},
                                  {6, 20, .test = PE_TEST_OWN, .clip = "swing"},
                                  {9, 30, .test = PE_TEST_OWN, .clip = "lunge_rears"},
                                  {11, 30, .test = PE_TEST_OWN, .clip = "lunge"},
                                  {12, 10, .test = PE_TEST_OWN, .clip = "claws"},
                                  {13, 10, .test = PE_TEST_OWN, .clip = "claws_alt"},
                                  {14, 0, .test = PE_TEST_OWN, .clip = "roar"},
                                  {16, 10, .test = PE_TEST_OWN, .clip = "ceil_stab"},
                                  {18, 7, .test = PE_TEST_OWN, .clip = "ceil_sweep"},
                                  {23, 0, .test = PE_TEST_OWN, .clip = "threat"},
                                  PE_BLOWS_END};
/* EM33.C: every one is pe_enemy_g3_re2.h's */
const PeBlow pe_re2_g3_blows[] = {{7, 20, .test = PE_TEST_OWN},
                                  {8, 20, .test = PE_TEST_OWN, .clip = "arm_left"},
                                  {9, 20, .test = PE_TEST_OWN},
                                  {PE_G3_AIMS, 0, .test = PE_TEST_OWN, .clip = "hurt_alt"},
                                  {11, 10, .test = PE_TEST_OWN, .clip = "finish"},
                                  {12, 0, .test = PE_TEST_OWN, .clip = "missed"},
                                  {PE_G3_GLOATS, 0, .test = PE_TEST_OWN, .clip = "hurt_alt"},
                                  {PE_G3_RESTS, 0, .test = PE_TEST_OWN, .clip = "idle"},
                                  PE_BLOWS_END};
/* EM34.C. Changed: its swipe (move 0) 20 and its lunge (move 26) 20. Upright, before that:
 * its claws (Em34_mv02, moves 3 and 4): within 4000 and 0x200 of its facing, within 2500 only move 4;
 * on the frames each clip marks, the right hand (part 18) for move 3, the left (part 13) for move 4,
 * within 1700 takes 15. Not followed: its switch to the other claw part way through. Changed, its bite (Em34_mv0f,
 * move 27, the named clip "bite"): within 3800 and 0x100 of its facing while Aya isn't reeling, once 3 to
 * 6 of its attacks have started since the last (RE2 counts its lunges only) or her life is below 30; it
 * lands on its first frame, taking 70, or leaving her at 100 when she has more than 170. */
const PeBlow pe_re2_g4_upright_blows[] = {{3, 15, .reach = 4000, .least = 2500, .test = PE_TEST_NEAR, .part = 18,
                                           .near = 1700, .marked = 1, .face = 0x200},
                                          {4, 15, .reach = 4000, .test = PE_TEST_NEAR, .part = 13, .near = 1700,
                                           .marked = 1, .face = 0x200},
                                          PE_BLOWS_END};
const PeBlow pe_re2_g4_blows[] = {{0, 20}, {26, 20},
                                  {27, 70, .reach = 3800, .test = PE_TEST_NEAR, .part = 0, .from = 0, .to = 0,
                                   .near = 3800, .face = 0x100, .when = PE_WHEN_STEADY, .every = 3,
                                   .every_spread = 3, .low = 30, .down_to = 100, .clip = "bite"},
                                  PE_BLOWS_END};
