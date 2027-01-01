/* RE2's part of the reaction family, listed in RE2's game pack (pe_re_game_re2.c). */

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "pe_re_reaction.h"
#include "pe_re_game_pack.h"
#include "pe_re_game_re2.h"

/* ---- RE2 ----
 * An enemy that takes hold of the player hands her its second sub move set and she plays it as its
 * routine for her says (its PLDAMEGE and PLDIE); a zombie that borrows another model's move sets
 * (Model_type 0x80) hands her the borrowed one:
 * - a zombie (EM10, kinds 0x10 to 0x1F) standing: from the front moves 0 (taken), 1 (the struggle,
 *   until it lets go) and 2 (pushed off); from behind 3, 4 and 5. Lying (its type word's bit 1, the
 *   crawling grab, Em10_pldm02): 6, 7 and 8 from the front, 10, 11 and 12 from behind, either
 *   way then 9, as she kicks or stamps on it. Killed while
 *   it holds her, standing or lying: 13 then 14 over and over (15 and 16 from behind).
 * - the roaches (EM29, 0x29), clinging to her: 0 then 1 over and over until the last lets go, with no
 *   clip of their own for that; killed by them, her own death (they set her own death routine).
 * - the plants (EM2E, 0x2E and 0x39), their catch: 0 (pulled in) then 1 (held, squeezed), pushed off
 *   with 4; killed while caught, 2, lying still at its end (Em2e_Pl_die20); killed by one facing her, drawn
 *   in and held up first, 0, 1 and 2 (Em2e_Pl_die10, 20).
 * Struck by a blow she lives through (Pl_damage, Routine_1 from the enemy: 0 or 1 a stagger, 2 or 3 a
 * push to the side, 4 knocked back, 5 knocked forward; or the enemy's own routine on its second sub set):
 * - a stagger, her own move 5 (pl_dm00): a crow flying into her (EM21, Em21_mv_crash_i), a small spider (EM26), a licker's tongue (move 7), Mr. X's swing
 *   (move 12, Em2a_att_w) and the Super Tyrant's single swings (moves 2 and 9, Pl_dm_set).
 * - pushed to the side, her own move 3 from the front, 4 from behind (pl_dm01): dogs (EM20), a licker's
 *   leap (move 32), the spiders (EM25) and moths (EM3A), the plants' arm (EM2E, move 2), and G's second to last forms and its arm (EM31,
 *   EM33, EM34, EM36, EM37: dir + 2). G's second form's claws (moves 12 and 13, Em31_mv06) stagger her
 *   instead, and its lunge (move 11, Em31_mv0b) always pushes her as from the front. Its third form's combo
 *   (move 9, Em33_pldmg_combo1) plays the same two moves, but carries her; its last blow (0x109 here) knocks
 *   her down as G's first form does, on its own sub set.
 * - Mr. X's punches and swings (moves 6, 7, 3 and 2, Pl_dm_set: Em2a_pl_dm and pl_dm_b on his sub set):
 *   from the front his 2 then 3 at twice the speed and she is up; from behind 4, then 1 at twice the
 *   speed, then her own 6 (getting up).
 * - the Super Tyrant's two-handed blow and its dash (moves 4 and 8, Pl_dm_set_push: Em2b_pl_dm_f and
 *   pl_dm_b): from the front its 3 then 4 at twice the speed; from behind 6, then 2 at twice the speed,
 *   then her own 6, twice as fast too.
 * Getting up, her own 6 plays backwards, and so does the clip she lies in (Joint_move with 0x10000).
 * - G's first form (EM30, Routine_1 4 + Cdir_ck on its sub set): from the front knocked back (pl_dm02):
 *   2, 3, lying in 4, 1 getting up, her own 6; from behind knocked forward (pl_dm03): 5, lying in 4, 1,
 *   her own 6. She lies (Timer0) 30 frames, 60 below 150 of her 200, 50 more below 70, 50 more below 30,
 *   100 more at 0; each frame she presses one of Gacha_ch's keys takes 5 off it (3 knocked forward).
 * How she slides as she is struck (Spd_x, moved by Add_speedXZ along her facing, Add_spdXZ along the
 * striking enemy's; a wall stops her as any step):
 * - pushed to the side (pl_dm01): 200 back from the front, 200 ahead from behind, for her first 3 frames.
 * - G's first form from the front (pl_dm02): 800 back, the speed 150 less each frame while she plays 4
 *   frames of its 2, then 15 less (to none) through its 3, and she stays on her feet; a wall
 *   met in those 4 frames (Sca_info SCA_HIT_SOLID) stops her instead: its 0, lying in its 4, 1, her own
 *   6. From behind (pl_dm03): 400 ahead, 20 less a frame for 2 frames, then 50, through its 5.
 * - Mr. X from the front (Em2a_pl_dm): 600 back, 112 less a frame for 4 frames, then 15; from behind
 *   (Em2a_pl_dm_b) 500 ahead, 30 less a frame for 2 frames, then 60, through his 4.
 * - the Super Tyrant from the front (Em2b_pl_dm_f): 700 along its facing, 100 less a frame for 5 frames
 *   (its 3 at twice the speed), then 10 through its 4; a wall in those 5 frames: its 1 at twice the speed,
 *   one frame of its 5 (Timer0 0), its 2, her own 6. From behind (Em2b_pl_dm_b): 300 along its facing,
 *   15 less a frame for 2 frames, then 25, through its 6.
 * - the alligator's bite (EM23 Em2a_pl_dm_f and pl_dm_b): from the front 800 back, 150 less a frame for 4
 *   frames, then 15; from behind 800 ahead, 120 less a frame, through 0x14.
 * - G's arm (EM37), its own routines for her on its own sub set: a sweep (Em37_pldm00), her own 4, or 3 from
 *   behind, dragged toward G at 800, half that each frame. A sweep that meets her over 6000 from it throws her
 *   (Em37_pldm01): turned to 0x280 or 0xD80, she flies backward at 800, and 100 along the room's x as well, in its 2
 *   from frame 6 at twice the speed, until a wall from the fifth frame on: its 0, its 1, her own 6. Stabbed
 *   (func_801046AC): its 4 from frame 7 at half the speed, 16 frames of its 3 at twice, its 1, her own 6,
 *   dragged toward G at 600, half that each frame; stabbed again while she reels (Em37_pldm03), its 5 for the 4.
 *   As it lashes out on G's lunge (0x202) it pushes her aside as the rest do.
 * The wall's own sounds and pad shake are cues (pe_re_feedback_re2.c). Not followed here: the adult G's and
 * G's fourth form's moves (Em28_pldm00, Em34_pldm00), which take their speed from the move's own data
 * (Spd_get); the facing she keeps (Neck_flg) is the battle's.
 * Killed by a dog's bite from the front, the dog's 0 (Em20's kill), lying still at its end.
 * The bosses' and G's own kills (each enemy's routine that the player runs once it has killed her, its
 * PLDIE or its damage routine with her life gone), the same from either side and lying still at the end:
 * - the alligator (EM23): its lunge (move 4, Em23_Chit and Em23_Pl_die) holds her on the first frame of her
 *   own move 2 for 14 frames, until its jaws close (its move 4's frame 13), then its 1; walking into its
 *   body (Player_stumble_ck, any other way it kills her) its 0 from frame 3 (Em23_Pl_stumble).
 * - Mr. X's swing at a weakened Aya (move 2, att_c; its grab, Em2a_pl_dm_c): his 3 to frame 5, then at
 *   half the speed to frame 26 (RE2 moves it on every other frame from 6), his 0 from frame 16 to its end
 *   and still 36 frames more, then his 5 to frame 12.
 * - the Super Tyrant's held blow (move 9 with its hold, att_t2, and the two-handed blow, 4, which this
 *   port's battle finishes her with; Em2b_pl_die): its 0 to frame 108.
 * - G's first form's catch (EM30 Em30_mv04, move 6): its 7 (Em30_pldie00). The second form's grab (EM31
 *   Em31_mv04, move 5, with her life below 21): its 0 (Em31_pldie00). The third form, any blow that leaves
 *   her below 0 (EM33 Mv_kill_ck, Em33_Mv_critical10): its 6 (Pldie_Em133). The fourth form's bite (EM34
 *   Em34_mv0f, move 27): its 1 then 2 (Em34_pldie01); its claws (moves 3 and 4, Em34_mv02): its 0
 *   (Em34_pldie00). The last form, its catch (EM36 Em36_mv04): its 0 (Em36_pldie00).
 * Struck and living through it, on the enemy's own routine for her (its PLDAMEGE):
 * - the alligator's bite (Em23_Bite, Pl_bite_dm): from the front the room's own player moves 0x12 while
 *   RE2 blends into it (4 frames) then 0x13 at twice the speed; from behind 0x14, then 0x11 at twice the
 *   speed, then her own 6 (EM23's Em2a_pl_dm_f and pl_dm_b, on the room's moves, not its own set).
 * - the adult G's strike (EM28 Em28_pldm00): its 0.
 * - G's fourth form's bite (move 27, Em34_pldm00): its 1, 2, then her own 6.
 * Held by crows (EM21 Em21_pldm00, clinging to her): 0 then 1 over and over; let go, 2; killed while they
 * hold her, her own death (they set her own death routine).
 * The adult G's young on her (EM27 Em27_pldm00): 0 over and over; off her, 4; killed by its bite, 1 over and
 * over as it goes down her throat, 2 from halfway, and 3 as she falls (Em27_mv04 11 to 14; how 3 moves her
 * along isn't followed). The moth's catch (EM3A Em3a_Pl_catch): 1 then 2 over and over; let go, 3.
 * Mr. X's punches from the front play his 2 only while RE2 blends into it (4 frames, Hokan_flg 3).
 * Killed any other way, her own death: move 2 of her own moves (PLAYER.C Pl_die), lying still at its
 * end. Repeats of zombie kill moves 14 and 16 hold their last frame 12 frames between bites. Not followed:
 * the side of the adult G's strike (RE2 plays 1 when G stands on her other side, which the battle
 * doesn't tell: 0 from either); G's second form holding her up before it lets go or kills her (it lasts as
 * long as its own move 5 shows her held). A licker's claw strikes her with no clip of her own
 * (Em22_mv0b only takes life). */
#define N PE_RE_REACT_NONE
#define S(m) {m, 0}
#define O(m) {m, PE_RE_STEP_OWN}
#define L(m) {m, PE_RE_STEP_LIE | PE_RE_STEP_BACK}
/* getting up: her own 6, which goes from standing to a crouch, played backwards (Joint_move's 0x10000) */
#define UP {6, PE_RE_STEP_OWN | PE_RE_STEP_BACK}
#define UP_FAST {6, PE_RE_STEP_OWN | PE_RE_STEP_BACK | PE_RE_STEP_FAST}
#define F(m) {m, PE_RE_STEP_FAST}
#define E {N, 0}
#define RG(m, fl, a, b, p) {m, fl, a, b, p}   /* frames a..b-1 (b 0: to its end), then held p frames */
#define REP(m, frames) {m, PE_RE_STEP_REPEAT, 0, frames, 0}
#define R(m) {m, PE_RE_STEP_ROOM}
#define RF(m) {m, PE_RE_STEP_ROOM | PE_RE_STEP_FAST}
/* killed by `kind`'s blow: the same steps from either side, its last frame held */
#define KILL(kind, blow, ...) {PE_RE_PLAYER_DIED, kind, kind, 0, 0, blow, SUB1, {{__VA_ARGS__}, {__VA_ARGS__}}, \
                               PE_RE_REACT_END_HOLD, {0, 0}}
#define ANY PE_RE_REACT_ANY_BLOW
#define ZONE(kind, step) {PE_RE_PLAYER_STRUCK, 0x00, 0xFF, 0, 0, PE_RE_BLOW_ZONE + (kind), OWN, {{step, E}, {step, E}}, \
                          PE_RE_REACT_END_NONE, {0, 0}}
/* a slide (PeReReactSlide): its speed, early change for early_frames, late change, the steps it lasts,
 * and the frames she moves (0: all of them); SLF along the striking foe's facing */
#define SL(v, a, b, n, steps, frames) {v, a, b, n, steps, frames, 0}
#define SLF(v, a, b, n, steps) {v, a, b, n, steps, 0, PE_RE_SLIDE_FOE}
#define SUB1 PE_RE_REACT_FOE_SUB1
#define OWN PE_RE_REACT_PLAYER_OWN
#define STAGGER(lo, hi, blow) {PE_RE_PLAYER_STRUCK, lo, hi, 0, 0, blow, OWN, {{S(5), E}, {S(5), E}}, PE_RE_REACT_END_NONE, {0, 0}}
#define PUSH(lo, hi, blow) {PE_RE_PLAYER_STRUCK, lo, hi, 0, 0, blow, OWN, {{S(3), E}, {S(4), E}}, PE_RE_REACT_END_NONE, {0, 0}, \
                           {SL(-200, 0, 0, 0, 1, 3), SL(200, 0, 0, 0, 1, 3)}}
#define MR_X(blow) {PE_RE_PLAYER_STRUCK, 0x2A, 0x2A, 0, 0, blow, SUB1, {{RG(2, 0, 0, 4, 0), F(3), E}, {S(4), F(1), UP, E}}, \
                    PE_RE_REACT_END_NONE, {0, 0}, {SL(-600, 112, 15, 4, 2, 0), SL(500, -30, -60, 2, 1, 0)}}
/* G's arm: SL's, with flags */
#define SLX(v, steps, how) {v, 0, 0, 0, steps, 0, how}
#define DRAGGED(v) {SLX(v, 1, PE_RE_SLIDE_TOWARD | PE_RE_SLIDE_HALVES), SLX(v, 1, PE_RE_SLIDE_TOWARD | PE_RE_SLIDE_HALVES)}
#define SWEPT(blow) {PE_RE_PLAYER_STRUCK, 0x37, 0x37, 0, 0, blow, OWN, {{S(4), E}, {S(3), E}}, PE_RE_REACT_END_NONE, {0, 0}, DRAGGED(800)}
#define STABBED(blow, ...) {PE_RE_PLAYER_STRUCK, 0x37, 0x37, 0, 0, blow, SUB1, \
                       {{__VA_ARGS__, F(3), RG(3, PE_RE_STEP_FAST, 0, 6, 0), F(1), UP, E}, \
                        {__VA_ARGS__, F(3), RG(3, PE_RE_STEP_FAST, 0, 6, 0), F(1), UP, E}}, \
                       PE_RE_REACT_END_NONE, {0, 0}, DRAGGED(600), .fallback = 1}
#define TYRANT(blow) {PE_RE_PLAYER_STRUCK, 0x2B, 0x2B, 0, 0, blow, SUB1, {{RG(3, PE_RE_STEP_FAST, 0, 10, 0), F(4), E}, \
                      {S(6), F(2), UP_FAST, E}}, PE_RE_REACT_END_NONE, {0, 0}, \
                      {SLF(700, -100, -10, 5, 2), SLF(300, -15, -25, 2, 1)}, {1, 0}, \
                      {{F(1), RG(5, 0, 0, 1, 0), S(2), UP_FAST, E}, {E}}}
#define KNOCKED(kind, blow) {PE_RE_PLAYER_STRUCK, kind, kind, 0, 0, blow, SUB1, {{RG(2, 0, 0, 4, 0), S(3), E}, {S(5), L(4), S(1), UP, E}}, \
                             PE_RE_REACT_END_NONE, {5, 3}, {SL(-800, 150, 15, 4, 2, 0), SL(400, -20, -50, 2, 1, 0)}, {1, 0}, \
                             {{S(0), L(4), S(1), UP, E}, {E}}}
static const PeReReactRule k_re2[] = {
    {PE_RE_PLAYER_HELD, 0x10, 0x1F, 1, 0, ANY, SUB1, {{S(0), S(1), E}, {S(3), S(4), E}}, PE_RE_REACT_END_LOOP, {0, 0}},
    {PE_RE_PLAYER_HELD, 0x10, 0x1F, 1, 1, ANY, SUB1, {{S(6), S(7), E}, {S(10), S(11), E}}, PE_RE_REACT_END_LOOP, {0, 0}},
    {PE_RE_PLAYER_LET_GO, 0x10, 0x1F, 1, 0, ANY, SUB1, {{S(2), E}, {S(5), E}}, PE_RE_REACT_END_NONE, {0, 0}},
    {PE_RE_PLAYER_LET_GO, 0x10, 0x1F, 1, 1, ANY, SUB1, {{S(8), S(9), E}, {S(12), S(9), E}}, PE_RE_REACT_END_NONE, {0, 0}},
    {PE_RE_PLAYER_DIED_HELD, 0x10, 0x1F, 0, 0, ANY, SUB1, {{S(13), RG(14, 0, 0, 0, 12), E}, {S(15), RG(16, 0, 0, 0, 12), E}}, PE_RE_REACT_END_LOOP, {0, 0}},
    {PE_RE_PLAYER_HELD, 0x29, 0x29, 0, 0, ANY, SUB1, {{S(0), S(1), E}, {S(0), S(1), E}}, PE_RE_REACT_END_LOOP, {0, 0}},
    {PE_RE_PLAYER_HELD, 0x2E, 0x2E, 0, 0, ANY, SUB1, {{S(0), RG(1, 0, 0, 0, 6), E}, {S(0), RG(1, 0, 0, 0, 6), E}}, PE_RE_REACT_END_LOOP, {0, 0}},
    {PE_RE_PLAYER_HELD, 0x39, 0x39, 0, 0, ANY, SUB1, {{S(0), RG(1, 0, 0, 0, 6), E}, {S(0), RG(1, 0, 0, 0, 6), E}}, PE_RE_REACT_END_LOOP, {0, 0}},
    {PE_RE_PLAYER_LET_GO, 0x2E, 0x2E, 0, 0, ANY, SUB1, {{S(4), E}, {S(4), E}}, PE_RE_REACT_END_NONE, {0, 0}},
    {PE_RE_PLAYER_LET_GO, 0x39, 0x39, 0, 0, ANY, SUB1, {{S(4), E}, {S(4), E}}, PE_RE_REACT_END_NONE, {0, 0}},
    {PE_RE_PLAYER_DIED_HELD, 0x2E, 0x2E, 0, 0, ANY, SUB1, {{S(2), E}, {S(2), E}}, PE_RE_REACT_END_HOLD, {0, 0}},
    {PE_RE_PLAYER_DIED_HELD, 0x39, 0x39, 0, 0, ANY, SUB1, {{S(2), E}, {S(2), E}}, PE_RE_REACT_END_HOLD, {0, 0}},
    {PE_RE_PLAYER_HELD, 0x27, 0x27, 0, 0, ANY, SUB1, {{S(0), E}, {S(0), E}}, PE_RE_REACT_END_LOOP, {0, 0}},
    {PE_RE_PLAYER_LET_GO, 0x27, 0x27, 0, 0, ANY, SUB1, {{S(4), E}, {S(4), E}}, PE_RE_REACT_END_NONE, {0, 0}},
    {PE_RE_PLAYER_DIED_HELD, 0x27, 0x27, 0, 0, ANY, SUB1, {{REP(1, 61), REP(2, 60), S(3), E}, {REP(1, 61), REP(2, 60), S(3), E}},
     PE_RE_REACT_END_HOLD, {0, 0}},
    {PE_RE_PLAYER_HELD, 0x3A, 0x3A, 0, 0, ANY, SUB1, {{S(1), S(2), E}, {S(1), S(2), E}}, PE_RE_REACT_END_LOOP, {0, 0}},
    {PE_RE_PLAYER_LET_GO, 0x3A, 0x3A, 0, 0, ANY, SUB1, {{S(3), E}, {S(3), E}}, PE_RE_REACT_END_NONE, {0, 0}},
    {PE_RE_PLAYER_DIED_HELD, 0x00, 0xFF, 0, 0, ANY, OWN, {{S(2), E}, {S(2), E}}, PE_RE_REACT_END_HOLD, {0, 0}},
    {PE_RE_PLAYER_HELD, 0x21, 0x21, 0, 0, ANY, SUB1, {{S(0), S(1), E}, {S(0), S(1), E}}, PE_RE_REACT_END_LOOP, {0, 0}},
    {PE_RE_PLAYER_LET_GO, 0x21, 0x21, 0, 0, ANY, SUB1, {{S(2), E}, {S(2), E}}, PE_RE_REACT_END_NONE, {0, 0}},
    KILL(0x20, 23, S(0), E),   /* (the dog's kill from the front is told as its move 23) */
    KILL(0x23, 4, RG(2, PE_RE_STEP_OWN, 0, 1, 13), S(1), E),
    KILL(0x23, ANY, RG(0, 0, 3, 0, 0), E),
    KILL(0x2A, 2, RG(3, 0, 0, 6, 0), RG(3, PE_RE_STEP_SLOW, 6, 27, 0), RG(0, 0, 16, 0, 36), RG(5, 0, 0, 13, 0), E),
    /* the Tyrant draws her to it, hurt (its move 9 to 41), then it is its 0 (EM2B.C Em2a_att_t2) */
    KILL(0x2B, 4, RG(5, PE_RE_STEP_OWN, 0, 10, 26), RG(0, 0, 0, 109, 0), E),
    KILL(0x2B, 9, RG(5, PE_RE_STEP_OWN, 0, 10, 26), RG(0, 0, 0, 109, 0), E),
    KILL(0x2E, 10, S(0), S(1), S(2), E), KILL(0x39, 10, S(0), S(1), S(2), E),   /* (the plants' killing bite is told as their move 10) */
    KILL(0x30, 6, S(7), E),
    KILL(0x31, 5, S(0), E),
    KILL(0x33, ANY, S(6), E),
    KILL(0x34, 27, S(1), RG(2, 0, 0, 35, 0), RG(2, PE_RE_STEP_OWN, 0x55, 0, 0), E), KILL(0x34, 3, S(0), E), KILL(0x34, 4, S(0), E),
    KILL(0x36, ANY, S(0), E),
    {PE_RE_PLAYER_DIED, 0x00, 0xFF, 0, 0, ANY, OWN, {{S(2), E}, {S(2), E}}, PE_RE_REACT_END_HOLD, {0, 0}},
    {PE_RE_PLAYER_STRUCK, 0x23, 0x23, 0, 0, ANY, SUB1, {{RG(0x12, PE_RE_STEP_ROOM, 0, 4, 0), RF(0x13), E},
                                                        {R(0x14), RF(0x11), UP, E}}, PE_RE_REACT_END_NONE, {0, 0},
     {SL(-800, 150, 15, 4, 2, 0), SL(800, -120, -120, 0, 1, 0)}},
    {PE_RE_PLAYER_STRUCK, 0x28, 0x28, 0, 0, ANY, SUB1, {{S(0), E}, {S(0), E}}, PE_RE_REACT_END_NONE, {0, 0}},
    {PE_RE_PLAYER_STRUCK, 0x34, 0x34, 0, 0, 27, SUB1, {{S(1), S(2), UP, E}, {S(1), S(2), UP, E}},
     PE_RE_REACT_END_NONE, {0, 0}},
    STAGGER(0x26, 0x26, ANY),
    STAGGER(0x21, 0x21, 12), STAGGER(0x22, 0x22, 7), STAGGER(0x24, 0x24, 7),
    PUSH(0x22, 0x22, 32), PUSH(0x24, 0x24, 32),
    PUSH(0x20, 0x20, ANY), PUSH(0x25, 0x25, ANY), PUSH(0x3A, 0x3A, ANY),
    PUSH(0x2E, 0x2E, 2), PUSH(0x39, 0x39, 2),   /* the plants' arm (EM2E Arm_ck_main, Em2e_Pl_to_dmg: dir + 2, its Rev_flg in our facing) */
    SWEPT(7), SWEPT(8),
    {PE_RE_PLAYER_STRUCK, 0x37, 0x37, 0, 0, PE_RE_BLOW_THROWN, SUB1,
     {{RG(2, PE_RE_STEP_FAST, 6, 0, 250), F(0), F(1), UP, E}, {RG(2, PE_RE_STEP_FAST, 6, 0, 250), F(0), F(1), UP, E}},
     PE_RE_REACT_END_NONE, {0, 0}, {SLX(800, 1, PE_RE_SLIDE_THROWN), SLX(800, 1, PE_RE_SLIDE_THROWN)}, {1, 1},
     {{F(0), F(1), UP, E}, {F(0), F(1), UP, E}}, .fallback = 1, .wall_after = 4},
    STABBED(PE_RE_BLOW_AGAIN, RG(5, PE_RE_STEP_SLOW, 0, 0, 0)),
    STABBED(21, RG(4, PE_RE_STEP_SLOW, 7, 0, 0)), STABBED(23, RG(4, PE_RE_STEP_SLOW, 7, 0, 0)),
    STAGGER(0x31, 0x31, 12), STAGGER(0x31, 0x31, 13),
    {PE_RE_PLAYER_STRUCK, 0x31, 0x31, 0, 0, 11, OWN, {{S(3), E}, {S(3), E}}, PE_RE_REACT_END_NONE, {0, 0},
     {SL(-200, 0, 0, 0, 1, 3), SL(-200, 0, 0, 0, 1, 3)}},
    {PE_RE_PLAYER_STRUCK, 0x33, 0x33, 0, 0, 9, OWN, {{S(3), E}, {S(4), E}}, PE_RE_REACT_END_NONE, {0, 0}},
    KNOCKED(0x33, 0x109),
    PUSH(0x31, 0x31, ANY), PUSH(0x33, 0x34, ANY), PUSH(0x36, 0x37, ANY),
    STAGGER(0x2A, 0x2A, 12), MR_X(6), MR_X(7), MR_X(3), MR_X(2),
    STAGGER(0x2B, 0x2B, 2), STAGGER(0x2B, 0x2B, 9), TYRANT(4), TYRANT(8),
    KNOCKED(0x30, ANY),
    /* a damage zone in the field (SCE_AT.C Sce_Damage, Routine_1 for PLAYER.C Pl_dm): 0 and 1 her own 5 in place (pl_dm00),
     * 2 her own 3 sliding 200 back and 3 her own 4 sliding 200 ahead while it blends in (pl_dm01, Hokan 3). Not
     * carried: 4 and 5 (pl_dm02 and pl_dm03 play from her second sub set, which isn't imported); killed, her own death below. */
    ZONE(0, S(5)), ZONE(1, S(5)),
    {PE_RE_PLAYER_STRUCK, 0x00, 0xFF, 0, 0, PE_RE_BLOW_ZONE + 2, OWN, {{S(3), E}, {S(3), E}}, PE_RE_REACT_END_NONE, {0, 0},
     {SL(-200, 0, 0, 0, 1, 3), SL(-200, 0, 0, 0, 1, 3)}},
    {PE_RE_PLAYER_STRUCK, 0x00, 0xFF, 0, 0, PE_RE_BLOW_ZONE + 3, OWN, {{S(4), E}, {S(4), E}}, PE_RE_REACT_END_NONE, {0, 0},
     {SL(200, 0, 0, 0, 1, 3), SL(200, 0, 0, 0, 1, 3)}},
};
#undef ZONE
#undef KNOCKED
#undef MR_X
#undef SLX
#undef DRAGGED
#undef SWEPT
#undef STABBED
#undef SL
#undef SLF
#undef KILL
#undef RF
#undef R
#undef REP
#undef RG
#undef TYRANT
#undef STAGGER
#undef PUSH
#undef OWN
#undef SUB1
#undef ANY
#undef E
#undef F
#undef L
#undef UP
#undef UP_FAST
#undef O
#undef S
#undef N

/* The importer files a player's moves under its PLD's own number ("player/pl00/moves"): only the models
 * have the people's names ("player/leon"). */
int pe_re2_player_moves(unsigned player, char *out, size_t size) {
    const int n = snprintf(out, size, "re2:player/pl%02x/moves", player >= 12 && player <= 15 ? player : player ? 1u : 0u);
    return n >= 0 && (size_t)n < size ? 0 : -1;
}

static int re2_asset(int bank, unsigned model, unsigned player, char *out, size_t size) {
    int n;
    if (bank == PE_RE_REACT_FOE_SUB1) {
        if (model < 0x10 || model > 0xFF) return -1;
        /* Claire's enemies come from her disc's archive, whose clips for her are her own height and length */
        const char *archive = pe_re_game_pack("re2")->enemy_archive(player);
        n = snprintf(out, size, player == 1 ? "re2:enemy/em%02x-%s/sub1" : "re2:enemy/em%02x/sub1", model, archive);
    } else {
        return pe_re2_player_moves(player, out, size);
    }
    return n >= 0 && (size_t)n < size ? 0 : -1;
}

/* PLAYER.C pl_dm02 and pl_dm03: Timer0 for her life of 200 */
static int re2_down_time(int life) {
    const int l = life * 200 / 1000;
    int t = l < 150 ? 60 : 30;
    if (l < 70) t += 50;
    if (l < 30) t += 50;
    if (l <= 0) t += 100;
    return t;
}

const PeReReactRules pe_re_react_re2_rules = {"re2", k_re2, sizeof k_re2 / sizeof *k_re2, re2_asset, re2_down_time};
