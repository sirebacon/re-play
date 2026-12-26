#ifndef PE_RE_PLAYER_MOVE_H
#define PE_RE_PLAYER_MOVE_H
/* Two moves the game plays on the player by itself: kneeling to what she picks up from the floor, and the drop off
 * a crate or a ledge. The numbers are the pack's (PeRePlayerMoveRule); RE-Play's own code. */
#include <stdint.h>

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
/* Room moves 0..2 climb up (start, repeat per floor, finish); 3..5 climb down. */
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

#endif
