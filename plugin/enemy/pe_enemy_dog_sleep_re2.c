#include "pe_enemy_dog_sleep_re2.h"

/* EM20.C Em20_Move_sleep, Em20_Mv_sleep00, Em20_Mv_sleep10, Em20_Mv_sleep20, Em20_Mv_sleep30 */
int pe_re2_dog_sleep_step(uint8_t *step, uint8_t *timer, int near, int heard, uint8_t *first, int ended, unsigned roll) {
    static const uint8_t delay[] = {15, 30, 45, 60, 60, 45, 30, 15};
    static const uint8_t wait[] = {10, 20, 30, 20, 30, 20, 10, 20};
    switch (*step) {
    case PE_DOG_ASLEEP:
        if (near) *step = PE_DOG_WAKING;
        else if (heard && !*first) {
            *first = 1;
            *step = PE_DOG_WAKING;
        } else if (heard) {
            *timer = delay[roll & 7];
            *step = PE_DOG_DELAY;
        }
        break;
    case PE_DOG_DELAY:
        if (!--*timer) *step = PE_DOG_WAKING;
        break;
    case PE_DOG_WAKING:
        if (ended) {
            *step = PE_DOG_LOOKING;
            *timer = wait[roll & 7];
        }
        return 8;
    case PE_DOG_LOOKING:
        return --*timer ? 0 : -1;
    }
    return *step == PE_DOG_WAKING ? 8 : 6;
}
