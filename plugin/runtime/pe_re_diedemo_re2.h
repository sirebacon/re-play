#ifndef PE_RE_DIEDEMO_RE2_H
#define PE_RE_DIEDEMO_RE2_H
/* RE2's death-demo tables (DIEDEMO.C: Critical_id, Die_wait_tbl, Cutinfo, Die_move_fade_out). */
#include "pe_re_diedemo.h"

/* Look up RE2's death-demo delay & camera orbit parameters for a killing enemy (`enemy_id`, `enemy_type`).
 * Returns the matched Critical_id/Die_wait_tbl index (0..15). */
int pe_re2_diedemo_cut(unsigned enemy_id, unsigned enemy_type, PeReDieCut *out);

#endif
