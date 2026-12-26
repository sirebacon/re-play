#include "pe_re_strikes.h"

void pe_re_strikes_tick(PeReStrikes *s) {
    for (unsigned k = 0; k < 16; k++)
        if (!s->stands[k] || !--s->stands[k]) s->struck &= ~(1u << k);
}

void pe_re_strikes_land(PeReStrikes *s, unsigned slot, const PeReFieldBlow *blow) {
    if (slot >= 16 || !blow) return;
    s->blow[slot] = *blow, s->stands[slot] = PE_RE_BLOW_STANDS, s->struck |= 1u << slot;
}
