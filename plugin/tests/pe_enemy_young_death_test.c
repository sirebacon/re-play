#include <assert.h>
#include "pe_enemy_young_death_re2.h"

int main(void) {
    /* Em27_Die, Em27_die00 */
    PeYoungDeath d;
    int travel, splash;
    pe_re2_young_death_begin(&d, 80, 2, 0);
    for (int i = 0; i < 4; ++i) assert(!pe_re2_young_death_step(&d, 0, &travel, &splash));
    assert(d.shrinking && travel == 20 && d.move == 9);
    int splashes = 0;
    for (int i = 1; i <= 103; ++i) {
        assert(pe_re2_young_death_step(&d, 0, &travel, &splash) == (i == 103));
        splashes += splash;
        assert(d.move == (i <= 30 ? 9 : i <= 60 ? 10 : 11));
    }
    assert(splashes == 3 && d.width == 5126 && d.height == -24);
    pe_re2_young_death_begin(&d, 80, 12, 0);
    assert(!d.speed);
    pe_re2_young_death_begin(&d, 80, 10, 1);
    assert(d.effect == 0x5040C1C);
    pe_re2_young_death_begin(&d, 80, 11, 0);
    assert(d.effect == 0x40F0C18);
    return 0;
}
