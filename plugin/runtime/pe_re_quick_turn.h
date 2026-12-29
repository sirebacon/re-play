#ifndef PE_RE_QUICK_TURN_H
#define PE_RE_QUICK_TURN_H

/* The quick turn: back and the run button turn her round on the spot, in a few frames, as later
 * fixed-camera games added to tank controls (RE3, the remasters). The source game may have none; this
 * is RE-Play's own, for any game a host walks by tank controls. Game-neutral: the host hands it the
 * pad each frame and turns her by what comes back, taking no walk while it turns.
 *
 * It starts on the frame back and run are first both held, so holding them turns her once; letting go
 * of either arms it again. A turn runs its frames to the end whatever the pad does then. */

typedef struct PeReQuickTurnRule {
    int frames;                 /* frames for the half turn; 0 or less: no quick turn */
    int half;                   /* a half turn, in the host's facing units (2048 of 4096) */
} PeReQuickTurnRule;

typedef struct {
    int left;                   /* frames of the turn still to come */
    int done;                   /* of `half` turned so far */
    int held;                   /* back and run both held last frame */
} PeReQuickTurn;

/* RE-Play's numbers: half a turn in 12 frames at 30 a second, 0.4 of a second (to check on a disc). */
const PeReQuickTurnRule *pe_re_quick_turn_rule(void);

/* One frame: `back` and `run` as the pad holds them. 1 while she is turning, with this frame's turn
 * (facing units, always the same way) in *turn; 0, and *turn 0, when the pad walks her as usual. */
int pe_re_quick_turn_step(PeReQuickTurn *q, const PeReQuickTurnRule *r, int back, int run, int *turn);

/* Forget it (a scene took her, a door, the switch went off): a turn under way stops where it is, and
 * back and run have to be pressed again for the next. */
void pe_re_quick_turn_reset(PeReQuickTurn *q);

#endif
