#ifndef PE_RE_ENEMY_RULES_H
#define PE_RE_ENEMY_RULES_H
/* RE2's enemies fight by RE2's rules, through the game's enemy_control service (pe_re_enemy_rules.c). */
#include "re_play_api.h"

/* In init: 0, or -1 (the game has no enemy_control, or no room for another controller). */
int pe_re_enemy_rules_install(void);
/* The room battle about to start (the director): the placements it stands in for, and the scripted
 * boss's finish (PE_RE_BOSS_*). */
void pe_re_enemy_rules_battle(const PeReRoomEvent *room, int boss_effect);
/* The last battle's boss went up with the alligator's gas canister */
int pe_re_enemy_rules_canister_detonated(void);

/* An enemy RE2 keeps on another one's body (its G arms on G's last form): the seat a `rider` placement
 * (its kind, behaviour word and room slot) takes on a `parent` placement, or -1 when it doesn't ride on
 * that one. Seat n is the rider n + 1 places after its parent in the room's list. */
typedef struct {
    unsigned rider, parent, type_mask, type;
    int part, seats, unhurt;
    int seat[4][3];               /* RE2 model units, in the parent part's own axes */
} PeReMount;
const PeReMount *pe_re_mount_of(unsigned rider_kind);
int pe_re_mount_seat(const char *game, unsigned rider_kind, unsigned behaviour, int rider_slot, unsigned parent_kind,
                     int parent_slot);
#endif
