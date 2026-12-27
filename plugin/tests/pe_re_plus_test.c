/* The points bought for the weapons (pe_re_plus.h): off the host's gun and back on, and the bytes kept beside the save. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "pe_re_plus.h"

int main(void) {
    static PeReProgress p, q;
    const int16_t base[3] = {0, 0, 1}, now[3] = {12, 0, 4}, sold[3] = {0, 0, 0};
    PeReOwnedWeapon *w = &p.weapons[1];
    w->item = 0x02;
    pe_re_plus_take(w->plus, now, base);
    assert(w->plus[0] == 12 && !w->plus[1] && w->plus[2] == 3);              /* what such a gun has anyway isn't bought */
    int16_t fresh[3] = {0, 0, 1};
    pe_re_plus_put(w->plus, fresh);
    assert(!memcmp(fresh, now, sizeof now));
    int16_t full[3] = {995, 0, 0};
    pe_re_plus_put(w->plus, full), assert(full[0] == PE_RE_PLUS_MAX);

    /* the bytes, for two weapons in any order of ownership */
    p.weapons[23].item = 0x1234, p.weapons[23].plus[1] = 999;
    p.melee_plus[0] = 7;
    uint8_t bytes[PE_RE_PLUS_SIZE];
    pe_re_plus_encode(&p, bytes);
    q.weapons[0].item = 0x1234, q.weapons[5].item = 0x02, q.weapons[7].item = 0x07, q.weapons[7].plus[0] = 5;
    pe_re_plus_decode(bytes, &q);
    assert(q.weapons[5].plus[0] == 12 && q.weapons[5].plus[2] == 3 && q.weapons[0].plus[1] == 999 && !q.weapons[7].plus[0]);

    assert(q.melee_plus[0] == 7 && !q.melee_plus[2]);

    /* the last room's points and those bought since: the greater of each, a weapon in either */
    static PeReProgress room, back;
    uint8_t old[PE_RE_PLUS_SIZE];
    room.weapons[1].item = 0x02, room.weapons[1].plus[0] = 5, room.weapons[1].plus[1] = 4;
    room.weapons[2].item = 0x07, room.weapons[2].plus[2] = 6;
    pe_re_plus_encode(&room, old);
    pe_re_plus_merge(old, bytes);
    back = room, back.weapons[0].item = 0x1234;
    pe_re_plus_decode(old, &back);
    assert(back.weapons[1].plus[0] == 12 && back.weapons[1].plus[1] == 4 && back.weapons[1].plus[2] == 3);
    assert(back.weapons[2].plus[2] == 6 && back.weapons[0].plus[1] == 999 && back.melee_plus[0] == 7);

    /* a weapon no longer owned, an older save (all zero), and bytes that make no sense */
    memset(&q, 0, sizeof q);
    pe_re_plus_decode(bytes, &q);
    for (int i = 0; i < PE_RE_OWNED_WEAPONS; i++) assert(!q.weapons[i].plus[0] && !q.weapons[i].plus[1]);
    memset(bytes, 0, sizeof bytes);
    pe_re_plus_decode(bytes, &p), assert(!w->plus[0] && !w->plus[2]);
    memset(bytes, 0xFF, sizeof bytes), bytes[0] = 0x02, bytes[1] = 0;
    pe_re_plus_decode(bytes, &p), assert(!w->plus[0] && !w->plus[1]);         /* never below nothing */
    pe_re_plus_take(w->plus, sold, base), assert(!w->plus[2]);
    puts("plus: ok");
    return 0;
}
