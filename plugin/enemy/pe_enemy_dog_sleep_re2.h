#ifndef PE_ENEMY_DOG_SLEEP_RE2_H
#define PE_ENEMY_DOG_SLEEP_RE2_H
#include <stdint.h>

enum { PE_DOG_ASLEEP, PE_DOG_DELAY, PE_DOG_WAKING, PE_DOG_LOOKING };
/* One tick at 30 Hz. Returns the move to play, or -1 when the dog starts following. */
int pe_re2_dog_sleep_step(uint8_t *step, uint8_t *timer, int near, int heard, uint8_t *first, int ended, unsigned roll);
#endif
