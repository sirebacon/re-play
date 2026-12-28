#ifndef PE_ENEMY_DOG_DEATH_RE2_H
#define PE_ENEMY_DOG_DEATH_RE2_H
#include "pe_enemy_dog_re2.h"

void pe_re2_dog_death_begin(PeRe2Dog *dog, int bearing, unsigned roll);
/* Returns 1 after the final pose. */
int pe_re2_dog_death_step(PeRe2Dog *dog, int frame, int ended, PeRe2DogStep *out);
#endif
