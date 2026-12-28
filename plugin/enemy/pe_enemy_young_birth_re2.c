#include "pe_enemy_young_birth_re2.h"

/* EM28.C Em28_mv06: the first call is unconditional, then the two checks use the live count. */
int pe_re2_young_call(int age, int count, int facing, int (*rnd)(void), int *direction) {
    if (age && (count >= 5 || (age != 20 && age != 30))) return 0;
    if (age == 30 && !(rnd() & 1)) return 0;
    const int bias = age == 0 ? 0x80 : age == 20 ? 0x880 : 0x480;
    *direction = (facing + bias - rnd()) & 0xFFF;
    return 1;
}

/* EM27.C Em27_Init, type 2. */
void pe_re2_young_birth_begin(PeRe2YoungBirth *birth) {
    *birth = (PeRe2YoungBirth){.size = 0x800, .shade = 0xC0, .move = 12, .hidden = 0x3F2};
}

/* Em27_mv06: the attachment timer is tested before decrementing, including its zero frame. */
PeYoungMotion pe_re2_young_birth_step(PeRe2YoungBirth *b, int height, int crushed, int (*rnd)(void)) {
    PeYoungMotion m = {.sound = -1};
    if (b->phase == PE_YOUNG_ATTACHED) {
        const int x = 30 + 5 * b->age;
        m.offset[0] = x;
        m.offset[1] = x / 5 + 60;
        m.offset[2] = 0x40 - (rnd() & 0x7F);
        if (!b->age) m.sound = 7;
        if (b->age == 30) b->hidden &= ~2u;
        b->height = height;
        if (++b->age == 91) b->phase = PE_YOUNG_FALLING;
        return m;
    }
    if (b->phase == PE_YOUNG_FALLING) {
        if (!b->velocity) m.sound = 7;
        b->hidden = 0;
        b->height -= b->velocity;
        b->velocity += 30;
        if (b->height < 0) {
            b->height = 0;
            b->phase = PE_YOUNG_GROWING;
        }
        return m;
    }
    if (b->phase != PE_YOUNG_GROWING) return m;
    if (b->move == 12) {
        b->timer = 120 + (rnd() & 31);
        b->move = 11;
        b->age = 0;
        m.sound = 5;
    }
    b->size += 18 + (b->age++ & 1 ? -30 : 30);
    if (b->size > 0x1000) b->size = 0x1000;
    if (b->timer == 60) b->move = 9;
    if ((b->timer & 63) && !(rnd() & 31)) m.sound = 5;
    m.dx = 16 - (rnd() & 31);
    m.dz = 16 - (rnd() & 31);
    m.turn = 128 - rnd();
    if (b->timer < 90) --b->shade;
    if (!b->timer--) b->phase = PE_YOUNG_READY;
    if (crushed) b->phase = PE_YOUNG_CRUSHED;
    return m;
}
