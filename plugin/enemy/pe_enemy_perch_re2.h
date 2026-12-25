#ifndef PE_ENEMY_PERCH_RE2_H
#define PE_ENEMY_PERCH_RE2_H
/* RE2-specific wall, ceiling, and ledge profiles for pe_enemy_perch.h. */
#include "pe_enemy_perch.h"

/* Returns the perch/surface profile for an RE2 enemy kind (0x22/0x24 lickers, 0x25 giant spider,
 * 0x3A giant moth, 0x34 G fourth form quad), or NULL for ground-only enemies. */
const PePerchProfile *pe_re2_perch_profile(int kind);

#endif
