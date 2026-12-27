#include <assert.h>
#include "pe_enemy_licker_hit_re2.h"

int main(void) {
    /* Em22_Damage, Em24_Damage, Em24_dm_flame */
    PeRe2LickerHit h = {0};
    assert(!pe_re2_licker_hit(&h, 0, 1, 0, 0, 0, 0));
    assert(pe_re2_licker_hit(&h, 0, 5, 0, 0, 4, 0) && h.move == 8);
    assert(pe_re2_licker_hit_speed(&h) == 94);
    assert(pe_re2_licker_hit(&h, 1, 10, 0, 0, 5, 0) && h.move == 8);
    for (int evolved = 0; evolved < 2; ++evolved) {
        /* Em22_mv04, Em24_mv04 */
        assert(pe_re2_licker_hit(&h, evolved, 5, 0, 0, 5, 0) && h.move == 10);
        h.frame = 3;
        assert(pe_re2_licker_hit_speed(&h) == 50);
        pe_re2_licker_hit_step(&h, 4, 2500, 0, 0);
        assert(h.move == 5);
        pe_re2_licker_hit_step(&h, 1, 2500, 0, 0);
        assert(h.move == (evolved ? 22 : 30));
        /* Em22_mv14 */
        pe_re2_licker_hit_step(&h, 1, 2199, 0, 0);
        assert(h.move == -1);
        assert(pe_re2_licker_hit(&h, evolved, 11, 0, 0x800, 5, 1) && h.move == 9);
        pe_re2_licker_hit_step(&h, 1, 3000, 0x1E0, 0);
        assert(h.move == 9);
        pe_re2_licker_hit_step(&h, 1, 3000, 0x1E0, 0);
        assert(h.move == (evolved ? 16 : 22));
        /* Em24_mv0c */
        pe_re2_licker_hit_step(&h, 1, 3000, 0x1E0, 0);
        assert(h.move == 6);
        pe_re2_licker_hit_step(&h, 1, 3000, 0x1E0, 0);
        assert(h.move == 0);
        pe_re2_licker_hit_step(&h, 1, 2499, 1, 0);
        assert(h.move == -1);
    }
    assert(pe_re2_licker_recover(2499, 0x13F, 0) == 1);
    assert(pe_re2_licker_recover(2499, 0x140, 1) == 6);
    assert(pe_re2_licker_recover(2500, -0x1E0, 0) == 30);
    assert(pe_re2_licker_recover(2500, 0x1E0, 0) == 6);
    /* Em24_mv02 */
    h.move = 2;
    pe_re2_licker_hit_step(&h, 1, 2000, 0, 0);
    assert(h.move == 4);
    for (int i = 0; i < 5; i++) pe_re2_licker_hit_step(&h, 10, 2000, 0, 0);
    assert(h.move == -1);
    /* Em22_mv0f, Em24_mv0f */
    assert(pe_re2_licker_dispatch(0, 2499, 0, 100, 0, 2, 2, 0) == 6);
    assert(pe_re2_licker_dispatch(1, 2499, 0, 100, 0, 0, 2, 0) == 9);
    assert(pe_re2_licker_dispatch(1, 2499, 0x200, 100, 0, 0, 1, 0) == 2);
    assert(pe_re2_licker_dispatch(0, 2500, 0, 100, 0, 0, 2, 0) == 10);
    assert(pe_re2_licker_dispatch(1, 2500, 0, 100, 0, 0, 2, 0) == 8);
    assert(pe_re2_licker_dispatch(1, 4500, 0, 100, 0, 0, 2, 5) == 10);
    assert(pe_re2_licker_dispatch(1, 4500, 0, 100, 0, 1, 2, 5) == 19);
    assert(pe_re2_licker_dispatch(0, 6500, 0, 100, 0, 0, 5, 0) == 20);
    assert(pe_re2_licker_dispatch(0, 10000, 0, 100, 0, 0, 0, 0) == 12);
    /* Blood_move */
    PeLickerBlood blood;
    assert(!pe_re2_licker_blood(1, 0, 0, &blood));
    assert(pe_re2_licker_blood(5, 0, 0, &blood) == 1 && blood.part == 0 && blood.local[2] == -400);
    assert(pe_re2_licker_blood(5, 1, 0, &blood) == 1 && blood.part == 7 && blood.local[0] == -300);
    assert(pe_re2_licker_blood(8, 0, 255, &blood) == 8 && blood.part == 18);
    assert(pe_re2_licker_blood(10, 0, 0, &blood) == 6 && blood.effect == 0x5041800);
    return 0;
}
