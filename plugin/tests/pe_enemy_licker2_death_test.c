#include <assert.h>
#include "pe_enemy_licker2_death_re2.h"

int main(void) {
    /* Em24_Die, Em24_die_ck, Em24_die_f, Em24_die_b */
    PeRe2LickerDeath d;
    pe_re2_licker2_death_begin(&d, 0xFFF, 0, -100);
    assert(d.move == 21 && pe_re2_licker_death_step(&d, 1));
    pe_re2_licker2_death_begin(&d, 0xFFF, 0x7FF, -100);
    assert(d.move == 20 && !pe_re2_licker_death_step(&d, 1));
    assert(d.move == 11 && pe_re2_licker_death_step(&d, 1));
    return 0;
}
