#ifndef PE_RE_WOUNDS_H
#define PE_RE_WOUNDS_H
/* The wounds of foes the player ran from, for any game: each keeps its life and lost parts until the player
 * leaves the room, as RE2 keeps an enemy's work (life, lost limbs) for the visit. One room's at a time: a foe
 * kept in another room starts the list again, and leaving the room forgets it all (pe_re_wounds_forget). */
#include <stdint.h>

#define PE_RE_WOUNDS_SLOTS 32

typedef struct PeReWound {
    int32_t life, most;             /* life left, of the most it had (the host's own scale) */
    uint32_t limbs, parts, ways;    /* the host's own marks, kept as they are: lost limbs, hidden parts, and the rest */
} PeReWound;

typedef struct PeReWounds {
    uint32_t kept;                  /* room slots with a wound, bit per slot */
    uint32_t stage, room;
    PeReWound wound[PE_RE_WOUNDS_SLOTS];
} PeReWounds;

/* 1 when `w` is a wound at all: life short of its most, or something lost or marked */
int pe_re_wounds_hurt(const PeReWound *w);
/* The foe in `slot` of that room got away hurt (slots 0 to 31); one unhurt is forgotten */
void pe_re_wounds_keep(PeReWounds *list, unsigned slot, uint32_t stage, uint32_t room, const PeReWound *w);
/* 1 with that slot's wound in that room in `out`, 0 with none */
int pe_re_wounds_get(const PeReWounds *list, unsigned slot, uint32_t stage, uint32_t room, PeReWound *out);
/* That slot's foe died: nothing kept for it */
void pe_re_wounds_drop(PeReWounds *list, unsigned slot);
/* The player left the room, or a new session began */
void pe_re_wounds_forget(PeReWounds *list);
#endif
