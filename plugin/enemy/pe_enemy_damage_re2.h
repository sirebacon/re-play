#ifndef PE_ENEMY_DAMAGE_RE2_H
#define PE_ENEMY_DAMAGE_RE2_H
/* RE2's elemental reaction and limb-loss profiles by enemy kind (0x10..0x3A). */
#include "pe_enemy_damage.h"

/* Returns the elemental/limb profile for RE2 enemy `kind`, or NULL for bosses/immune kinds. */
const PeDamageProfile *pe_re2_damage_profile(int kind);

#endif
