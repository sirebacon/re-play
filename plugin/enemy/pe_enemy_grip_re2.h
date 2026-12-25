/* RE2's enemies that get onto the player (pe_enemy_grip_re2.c), for the shared grip (pe_enemy_grip.h). */
#ifndef PE_ENEMY_GRIP_RE2_H
#define PE_ENEMY_GRIP_RE2_H

#include "pe_enemy_grip.h"

extern const PeGrip pe_re2_crow_grip;    /* EM21 */
extern const PeGrip pe_re2_embryo_grip;  /* the adult G's young (EM27) */
extern const PeGrip pe_re2_moth_grip;    /* EM3A */

/* The head of a player it hangs on (part 8 in the young's first held clip), from her feet: ahead along
 * her facing, and up */
#define PE_RE2_HEAD_AHEAD (-300)
#define PE_RE2_HEAD_UP 2400

#endif
