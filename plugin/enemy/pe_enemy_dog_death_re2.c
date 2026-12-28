#include "pe_enemy_dog_death_re2.h"

/* EM20.C Em20_Die_nml, Em20_Die_nml00 and Em20_Dmg_nml00 */
void pe_re2_dog_death_begin(PeRe2Dog *dog, int bearing, unsigned roll) {
    static const int scatter[] = {128, -192, -128, 192, -256, 256, 256, -256};
    dog->away = bearing + scatter[roll & 7];
    dog->spd = dog->airborne ? dog->spd >> 1 : dog->downed == 2 ? 0 : 240;
    dog->clip = PE_RE2_DOG_HURT;
}

/* Em20_Dmg_nml10, Em20_Die_nml20: land before completing the injury move. */
int pe_re2_dog_death_step(PeRe2Dog *dog, int frame, int ended, PeRe2DogStep *out) {
    *out = (PeRe2DogStep){.clip = -1, .freeze = -1, .sound = -1};
    if (dog->airborne) {
        out->ahead = dog->spd;
        out->along = dog->away;
        dog->rise -= dog->spd_y;
        dog->spd_y += 40;
        if (dog->rise > 0) {
            if (frame >= 3) out->freeze = 3;
        } else {
            dog->rise = dog->airborne = dog->spd = 0;
            out->sound = 11;
        }
        return 0;
    }
    if (dog->clip == PE_RE2_DOG_LIES) return ended;
    out->ahead = dog->spd;
    out->along = dog->away;
    if (dog->spd > 0) dog->spd -= 10;
    if (ended) dog->clip = out->clip = PE_RE2_DOG_LIES;
    return 0;
}
