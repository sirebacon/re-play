#include <assert.h>
#include "pe_enemy_licker_death_re2.h"

int main(void) {
    /* Em22_Die, Em22_die_ck, Em22_die_f, Em22_die_b */
    PeRe2LickerDeath d;
    pe_re2_licker_death_begin(&d, 0, 0x400, -950);
    assert(d.move == 28 && !pe_re2_licker_death_step(&d, 2));
    assert(d.offset == -1000 && d.frame == 1);
    assert(!pe_re2_licker_death_step(&d, 2) && d.move == 11 && !d.frame);
    assert(pe_re2_licker_death_step(&d, 1));
    pe_re2_licker_death_begin(&d, 0, 0xC00, -125);
    assert(d.move == 29 && pe_re2_licker_death_step(&d, 1) && d.offset == -100);
    return 0;
}
