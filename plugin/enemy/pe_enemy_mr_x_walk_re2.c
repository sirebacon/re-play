#include "pe_enemy_mr_x_walk_re2.h"

/* EM2A.C Em2a_walk and Em2a_walkf. The return threshold is lower than either starting threshold. */
int pe_re2_mr_x_walk_step(PeRe2MrXWalk *walk, int type, int distance) {
    const int limit = (type & 0x300) == 0x100 ? 0x1965 : 0x157D;
    const int move = distance >= (walk->move == 8 ? 0xED8 : limit) ? 8 : 1;
    if (move != walk->move) {
        walk->move = move;
        walk->frame = 0;
        walk->contact = 0;
    }
    return move == 1 ? 0x30 : 0x20;
}


/* Em2a_walk, Em2a_walkf and EM2A_SUB.C Sca_escape. Both timers keep counting
 * after a brief contact once they have reached 16. */
int pe_re2_mr_x_escape(PeRe2MrXWalk *walk, int touching, int side, int facing, int centre) {
    if (touching) {
        const int error = ((side << 10) + 0x800 - facing + 0x50) & 0xFFF;
        if (error < 0xA0) walk->contact++;
        else if (walk->contact < 0x10) walk->contact = 0;
    }
    if (walk->contact <= 60) return 0;
    if (walk->contact > (walk->move == 1 ? 92 : 48)) walk->contact = 0;
    const int toward = (centre - facing) & 0xFFF;
    return toward && toward <= 0x800 ? -0x20 : 0x20;
}
