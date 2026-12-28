#ifndef PE_ENEMY_YOUNG_DEATH_RE2_H
#define PE_ENEMY_YOUNG_DEATH_RE2_H
#include <stdint.h>
typedef struct {
    int speed, age, shrinking, move, width, height;
    unsigned effect;
    int dead_frames;
    uint8_t rgb[3];
} PeYoungDeath;

void pe_re2_young_death_begin(PeYoungDeath *d, int speed, int weapon, unsigned roll);
int pe_re2_young_death_step(PeYoungDeath *d, unsigned roll, int *travel, int *splash);
#endif
