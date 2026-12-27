#include "pe_enemy_licker2_death_re2.h"

/* EM24.C Em24_Die, Em24_die_ck */
void pe_re2_licker2_death_begin(PeRe2LickerDeath *death, int facing, int player, int offset) {
    pe_re2_licker_death_begin(death, facing, player, offset);
    death->move -= 8;
}
