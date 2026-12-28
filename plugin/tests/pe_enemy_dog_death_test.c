#include <assert.h>
#include "pe_enemy_dog_death_re2.h"

int main(void) {
    /* Em20_Die_nml, Em20_Die_nml00, Em20_Die_nml20, Em20_Dmg_nml10 */
    PeRe2Dog dog = {0};
    PeRe2DogStep step;
    pe_re2_dog_death_begin(&dog, 0x100, 1);
    assert(dog.clip == 17 && dog.away == 64);
    for (int i = 0; i < 13; ++i) {
        assert(!pe_re2_dog_death_step(&dog, i, i == 12, &step));
        assert(step.ahead == 240 - i * 10);
    }
    assert(step.clip == 18 && pe_re2_dog_death_step(&dog, 8, 1, &step));
    dog = (PeRe2Dog){.airborne = 1, .rise = 100, .spd = 280, .spd_y = 40};
    pe_re2_dog_death_begin(&dog, 0, 0);
    assert(!pe_re2_dog_death_step(&dog, 3, 0, &step));
    assert(step.freeze == 3 && step.ahead == 140 && dog.rise == 60);
    assert(!pe_re2_dog_death_step(&dog, 3, 0, &step));
    assert(!dog.rise && !dog.airborne && step.sound == 11);
    assert(!pe_re2_dog_death_step(&dog, 12, 1, &step) && step.clip == 18);
    assert(pe_re2_dog_death_step(&dog, 8, 1, &step));
    dog = (PeRe2Dog){.downed = 2};
    pe_re2_dog_death_begin(&dog, 0, 0);
    assert(!dog.spd);
    return 0;
}
