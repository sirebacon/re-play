#ifndef PE_ENEMY_DOG_INIT_RE2_H
#define PE_ENEMY_DOG_INIT_RE2_H
#include <stdint.h>

/* Initial pose and pacing count for the two kennel types. */
void pe_re2_dog_init_kennel(unsigned type, unsigned frame, unsigned count, uint8_t *move, uint8_t *at, uint8_t *timer);
#endif
