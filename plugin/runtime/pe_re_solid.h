#ifndef PE_RE_SOLID_H
#define PE_RE_SOLID_H
/* A room's solid things: what stops the player, what she can push, climb onto and stand on, and a crate
 * that falls. Each is one of the scripts' object works (run->works[18 + n]). The rules are the source
 * game's, written anew from its behaviour; the numbers that belong to a player are the pack's
 * (PeRePushRule). Heights grow downward, 1800 a floor. */
#include <stdint.h>

#include "pe_re_scd.h"
#include "pe_re_walls.h"

/* A player's body among the things, and her pushing: she turns to the nearest quarter, leans in, pushes
 * for as long as she is told to, and lets go. */
typedef struct PeRePushRule {
    int half, half_high;             /* half her box's width (its depth too), and half its height */
    uint8_t lean_move, push_move;    /* moves of the pack's player_moves: leaning in (and, backwards, letting go), pushing */
    uint8_t lean_frames, push_frames;
    uint8_t steps;                   /* frames of the push her planted foot carries her by */
    const uint8_t *step;             /* how far in each; past them she goes on by the last */
    uint32_t push_sound, let_go_sound;   /* sound codes (bank << 24 | sound << 16 | 3D); the first once a round */
    int climb_reach, climb_step;     /* climbing: how far ahead the top is looked for, and how far it takes her */
    int down_reach, down_step;       /* the same going down */
} PeRePushRule;

/* Where she is, and how she is being walked this frame (PE_RE_TANK_*, pe_re_tank.h) */
typedef struct {
    double x, z, old_x, old_z;
    int floor, facing;               /* facing as the session keeps it: 0 faces -z, 1024 -x */
    int walk;
} PeReSolidPlayer;

/* What her pushing did this frame, for whoever shows it */
typedef struct {
    double dx, dz;                   /* the step it takes her */
    int facing;                      /* the way she faces now */
    uint32_t sound;                  /* a sound to play where she stands, 0: none */
    uint8_t rumble, rumble_off;      /* the push's rumble starts; every rumble ends */
} PeRePushStep;

/* One frame of pushing, before she is moved: 1 while she is at it, else 0. `asked`: she is still told
 * to go the way she pushes. */
int pe_re_solid_push(PeReScdRun *run, const PeReFlags *flags, const PeRePushRule *rule, const PeReSolidPlayer *p,
                     int asked, PeRePushStep *out);
/* The move that shows it: 1 with the move of the pack's player_moves and its frame, 0 while she isn't
 * pushing or only turns. */
int pe_re_solid_push_clip(const PeReScdRun *run, const PeRePushRule *rule, unsigned *move, unsigned *frame, int *reverse);
/* She pushes something now (from squaring up to letting go) */
int pe_re_solid_pushing(const PeReScdRun *run);

/* One frame of the things, after she has moved: they stop her, one is pushed, and she stays on the top
 * she stands on. p->x and z come back as they leave her. */
void pe_re_solid_step(PeReScdRun *run, PeReFlags *flags, const PeRePushRule *rule, const PeRe2RoomCollision *walls,
                      PeReSolidPlayer *p);
/* The crates that fall, one frame */
void pe_re_solid_fall(PeReScdRun *run, const PeReFlags *flags, const PeRe2RoomCollision *walls);

/* Climbing onto a thing in front of her (down 0), or off the one she stands on (down 1). 1 with where it
 * takes her; 0: she can't. */
typedef struct { double x, z; int floor, facing; } PeReSolidClimb;
int pe_re_solid_climb(const PeReScdRun *run, const PeRePushRule *rule, const PeRe2RoomCollision *walls,
                      const PeReSolidPlayer *p, int down, PeReSolidClimb *out);
/* She came to stand at p after a climb: on a thing, if one's top is there (and then well onto it), else
 * on the room's own floor. */
void pe_re_solid_landed(PeReScdRun *run, const PeRePushRule *rule, PeReSolidPlayer *p);

#endif
