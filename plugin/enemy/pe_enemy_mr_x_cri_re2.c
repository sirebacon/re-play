#include "pe_enemy_mr_x_cri_re2.h"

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
