/* What RE2's G does in its second form (EM31.C), as rules a host's battle asks: RE-Play's own code, the numbers
 * the decompilation's. It fights in two stages. In the first it swings, grabs, and lunges at a player it hears
 * run close by; worn down to under 100 of its 700, or once its time below 500 is up, it roars (it can't be hurt
 * then), and from there on it walks slower, turns slower and only sweeps its claws.
 *
 * Distances are RE2's, bearings the player's off its facing (4096 a turn, signed), lives RE2's own (G's of 700,
 * 600 on easy; the player's of 200), frames 30 a second. `rnd` draws in [0, 1). */
#ifndef PE_ENEMY_G2_RE2_H
#define PE_ENEMY_G2_RE2_H

/* its moves, by RE2's numbers */
enum { PE_G2_WALKS = -1, PE_G2_BACKS = -2,
       PE_G2_STRIDE = 1, PE_G2_LOW_STRIDE = 2, PE_G2_GRAB = 5, PE_G2_SWING = 6, PE_G2_SWING_AGAIN = 7,
       PE_G2_REARS = 9, PE_G2_LUNGE = 11, PE_G2_CLAWS = 12, PE_G2_CLAWS_ALT = 13, PE_G2_ROAR = 14,
       PE_G2_CEIL_STAB = 16, PE_G2_CEIL_RETRACT = 17, PE_G2_CEIL_SWEEP = 18,
       PE_G2_THREAT = 23 };
enum { PE_G2_FIRST, PE_G2_ROARS, PE_G2_LAST };    /* its stages */

typedef struct {
    int stage;
    int time_left;                  /* before it roars whatever its life (life_timer) */
    int mend;                       /* frames to its next point of life back (plus_life) */
    int pause;                      /* after an attack (At_timer) */
    int threats;                    /* attacks on a weak player it has only threatened (ikaku_num) */
} PeG2;

/* What one of its claw moves does on the frames its clip marks as hitting: its hand (part 6) within `near` of
 * the player at either of two points along the hand (up and down its own y). It lands on her whenever she isn't
 * reeling. `turn`: it turns to her by this a frame then, and by `turn_all` on every frame. */
typedef struct { int move, from, to, near, y0, y1, damage, turn, turn_all; } PeG2Claw;
enum { PE_G2_HAND = 6 };

typedef struct { int dist, bearing, life; int reeling, runs; } PeG2Sees;   /* the player: `runs`, her foot fell this frame */

void pe_g2_begin(PeG2 *g);
/* A frame of its life: 1 when it mends by one point (never on easy, nor past 500, nor after its roar) */
int pe_g2_mends(PeG2 *g, int life, int easy);
/* Whether it roars now, instead of whatever else it would do */
int pe_g2_roars(const PeG2 *g, int life);
/* Its life after the roar */
int pe_g2_roared(PeG2 *g, int life);
/* Walking, what it does now: a move to start, PE_G2_BACKS or PE_G2_WALKS. Call it only while an attack may
 * start; the pause runs then. With `may` 0 it only backs off or walks. */
int pe_g2_choose(PeG2 *g, const PeG2Sees *s, int may, double (*rnd)(void));
/* Stepping back, `left` frames of its 40 to go (below 0: done): the same answers, PE_G2_BACKS to go on */
int pe_g2_backing(const PeG2 *g, const PeG2Sees *s, int left, double (*rnd)(void));
/* Threatening her, on frame `count` of the clip (`done`: its last): PE_G2_THREAT to go on, PE_G2_SWING (with
 * *feint, a swing it stops on frame 18), PE_G2_GRAB or PE_G2_WALKS. `nearing`: she comes at it, or backs into it. */
int pe_g2_threat(PeG2 *g, const PeG2Sees *s, int count, int done, int nearing, int *feint, double (*rnd)(void));
const PeG2Claw *pe_g2_claw(int move);
int pe_g2_claw_open(const PeG2Claw *c, int count);
/* An attack by `move` is over (`cut`: it gave the swing up): the pause after it */
void pe_g2_attacked(PeG2 *g, int move, int cut);
/* How far it turns a frame as it walks, with the way it goes `off` its facing */
int pe_g2_turn(const PeG2 *g, int off);

#endif
