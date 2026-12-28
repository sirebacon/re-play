#ifndef PE_ENEMY_DEATH_RE2_H
#define PE_ENEMY_DEATH_RE2_H
/* How a standing zombie dies (EM10.C Em10_die's table, EM10_S0.C Em10_die00 and Em10_die02 to 04). RE2's units, 30
 * frames a second; `rnd` gives RE2's Rnd, 0-255. */

enum { PE_RE2_KILL_OTHER, PE_RE2_KILL_MAGNUM, PE_RE2_KILL_SHOTGUN, PE_RE2_KILL_CUSTOM_SHOTGUN, PE_RE2_KILL_GRENADE,
       PE_RE2_KILL_ROCKET, PE_RE2_KILL_BOWGUN, PE_RE2_KILL_ACID, PE_RE2_KILL_BURNS };
/* die00: it drops where it stands; die04: thrown off its feet; die03: its head bursts; die02: its head bursts, one arm
 * comes off and maybe the other */
enum { PE_RE2_DIES_DROPS, PE_RE2_DIES_THROWN, PE_RE2_DIES_HEAD, PE_RE2_DIES_BLOWN };
/* `column`: 0 near, 1 middle, 2 far (pe_enemy_limbs_re2.h). PE_RE2_DIES_* */
int pe_re2_zombie_dies(int weapon, int column, int (*rnd)(void *ctx), void *ctx);

/* The clips it plays, moves of the first sub set but for the walk (its own set's) */
enum { PE_RE2_DEATH_FORWARD = 1, PE_RE2_DEATH_BACK = 2, PE_RE2_DEATH_HIT_FRONT = 3, PE_RE2_DEATH_HIT_BACK = 4,
       PE_RE2_DEATH_WALKS = 0 };
/* A frame's news */
enum { PE_RE2_DEATH_BEGINS = 1, PE_RE2_DEATH_SPURTS = 2, PE_RE2_DEATH_OVER = 4, PE_RE2_DEATH_RISES = 8 };
typedef struct {
    int how, stage, count, timer, back, front, alive_after, push;
    int head_melts;               /* acid has its head too */
    int arm, other_arm;           /* BLOWN: which come off */
} PeRe2Death;
typedef struct {
    int move, frame;              /* what it shows */
    int travels;                  /* it goes as far as the move does */
    int push;                     /* and this far besides, back (-) or on (+) along its facing */
    int turns;                    /* it turns to her by this at most */
} PeRe2DeathPose;
/* `weapon`: PE_RE2_KILL_*; `front`: hit from the front; `facing_her`: they face each other */
void pe_re2_death_begin(PeRe2Death *d, int how, int weapon, int front, int facing_her, int (*rnd)(void *ctx), void *ctx);
/* A frame; `frames(move, ctx)`: how long a move is. PE_RE2_DEATH_*: OVER it is dead, RISES it was not: it crawls on
 * with 1 life */
int pe_re2_death_step(PeRe2Death *d, PeRe2DeathPose *out, int (*frames)(int move, void *ctx), int (*rnd)(void *ctx), void *ctx);

/* The small spider killed as it swims (EM26.C Em26_Die10): it goes under where it is, turning and rolling over */
typedef struct { int lift, turn, roll; } PeRe2Sink;   /* above the bottom; about the upright, and about its own z */
int pe_re2_sink_step(PeRe2Sink *s);                   /* a frame: 1 until it is on the bottom, where it is gone */
#endif
