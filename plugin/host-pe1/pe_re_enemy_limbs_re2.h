/* What pe_re_enemy_limbs_re2.c lends to the rest: a part of a body drawn where it is told, on that body alone */
#pragma once
#include "pe_re_enemy_internal.h"

typedef struct { double at[3], m[3][3]; } PeEnemyBone3;   /* a part's joint in the field, and its axes */
int pe_enemy_limbs_bone(const Foe *f, int part, PeEnemyBone3 *b);   /* as it stands now, its step this frame counted in; 0, or -1 */
void pe_enemy_limbs_put(const Foe *f, int part, const PeEnemyBone3 *now, const PeEnemyBone3 *to);   /* until the next frame */
