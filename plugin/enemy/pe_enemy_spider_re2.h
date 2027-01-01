/* RE2's giant spider off the floor (EM25.C, EM25_S0.C; a reference only, no RE2 code copied): walking the ceiling and
 * charging along it with poison dripping, going onto a wall she stands near and down it, turning on it, spitting or
 * running at her along it, climbing back, and falling when a heavy round or its death takes it off. On the floor it is
 * the host's, and never climbs again.
 *
 * Units are RE2's: y grows downward, 30 frames a second, facings 4096 to a circle (0 faces +x, a quarter turn faces -z). */
#ifndef PE_ENEMY_SPIDER_RE2_H
#define PE_ENEMY_SPIDER_RE2_H

#include "pe_enemy_climb_re2.h"

enum { PE_RE2_SPIDER = 0x25 };
enum { PE_RE2_SPIDER_FLOOR, PE_RE2_SPIDER_CEILING, PE_RE2_SPIDER_WALL };
enum { PE_RE2_SPIDER_FOOT = 12 };     /* the part whose step carries it (Em25_foot_set) */

typedef struct {
    int place, set;                   /* PE_RE2_SPIDER_*; on a wall, its room put it there and she hasn't come yet */
    int pos[3];
    int dir;                          /* its facing; on the ceiling it goes the other way (its Flip) */
    int side, wall;                   /* the side of its wall (that wall's slot): it stands off it that way */
    int round, seen;                  /* how far round it has turned on the wall from head down, and as RE2 counts it */
    int down;                         /* the height it leaves the ceiling at, and climbs back to */
    int does, at, left, turn, wait;   /* its routine, the step of it and its timers */
    int next;                         /* what follows its walk down, or that it was hit (Em_next) */
    int rest, no_wall;                /* frames before it attacks again, and before it takes to a wall */
    int crosses, turns_over;          /* it is between wall and ceiling: one at a time; and nothing puts it off */
    int tough;                        /* heavy rounds don't take it off (its Type's low bit) */
    int spd, roll;                    /* falling: its speed, and how much of its turn over is left */
    int dies;
    int move, frame;
} PeRe2SpiderClimb;

typedef struct {
    const PeRe2RoomCollision *room;
    int her[3], dist;                 /* the player, and how far off she is on the ground plan */
    int may;                          /* she can be hit now */
    struct { int may, dist, y, first; } also;   /* another it can run into besides, and rather than her (its partner) */
    int shot;                         /* a shot was heard (Room_player_flg 1) */
    int stopped;                      /* it is against another enemy */
    int stride;                       /* how far its PE_RE2_SPIDER_FOOT went in its own frame since the last frame */
    int ground, water;                /* the floor's height under it, and the water's, 0 none */
    struct { int is, place, x, z, crosses; } other;    /* the room's other one, alive */
    int (*frames)(void *ctx, int move);
    void *ctx;
    int (*rnd)(void);                 /* RE2's random byte */
} PeRe2SpiderView;

typedef struct {
    int move, frame;                  /* what it shows */
    int hits, hits_other;             /* it runs into her: this much of her 200; and that was `also`, not her */
    unsigned spit;                    /* poison leaves it: the effect it is, 0 none; it starts 1000 ahead of its first part
                                       * and -100 across, and goes this way */
    int spit_dir;
    int sound;                        /* one of its own, -1 none */
    int landed;                       /* it is on the floor from now on, and the host's */
    int over;                         /* dead, and down */
    int swims;                        /* ... in the water */
} PeRe2SpiderStep;

/* One as its room places it (Em25_Init): 1 when it starts off the floor */
int pe_re2_spider_begin(PeRe2SpiderClimb *c, unsigned type, const int pos[3], int facing);
/* The placement word and facing for where it is now, and one taken up again from those (it goes on from there) */
unsigned pe_re2_spider_word(const PeRe2SpiderClimb *c, unsigned was, int *facing);
int pe_re2_spider_resume(PeRe2SpiderClimb *c, unsigned type, const int pos[3], int facing, const PeRe2RoomCollision *room);
/* How it lies: the surface's angles (RotMatrix) that its facing goes on top of, and that facing */
int pe_re2_spider_lies(const PeRe2SpiderClimb *c, int16_t rot[3]);
void pe_re2_spider_matrix(const PeRe2SpiderClimb *c, double m[3][3]);
/* It is hit, by what has it lose a leg (`heavy`), from up close (`near`: the first of its three ranges). What it does about it: */
enum { PE_RE2_SPIDER_GOES_ON, PE_RE2_SPIDER_FLINCHES, PE_RE2_SPIDER_TURNS_UP, PE_RE2_SPIDER_FALLS };
int pe_re2_spider_hit(PeRe2SpiderClimb *c, int heavy, int near, int dead);
/* What takes one of its legs, and it off its wall: Em25_dm's rows for RE2's `weapon` (1-19), its magnums, shotguns and rocket */
int pe_re2_spider_heavy(int weapon);
/* The small spiders that come out of it as `weapon` hits it (Em25_Set_child's callers): 6 to 9 as a heavy one kills it, 1 or
 * 2 as one only takes it off its wall or shakes it there. None from any other */
int pe_re2_spider_young(int weapon, int aloft, int dead, int (*rnd)(void));
/* EM25_S0.C Em25_Die_nml00, Em25_Die_ftl00 and Em25_Dead. `weak`: it lies with a life left (Die_weak), twitching now and
 * then, until a shot at it is its second death (`again`). */
typedef struct { int move, frame, delay, dead_at, weak, again; int (*rnd)(void); } PeRe2SpiderDeath;
void pe_re2_spider_death_begin(PeRe2SpiderDeath *d, int heavy, int landed, int (*rnd)(void));
/* 1 once it is over: after its one twitch, or the one after its second death when it lay weak */
int pe_re2_spider_death_step(PeRe2SpiderDeath *d);
/* Whether one `weapon` kills lies weak (Em25_Die_nml00, Em25_Die_nml102): any kill but a heavy one on the floor
 * (Em25_Die_ftl00) or acid's (Em25_Die_H2SO4's No_redie). `landed`: it was off the floor and fell. */
int pe_re2_spider_redies(int weapon, int landed);
/* It lies weak and can be shot */
int pe_re2_spider_body(const PeRe2SpiderDeath *d);
/* `weapon` hits it lying weak (Em25_Die_nml30, Em25_Die_ftl30): it twitches again, and this many young come out of it,
 * 6 to 9 from a heavy round, 1 to 4 from any other, none from the Sparkshot (Em25_Set_child) */
int pe_re2_spider_death_again(PeRe2SpiderDeath *d, int weapon);
/* One of those from up there (Em26_Mv_fall): 200 ahead a frame, down faster and faster. 1 once it is down */
typedef struct { int up, spd; } PeRe2YoungFall;
enum { PE_RE2_YOUNG_AHEAD = 200, PE_RE2_YOUNG_SAFE = 6 };
int pe_re2_young_falls(PeRe2YoungFall *f, int floor);
PeRe2SpiderStep pe_re2_spider_step(PeRe2SpiderClimb *c, const PeRe2SpiderView *v);

#endif
