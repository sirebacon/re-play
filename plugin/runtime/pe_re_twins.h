#ifndef PE_RE_TWINS_H
#define PE_RE_TWINS_H
/* A person whose parts turn into others: some games keep a second copy of a few parts in the model (a man's head
 * and arms, and the same as a zombie's), and when a bit of the person's Type is set each part fades into its twin.
 * A game says which parts and how (PeReTwinRule, from its game pack's `twins`); PeReTwins is how far one person has
 * got; PeReTwinLook is what a host draws in each part's place now. No game is named here.
 *
 * The fade, for every pair at once: the part's own mesh is drawn whole, its light going down from `full` a step a
 * frame, while the twin's is laid over it see-through (added to what is behind it) coming up from 0. When the two
 * meet at `half`, they change places: the twin is drawn whole, coming up to `full`, and the part's own is laid over
 * it, going down to 0. Then the twin stays, drawn whole, and the bit is cleared. A twin is drawn where its part is,
 * turned as it is; the twins are never drawn as parts of their own. */
#include <stdint.h>

enum { PE_RE_TWINS_MAX = 8 };

typedef struct PeReTwinRule {
    uint8_t pairs;                                 /* up to PE_RE_TWINS_MAX */
    uint8_t part[PE_RE_TWINS_MAX], twin[PE_RE_TWINS_MAX];
    uint8_t full, half, step;                      /* a part's light: as its picture is, where they meet, a frame's change */
    uint8_t blend;                                 /* the see-through layer's blend, as a PS1 page's bits 5-6 have it */
    uint16_t turns;                                /* Type bit: while set it fades, cleared once it has */
    uint16_t placed_turned;                        /* Type bits that, set as the person is placed, mean turned already;
                                                    * they are cleared then */
} PeReTwinRule;

/* OWN: its own mesh whole, the twin's coming up over it (level); GOING: the twin's whole, its own going (level) */
enum { PE_RE_TWIN_OWN, PE_RE_TWIN_GOING, PE_RE_TWIN_TURNED };
typedef struct {
    const PeReTwinRule *rule;                      /* NULL: this person has no twins */
    uint8_t placed;                                /* the rule has looked at the Type it was placed with */
    uint8_t phase;                                 /* PE_RE_TWIN_* */
    uint8_t level;                                 /* the see-through layer's light; the whole one has full - level */
} PeReTwins;

typedef struct {
    uint8_t part;                                  /* the place it is drawn in */
    uint8_t solid, solid_level;                    /* the mesh drawn whole there (a part of the model) and its light */
    uint8_t ghost, ghost_level;                    /* the mesh laid over it see-through (part + 1, 0 none) and its light */
} PeReTwinPart;
typedef struct {
    uint8_t n, blend;
    uint32_t twins;                                /* bit n: part n is a twin, drawn only in its part's place */
    PeReTwinPart at[PE_RE_TWINS_MAX];
} PeReTwinLook;

/* A person newly placed with `rule` (NULL: none): its fade starts from nothing. */
void pe_re_twins_reset(PeReTwins *t, const PeReTwinRule *rule);
/* A frame of the person whose Type is *type: the first one looks at the Type it was placed with; after it, while
 * `turns` is set, the fade goes a step (the bit cleared on the frame it ends). 1 while it fades, this frame included. */
int pe_re_twins_step(PeReTwins *t, uint16_t *type);
/* What to draw for it now: n 0 when it has no rule. */
void pe_re_twins_look(const PeReTwins *t, PeReTwinLook *out);
/* The twin for `part` in `look`, or NULL when the part is drawn as it is */
const PeReTwinPart *pe_re_twin_at(const PeReTwinLook *look, unsigned part);

#endif
