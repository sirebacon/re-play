#include "pe_enemy_mr_x_walk_re2.h"

/* EM2A.C Em2a_walk and Em2a_walkf. The return threshold is lower than either starting threshold. */
int pe_re2_mr_x_walk_step(PeRe2MrXWalk *walk, int type, int distance) {
    const int limit = (type & 0x300) == 0x100 ? 0x1965 : 0x157D;
    const int move = distance >= (walk->move == 8 ? 0xED8 : limit) ? 8 : 1;
    if (move != walk->move) {
        walk->move = move;
        walk->frame = 0;
    }
    return move == 1 ? 0x30 : 0x20;
}

