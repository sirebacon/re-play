/* A battle's dead that the room hasn't taken yet. See pe_re_owed.h. */
#include "pe_re_owed.h"

void pe_re_owed_add(PeReOwed *o, unsigned slot, uint32_t stage, uint32_t room) {
    if (!o || slot >= 32) return;
    if (o->slots && (o->stage != stage || o->room != room)) o->slots = 0;
    o->slots |= 1u << slot, o->stage = stage, o->room = room;
}

void pe_re_owed_paid(PeReOwed *o, unsigned slot) {
    if (o && slot < 32) o->slots &= ~(1u << slot);
}

uint32_t pe_re_owed_take(PeReOwed *o, uint32_t stage, uint32_t room) {
    if (!o) return 0;
    const uint32_t owed = o->stage == stage && o->room == room ? o->slots : 0;
    o->slots = 0;
    return owed;
}
