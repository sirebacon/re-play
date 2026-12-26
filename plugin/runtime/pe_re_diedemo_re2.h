#ifndef PE_RE_DIEDEMO_RE2_H
#define PE_RE_DIEDEMO_RE2_H
/* RE2's deaths (DIEDEMO.C, DIESPR.C), for its pack. */
#include "pe_re_diedemo.h"

extern const PeReDeathRules pe_re2_death_rules;

/* Its YOU DIED (DIESPR.C): a sheet of 16 x 16 pieces that drops in, trembles, runs, then ripples away; with `blood`
 * three splashes land behind it first. Steps by one frame into `out`. */
void *pe_re2_die_card_new(int blood);
void pe_re2_die_card_step(void *card, PeReDieCard *out);

#endif
