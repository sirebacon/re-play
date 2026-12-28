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
        assert(!pe_re2_young_death_step(&d, 0, &travel, &splash));
        splashes += splash;
        assert(d.move == (i <= 30 ? 9 : i <= 60 ? 10 : 11));
    }
    assert(splashes == 3 && d.width == 5126 && d.height == -24);
    assert(d.rgb[0] == 32 && d.rgb[1] == 128 && d.rgb[2] == 32);
    for (int i = 1; i <= 110; ++i) {
        assert(pe_re2_young_death_step(&d, 0, &travel, &splash) == (i == 110));
        assert(d.move == 9 && !travel && !splash);
        if (i == 30) assert(d.rgb[0] == 32 && d.rgb[1] == 128);
        if (i == 31) assert(d.rgb[0] == 15 && d.rgb[1] == 79 && d.rgb[2] == 15);
    }
    assert(!d.rgb[0] && !d.rgb[1] && !d.rgb[2]);
    pe_re2_young_death_begin(&d, 80, 12, 0);
    assert(!d.speed);
    pe_re2_young_death_begin(&d, 80, 10, 1);
    assert(d.effect == 0x5040C1C);
    pe_re2_young_death_begin(&d, 80, 11, 0);
    assert(d.effect == 0x40F0C18);
    return 0;
}
