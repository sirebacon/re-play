/* An enemy's face moving by itself in a battle, for any source game: morph weights that swing back
 * and forth (a mouth that opens and closes), texture places that wander (eyes that look about), and
 * a note of what was last sent, so the host sends a weight or an offset only when it changes.
 * Data and steps only: the host passes the numbers on to its battle (the enemy controller's
 * set_morph and shift_texture).
 *
 * Units are the source's: weights 4096 all the way (past it, or below 0, overshoots), texture places
 * in texels, frames at its rate. */
#ifndef PE_ENEMY_FACE_H
#define PE_ENEMY_FACE_H

#define PE_FACE_TARGETS 8
#define PE_FACE_GROUPS 8

/* A weight that swings: going up its speed grows by `add` a frame to `top`; once the weight passes
 * `turn` the speed falls by `add` a frame, and once it is below 0 the other leg starts from a speed
 * of its own `add`. Going down the same, with `turn` a floor. */
typedef struct { int add, top, turn; } PeSwingLeg;
typedef struct { PeSwingLeg up, down; } PeSwing;
typedef struct { int down, speed, capped; } PeSwingState;

void pe_swing_begin(const PeSwing *s, PeSwingState *st);
/* One frame: the weight after it. */
int pe_swing_step(const PeSwing *s, PeSwingState *st, int weight);

/* A place that wanders toward targets the host gives it, in two axes: each frame it pushes 1 toward
 * the target; a push that turns round keeps `keep_num`/`keep_den` of its speed; on the target with a
 * speed below `stop` it stops there. It stays within lo..hi. */
typedef struct { int lo, hi, stop, keep_num, keep_den; } PeWander;
typedef struct { int at[2], to[2], push[2], speed[2]; } PeWanderState;

void pe_wander_target(PeWanderState *s, int a, int b);
void pe_wander_step(const PeWander *w, PeWanderState *s);

/* What was last sent for one enemy: the morph weights and texture offsets */
typedef struct {
    int weight[PE_FACE_TARGETS], sent_weight[PE_FACE_TARGETS];
    int shift[PE_FACE_GROUPS][2], sent_shift[PE_FACE_GROUPS][2];
    unsigned sends;              /* how many it sent in all (for the host's cost checks) */
} PeFace;

/* Clears it: nothing pulled, nothing shifted, nothing sent. */
void pe_face_reset(PeFace *f);
/* 1 if target `t`'s weight differs from what was last sent (and marks it sent), else 0. */
int pe_face_weight_due(PeFace *f, int t);
/* The same for texture group `g`'s offset. */
int pe_face_shift_due(PeFace *f, int g);
/* Marks everything as needing a send (the battle lost what it had: a new form, a reload). */
void pe_face_resend(PeFace *f);

#endif
