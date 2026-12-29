#ifndef PE_RE_BATTLE_TALLY_H
#define PE_RE_BATTLE_TALLY_H
/* How a battle came out, from what the host's battle shows each frame. When she runs, the host clears its enemies
 * away before the battle closes: from there an enemy that is gone wasn't beaten, and the fight wasn't won. */
typedef struct {
    int saw;                   /* the enemies were up: before that, none alive means nothing */
    int live;                  /* the ones still standing */
    int fled;                  /* she is running, or ran */
} PeReBattleTally;
void pe_re_battle_tally(PeReBattleTally *, int live, int running);
/* won: the enemies were up, none is left standing, and she didn't run. A battle that closed before its
 * enemies were ever up beat nobody. */
int pe_re_battle_tally_won(const PeReBattleTally *);
#endif
