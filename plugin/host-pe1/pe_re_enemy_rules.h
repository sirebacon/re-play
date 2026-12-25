#ifndef PE_RE_ENEMY_RULES_H
#define PE_RE_ENEMY_RULES_H
/* RE2's enemies fight by RE2's rules, through the game's enemy_control service (pe_re_enemy_rules.c). */
#include "pe_re_mount.h"
#include "re_play_api.h"

/* In init: 0, or -1 (the game has no enemy_control, or no room for another controller). */
int pe_re_enemy_rules_install(void);
/* The room battle about to start (the director): the placements it stands in for, and the scripted
 * boss's finish (PE_RE_BOSS_*). */
void pe_re_enemy_rules_battle(const PeReRoomEvent *room, int boss_effect);
/* The last battle's boss went up with the alligator's gas canister */
int pe_re_enemy_rules_canister_detonated(void);
/* Each battle frame of a fight she can't run from: its standing foes answer Run as PE's own bosses do
 * ("can't escape") */
void pe_re_enemy_rules_no_running(void);
#endif
