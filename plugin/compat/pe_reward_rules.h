#ifndef PE_REWARD_RULES_H
#define PE_REWARD_RULES_H
/* `reward_rules` v1: RE-Play publishes it and answers from the played game's preset; PE's rewards ask
 * it (on RE-Play's old branch of the game). The game's release doesn't ask yet, so publishing it does
 * nothing until it does. */
#include <stdint.h>
#define PE_REWARD_RULES_SERVICE "reward_rules"
#define PE_REWARD_RULES_SERVICE_VERSION 1
typedef struct PeRewardRulesApi {
    uint32_t struct_size;
    int (*battle_extras)(void);         /* 0: no extra battle Junk and no rare cascade this battle */
    int (*supply_shop)(void);           /* 0: Requisition is hidden and refuses */
} PeRewardRulesApi;
#endif
