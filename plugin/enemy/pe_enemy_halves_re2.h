#ifndef PE_ENEMY_HALVES_RE2_H
#define PE_ENEMY_HALVES_RE2_H
/* A zombie a close shotgun shot cuts in half (EM10.C Em10_dm02): its top tips off its hips, drops and crawls on, and
 * its legs walk on by themselves until they topple (EM10_S0.C Em10_Kahannsin_walk). RE2's units and turn, 30 frames
 * a second; `rnd` gives RE2's Rnd, 0-255. */

enum { PE_RE2_CUT_FRONT = 3, PE_RE2_CUT_BACK = 4 };   /* the first sub set's moves: hit from the front, from behind */
/* A frame's news */
enum { PE_RE2_CUT_SPLITS = 1, PE_RE2_CUT_LANDS = 2, PE_RE2_CUT_BLEEDS = 4, PE_RE2_CUT_OVER = 8 };

typedef struct {
    int count;                    /* Move_cnt */
    int tilt[3];                  /* its top's turn on its hips (Super_vector) */
    int swing, back;              /* Timer3, Timer0 */
    int drop, fall, landings;     /* how far its top has sunk, by how much more a frame, and the landings left */
    int split;
} PeRe2Cut;
void pe_re2_cut_begin(PeRe2Cut *c);
/* A frame of its clip (`frames` long): the one to show is c->count before the call. `chest_y`: the chest's height in
 * it (y down). PE_RE2_CUT_* */
int pe_re2_cut_step(PeRe2Cut *c, int frames, int chest_y);

enum { PE_RE2_LEGS_TOPPLE = 1, PE_RE2_LEGS_TWITCH = 22 };   /* moves of the first sub set */
typedef struct { int state, move, count, blend, left, walk; } PeRe2Legs;
typedef struct {
    int move, frame;              /* what they show, move -1: as they were */
    int own;                      /* a move of its own set (the walk), else of the first sub set */
    int blend;                    /* how much of the pose before stays, of 4096 */
    int step;                     /* how far they go this frame, the way they faced */
    int stands;                   /* 0: the hips lie where they were */
} PeRe2LegsPose;
void pe_re2_legs_begin(PeRe2Legs *l, int (*rnd)(void *ctx), void *ctx);
/* A frame; the lengths of the walk (l->walk) and of the two moves above */
void pe_re2_legs_step(PeRe2Legs *l, int walk_frames, int topple_frames, int twitch_frames, PeRe2LegsPose *out,
                      int (*rnd)(void *ctx), void *ctx);
#endif
