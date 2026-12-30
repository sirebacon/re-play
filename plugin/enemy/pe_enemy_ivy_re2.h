#ifndef PE_ENEMY_IVY_RE2_H
#define PE_ENEMY_IVY_RE2_H
#include <stdint.h>
/* The plant and the tentacles on it (EM2E.C, EM2F.C). It turns slowly, so for one behind it it doesn't: it walks through
 * itself and has its front where its back was, with a second set of moves for that. Its tentacles are bodies of their own
 * on four of its parts, and lash at who stays close to it. RE2's units and turn (4096), 30 frames a second; `rnd` gives
 * RE2's Rnd, 0-255. Every turn here is off its front, whichever side that is. */

typedef int (*PeRe2IvyRnd)(void *ctx);

/* ---- the plant ---- */

enum { PE_RE2_IVY_NONE, PE_RE2_IVY_WAITS, PE_RE2_IVY_WALKS, PE_RE2_IVY_REVERSES, PE_RE2_IVY_TURNS, PE_RE2_IVY_STRIKES,
       PE_RE2_IVY_SPITS, PE_RE2_IVY_HOLDS, PE_RE2_IVY_LETS_GO, PE_RE2_IVY_REELS };
enum { PE_RE2_IVY_MOVES = 13, PE_RE2_IVY_NECK = 9, PE_RE2_IVY_FLOWER = 11 };   /* its reversed moves are 13 on */
/* what its tentacles are told (Hand_req, less 1) */
enum { PE_RE2_ARMS_NOTHING = -1, PE_RE2_ARMS_LIE = 0, PE_RE2_ARMS_IDLE = 2, PE_RE2_ARMS_LASH = 3, PE_RE2_ARMS_FOLD = 4,
       PE_RE2_ARMS_HURT = 5, PE_RE2_ARMS_DARKEN = 6,
       /* from here on it is told nothing more: it droops, then lashes from the dead plant; acid eats it; it is blown off */
       PE_RE2_ARMS_DROOP = 0x40, PE_RE2_ARMS_LAST = 0x42, PE_RE2_ARMS_MELT = 0x44, PE_RE2_ARMS_CUT = 0x45 };
enum { PE_RE2_ARMS_LEFT = 1, PE_RE2_ARMS_RIGHT = 2, PE_RE2_ARMS_BOTH = 3 };

typedef struct {
    int does, step, begun;
    int move, frame, base[2];     /* its move, less 13 while reversed, and how far that had gone by the last frame */
    int back;                     /* Rev_flg: its front is where its back was */
    int no_strike, no_spit, no_catch, no_reverse, no_lash[2];
    int close;                    /* Stick_cnt: runs out as she stays within 1500 */
    int stood;                    /* Stay: frames it hasn't got anywhere */
    int timer, way;
    int hit;                      /* this strike has landed */
    int neck;                     /* its head's turn after her */
    int eased;                    /* frames left of easing out of the pose before (Hokan_flg) */
    int eases;                    /* and how much of it is kept a frame left, 4096ths */
} PeRe2Ivy;

typedef struct {
    double dist;
    int bearing, way;             /* to her, and the way it should walk */
    int alive, open;              /* she lives; a blow would land on her as she stands */
    int down;                     /* she lies thrown back (Routine 0x201) */
    int may;                      /* it may start an attack */
    int others;                   /* another plant strikes, or has her */
    double flower_dist;           /* from its flower to her, and which way off its front */
    int flower_bearing;
    int moved;                    /* it got somewhere since the last frame */
    int walled;                   /* an arm of its is in the scenery */
    int (*frames)(int move, void *ctx);
    const int16_t *(*speed)(int move, void *ctx);                   /* how far by each frame, three to a frame, or NULL */
    int (*sway)(int move, int frame, void *ctx);                    /* its neck's own turn in the move */
    void *ctx;
} PeRe2IvyView;

typedef struct {
    int move, frame;
    int turn, go;                 /* this frame's, and how far along its front */
    int hits;                     /* an arm of its may land now: 15, and her thrown back */
    int catches, spits;           /* now: it takes hold of her; it is to spit */
    int spit_again;               /* ... as she lies there (Poison_type 1) */
    int arms, side;               /* what its tentacles are told, and which */
    int cries;                    /* its sound, 0 none */
} PeRe2IvyStep;

void pe_re2_ivy_begin(PeRe2Ivy *p);
void pe_re2_ivy_step(PeRe2Ivy *p, const PeRe2IvyView *v, PeRe2IvyStep *s, PeRe2IvyRnd rnd, void *ctx);
void pe_re2_ivy_spat(PeRe2Ivy *p, PeRe2IvyRnd rnd, void *ctx);      /* Em2e_Mv_poison30 */
/* She is in its arms: `held` frames of it. Then it lets go */
/* How far off it holds her (Em2e_Pl_dmg00 and 10): drawn in over 7 frames from where it caught her, then closer over 31 */
int pe_re2_ivy_held_at(int held, int from);
void pe_re2_ivy_holds(PeRe2Ivy *p, const PeRe2IvyView *v, PeRe2IvyStep *s, int held);
void pe_re2_ivy_lets_go(PeRe2Ivy *p);
/* A heavy hit it lives through (Em2e_dmg_ftl) */
void pe_re2_ivy_reels(PeRe2Ivy *p, int bearing);
int pe_re2_ivy_heavy(int weapon);
/* The bites as it holds her: three puffs of acid, four frames apart, before each (Em2e_Mv_catch10); the bite lands with the third */
int pe_re2_ivy_puffs(int held);
/* It bites her head off (Em2e_Mv_neck10, 20): the move and frame `age` frames on; -1 once it stands there */
int pe_re2_ivy_devours(const PeRe2IvyView *v, int held, int age, int *frame);
enum { PE_RE2_IVY_KILLS = 10, PE_RE2_IVY_PULLS = 100, PE_RE2_IVY_HOLDS_AT = 1500 };
/* Before that, unless it holds her already, she is turned to it and drawn in (Em2e_Mv_neck00): how far she turns this
 * frame, `off` her turn still to go, and how far she comes, `dist` away; 1 once she is there */
int pe_re2_ivy_pulls(int off, int dist, int *turn, int *comes);
/* What of the pose before is kept this frame, 4096ths; counts it down */
int pe_re2_ivy_eases(PeRe2Ivy *p);

/* What a hit draws on it: blood, flames, smoke of the acid, sparks (Set_blood, Set_dmg_fire). `follows`: it stays on that
 * part. By RE2's weapon number; `no_fire` is how long the Flamethrower can't light it again, `crackles` a shock's sparks */
enum { PE_RE2_IVY_MARKS = 13, PE_RE2_IVY_BLEEDS = 0x111800, PE_RE2_IVY_CRACKLES_HIT = 15, PE_RE2_IVY_CRACKLES_DEAD = 45 };
typedef struct { int no_fire, crackles; } PeRe2IvyScorch;
typedef struct { int n; struct { uint8_t part, follows; uint32_t effect; } mark[PE_RE2_IVY_MARKS]; } PeRe2IvyMarks;
PeRe2IvyMarks pe_re2_ivy_marked(PeRe2IvyScorch *k, int weapon, int dies, PeRe2IvyRnd rnd, void *ctx);
/* and each frame after, dying too */
PeRe2IvyMarks pe_re2_ivy_scorches(PeRe2IvyScorch *k, PeRe2IvyRnd rnd, void *ctx);

/* ---- its tentacles ---- */

enum { PE_RE2_TENTACLES = 4, PE_RE2_TENTACLE_PARTS = 3, PE_RE2_TENTACLE_REACH = 700, PE_RE2_TENTACLE_DAMAGE = 5,
       PE_RE2_TENTACLE_LAST_REACH = 1000 };
enum { PE_RE2_TENTACLE_FLIES = 1, PE_RE2_TENTACLE_DROPS };
typedef struct {
    int part, side;               /* the plant's part it grows from; its side, PE_RE2_ARMS_* */
    int number;
    int does, step;
    int base, dir, tilt;          /* its turn off the plant's body, and how far over it leans */
    int move, frame;
    int timer, aim;
    int hit;
    int eased;                    /* as the plant's; 0x200 of 4096 a frame left */
    int active;                   /* Act_type: the one of the four that lashes on once the plant is dead */
    int dark;                     /* Col_flg: it darkens as a burning plant does, and lashes no more */
    int size;                     /* 4096ths */
    uint8_t rgb[3];               /* 128: as its picture is */
    int part_way, keep, rest, was, turned;       /* its last lashes */
    int apart;                    /* its parts come off this frame, PE_RE2_TENTACLE_FLIES or _DROPS */
} PeRe2Tentacle;

typedef struct {
    int body;                     /* the plant's body's own turn, RE2's */
    int bearing;                  /* to her off that */
    int own_bearing;              /* ... from the tentacle's foot, off its own (body + dir) */
    int below;                    /* its end is on the floor */
    double dist;                  /* from its foot to her */
    int fades;                    /* its plant died burning, or of a shock (Die_cnt) */
    int (*frames)(int move, void *ctx);
    void *ctx;
} PeRe2TentacleView;

/* The four of a plant, or three (its Type's 0x10). How many */
int pe_re2_tentacles_grow(PeRe2Tentacle t[PE_RE2_TENTACLES], int three, PeRe2IvyRnd rnd, void *ctx);
void pe_re2_tentacle_told(PeRe2Tentacle *t, int what, int side);
/* A frame. `lands`: it hits who is within its reach now; `sounds`: it swishes */
void pe_re2_tentacle_step(PeRe2Tentacle *t, const PeRe2TentacleView *v, int *lands, int *sounds, PeRe2IvyRnd rnd, void *ctx);
void pe_re2_tentacle_hit(PeRe2Tentacle *t);
/* EM2F.C Em2f_move_hole, Em2f_Die_fire: a tentacle that comes out of a hole in a wall and stays there. It lashes at who is
 * near for one point, and nothing but fire rids the room of it: then all of them burn. */
enum { PE_RE2_HOLE_HANGS = 0x21, PE_RE2_HOLE_DAMAGE = 1 };       /* a type (its low byte) that never lashes */
typedef struct { uint8_t begun, lashes, hit, burns; int move, frame, rest, dir, size, timer, rgb; } PeRe2Hole;
typedef struct {
    int type, lit;                /* the room's script burns it, or another there burns already */
    double dist;
    int (*frames)(int move, void *ctx);
    void *ctx;
} PeRe2HoleView;
typedef struct { uint8_t lands, sounds, burns, over; int smokes; } PeRe2HoleStep;   /* smokes: 1 while big, 2 once small */
PeRe2HoleStep pe_re2_hole_step(PeRe2Hole *h, const PeRe2HoleView *v, PeRe2IvyRnd rnd, void *ctx);
/* It has yet to lash its last */
int pe_re2_tentacle_threatens(const PeRe2Tentacle *t);
int pe_re2_tentacle_eases(PeRe2Tentacle *t);
#endif
