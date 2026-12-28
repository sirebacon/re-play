#include <assert.h>
#include "pe_enemy_dog_init_re2.h"

int main(void) {
    /* Em20_Init */
    uint8_t move, at, timer;
    pe_re2_dog_init_kennel(7, 63, 7, &move, &at, &timer);
    assert(move == 11 && at == 31 && timer == 4);
    pe_re2_dog_init_kennel(8, 63, 7, &move, &at, &timer);
    assert(!move && !at && !timer);
    return 0;
}
