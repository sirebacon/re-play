/* What pe_re_enemy_limbs_re2.c lends to the rest: a part of a body drawn where it is told, on that body alone */
#pragma once
#include "pe_re_enemy_internal.h"
#include "pe_imp.h"

typedef struct { double at[3], m[3][3]; } PeEnemyBone3;   /* a part's joint in the field, and its axes */
int pe_enemy_limbs_bone(const Foe *f, int part, PeEnemyBone3 *b);   /* as it stands now, its step this frame counted in; 0, or -1 */
void pe_enemy_limbs_put(const Foe *f, int part, const PeEnemyBone3 *now, const PeEnemyBone3 *to);   /* until the next frame */
const PeImpMove *pe_enemy_source_move(const Foe *f, int own, int move);   /* of its kind's own set or the first sub set, or NULL */
void pe_enemy_limbs_sized(const Foe *f, int part, const int size[3]);   /* after that: one's own corners at this size, 4096ths */
/* Its parts turned on their joints until the next frame, with all that hangs on them: `turns` is asked for each part
 * how it stands on the one that carries it, and may change it */
int pe_enemy_limbs_turned(const Foe *f, int part, PeEnemyBone3 *b);        /* where that left one, or where it stands; 0, or -1 */
void pe_enemy_limbs_turn(const Foe *f, void (*turns)(void *ctx, int part, double on[3][3]), void *ctx, const double root[3]);   /* `root`: where its first part goes, NULL: it stays */
