/* RE2's crow (EM21.C) in the air: it sits until she comes near or makes a noise, takes off or glides down, flies about her
 * or off to another part of the room, up and down between 1800 and 4800 over her floor, turns away from the walls it
 * meets (or, flying straight into one, drops), lands, and goes for her. What it does on her head is its grip
 * (pe_enemy_grip_re2.h). RE-Play's own code, no RE2 code copied; the numbers are the routines' own.
 *
 * RE2's units, 30 frames a second, 4096 to a circle (0 faces +x), y growing downward. */
#ifndef PE_ENEMY_CROW_RE2_H
#define PE_ENEMY_CROW_RE2_H
#include <stdint.h>
#include "pe_imp_room.h"

enum { PE_RE2_CROW = 0x21, PE_RE2_CROW_SITS_UP = 250 };      /* its middle, over what it sits on */

/* What it does, as RE2 numbers its routines */
enum { PE_RE2_CROW_WAITS, PE_RE2_CROW_WAKES, PE_RE2_CROW_TAKES_OFF, PE_RE2_CROW_GLIDES, PE_RE2_CROW_FLIES, PE_RE2_CROW_RISES,
       PE_RE2_CROW_SINKS, PE_RE2_CROW_LANDS, PE_RE2_CROW_TURNS, PE_RE2_CROW_HOPS, PE_RE2_CROW_DROPS, PE_RE2_CROW_DIVES,
       PE_RE2_CROW_HITS, PE_RE2_CROW_GOES_FOR_HER, PE_RE2_CROW_PECKS, PE_RE2_CROW_IS_SHOT,
       PE_RE2_CROW_BLOWN, PE_RE2_CROW_THROWN, PE_RE2_CROW_BOLTED, PE_RE2_CROW_PINNED };   /* ... and how it can die */
enum { PE_RE2_CROW_PARTS = 13 };

typedef struct {
    int does, at;                    /* PE_RE2_CROW_*, and the step of it */
    int pos[3], dir, roll, pitch;
    int move, frame;                 /* its clip and that clip's next frame */
    int shows;                       /* the frame it shows */
    int speed, rise;                 /* along its facing, and down */
    int radius;
    uint8_t tmp, cnt, cnt2, cnt3;    /* the routines' counts, kept from one to the next as theirs are */
    uint16_t timer;
    int fall, along;                 /* a fall's speed; the way a shot drives it, off its facing */
    uint8_t wall, met;               /* frames it has been against a wall; and against her */
    uint8_t walled;                  /* a wall stopped it last frame, on this side of it (PE_RE_SIDE_*) */
    int side;
    uint8_t across;                  /* a wall has pushed it along z (Be_flg 0x4000, never taken back) */
    uint8_t rests, wanders;          /* frames before it goes for her again; and of flying off elsewhere */
    int area;
    int dest[2], home[2];
    uint8_t timed, hangs_back, joins, flees;
    uint8_t has_her;                 /* it is the one going for her */
    uint8_t glides;                  /* Type 0x40: placed high up, out of reach until it has come down a little */
    uint8_t placed;
    uint8_t last;                    /* the shot it falls from is its last */
    uint8_t death;                   /* ... and how it dies of it: PE_RE2_CROW_IS_SHOT and after */
    int carry[2];                    /* a bolt carries it, along x and z */
} PeRe2CrowFlight;

typedef struct {
    const PeRe2RoomCollision *room;
    unsigned floor;                  /* its floor's walls stop it */
    int her[3], dist;                /* her place (y her floor's), and how far off she is */
    int runs, shot;                  /* she runs; she has just fired */
    int alive, may;                  /* she can be gone for now */
    int hurry;                       /* the fight waits for it alone: dead, it twitches once and is done */
    int flying;                      /* parts of it are in the air still (BLOWN) */
    int taken;                       /* another crow is at her */
    int touches;                     /* it is against her */
    int press;                       /* struggle keys this frame */
    int player;                      /* RE2's number for her: an odd one's head is lower */
    int stride[2];                   /* how far its foot went since the last frame */
    int (*frames)(void *ctx, int move);
    int (*route)(void *ctx, int area, int out[2]);           /* the way to area `area`'s middle, or her with -1: 1 with it */
    void *ctx;
    int (*rnd)(void);                /* RE2's random byte */
} PeRe2CrowView;

typedef struct {
    int move, frame;
    int sound;                       /* one of its own sounds, -1 none */
    int feathers;                    /* how many it loses */
    int takes;                       /* it goes for her head: the grip has it until pe_re2_crow_let_go */
    int hits;                        /* it flies into her: she staggers and loses nothing */
    int safe;                        /* it can't be hit yet */
    int over;                        /* it is dead on the ground */
    int blood;                       /* how often it bleeds, over what a hit draws */
    int blown;                       /* it comes apart: each part flies off (a bit in `burst`) or falls, along `heading` */
    unsigned burst;
    int heading;
} PeRe2CrowStep;

/* `flying`: it is in the air already. `type` is its placement's. */
void pe_re2_crow_begin(PeRe2CrowFlight *c, unsigned type, const int pos[3], int dir, int flying);
PeRe2CrowStep pe_re2_crow_step(PeRe2CrowFlight *c, const PeRe2CrowView *v);
/* The grip is over: it flies on, off elsewhere for a while when it had her. The others are told (pe_re2_crow_tell). */
void pe_re2_crow_let_go(PeRe2CrowFlight *c, int had_her, int (*rnd)(void));
/* What one of them does tells the others (Em21_set_flg_all): it has her, and they come; it is done, and they leave her */
void pe_re2_crow_tell(PeRe2CrowFlight *c, int it_is_done);
/* A shot: it tumbles down, away from her, and with `last` stays there */
void pe_re2_crow_shot(PeRe2CrowFlight *c, const int her[3], int last);
/* How RE2's `weapon` (1-19) kills it (Em21_dm's rows): PE_RE2_CROW_IS_SHOT, _BLOWN, _THROWN or _BOLTED */
int pe_re2_crow_death(int weapon);
/* It is past being shot down: its last shot has done its work */
int pe_re2_crow_done_for(const PeRe2CrowFlight *c);
/* ... and dead: all it does is twitch, fall or lie */
int pe_re2_crow_beaten(const PeRe2CrowFlight *c);
/* Its body as it lies, in the room's axes */
void pe_re2_crow_matrix(const PeRe2CrowFlight *c, double m[3][3]);
/* Whether it is the one at her */
int pe_re2_crow_at_her(const PeRe2CrowFlight *c);
#endif
