#include "pe_enemy_dog_init_re2.h"

/* EM20.C Em20_Init: type 7 seeds its pacing, then falls through to type 8's initial pose. */
void pe_re2_dog_init_kennel(unsigned type, unsigned frame, unsigned count, uint8_t *move, uint8_t *at, uint8_t *timer) {
    *move = 0;
    *at = 0;
    *timer = 0;
    if (type == 7) {
        *move = 11;
        *at = frame & 31;
        *timer = (count & 3) + 1;
    }
}
