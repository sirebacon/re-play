/* What RE2's G does in its first form (EM30.C), a frame at a time: RE-Play's own code, the numbers the
 * decompilation's. It walks at her, backs off when she is too near, swings its claw in two ways, swipes close to, and
 * catches her while she reels. It goes into a rage after it flinches, when it gives a swing or a catch up (at times),
 * and when its claw has struck the room (half the time); enraged it walks with another gait, starts its swings well
 * into them and doesn't flinch, until a blow of its lands. Under 200 of its life the rage stays. Beaten, it turns on
 * her once more, then runs for the edge of the room and jumps.
 *
 * Distances are RE2's, bearings off its facing (4096 a turn, signed), lives RE2's own (the player's of 200), frames 30
 * a second. `rnd` draws 0-255. */
#ifndef PE_ENEMY_G1_RE2_H
#define PE_ENEMY_G1_RE2_H

/* its moves, by RE2's numbers */
enum { PE_G1_WALK = 1, PE_G1_SWIPE = 2, PE_G1_SWING = 4, PE_G1_CATCH = 6, PE_G1_STUCK = 7, PE_G1_SWING_BACK = 8,
       PE_G1_HURT_BACK = 9, PE_G1_HURT = 10, PE_G1_SWING_LOW = 11, PE_G1_RAGE_WALK = 12, PE_G1_RUN = 14, PE_G1_JUMP = 16,
       PE_G1_RAGES = 17 };
/* what it is doing (Routine_1, and its damage and death) */
enum { PE_G1_WALKS = 1, PE_G1_SWINGS, PE_G1_SWIPES, PE_G1_CATCHES, PE_G1_BACKS, PE_G1_PULLS_OUT, PE_G1_SWINGS_LOW,
       PE_G1_TURNS, PE_G1_FLEES, PE_G1_FLINCHES, PE_G1_DIES };
enum { PE_G1_HAND = 6, PE_G1_HAND_Y = 0x183, PE_G1_KILLS = 500, PE_G1_LOW = 200, PE_G1_LIFE = 500 };
extern const unsigned char pe_re2_g1_flinch[18];   /* what a hit by each weapon counts toward a flinch, of 12 */

typedef struct {
    int does, step;                 /* ... and the part of it (Routine_2) */
    int move, frame;                /* the frame of it to show next */
    int back;                       /* it plays that move backwards */
    int blend;                      /* frames still blending into it (Hokan_flg): its first steps are short */
    int rage, low;                  /* low: for good */
    int queued;                     /* its next swing is the low one (ATK07_QUEUE) */
    int pause;                      /* before its next attack (At_timer) */
    int count, decay;               /* hits toward a flinch, and the frames to one less (Dm_cnt, Dm_timer0) */
    int timer0, timer1, struck;     /* Timer0, Timer1, Timer3 */
    int spot, heading, first;       /* fleeing: where to, the way it faces there, and whether it is 3-03's */
    int over;                       /* it has jumped */
} PeG1;

typedef struct {
    int dist, bearing;              /* the player */
    int way;                        /* where it walks to, off its facing, round the furniture: her, or its spot */
    int reeling;                    /* she is */
    int alive;
    int may;                        /* an attack may start */
    int unseen;                     /* it is out of the shown camera's area */
    int x, z, facing;               /* fleeing: in the room, its facing RE2's */
    int walled;                     /* its last step met a wall */
    int (*frames)(void *ctx, int move);
    int (*rnd)(void *ctx);
    /* the point `x` out along its hand (and PE_G1_HAND_Y along that one's y) is within `near` of her */
    int (*near_her)(void *ctx, int x, int near);
    int (*hits)(void *ctx, int damage);                  /* she is hit: 1 when it took */
    /* the point `x` out along its hand, `down` lower, is within `radius` of something solid, or in the ground
     * (Sca_get_ground); x 0 is the hand itself */
    int (*in_wall)(void *ctx, int x, int down, int radius);
    void *ctx;
} PeG1View;

enum { PE_G1_SPARKS = 4 };
typedef struct {
    int move, frame;                /* to show */
    int back, half;                 /* it goes the other way; as far as that frame does halved this many times */
    int more;                       /* and this much farther ahead */
    int to_her, to_way, to_heading, spin;   /* how far it turns to each of them at most, and blindly */
    int through;                    /* walls don't stop it */
    int sound[2];                   /* -1 none */
    int sparks;                     /* off its claw */
    int began;                      /* it starts an attack by `move` */
} PeG1Frame;

void pe_g1_begin(PeG1 *g);
/* It is hit by RE2's `weapon` (1-18), from the near `column` (0) or farther, with `life` left. `from_behind`: she faces
 * the way it does. 1 when it flinches. */
int pe_g1_hit(PeG1 *g, int weapon, int column, int life, int from_behind);
void pe_g1_dies(PeG1 *g, int from_behind);
/* It is about to run, from (x, z): to the nearest of the edges it knows, 3-03's or the other room's. Where that is. */
void pe_g1_flees_in(PeG1 *g, int first, int x, int z);
void pe_g1_spot(const PeG1 *g, int *x, int *z);
PeG1Frame pe_g1_step(PeG1 *g, const PeG1View *v);

#endif
