#include <assert.h>
#include "pe_enemy_licker_escape_re2.h"

int main(void) {
    /* Em24_Wall_escape */
    PeRe2RoomCollision room = {.count = 1};
    room.entries[0] = (PeRe2Collider){2000, -5000, 3000, 5000, 0, 4 << 6, 0xF, 0x8400, 1};
    const int pos[3] = {0, 0, 0};
    int contact = 0, turn = 0;
    for (int i = 0; i < 20; ++i) assert(!pe_re2_licker_escape(&room, 0, pos, 0, 1, &contact, &turn));
    assert(pe_re2_licker_escape(&room, 0, pos, 0, 1, &contact, &turn) == -50);
    assert(pe_re2_licker_escape(&room, 0, pos, 0x100, 1, &contact, &turn) == -50);
    assert(!pe_re2_licker_escape(&room, 0, pos, 0, 0, &contact, &turn) && !contact);
    return 0;
}
