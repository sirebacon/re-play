#ifndef PE_RE_DEATH_PE1_H
#define PE_RE_DEATH_PE1_H
/* The game's own death scene in a battle, in place of PE's Game Over: while PE asks whether the defeat waits. */
#include "re_play_api.h"

typedef struct {
    const PeRePlayerState *state;       /* how she died, as the game was told */
    int foe;                            /* the killer's battle index, -1 none */
    int foe_facing;
    double foe_at[3];                   /* where it stands (host units) */
    int (*part)(int foe, int part, double out[3]);  /* where a part of a foe is (host units): 0, or -1 */
    const PeReEnemyPlacement *room;     /* the room's enemies */
    int room_count;
} PeReDeathIn;

/* One frame: 1 while the scene goes on or once it has ended the battle, 0: the game has none, PE's own goes on */
int pe_re_death_step(const PeReDeathIn *in);
int pe_re_death_on(void);
int pe_re_death_stands(void);           /* nothing moves this frame */
int pe_re_death_hides(int slot, double dist);   /* 1: it leaves out that room enemy, `dist` room units from her */
void pe_re_death_reset(void);
void pe_re_death_bars_begin(void);      /* as a battle frame starts, and once PE has drawn its bars */
void pe_re_death_bars_end(void);

#endif
