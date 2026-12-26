/* RE2's two that take to a wall in the middle of a fight: the giant moth (EM3A.C), which flies off to one as it is hurt
 * and hangs there a while, and G's fourth form (EM34.C), which catches one it jumps at and springs off it at her.
 * RE-Play's own code, no RE2 code copied; the numbers are the routines' own.
 *
 * RE2's units, 30 frames a second, 4096 to a circle (0 faces +x), y growing downward. */
#ifndef PE_ENEMY_CLING_RE2_H
#define PE_ENEMY_CLING_RE2_H
#include <stdint.h>
#include "pe_imp_room.h"

/* ---- the moth ---- */

enum { PE_RE2_MOTH = 0x3A, PE_RE2_MOTH_ON_WALL = 0x10 };    /* the Type of one placed on its wall */
enum { PE_RE2_MOTH_FIGHTS, PE_RE2_MOTH_TURNS, PE_RE2_MOTH_RISES, PE_RE2_MOTH_FLIES, PE_RE2_MOTH_SETTLES, PE_RE2_MOTH_GETS_ON,
       PE_RE2_MOTH_HANGS, PE_RE2_MOTH_LETS_GO };

typedef struct {
    int does;                        /* PE_RE2_MOTH_*: FIGHTS, it is the host's, on the floor */
    int pos[3], dir, rock, tilt;     /* its facing, and its body's roll and its rise from the floor's plane */
    int move, frame, shows;
    int speed, rise, add, stage, half;
    int timer, left, way, along;
    int waits;                       /* placed on its wall: it hangs until it is let go or hit */
    int walled;
    int from[2], stuck;              /* where it last took off, and how often it has come down near there */
} PeRe2Moth;

typedef struct {
    const PeRe2RoomCollision *room;
    unsigned floor;
    int ground;                      /* the height of the floor under it */
    int her[2];
    int hit, freed;                  /* hit this frame; its script lets it go (Sce_free0) */
    int (*frames)(void *ctx, int move);
    void *ctx;
    int (*rnd)(void);                /* RE2's random byte */
} PeRe2MothView;

typedef struct { int move, frame, sound, down; } PeRe2MothStep;     /* sound -1 none; down: it is on the floor again */

/* One hanging on its wall as its room has it: `pos` and `dir` its placement's, which it is a way ahead of, or (`there`)
 * where it hangs already */
void pe_re2_moth_hangs(PeRe2Moth *m, const int pos[3], int dir, int there);
/* As one is brought below `life` of `most`: whether it flies off now. `limit` starts at 2, one of its two times left each. */
int pe_re2_moth_flees(int life, int most, int *limit);
/* It makes for a wall away from her, one hop after another until it has one, or has got nowhere three times */
void pe_re2_moth_goes(PeRe2Moth *m, const int pos[3], int dir, const int her[2]);
PeRe2MothStep pe_re2_moth_step(PeRe2Moth *m, const PeRe2MothView *v);
void pe_re2_moth_matrix(const PeRe2Moth *m, double out[3][3]);
/* How the wall it hangs on lies for a facing by the room's quarters (RotMatrix's angles) */
void pe_re2_moth_lies(const PeRe2Moth *m, int16_t rot[3]);

/* ---- G's fourth form ---- */

enum { PE_RE2_G4 = 0x34, PE_RE2_G4_FALLS_AT = 100 };        /* the speed it comes off its wall by */

typedef struct { int dir, along, speed, move, frame, shows; int rise; } PeRe2G4Cling;

/* Its jump meets a wall on its `side` (PE_RE_SIDE_*) that it isn't jumping at her past: which wall, or -1. `pos` where it
 * is over the ground, `next` where it will be a frame on, `off` how far off its facing she is. */
int pe_re2_g4_meets(const PeRe2RoomCollision *room, unsigned floor, const int pos[3], const int next[2], int off);
void pe_re2_g4_clings(PeRe2G4Cling *c, int side, int dir, int rise);
/* A frame of it; `off` how far off its facing she is, `go` how far it goes along its facing. 1 as it springs off. */
int pe_re2_g4_cling_step(PeRe2G4Cling *c, int off, int frames, int rnd, int *go);

#endif
