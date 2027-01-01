#ifndef PE_ENEMY_FLINCH_ODDS_H
#define PE_ENEMY_FLINCH_ODDS_H
/* Whether a hit an enemy lives through makes it flinch, for games whose enemies don't flinch at every hit. Game-neutral:
 * a game gives its numbers by weapon, in its own weapon numbering (0 to PE_FLINCH_WEAPONS - 1).
 *
 * By odds: one hit in n flinches, n by weapon (0 never). Drawn at random each hit, or (`bag`) one in each run of n hits,
 * at a place drawn as the run starts. After a flinch it may rest: it doesn't flinch again for `rest` frames and up to
 * `rest_more` more, drawn.
 *
 * By tally: each hit adds by weapon; at `need` it flinches and the tally starts again. The tally falls by one every
 * `decay` frames. Under a mark of its life (`low`) it may add by another table; with `low_force`, the first hit under
 * it counts as 50; with `low_stops`, after that first hit under it, hits count no more. */

enum { PE_FLINCH_WEAPONS = 20, PE_FLINCH_ODDS_MOST = 8 };

typedef struct {
    const unsigned char *odds;       /* by weapon: one hit in that many flinches, 0 never */
    int bag;
    int rest, rest_more;
} PeFlinchOddsRule;
typedef struct {
    unsigned char left[PE_FLINCH_ODDS_MOST + 1], at[PE_FLINCH_ODDS_MOST + 1];    /* each run of n: hits left, the one that flinches */
    int rest;
} PeFlinchOdds;
/* A hit by `weapon`: 1 when it flinches. `rnd` gives 0 to below 1. */
int pe_flinch_odds_hit(const PeFlinchOddsRule *rule, PeFlinchOdds *s, int weapon, double (*rnd)(void));
void pe_flinch_odds_frame(PeFlinchOdds *s);

typedef struct {
    const unsigned char *add, *add_low;      /* by weapon, from weapon 1 (add[0] is weapon 1's) */
    int need, decay, low_force, low_stops;
} PeFlinchTallyRule;
typedef struct { int count, timer, low_done; } PeFlinchTally;
/* A hit by `weapon` (1 to PE_FLINCH_WEAPONS - 2), `low`: its life is under the rule's mark. `held`: the hit counts but
 * it can't flinch now. 1 when it flinches. */
int pe_flinch_tally_hit(const PeFlinchTallyRule *rule, PeFlinchTally *t, int weapon, int low, int held);
void pe_flinch_tally_frame(const PeFlinchTallyRule *rule, PeFlinchTally *t);

#endif
