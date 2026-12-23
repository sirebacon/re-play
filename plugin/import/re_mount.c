/* Which enemy rides on another's body (RE2's G arms on G's last form), for the battle (pe_re_battle.c).
 * In the game this was a move hint of RE2's reader; the reader is in the add-on now, and only RE-Play
 * plays it, so the rule is here. EM37.C EM_MAIN: with its Type's low bits 0, arm n (G.pEnemy[3 + n],
 * the n + 1st after G's in the room) stands where G's part 2 puts its seat. */
#include <string.h>

int pe_imp_enemy_mount_seat(const char *game, unsigned rider_kind, unsigned behaviour, int rider_slot,
                            unsigned parent_kind, int parent_slot) {
    enum { RIDER = 0x37, PARENT = 0x36, TYPE_MASK = 0xFFF, TYPE = 0, SEATS = 4 };
    const int seat = rider_slot - parent_slot - 1;
    if (!game || strcmp(game, "re2") || rider_kind != RIDER || parent_kind != PARENT || (behaviour & TYPE_MASK) != TYPE)
        return -1;
    return seat >= 0 && seat < SEATS ? seat : -1;
}
