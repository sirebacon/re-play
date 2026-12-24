#ifndef PE_RE_REWARDS_H
#define PE_RE_REWARDS_H
/* What a finished run wins: items for the next new games, and scenarios it opens. A game supplies its own rules
 * (PeReGamePack.rewards) and numbers both in bits of its own. Shared code keeps them between runs, in a small
 * file for each game beside the option settings, and hands them to every new game. No host code. */
#include <stdint.h>

#include "pe_re_rules.h"
#include "pe_re_run.h"

typedef struct PeReRewards {
    uint32_t items, unlocked;
} PeReRewards;

typedef struct PeReRewardRules {
    /* A run just ended. `counted`: RE-Play counted it from its start, so it can win something. Adds to `kept`
     * what it won and what it already had; `won` gets only what is new to it. */
    void (*finish)(const PeReProgress *p, const PeReRunScore *score, int counted, PeReRewards *kept, PeReRewards *won);
    /* a new game, once its kit is given */
    void (*new_game)(PeReProgress *p, const PeReRewards *kept);
    uint32_t extra_scenario;                    /* in `unlocked`: the pack's extra scenario can be played */
    const char *extra_label;                    /* its name on the title, in capitals */
} PeReRewardRules;

enum { PE_RE_REWARDS_BYTES = 13 };
void pe_re_rewards_encode(const PeReRewards *r, uint8_t out[PE_RE_REWARDS_BYTES]);
/* 0, or -1 when they aren't rewards (`r` is then none). */
int pe_re_rewards_decode(const uint8_t *bytes, unsigned n, PeReRewards *r);

#endif
