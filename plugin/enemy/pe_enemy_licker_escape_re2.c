#include "pe_enemy_licker_escape_re2.h"

/* Em22_mv14, Em24_mv14, Em24_Wall_escape: after twenty consecutive contacts, turn away. */
int pe_re2_licker_escape(const PeRe2RoomCollision *room, int floor, const int pos[3], int facing, int touching, int *contact, int *turn) {
    if (!touching) {
        *contact = 0;
        return 0;
    }
    if (++*contact <= 20) return 0;
    if (*contact == 21) *turn = 0;
    return pe_re2_licker_turns_away(room, floor, pos, facing, 50, turn);
}
