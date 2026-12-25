/* Resident Evil 2's moth larvae (EM3B) in a battle: how they crawl and spit, frame by frame. RE-Play's own
 * code, written to the behaviour of EM3B.C (a reference only). The host turns the body, moves it along its
 * facing, plays the clips and starts the spit.
 *
 * Those lying about the moth's room (Type 0x2008) only crawl round in circles and never do anything to the
 * player. The ones the nest drops (Type 0x6001) crawl to her and spit, one of them at a time: the spit is an
 * effect (Esp 0x2B) that shakes the pad near her and takes no life. Units are RE2's, frames 30 a second. */
#ifndef PE_ENEMY_LARVA_RE2_H
#define PE_ENEMY_LARVA_RE2_H

#define PE_RE2_LARVA_SPIT 0x2B001000u     /* the spit: Esp_call's bit, from its body part PE_RE2_LARVA_MOUTH */
#define PE_RE2_LARVA_MOUTH 2

enum { PE_RE2_LARVA_KEEP, PE_RE2_LARVA_CRAWLS, PE_RE2_LARVA_REARS };   /* the clip to start: moves 0 and 1 */

typedef struct {
    int begun, circles;
    int turn_in;            /* frames before it looks where she is again */
    int rest;               /* frames before it may spit again; it crawls away from her meanwhile */
    int rears, settles;     /* frames left reared up; and coming back down */
    int side, circle_left;  /* a circling one's turn, and how much of its circle is left */
} PeRe2Larva;

typedef struct {
    int dist, bearing;      /* the player's distance, and how far off its facing she is (4096 a turn, signed) */
    int may;                /* it may spit now: no other larva is at it, and the battle lets it */
} PeRe2LarvaView;

typedef struct {
    int turn, ahead;        /* this frame's turn, then its step along its facing */
    int clip;               /* PE_RE2_LARVA_*: a clip to start */
    int spits;              /* the spit leaves its mouth this frame */
} PeRe2LarvaStep;

/* `type` its room placement's Type */
void pe_re2_larva_begin(PeRe2Larva *l, unsigned type);
/* One frame. `rnd` gives RE2's random byte, 0 to 255. */
PeRe2LarvaStep pe_re2_larva_step(PeRe2Larva *l, const PeRe2LarvaView *v, int (*rnd)(void));
/* It has the room's one turn to spit (Room_enemy_flg 0x10), from rearing up until its rest is over */
static inline int pe_re2_larva_has_turn(const PeRe2Larva *l) { return l->rest > 0; }

/* RE2's Goto00_ck: a turn of `step` toward `bearing`, 0 once she is within it */
int pe_re2_goto(int bearing, int step);

#endif
