#include "pe_enemy_licker_death_re2.h"

/* EM22.C Em22_Die, Em22_die_ck. Cdir_ck compares the two facings. */
void pe_re2_licker_death_begin(PeRe2LickerDeath *death, int facing, int player, int offset) {
    const int back = ((player - facing + 0x400) & 0xFFF) < 0x800;
    *death = (PeRe2LickerDeath){.move = back ? 29 : 28, .offset = offset};
}

/* Em22_die_f, Em22_die_b, Em24_die_f, Em24_die_b. Only a front fall plays the settling move. */
int pe_re2_licker_death_step(PeRe2LickerDeath *death, int frames) {
    const int front = death->move == 28 || death->move == 20;
    if (front && death->offset > -1000) death->offset -= 50;
    if ((death->move == 29 || death->move == 21) && death->offset < -100) death->offset += 25;
    if (++death->frame < frames) return 0;
    if (!front) return 1;
    death->move = 11;
    death->frame = 0;
    return 0;
}
