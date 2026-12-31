/* RE2's cockroaches (EM29.C) in the sewer pipe they live in: they run about its wall, now and then one flies at her and
 * clings to a part of her, drops off after a while (sooner the more buttons she presses) and goes back to the wall; one
 * she runs over is crushed. They take no life; but while three or more hold her each of them adds one a frame to a count,
 * and the next to land once that is 226 is her death (three on her: some two and a half seconds). RE-Play's own
 * code, no RE2 code copied; the numbers are the routines' own, the pipe's middle and radius among them.
 *
 * RE2's units, 30 frames a second, 4096 to a circle (0 faces +x), y growing downward. */
#ifndef PE_ENEMY_ROACH_RE2_H
#define PE_ENEMY_ROACH_RE2_H
#include <stdint.h>

enum { PE_RE2_ROACH = 0x29, PE_RE2_ROACH_GRIPS = 32, PE_RE2_ROACH_WINGS = 1u << 2 | 1u << 3 };   /* its wings' parts */
enum { PE_RE2_PIPE_Z = -25200, PE_RE2_PIPE_Y = -1800, PE_RE2_PIPE_R = 1800 };

/* What it does, as RE2 numbers its routines, and dead */
enum { PE_RE2_ROACH_WAITS, PE_RE2_ROACH_RUNS, PE_RE2_ROACH_FLIES, PE_RE2_ROACH_CLINGS, PE_RE2_ROACH_FALLS, PE_RE2_ROACH_CRUSHED };

typedef struct {
    int does, at;                    /* PE_RE2_ROACH_*, and the step of it */
    int pos[3], dir;
    int lies[3];                     /* the turn of what it is on, RotMatrix's angles */
    int move, frame, next;           /* its clip, the frame it shows and the one to come */
    int round, speed, rise, to;      /* how far round the pipe; along its facing; down; the way it turns to */
    int timer, gains, hums;
    int away[2];                     /* a fall's own speed, along x and z */
    int grip;                        /* where on her it goes, -1 nowhere */
    uint8_t wings, had, free;        /* they are out; it has had her this flight; on the wall or on the wing */
} PeRe2Roach;

/* All of them together */
typedef struct {
    uint32_t taken;                  /* the places on her one is on or on its way to */
    int on_her, time;                /* how many hold her; what three or more have counted */
    int fatal;                       /* she is dead of them: the rest come too, and none lets go */
} PeRe2Roaches;

/* A place on her: her part, and how the roach sits off it */
typedef struct { uint8_t part; int16_t at[3], turn[3]; } PeRe2RoachGrip;
extern const PeRe2RoachGrip pe_re2_roach_grip[PE_RE2_ROACH_GRIPS];

typedef struct {
    int her[3], dist;                /* her place, and how far off along the floor */
    int walks, alive, press;         /* she is on the move; can be taken hold of; a button went down this frame */
    int (*spot)(void *ctx, int grip, int out[3]);            /* where that place on her is now: 0 not known */
    int (*frames)(void *ctx, int move);
    int (*ground)(void *ctx, const int pos[3]);
    void *ctx;
    int (*rnd)(void);                /* RE2's random byte */
} PeRe2RoachView;

typedef struct {
    int sound;                       /* one of its own sounds, -1 none */
    int took, left;                  /* it took hold of her; it let go */
    int crushed;                     /* she ran it over: it bleeds */
} PeRe2RoachStep;

void pe_re2_roach_begin(PeRe2Roach *r, const int pos[3], int (*rnd)(void));
PeRe2RoachStep pe_re2_roach_step(PeRe2Roach *r, PeRe2Roaches *all, const PeRe2RoachView *v);
#endif
