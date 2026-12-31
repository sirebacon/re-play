/* What RE2's G does in its third form (EM33.C), as rules a host's battle asks: RE-Play's own code, the numbers
 * the decompilation's. It strikes with one arm or the other, sometimes both in turn; hurt enough to roar, it
 * follows with a combo; it finishes a player with under 20 of her life left who faces it; and where the room's
 * walking areas put her out of its way it jumps to the roof of the machine and down by her.
 *
 * Distances are RE2's, bearings the player's off its facing (4096 a turn, signed), lives RE2's own (G's of 900,
 * 750 on easy; the player's of 200), frames 30 a second. `rnd` draws in [0, 1). */
#ifndef PE_ENEMY_G3_RE2_H
#define PE_ENEMY_G3_RE2_H

/* its moves, by RE2's numbers; past 0x100, a clip of one of those numbers played for something else */
enum { PE_G3_WALKS = -1, PE_G3_JUMPS = -2, PE_G3_TURNS = -3,
       PE_G3_STRIDE = 1, PE_G3_LOW_STRIDE = 3, PE_G3_ROAR = 6, PE_G3_ARM = 7, PE_G3_ARM_LEFT = 8, PE_G3_COMBO = 9,
       PE_G3_CATCH = 11, PE_G3_MISSED = 12, PE_G3_LEAP = 13, PE_G3_LANDS = 14,
       PE_G3_KNOCKS_BACK = 0x109,       /* the combo's last blow, which knocks her down */
       PE_G3_AIMS = 0x106,              /* the roar, before the catch */
       PE_G3_GLOATS = 0x206,            /* the roar, after a combo */
       PE_G3_RESTS = 0x100 };           /* its idle, 31 frames, after that */

typedef struct {
    int roused;                     /* it has roared: its low walk, and the combo next (Status) */
    int pause[2];                   /* before its right arm, and everything but the arms; its left (No_atck) */
    int no_jump;                    /* before it may jump again */
    int both, second;               /* this strike goes on to the other arm; it has (Timer1, Routine_3) */
    int turn_on;                    /* it turns to her as the strike ends */
    int hit;                        /* this strike landed; in a combo, which of its blows landed last */
    int turned, turns;              /* the way it last turned on the spot, and how often running */
} PeG3;

/* A part that lands a blow within `near` of the player, and within 3300 of its feet's height */
typedef struct { int part, near; } PeG3Touch;
enum { PE_G3_TOUCH_ARM, PE_G3_TOUCH_ARM_LEFT, PE_G3_TOUCH_HAND, PE_G3_TOUCH_ELBOW, PE_G3_TOUCH_CATCH, PE_G3_TOUCHES };
extern const PeG3Touch pe_g3_touch[PE_G3_TOUCHES];

/* `same_way`: she faces as it does (it is behind her) */
typedef struct { int dist, bearing, life, same_way; } PeG3Sees;

void pe_g3_begin(PeG3 *g);
void pe_g3_frame(PeG3 *g);
/* Walking, the attack it starts now, or PE_G3_WALKS */
int pe_g3_choose(PeG3 *g, const PeG3Sees *s, double (*rnd)(void));
/* Whether it turns to her on the spot now, as it walks or as a strike ends */
int pe_g3_turns(PeG3 *g, const PeG3Sees *s, double (*rnd)(void));
/* Its turn on the spot begins: how far it turns each frame, for at most 32 (0: she is ahead) */
int pe_g3_turn_begins(PeG3 *g, const PeG3Sees *s);
/* How far it turns a frame as it walks */
int pe_g3_turn(int dist);

/* An arm's strike, frame `count` of move `move`: 1 while the arm can land */
int pe_g3_arm_open(int move, int count);
void pe_g3_arm_begins(PeG3 *g, double (*rnd)(void));
/* ... whether it now goes on to the other arm: that arm's move, or 0 */
int pe_g3_arm_next(PeG3 *g, int move, int count, const PeG3Sees *s, double (*rnd)(void));
void pe_g3_arm_ends(PeG3 *g, int move, double (*rnd)(void));

/* The combo's blow open on frame `count`: 1 to 4, landing with pe_g3_touch[blow - 1], or 0. Its first is the 4;
 * without it landing the combo stops at PE_G3_COMBO_MISS. A blow doesn't land twice running. */
enum { PE_G3_COMBO_MISS = 16 };
int pe_g3_combo_open(const PeG3 *g, int count);
int pe_g3_combo_damage(int blow);
/* The part that carries her on frame `count` of a combo that has struck her, or -1 */
int pe_g3_combo_carries(int count);

/* Arm_spark_ck: the part of a strike or combo that scrapes what it swings through on frame `count`, or -1; and whether
 * it does at (x, z), in the room's own units: only by the machine it is fought on. */
enum { PE_G3_SCRAPES_WITHIN = 100, PE_G3_SCRAPE_SOUND = 5, PE_G3_SCRAPE = 0x1062000 };
int pe_g3_scrapes(const PeG3 *g, int move, int count);
int pe_g3_scrape_arm(int move);          /* the part of that arm */
int pe_g3_scrapes_at(int x, int z);

/* The catch: its hand is open on frames 21 to 29, after its roar's frame 27 */
enum { PE_G3_AIMS_AT = 27, PE_G3_CATCH_FROM = 21, PE_G3_CATCH_TO = 29, PE_G3_CATCH_DAMAGE = 10 };
int pe_g3_kills(const PeG3Sees *s);

/* It jumps only in the room with the 11 walking areas its tables are about: from area `from`, with her in area
 * `to`, whether it wants to (`low`: its life is below half, or it was staggered) */
enum { PE_G3_AREAS = 11, PE_G3_STAGGER_JUMP = 16 };
int pe_g3_out_of_reach(int from, int to, int low);
int pe_g3_jumps(const PeG3 *g, int from, int to, int low, double (*rnd)(void));
int pe_g3_lands_in(int her_area);

/* The jump itself, in the room's own units, y down */
enum { PE_G3_OVER, PE_G3_CROUCHES, PE_G3_RISES, PE_G3_ON_ROOF, PE_G3_CROUCHES_ABOVE, PE_G3_FALLS, PE_G3_LANDED };
enum { PE_G3_ROOF_X = 5000, PE_G3_ROOF_Y = -6000, PE_G3_ROOF_Z = -16600, PE_G3_TAKES_OFF = 10 };
typedef struct {
    int phase;
    double x, y, z, to_x, to_z;     /* where it is, and where it comes down */
    double ahead;                   /* its speed along its way */
    int up;                         /* its speed down (up is less than 0) */
    int roof;                       /* what it has still to walk up there */
    int turns_to_her;               /* this frame it turns to face her */
} PeG3Jump;
void pe_g3_jump_begins(PeG3Jump *j, double x, double z);
/* A frame, `count` its clip's: `strides` how far its walk goes on it (on the roof), her place, and the middle of
 * the area it would come down in. 1 as its phase changes. */
int pe_g3_jump_step(PeG3Jump *j, int count, int strides, double her_x, double her_z, double to_x, double to_z);
/* Off the ground nothing hurts it */
int pe_g3_jump_aloft(const PeG3Jump *j);
void pe_g3_jump_ends(PeG3 *g, double (*rnd)(void));

/* EM33.C Em33_Die. Heights are above the floor, in RE2 units. */
typedef struct {
    int move, frame, direction, wall_height, runs, passes;
    int airborne, lift, vertical, rising;
} PeG3Death;

typedef struct {
    int restart, sound, turn, travel, forward, finished;
} PeG3DeathFrame;

void pe_g3_death_begin(PeG3Death *d, int area, int facing);
PeG3DeathFrame pe_g3_death_step(PeG3Death *d, int facing, int at_wall);

#endif
