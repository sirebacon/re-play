#include <assert.h>
#include "pe_enemy_dog_sleep_re2.h"

int main(void) {
    /* Em20_Move_sleep, Em20_Mv_sleep00, Em20_Mv_sleep10, Em20_Mv_sleep20, Em20_Mv_sleep30 */
    uint8_t step = 0, timer = 0, first = 0;
    assert(pe_re2_dog_sleep_step(&step, &timer, 0, 0, &first, 0, 0) == 6);
    assert(pe_re2_dog_sleep_step(&step, &timer, 1, 0, &first, 0, 0) == 8 && !first);
    step = 0;
    assert(pe_re2_dog_sleep_step(&step, &timer, 0, 1, &first, 0, 0) == 8 && first);
    step = 0;
    assert(pe_re2_dog_sleep_step(&step, &timer, 0, 1, &first, 0, 3) == 6 && timer == 60);
    for (int i = 0; i < 59; ++i) assert(pe_re2_dog_sleep_step(&step, &timer, 1, 0, &first, 0, 0) == 6);
    assert(pe_re2_dog_sleep_step(&step, &timer, 0, 0, &first, 0, 0) == 8);
    assert(pe_re2_dog_sleep_step(&step, &timer, 0, 0, &first, 1, 2) == 8 && timer == 30);
    for (int i = 0; i < 29; ++i) assert(pe_re2_dog_sleep_step(&step, &timer, 0, 0, &first, 0, 0) == 0);
    assert(pe_re2_dog_sleep_step(&step, &timer, 0, 0, &first, 0, 0) == -1);
    return 0;
}
