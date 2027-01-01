/* See pe_enemy_flinch_odds.h */
#include "pe_enemy_flinch_odds.h"

int pe_flinch_odds_hit(const PeFlinchOddsRule *rule, PeFlinchOdds *s, int weapon, double (*rnd)(void)) {
    if (!rule->odds || weapon < 0 || weapon >= PE_FLINCH_WEAPONS) return 0;
    const int n = rule->odds[weapon];
    if (!n || n > PE_FLINCH_ODDS_MOST) return 0;
    if (s->rest > 0) return 0;
    int flinches;
    if (rule->bag) {
        if (!s->left[n]) s->left[n] = (unsigned char)n, s->at[n] = (unsigned char)(rnd() * n);
        flinches = n - s->left[n] == s->at[n];
        s->left[n]--;
    } else {
        flinches = (int)(rnd() * n) == 0;
    }
    if (flinches && (rule->rest || rule->rest_more)) s->rest = rule->rest + (int)(rnd() * (rule->rest_more + 1));
    return flinches;
}

void pe_flinch_odds_frame(PeFlinchOdds *s) {
    if (s->rest > 0) s->rest--;
}

int pe_flinch_tally_hit(const PeFlinchTallyRule *rule, PeFlinchTally *t, int weapon, int low, int held) {
    if (low && rule->low_stops && t->low_done) return 0;
    const unsigned char *add = low && rule->add_low ? rule->add_low : rule->add;
    if (low && rule->low_force && !t->low_done) t->low_done = 1, t->count = 50;
    t->count += add && weapon >= 1 && weapon <= PE_FLINCH_WEAPONS - 2 ? add[weapon - 1] : 0;
    if (t->timer <= 0) t->timer = rule->decay;
    if (t->count < rule->need || held) return 0;
    t->count = 0;
    return 1;
}

void pe_flinch_tally_frame(const PeFlinchTallyRule *rule, PeFlinchTally *t) {
    if (!rule->decay || !t->count) return;
    if (--t->timer <= 0) t->count--, t->timer = rule->decay;
}
