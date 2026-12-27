#ifndef PE_RE_SHOT_RE2_H
#define PE_RE_SHOT_RE2_H
/* One shot of RE2's guns with no fight on, at something of the room's that hangs above her (the tentacles in their holes):
 * she turns to it as she raises the gun, aims up and fires once, and lowers it. RE-Play's own code, written to the behaviour
 * of PL_WEP.C's pl_mv05 and PL_WEP2.C's pl_w02_t2_move to pl_w13_t2_move (a reference only). No session in here. */
#include <stdint.h>
#include "pe_re_scd.h"

/* The game's weapon numbers (the player's Type) */
enum { PE_RE2_GUN_HANDGUN = 2, PE_RE2_GUN_GRENADE = 9, PE_RE2_GUN_FIRE_ROUND, PE_RE2_GUN_ACID_ROUND, PE_RE2_GUN_FLAMES = 16,
       PE_RE2_GUN_ROCKET, PE_RE2_GUN_LAST = 19 };
enum { PE_RE2_SHOT_TURNS = 216 };                          /* Goto00's turn a frame */

enum { PE_RE2_SHOT_NONE, PE_RE2_SHOT_RAISES, PE_RE2_SHOT_FIRES, PE_RE2_SHOT_LOWERS };
typedef struct { uint8_t step, weapon; int16_t frame; } PeRe2Shot;
typedef struct {
    int dir, want;                                         /* the way she faces, and the way to it */
    int (*frames)(int move, void *ctx);                    /* how long a move of the gun's own is, 0 unknown */
    int (*spend)(void *ctx);                               /* a round of the gun in hand: 1, 0 when it is empty */
    void *ctx;
} PeRe2ShotView;
typedef struct {
    int move, frame;                                       /* what she plays; move -1: nothing any more */
    int turn;
    int fires;                                             /* the frame of the shot, from 1; 0 between */
    int spent;                                             /* a round left the gun on it */
    int clicks;                                            /* she pulled the trigger of an empty gun */
} PeRe2ShotStep;
int pe_re2_shot_begin(PeRe2Shot *k, int weapon);           /* 1, or 0: she is at one, or that is no gun */
PeRe2ShotStep pe_re2_shot_step(PeRe2Shot *k, const PeRe2ShotView *v);

/* What frame `frame` of the shot draws at the gun: how many of `out` */
enum { PE_RE2_SHOT_MARKS = 12 };
int pe_re2_shot_marks(int weapon, int frame, PeReGunEffect out[PE_RE2_SHOT_MARKS]);

/* The turn of the hand that has the gun (part 11), its y along the barrel, on frame `frame` of one of the gun's moves, she
 * facing `dir`. No move: the gun held level. */
void pe_re2_shot_hand(const PeImpMove *move, int frame, int dir, int16_t m[3][3]);

/* Em2e_damage_tbl's band for a gun aimed up: whether its shot takes one whose y is `rel` from her own (negative: above).
 * The rounds, the rocket and the flames strike by where they fly instead (0). */
int pe_re2_shot_rises(int weapon, int rel);
/* Pos_em_at_ck on one of the tentacles, at x, y, z: whether what flies at `pos`, turned to `dir`, meets it. The box is the
 * effect's own (its reach behind it, ahead and to each side); each one tried widens it, so `wider` counts those before. */
int pe_re2_shot_meets(const int32_t pos[3], int dir, int behind, int ahead, int side, int wider, int x, int y, int z);
#endif
