/* The wounds of foes the player ran from. See pe_re_wounds.h. */
#include "pe_re_wounds.h"

int pe_re_wounds_hurt(const PeReWound *w) {
    return w && ((w->most > 0 && w->life < w->most) || w->limbs || w->parts || w->ways);
}

void pe_re_wounds_keep(PeReWounds *list, unsigned slot, uint32_t stage, uint32_t room, const PeReWound *w) {
    if (!list || slot >= PE_RE_WOUNDS_SLOTS) return;
    if (list->kept && (list->stage != stage || list->room != room)) list->kept = 0;
    list->stage = stage, list->room = room;
    if (!pe_re_wounds_hurt(w) || w->most <= 0 || w->life <= 0) {
        list->kept &= ~(1u << slot);
        return;
    }
    list->wound[slot] = *w;
    list->kept |= 1u << slot;
}

int pe_re_wounds_get(const PeReWounds *list, unsigned slot, uint32_t stage, uint32_t room, PeReWound *out) {
    if (!list || slot >= PE_RE_WOUNDS_SLOTS || !(list->kept >> slot & 1) || list->stage != stage || list->room != room) return 0;
    if (out) *out = list->wound[slot];
    return 1;
}

void pe_re_wounds_drop(PeReWounds *list, unsigned slot) {
    if (list && slot < PE_RE_WOUNDS_SLOTS) list->kept &= ~(1u << slot);
}

void pe_re_wounds_forget(PeReWounds *list) {
    if (list) list->kept = 0;
}
