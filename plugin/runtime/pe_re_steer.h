#ifndef PE_RE_STEER_H
#define PE_RE_STEER_H

/* Help for walking by the screen (modern controls) in rooms shot from fixed cameras, where the player
 * can't see well how close a corner, a door frame or a desk's edge is. Game-neutral and RE-Play's own:
 * the source game walks her straight into a corner and stops her there; later games steer the body round
 * an edge it only clips, and turn the body toward the way it walks over a few frames instead of all at
 * once, so a stick swept round or a camera cut doesn't snap her about.
 *
 * Round corners: a step that walls stop short is tried again turned a little to each side, a few times
 * (`nudge_tries` of `nudge_angle` radians, the nearest first), each tried by the host's own walk without
 * keeping it. The turned step that gets her furthest the way the player asked is taken, if it gets her at
 * least `nudge_keep` of the step that way and further than the straight one did. Walking straight at a
 * wall finds nothing: every turned try slides along it and gets her nowhere the asked way. Every step
 * taken is one the host's walls allow.
 *
 * Turning: the facing moves toward the way she walks by at most `turn` facing units a frame (4096 to a
 * full turn); 0 faces it at once. */

typedef struct PeReSteerRule {
    int nudge_tries;            /* turned tries to each side; 0: no help round corners */
    double nudge_angle;         /* radians between tries */
    double nudge_keep;          /* share of the step the asked way a turned step must make */
    double straight_keep;       /* a straight step making this share needs no help */
    int turn;                   /* facing units a frame; 0: at once */
} PeReSteerRule;

/* RE-Play's numbers (to check on a disc): three tries of 15 degrees each way (up to 45), a turned step
 * kept when it makes 40% of the step, no help when the straight step makes 85%; 360 units a frame, half a
 * turn in about 6 frames. */
const PeReSteerRule *pe_re_steer_rule(void);

/* The host's walk tried without keeping it: from where she is now, the step dx dz; where it would
 * leave her, as the change from where she is (moved_x, moved_z). */
typedef void (*PeReSteerTry)(void *ctx, double dx, double dz, double *moved_x, double *moved_z);

/* The step to take for the asked step dx dz: dx dz itself, or one turned round an edge. With a NULL rule
 * or no tries, the asked step. */
void pe_re_steer_step(const PeReSteerRule *r, double dx, double dz, PeReSteerTry try_step, void *ctx,
                      double *out_dx, double *out_dz);

/* The facing after this frame's turn from `facing` toward `wanted` (both 0..4095), the short way round. */
int pe_re_steer_face(const PeReSteerRule *r, int facing, int wanted);

#endif
