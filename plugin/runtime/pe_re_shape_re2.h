#ifndef PE_RE_SHAPE_RE2_H
#define PE_RE_SHAPE_RE2_H
/* RE2's bodies that change shape: how G's forms move theirs (EM30.C, EM34.C, EM36.C), a frame at a time, and
 * how the shapes lie in an enemy's file (SABUN.C). Numbers are the game's; the code is RE-Play's. */
#include "pe_re_shape.h"

/* What a motion asks of its caller: the game's random byte, and a blood burst at `ofs` from the middle of a
 * part (Esp_call's bits and direction). Either may be NULL: no chance, no blood. */
typedef struct {
    void *ctx;
    unsigned (*rnd)(void *ctx);
    void (*burst)(void *ctx, uint32_t bit, int dir, unsigned part, const int16_t ofs[3]);
} PeReShapeHost;

typedef struct {
    uint8_t iki;                                   /* the breath: a place in a 64-frame wave */
    uint8_t mouth;                                 /* the jaws move by themselves (mode, step and what follows) */
    uint8_t mode, step, lead, other;
    int8_t sign, turned;
    int16_t t0, t1, t3;
    int16_t m0, m1;
} PeReShapeMotion;

/* Whether an enemy's body changes shape in RE-Play: its shapes are worth reading. */
int pe_re2_shape_kind(unsigned kind);

/* G's first form (EM30.C). Before it changes (Em30_init, Type 0): still a man, and a little smaller. */
void pe_re2_shape_g1_before(PeReShape *s, PeReShapeMotion *m);
/* A frame of its change (Em30_mv09): the step (Routine_2) and move frame the frame began with, the move frame
 * it ended with, the step's countdown after it, and where it faces. */
void pe_re2_shape_g1_change(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int step, int frame,
                            int frame_after, int left, int dir);

/* G's fourth form (EM34.C): upright, and on all fours without its old head (Em34_Init, Types 0 and 3). */
void pe_re2_shape_g4_upright(PeReShape *s, PeReShapeMotion *m);
void pe_re2_shape_g4_beast(PeReShape *s, PeReShapeMotion *m);
/* A frame of its change (Em34_mv00), from the step it began with: `left` the countdown before the frame,
 * `frame_after` the move's frame after it. Then its jaws (Em34_kuchi_move), as after every frame of its. */
void pe_re2_shape_g4_change(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h, int step, int left, int frame_after);
void pe_re2_shape_g4_mouth(PeReShape *s, PeReShapeMotion *m, const PeReShapeHost *h);
void pe_re2_shape_g4_rest(PeReShapeMotion *m);     /* the change is over: the jaws close and then breathe */

/* G's last form (EM36.C): its mouth, which sways (Em37_K_mv00) until it bites (Em37_K_mv01). */
void pe_re2_shape_g5(PeReShape *s, PeReShapeMotion *m);
void pe_re2_shape_g5_bite(PeReShapeMotion *m);
enum { PE_RE2_G5_SWAYS, PE_RE2_G5_REARS, PE_RE2_G5_REACHES, PE_RE2_G5_SHAKES, PE_RE2_G5_DRAWS_BACK };
/* A frame of it; `near`: the player is within 3000 of the mouth, which then draws back faster. What it does
 * after the frame (PE_RE2_G5_*). It can hurt while it reaches. */
int pe_re2_shape_g5_step(PeReShape *s, PeReShapeMotion *m, int near);

/* The key shapes in an enemy's file: section 0 at `at` (SABUN.C), `len` bytes, beside its mesh (MD1) at `mesh`,
 * both in `b`. 0, or -1 when there are none or they don't read; `out` is then empty. */
int pe_re2_shapes_parse(const uint8_t *b, uint32_t size, uint32_t at, uint32_t len, uint32_t mesh, uint32_t bones,
                        PeReShapes *out);
#endif
