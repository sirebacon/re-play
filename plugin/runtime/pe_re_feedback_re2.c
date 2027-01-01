/* RE2's part of the feedback family, listed in RE2's game pack (pe_re_game_re2.c). */

#include <string.h>
#include "pe_re_feedback.h"
#include "pe_re_game_pack.h"
#include "pe_re_game_re2.h"

/* ---- RE2 ----
 * Pad_vib_set0(time, delay): the small motor on for `time` frames; Pad_vib_set1(time, power, delay): the
 * large one; Pad_vib_fade_set(time, from, to, delay): the large one from one power to another. Sounds
 * are Snd_se_enem's, numbered in the enemy's set; the sets here are those the importer reads for each
 * kind (pe_src_re2_enemies.c), the solo ones (a room pairing two kinds plays the second's 16 on).
 * - a zombie (EM10) taking hold: its sound 10, the large motor rising 0 to 250 over 20 frames; each bite:
 *   its sound 3, the large motor 250 for 6 frames and again for 4 after 15, the small one for 10 and
 *   again for 4 after 13; letting go, the large motor 250 for 4 after 10. Killing her as it feeds: its
 *   blood (Esp_call 0x1000).
 * - a licker's (EM22, EM24) tongue: the small motor 3 frames, the large 255 to 50 over 4 after 2 and 140
 *   to 50 over 10 after 2; its leap: its sound 10, the small motor 10 frames, the large 255 to 50 over 22
 *   after 3 and 55 to 40 over 12 after 22; its claw: blood (Esp_call 0x2400), the small motor 5 frames,
 *   the large 200 to 40 over 11 after 3.
 * - Mr. X's swing (EM2A att_w, move 12): his sound 2. The Super Tyrant's dash (EM2B, move 8): its sound 5.
 * - a crow's peck (EM21 Em21_mv_peck_i, move 5): its sound 2 (set 7), the small motor 6 frames, the large
 *   150 for 4 after 1. The adult G's strike (EM28 Em28_mv03): its sound 6 (22 in set 59,
 *   which it shares with its young: theirs come first and its own from 16 on), the small motor 3
 *   frames, the large 200 for 10. G's second form's blow (EM31 Em31_mv02, moves 6 and 7, its swing): its sound 3 (set 21), the small motor 8 frames, the large 250 for 8 after 4; its lunge (Em31_mv0b, move 11) the
 *   same with its sound 4; its claws (Em31_mv06, moves 12 and 13): its sound 6, the small motor 6 frames,
 *   the large 150 for 8 after 4; the third form's arm
 *   and combo (EM33 Arm_atck_ck, Combo_atck_ck): no sound, the same two shakes. G's arm's two swings
 *   (EM37 Em37_mv03, moves 7 and 8): its sound 3 (set 25), the small motor 3 frames, the large 250 for 10.
 *   The moth's body strike (EM3A Bodyatck_ck, move 4): its sound 4 (set 18), the small motor 3 frames, the
 *   large 250 for 8. (tools: the decomp's every Pl_life_down with the sounds and shakes beside it.)
 * - her death (PLAYER.C Pl_die): the small motor 3 frames, the large 200 for 8 and 200 to 0 over 90 after
 *   8.
 * - the kills of the bosses and later forms (EM23 Em23_Chit and its stumble, EM2A att_c, EM2B att_t2,
 *   EM30 mv04, EM31's grab, EM33 Pldie_Em133, EM34 pldie00 and pldie01): each its own Pad_vib_set0,
 *   set1 and fade calls, those timed to a frame of the kill counted from its start, and then a STOP so
 *   her death's own shakes don't come too. EM36's kill has none.
 * - a dog's bite she lives through (EM20 Em20_Mv_atck10): the small motor 5 frames, the large 200 for 5. Its kill
 *   from the front (Em20_Mv_critical00): its own nine requests, all from its start, then a STOP.
 * - knocked back from the front by G's first form (PLAYER.C pl_dm02) or by the Super Tyrant's swing or dash
 *   (Em2b_pl_dm_f): into a wall, the room's sound 0x29, with G's the small motor 1 frame and the large 250 for
 *   5; with none in the way the room's sound 0x2A as she lands, on frame 4 or 5. A room without them is silent.
 * - thrown into a wall by G's arm (Em37_pldm01): the room's sound 0x29, the small motor 3 frames, the large 250 for 6.
 * Not here: the player's own core bank sounds (Leon's and Claire's voices and falls), which aren't hers. */
#define V0(when, state, lo, hi, blow, time, delay) \
    {state, lo, hi, blow, when, 0, PE_RE_CUE_SHAKE, 0, PE_RE_MOTOR_SMALL, time, 255, 255, delay}
#define V1(when, state, lo, hi, blow, time, power, delay) \
    {state, lo, hi, blow, when, 0, PE_RE_CUE_SHAKE, 0, PE_RE_MOTOR_LARGE, time, power, power, delay}
#define VF(when, state, lo, hi, blow, time, from, to, delay) \
    {state, lo, hi, blow, when, 0, PE_RE_CUE_SHAKE, 0, PE_RE_MOTOR_LARGE, time, from, to, delay}
#define SE(when, state, lo, hi, blow, bank, se) {state, lo, hi, blow, when, 0, PE_RE_CUE_SOUND, bank, se, 0, 0, 0, 0}
/* part: RE2's player part the blood is on (PLAYER.C: 0 chest, 8 the neck Neck_no), -1 none. RE2 puts it at a
 * height over her feet (`up`); the part is the one at that height on its own player, so on Aya, built and posed
 * her own way, the blood stays on her body and goes down with her. */
#define BLOOD(when, state, lo, hi, blow, bit, up, part) \
    {state, lo, hi, blow, when, 0, PE_RE_CUE_BLOOD, 0, bit, up, (part) + 1, 0, 0}
#define ON PE_RE_CUE_START
#define STOP(state, lo, blow) {state, lo, lo, blow, PE_RE_CUE_START, 0, PE_RE_CUE_STOP, 0, 0, 0, 0, 0, 0}
#define DIED PE_RE_PLAYER_DIED
/* On part `part`, `x, y, z` off it: at a frame of it, turned about with her struck from behind, or not */
#define SPURT(state, at, kind, blow, bit, part, turn, x, y, z, about) \
    {state, kind, kind, blow, PE_RE_CUE_FRAME, at, PE_RE_CUE_BLOOD, 0, bit, 1100, (part) + 1, 0, 0, {x, y, z}, turn, about}
/* EM22.C func_80104204, EM24.C Dm_eff_bite_blood: the leap's blood, down her front over 7 frames */
#define LEAP_BLEEDS(kind) \
    SPURT(STRUCK, 0, kind, 32, 0x22400, 0, 0, 350, -400, 400, 1), SPURT(STRUCK, 2, kind, 32, 0x22400, 0, 0, 350, -300, 250, 1), \
    SPURT(STRUCK, 4, kind, 32, 0x22400, 0, 0, 350, -200, 100, 1), SPURT(STRUCK, 6, kind, 32, 0x22400, 0, 0, 350, -100, -50, 1)
/* EM23.C Pl_stumble_blood: run over, six sprays a frame on three parts running from `p` */
#define CRUSHED(at, p, turn, ax, ay, az, bx, by, bz, cx, cy, cz) \
    SPURT(DIED, at, 0x23, -1, 0x11800, p, turn, ax, ay, az, 0), SPURT(DIED, at, 0x23, -1, 0x21000, (p) + 1, turn, bx, by, bz, 0), \
    SPURT(DIED, at, 0x23, -1, 0x11800, (p) + 2, turn, cx, cy, cz, 0), SPURT(DIED, at, 0x23, -1, 0x22000, p, (turn) + 0x400, ax, ay, az, 0), \
    SPURT(DIED, at, 0x23, -1, 0x1800, (p) + 1, (turn) + 0x400, bx, by, bz, 0), SPURT(DIED, at, 0x23, -1, 0x1000, (p) + 2, (turn) + 0x400, cx, cy, cz, 0)
#define HIT PE_RE_CUE_HIT
#define HELD PE_RE_PLAYER_HELD
#define STRUCK PE_RE_PLAYER_STRUCK
#define THUD(when, at, kind, blow, code) {STRUCK, kind, kind, blow, when, at, PE_RE_CUE_ROOM_SOUND, 0, code, 0, 0, 0, 0}
#define MEETS PE_RE_CUE_WALL
#define LANDS PE_RE_CUE_CLEAR
static const PeReCue k_re2[] = {
    V0(ON, STRUCK, 0x20, 0x20, 20, 5, 0), V1(ON, STRUCK, 0x20, 0x20, 20, 5, 200, 0),
    THUD(MEETS, 0, 0x30, -1, 0x2290001), V0(MEETS, STRUCK, 0x30, 0x30, -1, 1, 0), V1(MEETS, STRUCK, 0x30, 0x30, -1, 5, 250, 0),
    THUD(LANDS, 4, 0x30, -1, 0x22A0001),
    THUD(MEETS, 0, 0x2B, 4, 0x2290001), THUD(LANDS, 5, 0x2B, 4, 0x22A0001),
    THUD(MEETS, 0, 0x2B, 8, 0x2290001), THUD(LANDS, 5, 0x2B, 8, 0x22A0001),
    VF(ON, DIED, 0x20, 0x20, 23, 30, 0x32, 0x96, 0), V1(ON, DIED, 0x20, 0x20, 23, 8, 0xFA, 0x1E),
    V0(ON, DIED, 0x20, 0x20, 23, 5, 0x32), V1(ON, DIED, 0x20, 0x20, 23, 0x3C, 0x78, 0x32),
    V0(ON, DIED, 0x20, 0x20, 23, 5, 0x46), V0(ON, DIED, 0x20, 0x20, 23, 5, 0x55), V0(ON, DIED, 0x20, 0x20, 23, 0x14, 0x64),
    VF(ON, DIED, 0x20, 0x20, 23, 8, 0x64, 0xFA, 0x71), VF(ON, DIED, 0x20, 0x20, 23, 0x3C, 0xFA, 0, 0x79), STOP(DIED, 0x20, 23),
    SE(ON, HELD, 0x10, 0x1F, -1, 0, 10),
    VF(ON, HELD, 0x10, 0x1F, -1, 20, 0, 250, 0),
    SE(HIT, HELD, 0x10, 0x1F, -1, 0, 3),
    V1(HIT, HELD, 0x10, 0x1F, -1, 6, 250, 0),
    V0(HIT, HELD, 0x10, 0x1F, -1, 10, 0),
    V1(HIT, HELD, 0x10, 0x1F, -1, 4, 250, 15),
    V0(HIT, HELD, 0x10, 0x1F, -1, 4, 13),
    V1(ON, PE_RE_PLAYER_LET_GO, 0x10, 0x1F, -1, 4, 250, 10),
    BLOOD(ON, PE_RE_PLAYER_DIED_HELD, 0x10, 0x1F, -1, 0x1000, 1500, 8),
    V0(ON, STRUCK, 0x22, 0x22, 7, 3, 0), V0(ON, STRUCK, 0x24, 0x24, 7, 3, 0),
    VF(ON, STRUCK, 0x22, 0x22, 7, 4, 255, 50, 2), VF(ON, STRUCK, 0x24, 0x24, 7, 4, 255, 50, 2),
    VF(ON, STRUCK, 0x22, 0x22, 7, 10, 140, 50, 2), VF(ON, STRUCK, 0x24, 0x24, 7, 10, 140, 50, 2),
    SE(ON, STRUCK, 0x22, 0x22, 32, 8, 10), SE(ON, STRUCK, 0x24, 0x24, 32, 9, 10),
    V0(ON, STRUCK, 0x22, 0x22, 32, 10, 0), V0(ON, STRUCK, 0x24, 0x24, 32, 10, 0),
    VF(ON, STRUCK, 0x22, 0x22, 32, 22, 255, 50, 3), VF(ON, STRUCK, 0x24, 0x24, 32, 22, 255, 50, 3),
    VF(ON, STRUCK, 0x22, 0x22, 32, 12, 55, 40, 22), VF(ON, STRUCK, 0x24, 0x24, 32, 12, 55, 40, 22),
    LEAP_BLEEDS(0x22), LEAP_BLEEDS(0x24),
    BLOOD(ON, STRUCK, 0x22, 0x22, 21, 0x2400, 1100, 0), BLOOD(ON, STRUCK, 0x24, 0x24, 15, 0x2400, 1100, 0),
    V0(ON, STRUCK, 0x22, 0x22, 21, 5, 0), V0(ON, STRUCK, 0x24, 0x24, 15, 5, 0),
    VF(ON, STRUCK, 0x22, 0x22, 21, 11, 200, 40, 3), VF(ON, STRUCK, 0x24, 0x24, 15, 11, 200, 40, 3),
    SE(ON, STRUCK, 0x2A, 0x2A, 12, 12, 2),
    SE(ON, STRUCK, 0x2B, 0x2B, 8, 26, 5),
    SE(ON, STRUCK, 0x21, 0x21, 5, 7, 2), V0(ON, STRUCK, 0x21, 0x21, 5, 6, 0), V1(ON, STRUCK, 0x21, 0x21, 5, 4, 150, 1),
    V0(ON, STRUCK, 0x21, 0x21, 12, 4, 0), V1(ON, STRUCK, 0x21, 0x21, 12, 10, 150, 0),
    SE(ON, STRUCK, 0x28, 0x28, -1, 59, 22), V0(ON, STRUCK, 0x28, 0x28, -1, 3, 0), V1(ON, STRUCK, 0x28, 0x28, -1, 10, 200, 0),
    SE(ON, STRUCK, 0x31, 0x31, 7, 21, 3), V0(ON, STRUCK, 0x31, 0x31, 7, 8, 0), V1(ON, STRUCK, 0x31, 0x31, 7, 8, 250, 4),
    SE(ON, STRUCK, 0x31, 0x31, 6, 21, 3), V0(ON, STRUCK, 0x31, 0x31, 6, 8, 0), V1(ON, STRUCK, 0x31, 0x31, 6, 8, 250, 4),
    SE(ON, STRUCK, 0x31, 0x31, 11, 21, 4), V0(ON, STRUCK, 0x31, 0x31, 11, 8, 0), V1(ON, STRUCK, 0x31, 0x31, 11, 8, 250, 4),
    SE(ON, STRUCK, 0x31, 0x31, 12, 21, 6), V0(ON, STRUCK, 0x31, 0x31, 12, 6, 0), V1(ON, STRUCK, 0x31, 0x31, 12, 8, 150, 4),
    SE(ON, STRUCK, 0x31, 0x31, 13, 21, 6), V0(ON, STRUCK, 0x31, 0x31, 13, 6, 0), V1(ON, STRUCK, 0x31, 0x31, 13, 8, 150, 4),
    V0(ON, STRUCK, 0x33, 0x33, -1, 8, 0), V1(ON, STRUCK, 0x33, 0x33, -1, 8, 250, 4),
    SE(ON, STRUCK, 0x37, 0x37, 7, 25, 3), SE(ON, STRUCK, 0x37, 0x37, 8, 25, 3),
    SE(ON, STRUCK, 0x37, 0x37, 21, 25, 3), SE(ON, STRUCK, 0x37, 0x37, 23, 25, 3),
    V0(ON, STRUCK, 0x37, 0x37, -1, 3, 0), V1(ON, STRUCK, 0x37, 0x37, 2, 5, 250, 0),   /* (2: as G lunges, mv0b) */
    V1(ON, STRUCK, 0x37, 0x37, 7, 10, 250, 0), V1(ON, STRUCK, 0x37, 0x37, 8, 10, 250, 0),
    V1(ON, STRUCK, 0x37, 0x37, 21, 10, 250, 0), V1(ON, STRUCK, 0x37, 0x37, 23, 10, 250, 0),
    SE(ON, STRUCK, 0x37, 0x37, PE_RE_BLOW_THROWN, 25, 3), V1(ON, STRUCK, 0x37, 0x37, PE_RE_BLOW_THROWN, 10, 250, 0),
    SE(ON, STRUCK, 0x37, 0x37, PE_RE_BLOW_AGAIN, 25, 3), V1(ON, STRUCK, 0x37, 0x37, PE_RE_BLOW_AGAIN, 10, 250, 0),
    THUD(MEETS, 0, 0x37, PE_RE_BLOW_THROWN, 0x2290001), V0(MEETS, STRUCK, 0x37, 0x37, PE_RE_BLOW_THROWN, 3, 0),
    V1(MEETS, STRUCK, 0x37, 0x37, PE_RE_BLOW_THROWN, 6, 250, 0),
    SE(ON, STRUCK, 0x3A, 0x3A, 4, 18, 4), V0(ON, STRUCK, 0x3A, 0x3A, 4, 3, 0), V1(ON, STRUCK, 0x3A, 0x3A, 4, 8, 250, 0),
    /* the kills with shakes of their own (pe_re_reaction.c), each ending the cues for its kill */
    VF(ON, DIED, 0x23, 0x23, 4, 10, 40, 150, 11), V0(ON, DIED, 0x23, 0x23, 4, 3, 22), V0(ON, DIED, 0x23, 0x23, 4, 3, 26),
    VF(ON, DIED, 0x23, 0x23, 4, 65, 240, 120, 21), VF(ON, DIED, 0x23, 0x23, 4, 10, 245, 70, 86),
    VF(ON, DIED, 0x23, 0x23, 4, 5, 70, 140, 106), V0(ON, DIED, 0x23, 0x23, 4, 3, 110),
    VF(ON, DIED, 0x23, 0x23, 4, 20, 255, 120, 108), VF(ON, DIED, 0x23, 0x23, 4, 20, 190, 100, 128),
    VF(ON, DIED, 0x23, 0x23, 4, 145, 160, 30, 148), STOP(DIED, 0x23, 4),
    CRUSHED(0, 4, 2128, 0, 0, 0, 0, 0, 0, 0, 200, 0), CRUSHED(1, 3, 1334, 0, 200, 0, 0, 300, 0, 0, 200, 0),
    CRUSHED(2, 1, 2534, -300, -500, 200, 0, 0, 200, -200, 600, 400),
    VF(ON, DIED, 0x23, 0x23, -1, 53, 240, 40, 0), STOP(DIED, 0x23, -1),
    V0(ON, DIED, 0x2A, 0x2A, 2, 3, 0), V1(ON, DIED, 0x2A, 0x2A, 2, 8, 255, 0), VF(ON, DIED, 0x2A, 0x2A, 2, 4, 255, 40, 8),
    STOP(DIED, 0x2A, 2),
    V0(ON, DIED, 0x2B, 0x2B, 9, 3, 0), VF(ON, DIED, 0x2B, 0x2B, 9, 12, 180, 40, 0),
    V0(ON, DIED, 0x2B, 0x2B, 9, 6, 3), VF(ON, DIED, 0x2B, 0x2B, 9, 30, 240, 120, 2),
    V1(ON, DIED, 0x2B, 0x2B, 9, 50, 120, 31), VF(ON, DIED, 0x2B, 0x2B, 9, 20, 255, 100, 97),
    VF(ON, DIED, 0x2B, 0x2B, 9, 17, 180, 50, 117), STOP(DIED, 0x2B, 9),
    V0(ON, DIED, 0x30, 0x30, 6, 2, 0), V1(ON, DIED, 0x30, 0x30, 6, 10, 250, 0), VF(ON, DIED, 0x30, 0x30, 6, 30, 250, 80, 10),
    V0(ON, DIED, 0x30, 0x30, 6, 2, 55), V0(ON, DIED, 0x30, 0x30, 6, 3, 60), V0(ON, DIED, 0x30, 0x30, 6, 3, 66),
    V0(ON, DIED, 0x30, 0x30, 6, 8, 75), V1(ON, DIED, 0x30, 0x30, 6, 30, 120, 45), VF(ON, DIED, 0x30, 0x30, 6, 30, 120, 0, 75),
    V1(ON, DIED, 0x30, 0x30, 6, 5, 250, 170), VF(ON, DIED, 0x30, 0x30, 6, 60, 250, 0, 175), STOP(DIED, 0x30, 6),
    V0(ON, DIED, 0x31, 0x31, 5, 30, 0), V1(ON, DIED, 0x31, 0x31, 5, 15, 120, 15),
    V1(ON, DIED, 0x31, 0x31, 5, 10, 250, 10), VF(ON, DIED, 0x31, 0x31, 5, 30, 250, 110, 20),
    V1(ON, DIED, 0x31, 0x31, 5, 40, 110, 50), V0(ON, DIED, 0x31, 0x31, 5, 8, 20),
    V0(ON, DIED, 0x31, 0x31, 5, 3, 30), V0(ON, DIED, 0x31, 0x31, 5, 2, 35),
    V0(ON, DIED, 0x31, 0x31, 5, 3, 40), V0(ON, DIED, 0x31, 0x31, 5, 3, 45),
    V0(ON, DIED, 0x31, 0x31, 5, 5, 50), V0(ON, DIED, 0x31, 0x31, 5, 3, 65),
    V0(ON, DIED, 0x31, 0x31, 5, 3, 80), STOP(DIED, 0x31, 5),
    V0(ON, DIED, 0x33, 0x33, -1, 8, 0), V1(ON, DIED, 0x33, 0x33, -1, 20, 250, 4), VF(ON, DIED, 0x33, 0x33, -1, 35, 250, 60, 24),
    V0(ON, DIED, 0x33, 0x33, -1, 3, 30), V0(ON, DIED, 0x33, 0x33, -1, 2, 40), V0(ON, DIED, 0x33, 0x33, -1, 3, 60),
    V1(ON, DIED, 0x33, 0x33, -1, 8, 250, 60), V1(ON, DIED, 0x33, 0x33, -1, 35, 80, 68), V0(ON, DIED, 0x33, 0x33, -1, 2, 68),
    V0(ON, DIED, 0x33, 0x33, -1, 2, 75), V0(ON, DIED, 0x33, 0x33, -1, 3, 80), V0(ON, DIED, 0x33, 0x33, -1, 3, 100),
    V1(ON, DIED, 0x33, 0x33, -1, 6, 250, 100), V0(ON, DIED, 0x33, 0x33, -1, 2, 106), V1(ON, DIED, 0x33, 0x33, -1, 8, 250, 110),
    VF(ON, DIED, 0x33, 0x33, -1, 60, 250, 0, 118), STOP(DIED, 0x33, -1),
    V1(ON, DIED, 0x34, 0x34, 27, 30, 120, 5), STOP(DIED, 0x34, 27),
    STOP(DIED, 0x36, -1),                                /* G5's kill: no shakes */
    V0(ON, DIED, 0x34, 0x34, 3, 2, 0), V0(ON, DIED, 0x34, 0x34, 3, 6, 10), V0(ON, DIED, 0x34, 0x34, 3, 10, 23),
    V0(ON, DIED, 0x34, 0x34, 3, 6, 40), V1(ON, DIED, 0x34, 0x34, 3, 30, 250, 0), VF(ON, DIED, 0x34, 0x34, 3, 120, 250, 0, 30),
    V0(ON, DIED, 0x34, 0x34, 3, 3, 72), V1(ON, DIED, 0x34, 0x34, 3, 8, 250, 72), STOP(DIED, 0x34, 3),
    V0(ON, DIED, 0x34, 0x34, 4, 2, 0), V0(ON, DIED, 0x34, 0x34, 4, 6, 10), V0(ON, DIED, 0x34, 0x34, 4, 10, 23),
    V0(ON, DIED, 0x34, 0x34, 4, 6, 40), V1(ON, DIED, 0x34, 0x34, 4, 30, 250, 0), VF(ON, DIED, 0x34, 0x34, 4, 120, 250, 0, 30),
    V0(ON, DIED, 0x34, 0x34, 4, 3, 72), V1(ON, DIED, 0x34, 0x34, 4, 8, 250, 72), STOP(DIED, 0x34, 4),
    V0(ON, PE_RE_PLAYER_DIED, 0, 0xFF, -1, 3, 0),
    V1(ON, PE_RE_PLAYER_DIED, 0, 0xFF, -1, 8, 200, 0),
    VF(ON, PE_RE_PLAYER_DIED, 0, 0xFF, -1, 90, 200, 0, 8),
};
#undef STRUCK
#undef HELD
#undef HIT
#undef ON
#undef STOP
#undef DIED
#undef BLOOD
#undef SPURT
#undef LEAP_BLEEDS
#undef CRUSHED
#undef SE
#undef VF
#undef V1
#undef V0

/* PL_WEP.C Pl_weapon_vib / Pl_vib_tbl[18][6]: per-weapon recoil shake for items 2..19. */
static const PeReWeaponVib k_re2_weapon_vib[18] = {
    {0x03, 0x05, 0xFA, 0x00, 0x00, 0x00}, /* 0x02 H&K VP70 */
    {0x03, 0x05, 0xFA, 0x00, 0x00, 0x00}, /* 0x03 Browning HP */
    {0x02, 0x01, 0xFA, 0xB4, 0x00, 0x0F}, /* 0x04 Custom Handgun */
    {0x05, 0x07, 0xFA, 0xFA, 0x00, 0x0B}, /* 0x05 Desert Eagle */
    {0x08, 0x08, 0xFA, 0xC8, 0x00, 0x10}, /* 0x06 Custom Magnum */
    {0x04, 0x09, 0xE6, 0xE6, 0x00, 0x08}, /* 0x07 Shotgun */
    {0x0A, 0x08, 0xE6, 0xB4, 0x00, 0x14}, /* 0x08 Custom Shotgun */
    {0x05, 0x07, 0xE6, 0xC8, 0x00, 0x07}, /* 0x09 Grenade Launcher (Explosive) */
    {0x05, 0x07, 0xE6, 0xC8, 0x00, 0x07}, /* 0x0A Grenade Launcher (Flame) */
    {0x05, 0x07, 0xE6, 0xC8, 0x00, 0x07}, /* 0x0B Grenade Launcher (Acid) */
    {0x02, 0x04, 0xE6, 0x00, 0x00, 0x00}, /* 0x0C Bowgun */
    {0x03, 0x06, 0xC8, 0x00, 0x00, 0x00}, /* 0x0D Colt S.A.A. */
    {0x0A, 0x08, 0xFA, 0xC8, 0x00, 0x0F}, /* 0x0E Spark Shot */
    {0x02, 0x01, 0xC8, 0x96, 0x00, 0x14}, /* 0x0F Sub Machine Gun */
    {0x01, 0x05, 0xC8, 0xC8, 0x64, 0x14}, /* 0x10 Flamethrower */
    {0x0F, 0x0F, 0xFA, 0xFA, 0x00, 0x14}, /* 0x11 Rocket Launcher */
    {0x02, 0x01, 0xFA, 0xC8, 0x00, 0x28}, /* 0x12 Gatling Gun */
    {0x03, 0x05, 0xFA, 0x00, 0x00, 0x00}, /* 0x13 Machine Gun */
};

static const PeReWeaponVib *re2_weapon_vib(int weapon_item) {
    return (weapon_item >= 2 && weapon_item <= 19) ? &k_re2_weapon_vib[weapon_item - 2] : NULL;
}

const PeReCueRules pe_re_cue_re2_rules = {"re2", k_re2, sizeof k_re2 / sizeof *k_re2, re2_weapon_vib};
