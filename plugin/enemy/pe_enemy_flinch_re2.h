#ifndef PE_ENEMY_FLINCH_RE2_H
#define PE_ENEMY_FLINCH_RE2_H
/* How a standing zombie takes a hit it lives through (EM10.C Em10_Damage, Em10_dm00, Em10_dm07, Em10_mv06), and how the
 * plant's flower opens (EM2E.C Set_flower, Em2e_Mv_flower10 and 20, Head_open_ck). RE2's units and turn, 30 frames a
 * second; `rnd` gives RE2's Rnd, 0-255. */

#include "pe_enemy_flinch_odds.h"

typedef int (*PeRe2Rnd)(void *ctx);

/* ---- its nerve ---- */

/* SWAYS: its upper body is thrown over its hips and comes back up, as it walks on. REELS: it is knocked back a step
 * (Em10_dm01). DROPS: it goes down, lies there and gets up again. PUSHED: the Bowgun's bolt drives it back. JERKS: the
 * machine guns shake it.
 * OTHERS: a weapon with a way of its own */
enum { PE_RE2_SWAYS, PE_RE2_REELS, PE_RE2_DROPS, PE_RE2_PUSHED, PE_RE2_JERKS, PE_RE2_OTHERS };
typedef struct {
    int nerve;                    /* what is left of it, worn down by each sway */
    int gone;                     /* it has run out */
    int tough;                    /* its Type's 0x40: it isn't given new nerve, and reels sooner */
} PeRe2Nerve;
void pe_re2_nerve_begin(PeRe2Nerve *n, int tough, PeRe2Rnd rnd, void *ctx);
/* Hit by RE2's `weapon` (1-19) from its near, middle or far `column` (0-2), with `life` left (RE2's points) */
int pe_re2_nerve_hit(PeRe2Nerve *n, int weapon, int column, int life, PeRe2Rnd rnd, void *ctx);
void pe_re2_nerve_reeled(PeRe2Nerve *n, PeRe2Rnd rnd, void *ctx);      /* its reel is over */
void pe_re2_nerve_missed(PeRe2Nerve *n, PeRe2Rnd rnd, void *ctx);      /* it threw itself at her for nothing (Em10_mv0d case 2) */

typedef struct { int on, at, way, by; } PeRe2Sway;
enum { PE_RE2_SWAY_HELD = 4 };    /* the frames it is thrown over in: it goes at half its pace, and does nothing else */
/* `front`: hit from the front; `flames`: the Flamethrower's hits shake it far less */
void pe_re2_sway_begin(PeRe2Sway *s, int front, int flames);
int pe_re2_sway_step(PeRe2Sway *s);        /* a frame: how far its upper body leans, about its own z; its hips lean back as far */

/* Em10_dm01, its reel: one move for a hit from the front, another from behind, which also throws it on. It goes as far
 * as the move does */
typedef struct { int on, move, frame; } PeRe2Reel;
enum { PE_RE2_REEL_FRONT = 3, PE_RE2_REEL_BACK = 4 };              /* moves of its first sub set */
void pe_re2_reel_begin(PeRe2Reel *r, int front);
int pe_re2_reel_step(PeRe2Reel *r, int *push, int (*frames)(int move, void *ctx), void *ctx);   /* a frame: which to show */

/* Em10_mv0b: one thrown off her knocks it over: it staggers the way it is thrown, `back` or forward, slower by 30 each
 * frame, and most times goes down as that ends */
typedef struct { int on, back, move, frame, speed, stopped; } PeRe2Shove;
void pe_re2_shove_begin(PeRe2Shove *s, int back, PeRe2Rnd rnd, void *ctx);
enum { PE_RE2_SHOVE_FALLS = -1 };          /* told in place of a frame: it goes down (pe_re2_fall_from) */
int pe_re2_shove_step(PeRe2Shove *s, int *push, int (*frames)(int move, void *ctx), PeRe2Rnd rnd, void *ctx);

/* Em10_mv03's cases 5 to 8: thrown off her, it goes as its move does, slower by 30 each frame from the eighth, and most
 * times falls on its back */
typedef struct { int on, frame; } PeRe2Thrown;
enum { PE_RE2_THROWN_MOVE = 13, PE_RE2_THROWN_FREE = 7, PE_RE2_THROWN_FALLS = -1 };     /* until then she and it are one pair */
int pe_re2_thrown_step(PeRe2Thrown *t, int *slower, int frames, PeRe2Rnd rnd, void *ctx);   /* a frame: which of it to show */

/* Em10_dm04: a bolt drives it back the way it flew, slower by 50 more each frame, as it treads on where it is */
typedef struct { int on, speed, slows; } PeRe2Push;
void pe_re2_push_begin(PeRe2Push *p);
int pe_re2_push_step(PeRe2Push *p);        /* a frame: how far back; `on` is 0 after its last */

/* Em10_dm08: one of three jerks, thrown away from her a little and to a side, and its facing knocked off */
typedef struct { int on, move, frame; } PeRe2Jerk;
enum { PE_RE2_JERK_FIRST = 28, PE_RE2_JERK_LAST = 30 };            /* moves of its first sub set */
void pe_re2_jerk_begin(PeRe2Jerk *j, int *back, int *aside, int *turn, PeRe2Rnd rnd, void *ctx);
int pe_re2_jerk_step(PeRe2Jerk *j, int (*frames)(int move, void *ctx), void *ctx);     /* a frame: which of it to show */

typedef struct { int stage, back, frame, wait, pause, still; } PeRe2Fall;
enum { PE_RE2_FALL_OVER, PE_RE2_FALL_FALLING, PE_RE2_FALL_LYING, PE_RE2_FALL_RISING, PE_RE2_FALL_DIES };
void pe_re2_fall_begin(PeRe2Fall *d, PeRe2Rnd rnd, void *ctx);
void pe_re2_fall_from(PeRe2Fall *d, int back);                      /* on its back, or on its face */
void pe_re2_fall_lies(PeRe2Fall *d, int back, PeRe2Rnd rnd, void *ctx);     /* already down (Em10_mv06 case 2) */
/* Em10_mv07: one that lay in the room (its Type 2 on its back, 4 on its face) gets up */
void pe_re2_fall_wakes(PeRe2Fall *d, int back, PeRe2Rnd rnd, void *ctx);
enum { PE_RE2_ZOMBIE_GRABS = 11, PE_RE2_ZOMBIE_LEAVES_MEAL = 21 };  /* Em10_mv03 case 0; Em10_mv0a case 3 (Type 8) */
/* A frame: the move of its first sub set to show, and its frame; -1 once it stands. `hit`: it was hit as it lay */
int pe_re2_fall_step(PeRe2Fall *d, int hit, int *frame, int (*frames)(int move, void *ctx), PeRe2Rnd rnd, void *ctx);

/* Killed as it lies or gets up (Em10_die05): it stays as it lay, or drops back; the step's -1 is then its end */
void pe_re2_fall_dies(PeRe2Fall *d);

/* ---- the plant's flower ---- */

enum { PE_RE2_PETALS = 11, PE_RE2_PETAL_PARTS = 3, PE_RE2_FLOWER_FULL = 0x100 };
typedef struct {
    int rate, by;                 /* how far open, and by how much more a frame */
    int shown;                    /* its petals are put by this, not by its clip */
} PeRe2Flower;
enum { PE_RE2_FLOWER_SPITS = 0x20, PE_RE2_FLOWER_HURT = 8 };   /* to spit, and once it is down to half its life */
int pe_re2_flower_step(PeRe2Flower *f);    /* a frame; 1 once it is as open, or as closed, as it was going */
int pe_re2_flower_hurt(const PeRe2Flower *f, int life, int most);      /* is it time it opened for good? */
/* The turn of petal `k` (0-2, parts 11 to 13) at that rate: which of its angles are set, a bit each */
unsigned pe_re2_flower_petal(int rate, int k, int angle[3]);

/* ---- bosses that flinch at some hits only (pe_enemy_flinch_odds.h) ---- */

/* EM2B.C Em2b_damage_ck: the Super Tyrant flinches at one hit in each run of 4 (S_rnd) from the knife, the magnums, the
 * Flamethrower, the Rocket Launcher and the Gatling gun, one in each run of 3 from the shotguns, grenades, acid and the
 * Sparkshot, and never from the handguns, the Bowgun, flame rounds or the SMG. Never as it dashes (move 8 up to frame 27,
 * EM2B_ATTR_DASH). Hit from the front it reels with move 5, from behind with move 6 or 7. */
extern const PeFlinchOddsRule pe_re2_super_tyrant_flinch;
enum { PE_RE2_SUPER_TYRANT_DASH = 8, PE_RE2_SUPER_TYRANT_DASH_ENDS = 27 };
/* EM23.C Em23_damage_ck: the Alligator flinches (move 10) at one hit in 4 at random, then not for 120 to 183 frames
 * (Dm_timer), and never as it turns */
extern const PeFlinchOddsRule pe_re2_alligator_flinch;
#endif
