#ifndef PE_ENEMY_GAIT_RE2_H
#define PE_ENEMY_GAIT_RE2_H
#include <stdint.h>
/* How a zombie on its feet comes at her (EM10.C Em10_mv01, mv02, mv0e and mv10, with their _br). It has one of two walks,
 * and to each a walk with its arms out for when she is near. Off to its side and moving or shooting, she has it turn at
 * once and lunge. With her partner in its way it is sick. RE2's units and turn (4096), 30 frames a second; `rnd` gives
 * RE2's Rnd, 0-255. */

enum { PE_RE2_GAIT_NONE, PE_RE2_GAIT_WALKS, PE_RE2_GAIT_REACHES, PE_RE2_GAIT_TURNS, PE_RE2_GAIT_LUNGES, PE_RE2_GAIT_SICK };
enum { PE_RE2_GAIT_TURN_MOVE = 25, PE_RE2_GAIT_LUNGE_MOVE = 27, PE_RE2_GAIT_SICK_MOVE = 17 };   /* of its first sub set */
enum { PE_RE2_GAIT_REACH = 1300 };                                  /* its lunge takes her from further than its walk */

typedef struct {
    int walk;                     /* of its kind's own set: 0 or 2, and 4 more with its arms out */
    int does, begun, frame;
    int timer[4];                 /* Timer0 to 3 */
    int spin, rest;
    int base[2];                  /* how far the move had gone by the last frame */
} PeRe2Gait;

typedef struct {
    double dist;
    int bearing, way;             /* to her, and the way it should walk, off its facing */
    int held;                     /* she is in another's hands, or thrown back */
    int fires, runs, walks;       /* what she does (Room_player_flg 1, 4, 2) */
    int hurries;                  /* it burns, or is of the quick kind: one frame in three is left out */
    int walled;                   /* it is against a wall */
    int partner;                  /* her partner is near, right before it */
    int (*frames)(int own, int move, void *ctx);
    const int16_t *(*speed)(int own, int move, void *ctx);          /* how far by each frame, three to a frame, or NULL */
    void *ctx;
} PeRe2GaitView;

typedef struct {
    int own, move, frame;         /* what to show, of its own set or its first sub set */
    int turn;                     /* this frame's, already in the step below */
    int go[2];                    /* along its facing and across */
    int takes;                    /* it lunges: she is caught now within PE_RE2_GAIT_REACH */
    int cries;                    /* its moan (10 or 11), 0 none: when it has been quiet a while */
    int sick;                     /* its mouth lets go now */
} PeRe2GaitStep;

typedef int (*PeRe2GaitRnd)(void *ctx);
void pe_re2_gait_begin(PeRe2Gait *g, PeRe2GaitRnd rnd, void *ctx);
/* Something else had it (a hit, a hold, her out of reach of it): it starts over with its walk */
void pe_re2_gait_again(PeRe2Gait *g);
/* A sway, a reel or a jerk is over (PE_RE2_RUSH_*: Em10_dm00, 01, 08), and it doesn't throw itself at her */
void pe_re2_gait_after(PeRe2Gait *g, int after, double dist, int bearing, PeRe2GaitRnd rnd, void *ctx);
void pe_re2_gait_step(PeRe2Gait *g, const PeRe2GaitView *v, PeRe2GaitStep *s, PeRe2GaitRnd rnd, void *ctx);
/* While it sways: the move goes on, at half its pace (Em10_dm00) */
int pe_re2_gait_sways(PeRe2Gait *g, const PeRe2GaitView *v, PeRe2GaitStep *s);

/* One that stands about in the room and hasn't noticed her (Em10_mv00): it stands and moans now and then, and one time in
 * two goes for a walk toward a part of the room */
enum { PE_RE2_IDLE_STANDS, PE_RE2_IDLE_SETS_OUT, PE_RE2_IDLE_WALKS, PE_RE2_IDLE_NOTICES };
typedef struct { int does, begun, stands, walks, quiet; } PeRe2Idle;
/* A frame; SETS_OUT is WALKS' first, when it picks where to. `moans`: its sound 11 */
int pe_re2_idle_step(PeRe2Idle *g, double dist, int sees, int *moans, PeRe2GaitRnd rnd, void *ctx);
#endif
