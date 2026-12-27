#include "pe_enemy_mr_x_cri_re2.h"
#include <math.h>

/* EM2A.C Em2a_cri: seven frames of the grab, then swing from frame nine and hold the pose. */
void pe_re2_mr_x_cri_step(PeRe2MrXCri *cri, int age, int ended) {
    if (age < 7) {
        cri->move = 2;
        cri->frame = age;
    } else if (age == 7) {
        cri->move = 12;
        cri->frame = 9;
    } else if (cri->move == 12 && (ended || cri->frame == 0x3E)) {
        cri->move = 13;
        cri->frame = 0;
    } else if (!ended) {
        cri->frame++;
        if (cri->move == 13 && cri->frame == 0x95) cri->frame = 0x74;
    }
}

/* Em2a_cri, EM_SUB2.C Approach: rotate the offset into the room, then step toward it. */
void pe_re2_mr_x_cri_position(int move, int facing, int player, const int origin[3], int at[3], int *height) {
    const int front = ((player - facing + 0x400) & 0xFFF) < 0x800;
    if (!front) {
        const int target = at[1] + 0x82;
        *height += *height < target ? 1 : *height > target ? -1 : 0;
    }
    if (move == 13) return;
    const double angle = facing * acos(-1.0) / 2048;
    const int x = front ? 0x640 : 0x7D0, z = front ? 0x12C : 0x10E;
    const int dx = origin[0] + (int)lround(x * cos(angle) + z * sin(angle)) - at[0];
    const int dz = origin[2] + (int)lround(z * cos(angle) - x * sin(angle)) - at[2];
    const int step = move == 2 ? 0x12C : 0xFA;
    const double distance = hypot(dx, dz);
    if (distance <= step) {
        at[0] += dx;
        at[2] += dz;
    } else {
        at[0] += (int)lround(dx * step / distance);
        at[2] += (int)lround(dz * step / distance);
    }
    if (move == 2) *height += 25;
}
