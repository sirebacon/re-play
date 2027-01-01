/* See pe_enemy_g5_re2.h */
#include "pe_enemy_g5_re2.h"

int pe_g5_finishes_first(int lunges, int backs_off, int reels) { return lunges || backs_off || reels; }

int pe_g5_dying_bursts(int frame, PeG5Burst out[PE_G5_BURSTS_MOST]) {
    if (!(frame & 7)) {
        out[0] = (PeG5Burst){0, {0, 0}}, out[1] = (PeG5Burst){4, {0, 0}}, out[2] = (PeG5Burst){5, {0, 0}};
        return 3;
    }
    if ((frame & 7) == 4) {
        out[0] = (PeG5Burst){6, {0, 0}}, out[1] = (PeG5Burst){1, {1200, 400}};
        return 2;
    }
    return 0;
}
