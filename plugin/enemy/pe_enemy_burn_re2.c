/* RE2's fire and acid (pe_enemy_burn_re2.h) */
#include "pe_enemy_burn_re2.h"
#include <string.h>

void pe_re2_burn_begin(PeRe2Burn *b) {
    memset(b, 0, sizeof *b);
    b->wings = 30;   /* Em3a_Init */
}

/* EM10.C Em10_dm00, Em10_dm01 */
int pe_re2_burn_zombie(PeRe2Burn *b, int how, int near, int *arm, int (*rnd)(void *ctx), void *ctx) {
    *arm = 0;
    if (how == PE_RE2_BURN_FLAMES) {
        const int catches = !b->alight && b->touches >= 9;
        if (b->touches < 255) b->touches++;
        if (catches) b->alight = 1;
        return catches;
    }
    if (!near) return 0;
    if (how == PE_RE2_BURN_ROUND && !b->alight) return b->alight = 1;
    if (how != PE_RE2_BURN_ACID || b->melts) return 0;
    if (!(rnd(ctx) & 1)) {
        const int v = rnd(ctx);
        *arm = v >> (rnd(ctx) & 3) & 1 ? 12 : 9;
    }
    return b->melts = 1;
}

/* EM10.C Em10_mv01 */
int pe_re2_burn_step(PeRe2Burn *b, int walks, int *turn, int (*rnd)(void *ctx), void *ctx) {
    const int due = !(b->frame++ & 7);
    int lost = 0;
    *turn = 0;
    if (!walks || !(b->alight || b->melts)) return 0;
    if (due) {
        const int v = rnd(ctx);
        *turn += 0x40 - ((v >> (rnd(ctx) & 3) & 1) << 7);
        lost = 1;
    }
    if (b->melts) *turn += 0x40 - (rnd(ctx) >> 1);
    return lost;
}

/* EM3A.C Em3a_dmg_fire00 (a flame round), Em3a_dmg_fire200 (the flamethrower) */
int pe_re2_burn_moth(PeRe2Burn *b, int how) {
    const int by = how == PE_RE2_BURN_ROUND ? 15 : how == PE_RE2_BURN_FLAMES ? 6 : 0;
    if (!by || b->wings <= 0) return 0;
    b->wings = b->wings > by ? b->wings - by : 0;
    return !b->wings;
}

int pe_re2_spider_leg(PeRe2Burn *b, int (*rnd)(void *ctx), void *ctx) {
    const int no = rnd(ctx) & 7;
    int left = PE_RE2_SPIDER_LEGS;
    for (int i = 0; i < PE_RE2_SPIDER_LEGS; i++) left -= b->legs >> i & 1;
    if (left < 3 || (b->legs >> no & 1)) return -1;
    b->legs |= 1u << no;
    return no;
}
