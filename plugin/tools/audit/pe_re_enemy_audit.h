/* The enemy animation audit (pe_re_enemy_audit.c): rows for a pack's attacks and named clips. */
#ifndef PE_RE_ENEMY_AUDIT_H
#define PE_RE_ENEMY_AUDIT_H
#include <stdio.h>
#include "pe_enemy_pack.h"

/* Where the rows go: `out`, or stdout when NULL. */
void pe_re_enemy_audit_to(FILE *out);
/* The rows for `pack`, its id `asset`. */
void pe_re_enemy_audit_pack(const char *asset, const PeEnemyPack *pack);
/* The command line: --audit-pack DIRECTORY --audit-catalog STORE GAME, or
 * --audit-moves STORE GAME (which move of the source each role plays). 0 when the rows were written,
 * 1 if the store or the game can't be read, 2 on a usage error. */
int pe_re_enemy_audit_main(int argc, char **argv);
#endif
