#include "pe_re_battle_tally.h"

void pe_re_battle_tally(PeReBattleTally *t, int live, int running) {
    if (running) t->fled = 1;
    if (t->fled) return;                                   /* those she ran from are the ones last seen standing */
    if (live) t->saw = 1;
    if (t->saw) t->live = live;
}

int pe_re_battle_tally_won(const PeReBattleTally *t) {
    return t->saw && !t->live && !t->fled;
}
