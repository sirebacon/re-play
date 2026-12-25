#ifndef PE_RE_OWED_H
#define PE_RE_OWED_H
/* A battle's dead that the room hasn't taken yet, for any game: the encounter side reports them once the
 * room is back, and a player who stops before then keeps them beaten (pe_re_owed_take). One room's at a
 * time: a death in another room starts the list again. */
#include <stdint.h>

typedef struct PeReOwed {
    uint32_t slots;                 /* room slots, bit per slot */
    uint32_t stage, room;
} PeReOwed;

/* The foe in `slot` of that room died in the battle (slots 0 to 31) */
void pe_re_owed_add(PeReOwed *o, unsigned slot, uint32_t stage, uint32_t room);
/* The room took that slot's defeat */
void pe_re_owed_paid(PeReOwed *o, unsigned slot);
/* The slots still owed in that room, which the list then forgets (all of it, whichever room) */
uint32_t pe_re_owed_take(PeReOwed *o, uint32_t stage, uint32_t room);
#endif
