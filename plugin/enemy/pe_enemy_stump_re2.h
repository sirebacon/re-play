#ifndef PE_ENEMY_STUMP_RE2_H
#define PE_ENEMY_STUMP_RE2_H
/* A zombie's torn parts (EM10.C, EM10_S0.C): its model has two more than its skeleton, 16 worn by its body once an arm
 * is blown off (Em10_die02) and 15 by an upper arm, one time in two that a shot takes the rest of it (Em10_Damage). */
#include "pe_enemy_pack.h"
#include "pe_imp.h"

enum { PE_RE2_STUMP_BODY = 1, PE_RE2_STUMP_ARM_L = 2, PE_RE2_STUMP_ARM_R = 4 };
typedef struct {
    int vertices, triangles;      /* all of the torn model's */
    PeEnemyVertex *vertex;
    PeEnemyTriangle *triangle;
} PeRe2Stumps;
/* The torn model that goes with `pack`, made from the whole one it was: 0, or -1 when it has no such parts or isn't
 * that model. */
int pe_re2_stumps_make(PeRe2Stumps *s, const PeEnemyPack *pack, const PeImpModel *model);
void pe_re2_stumps_free(PeRe2Stumps *s);
/* `pack`'s mesh wearing PE_RE2_STUMP_*: its own corners first, each in its place, then the torn parts'. `vertex` and
 * `triangle` have room for both meshes. */
void pe_re2_stumps_wear(const PeRe2Stumps *s, const PeEnemyPack *pack, unsigned worn, PeEnemyVertex *vertex, int *vertices,
                        PeEnemyTriangle *triangle, int *triangles);
#endif
