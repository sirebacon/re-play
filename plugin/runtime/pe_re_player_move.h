#ifndef PE_RE_PLAYER_MOVE_H
#define PE_RE_PLAYER_MOVE_H
/* Two moves the game plays on the player by itself: kneeling to what she picks up from the floor, and the drop off
 * a crate or a ledge. The numbers are the pack's (PeRePlayerMoveRule); RE-Play's own code. */
#include <stdint.h>
#include "pe_imp_room.h"

typedef struct PeRePlayerMoveRule {
    uint8_t kneel_action;            /* the bit of a pickup's action byte that has her kneel */
    uint8_t kneel_move;              /* the move, of the pack's player_moves */
    uint8_t step_off;                /* frames she steps off for, before she falls */
    uint8_t land_from;               /* the landing's move starts at this frame */
    uint8_t land_foot;               /* and at this one her other foot comes down */
    int16_t drop_first;              /* how far down the fall starts, and by how much it grows a frame: */
    uint8_t drop_from, drop_add;     /* drop_add times drop_from, then drop_from + 1... */
    int16_t drop_near;               /* she has landed once she is this near the ground */
    uint8_t splash_climb;            /* climbing up out of water: a splash every other frame before this one */
    uint8_t splash_fall;             /* falling into it: this many frames of them */
    /* A scripted walk that meets stairs climbs them (pe_re_stairs_*). stairs_shape 0: she never does. */
    uint8_t stairs_shape;            /* the collision shape of stairs */
    uint16_t stairs_walls;           /* the wall class she meets them by */
    int16_t stairs_r;                /* she starts this far out from the end she meets */
    int16_t stairs_side;             /* she meets them only this far in from their sides, */
    int16_t stairs_reach;            /* and no further than this beyond either end */
    int16_t stairs_level;            /* a floor level's height: the stairs' rise counts these */
    int16_t stairs_turn, stairs_near;/* she turns to face along them by this a frame, and is turned once this near */
} PeRePlayerMoveRule;

/* ---- kneeling ---- */
typedef struct {
    uint8_t step;                    /* 0: she stands */
    uint16_t frame, frames;
} PeReKneel;
/* She goes down, over the move's `frames`: 1, or 0 (no such move, or she is at it) */
int pe_re_kneel_start(PeReKneel *k, int frames);
/* One frame; `waits`: what she picked up is still being shown or asked about. 1 on the frame she is down
 * and reaches for it, else 0. */
int pe_re_kneel_frame(PeReKneel *k, int waits);
/* What shows it: 1 with the move's frame counted from its start (or, `reverse`, from its end), else 0 */
int pe_re_kneel_clip(const PeReKneel *k, unsigned *frame, int *reverse);

/* ---- the drop ---- */
/* Where a climb the host shows stands: going up, or down in three parts; `frame` of the part's move, `left` its frames after this */
enum { PE_RE_CLIMB_UP, PE_RE_CLIMB_STEPS_OFF, PE_RE_CLIMB_FALLS, PE_RE_CLIMB_LANDS };
typedef struct PeReClimbFrame { int part, frame, left; } PeReClimbFrame;
/* How far below where she stood she is at frame `n` of the fall (0 the first), and how many frames it takes
 * to fall `down` */
int pe_re_drop_at(const PeRePlayerMoveRule *rule, int n);
int pe_re_drop_frames(const PeRePlayerMoveRule *rule, int down);

/* ---- multi-floor climb (PLAYER.C pl_mv07: pl_mv07_mot[2] = {0, 3}) ---- */
/* Room moves 0..2 climb up (start, repeat per floor, finish); 3..5 climb down. `floors`: how many times the
 * repeat plays, 0 for none (the start, then the finish). */
typedef struct {
    uint8_t active;                  /* 0: idle, 1: start, 2: repeat, 3: finish */
    uint8_t down;                    /* 0: up, 1: down */
    uint8_t floors_left;             /* floors still to cross in the repeat move */
    uint8_t move;                    /* current room move index (0..5) */
    uint16_t frame;                  /* current frame within `move` */
} PeReFloorClimb;
int pe_re_floor_climb_start(PeReFloorClimb *c, int down, int floors);
/* One frame; `move_frames` is the length of `c->move`. Returns 1 when a floor is crossed, 2 when done, 0 else. */
int pe_re_floor_climb_step(PeReFloorClimb *c, int move_frames, unsigned *out_move, unsigned *out_frame);

/* ---- the scripted walk over stairs (SCA.C Sca_hit_stairs, SPL_AUTO.C Aida_mv07) ---- */
/* Stairs she meets: where she starts and which way she faces, whether she goes down, how many floor levels they
 * rise, and the height and place she ends at. */
typedef struct PeReStairs {
    uint8_t step;                    /* 0: none, 1: she turns to them, 2: she climbs */
    uint8_t down;
    int16_t facing;                  /* 0 +x, 0x400 -z, 0x800 -x, 0xC00 +z */
    int rise;                        /* floor levels from their bottom to their top */
    int from_x, from_z, from_y;      /* where she starts, at the end she met */
    int to_x, to_z, to_y;            /* the other end, where she stands after */
    int x, y, z;                     /* where she is now */
    uint16_t part;                   /* which of the climb's moves she is at: 0 the start, the last the finish */
    int16_t travel_was[3];           /* the move's travel as of the frame before */
    uint8_t travelled;               /* a move gave travel: her end place is its */
    uint8_t shown_move;              /* the move and frame the last frame showed */
    uint16_t shown_frame;
    PeReFloorClimb climb;            /* the room moves that show it: start, repeat, finish */
} PeReStairs;
/* She walks at (x, z) with stairs `c` beside her: 1 with `out` set to climb them (step 1, at the end she met),
 * 0 when she isn't at one of their ends or they rise no floor level. */
int pe_re_stairs_meet(const PeRePlayerMoveRule *rule, const PeRe2Collider *c, int x, int z, PeReStairs *out);
/* One frame of them. While she turns, `facing` is brought round by the rule's turn (1 once she faces along them).
 * While she climbs, `frames` the length of the move `move` that shows it, and `travel` that move's travel at the
 * frame (the model's own, a running total from the move's start: NULL when it has none): she moves by it, turned
 * by her facing, or else the rest of the way over the frames left. Returns 1 on a frame she turns, 2 on one she
 * climbs, 3 on the frame she stands at the other end (x, y, z there), 0 with no stairs. */
int pe_re_stairs_frame(const PeRePlayerMoveRule *rule, PeReStairs *st, int *facing, int frames, const int16_t travel[3],
                       unsigned *move, unsigned *frame);

#endif
