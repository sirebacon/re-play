#ifndef PE_ENEMY_BURN_RE2_H
#define PE_ENEMY_BURN_RE2_H
/* What fire and acid do to RE2's enemies past the hit itself. Only a zombie's life goes on falling (EM10.C Em10_mv01);
 * the giant spider loses a leg to acid (EM25_S0.C Em25_dm_H2SO4) and the moth its wings to fire (EM3A.C
 * Em3a_dmg_fire00). `rnd` gives RE2's Rnd, 0-255. */
#include <stdint.h>

enum { PE_RE2_BURN_NONE, PE_RE2_BURN_ROUND, PE_RE2_BURN_FLAMES, PE_RE2_BURN_ACID };   /* damage 10, 16 and 11 */
enum { PE_RE2_SPIDER_LEGS = 8, PE_RE2_SPIDER_DRAGS = 4 };

typedef struct {
    uint8_t alight, melts;        /* Type 0x80, and Free's 0x1000 */
    uint8_t touches;              /* the flamethrower's, so far (Free 0x22) */
    unsigned frame;               /* Free 0x1E */
    int wings;                    /* EM3A Burn_cnt: 0 with none left */
    unsigned legs;                /* EM25 Foot_flg: those gone */
} PeRe2Burn;

void pe_re2_burn_begin(PeRe2Burn *b);
/* A hit a zombie lives through; `near`: RE2's nearest column (Damage_no under 3). 1 if it catches now. With acid,
 * *arm is the arm that melts (its first part), or 0 */
int pe_re2_burn_zombie(PeRe2Burn *b, int how, int near, int *arm, int (*rnd)(void *ctx), void *ctx);
/* A frame, `walks` if it walks: 1 if it costs a life point; *turn is how far it reels */
int pe_re2_burn_step(PeRe2Burn *b, int walks, int *turn, int (*rnd)(void *ctx), void *ctx);
/* Fire on the moth: 1 as its wings go */
int pe_re2_burn_moth(PeRe2Burn *b, int how);
/* Acid or a heavy round on the spider (Foot_break_set): the leg it loses, 0 to 7, or -1. Its parts are 2n + 3 and the
 * next; acid takes only the second. Without PE_RE2_SPIDER_DRAGS its feet no longer carry it (Em25_foot_set). */
int pe_re2_spider_leg(PeRe2Burn *b, int (*rnd)(void *ctx), void *ctx);
#endif
