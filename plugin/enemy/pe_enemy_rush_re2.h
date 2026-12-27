#ifndef PE_ENEMY_RUSH_RE2_H
#define PE_ENEMY_RUSH_RE2_H
#include <stdint.h>
/* EM10.C Em10_mv0d: hit and still standing, a zombie may throw itself at her. It lands on the floor with her leg in its hands,
 * and is one on the floor from then on, or on its face, to get up again. RE2's units and turn, 30 frames a second;
 * `rnd` gives RE2's Rnd, 0-255. */
enum { PE_RE2_RUSH_MOVE = 10 };                                    /* of its first sub set */

/* As its sway, its reel or its jerk ends (Em10_dm00, 01 and 08), she `dist` off and `bearing` from its facing. The caller
 * sees that she is alive and not held */
enum { PE_RE2_RUSH_SWAYED, PE_RE2_RUSH_REELED, PE_RE2_RUSH_JERKED };
int pe_re2_rush_starts(int after, double dist, int bearing, int (*rnd)(void *ctx), void *ctx);

typedef struct { int on, frame, spd[2], base[2]; } PeRe2Rush;
void pe_re2_rush_begin(PeRe2Rush *r);
/* A frame of its `frames`: which to show. `speed`: how far the move has gone by each frame, three to a frame, or NULL.
 * *go: how far now, along and across its facing; *turn: how much it may turn to her; *takes: near enough before it, she is
 * caught now. `on` is 0 after its last */
int pe_re2_rush_step(PeRe2Rush *r, int frames, const int16_t *speed, int go[2], int *turn, int *takes);
int pe_re2_rush_takes(double dist, int bearing);
#endif
