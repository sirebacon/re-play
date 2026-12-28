/* RE2's enemy blows that RE-Play shares between its battle and its checks (pe_enemy_blows_re2.c). Kinds
 * whose blows have named clips or other shared rules live here; the rest stay in the PE1 battle's habits. */
#ifndef PE_ENEMY_BLOWS_RE2_H
#define PE_ENEMY_BLOWS_RE2_H

#include "pe_enemy_blow.h"

extern const PeBlow pe_re2_g1_blows[];   /* G's first form (EM30) */
extern const PeBlow pe_re2_g1_die_blow;  /* G's first form dying swipe (EM30.C Em30_die00) */
extern const PeBlow pe_re2_g2_blows[];   /* G's second form (EM31) */
extern const PeBlow pe_re2_g3_blows[];   /* G's third form (EM33) */
extern const PeBlow pe_re2_g4_blows[];   /* G's fourth form (EM34), changed */
extern const PeBlow pe_re2_g4_upright_blows[];   /* before that */

/* EM30.C Em30_die00: the final swipe takes over from move 4 at frame 46. */
typedef struct { int move, frame; } PeG1Death;
void pe_g1_death_begin(PeG1Death *d, int same_way);
int pe_g1_death_step(PeG1Death *d);

/* EM28.C Em28_Damage: weapon pressure on the arm and the recovery sequence. */
typedef struct { int arm, move, wait, follow; } PeAdultReaction;
int pe_adult_reaction(PeAdultReaction *r, int weapon, int bearing);
int pe_adult_recover(PeAdultReaction *r, int clip_done);

#endif
