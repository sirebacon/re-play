#include <assert.h>
#include "pe_enemy_young_birth_re2.h"

static int value;
static int roll(void) { return value; }

int main(void) {
    /* Em28_mv06 */
    int dir;
    value = 128;
    assert(pe_re2_young_call(0, 1, 0, roll, &dir) && dir == 0);
    assert(!pe_re2_young_call(19, 1, 0, roll, &dir));
    assert(pe_re2_young_call(20, 2, 0, roll, &dir) && dir == 0x800);
    assert(!pe_re2_young_call(30, 3, 0, roll, &dir));
    value = 1;
    assert(!pe_re2_young_call(30, 5, 0, roll, &dir));
    assert(pe_re2_young_call(30, 3, 0, roll, &dir) && dir == 0x47F);

    /* Em27_Init, Em27_mv06 */
    PeRe2YoungBirth b;
    pe_re2_young_birth_begin(&b);
    assert(b.hidden == 0x3F2 && b.size == 0x800);
    for (int i = 0; i <= 90; i++) {
        PeYoungMotion m = pe_re2_young_birth_step(&b, 60, 0, roll);
        assert(m.offset[0] == 30 + i * 5 && m.offset[1] == 66 + i && m.offset[2] == 63);
        assert(b.hidden == (i < 30 ? 0x3F2 : 0x3F0));
        assert(m.sound == (i ? -1 : 7));
    }
    assert(b.phase == PE_YOUNG_FALLING);
    for (int i = 0; i < 3; ++i) pe_re2_young_birth_step(&b, 0, 0, roll);
    assert(!b.hidden && !b.height && b.phase == PE_YOUNG_GROWING);
    for (int i = 0; i <= 121; i++) {
        PeYoungMotion m = pe_re2_young_birth_step(&b, 0, 0, roll);
        assert(m.dx == 15 && m.dz == 15 && m.turn == 127);
        assert(b.move == (i < 61 ? 11 : 9));
    }
    assert(b.phase == PE_YOUNG_READY && b.size == 4084 && b.shade == 102);
    b.phase = PE_YOUNG_GROWING;
    b.timer = 60;
    pe_re2_young_birth_step(&b, 0, 1, roll);
    assert(b.phase == PE_YOUNG_CRUSHED);
    return 0;
}
