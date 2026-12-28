#include "pe_enemy_young_death_re2.h"

/* EM27.C Em27_Die, Em27_die00: the weapon selects an effect and whether it slides. */
void pe_re2_young_death_begin(PeYoungDeath *d, int speed, int weapon, unsigned roll) {
    *d = (PeYoungDeath){.move = 9, .speed = weapon == 12 ? 0 : speed, .width = 4096, .height = 4096, .rgb = {128, 128, 128}};
    if (weapon == 9 || weapon == 10 || weapon == 16 || weapon == 17) d->effect = 0x5040000;
    if (weapon == 11 || weapon == 14) d->effect = 0x40F0000;
    if (d->effect) d->effect |= (roll << 2) + 0xC18;
}

int pe_re2_young_death_step(PeYoungDeath *d, unsigned roll, int *travel, int *splash) {
    *travel = *splash = 0;
    /* EM27.C Em27_Dead: hold move 9 for 30 frames, then dim the ten parts to black. */
    if (d->height < 0) {
        if (++d->dead_frames == 1) d->move = 9;
        if (d->dead_frames == 31) {
            d->rgb[0] -= 16;
            d->rgb[1] -= 48;
            d->rgb[2] -= 16;
        }
        if (d->dead_frames >= 31) {
            if (d->rgb[0]) {
                --d->rgb[0];
                --d->rgb[2];
            }
            if (d->rgb[1]) --d->rgb[1];
        }
        return !d->rgb[0] && !d->rgb[1] && !d->rgb[2];
    }
    if (!d->shrinking) {
        *travel = d->speed;
        d->speed -= d->age++ * 20;
        if (d->speed < 0) {
            d->shrinking = 1;
            d->age = roll & 7;
        }
        return 0;
    }
    if (d->age == 30 || d->age == 60) ++d->move;
    *splash = !(++d->age & 31) && !d->effect;
    d->width += 10;
    d->height -= 40;
    if (d->rgb[0] > 32) {
        --d->rgb[0];
        --d->rgb[2];
    }
    return 0;
}
