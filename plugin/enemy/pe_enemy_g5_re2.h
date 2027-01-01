/* RE2's G in its last form (EM36.C) as it is killed in the middle of a move: RE-Play's own code, RE2's numbers */
#ifndef PE_ENEMY_G5_RE2_H
#define PE_ENEMY_G5_RE2_H
#include <stdint.h>

/* Em36_die_wait: killed as it lunges (Em36_mv01), backs off (Em36_mv03) or reels (Em36_dm00), it finishes that move
 * at no life (EM36_ETC_ROUTINE_BUSY), and only then dies; at rest it dies at once */
int pe_g5_finishes_first(int lunges, int backs_off, int reels);

/* Blood as it finishes, frame `frame` of the move: `n` bursts put in `out`, each on a part, moved off its random
 * spot by `ofs` (RE2 units). Every 8 frames on parts 0, 4 and 5; 4 frames later on 6 and on 1, the last 1200
 * along and 400 up. */
typedef struct { int part; int16_t ofs[2]; } PeG5Burst;
enum { PE_G5_BURSTS_MOST = 3, PE_G5_BURST = 0x1FA0 };   /* (RE2's effect, plus 0 to 1020 by four, and 0x10000 at half) */
int pe_g5_dying_bursts(int frame, PeG5Burst out[PE_G5_BURSTS_MOST]);

#endif
