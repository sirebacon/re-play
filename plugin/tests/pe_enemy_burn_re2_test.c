/* RE2's fire and acid (enemy/pe_enemy_burn_re2.c). */
#include <assert.h>
#include <stdio.h>
#include "pe_enemy_burn_re2.h"

static int s_say[4], s_at;
static int say(void *ctx) { (void)ctx; return s_say[s_at++ & 3]; }
static void says(int a, int b, int c, int d) { s_say[0] = a, s_say[1] = b, s_say[2] = c, s_say[3] = d, s_at = 0; }

static void zombie(void) {
    PeRe2Burn b;
    int arm, turn;
    pe_re2_burn_begin(&b);
    assert(!pe_re2_burn_zombie(&b, PE_RE2_BURN_ROUND, 0, &arm, say, NULL) && !b.alight);      /* only near */
    assert(pe_re2_burn_zombie(&b, PE_RE2_BURN_ROUND, 1, &arm, say, NULL) && b.alight && !arm);
    assert(!pe_re2_burn_zombie(&b, PE_RE2_BURN_ROUND, 1, &arm, say, NULL));                   /* once */
    says(0, 0, 0, 0);
    int lost = 0;
    for (int i = 0; i < 80; i++) {
        lost += pe_re2_burn_step(&b, 1, &turn, say, NULL);
        assert(turn == (i & 7 ? 0 : 64));
    }
    assert(lost == 10);                                      /* a point every 8 frames, and it never goes out */
    for (int i = 0; i < 80; i++) assert(!pe_re2_burn_step(&b, 0, &turn, say, NULL) && !turn);   /* not standing still */

    pe_re2_burn_begin(&b);
    for (int i = 0; i < 9; i++) assert(!pe_re2_burn_zombie(&b, PE_RE2_BURN_FLAMES, 1, &arm, say, NULL));
    assert(pe_re2_burn_zombie(&b, PE_RE2_BURN_FLAMES, 1, &arm, say, NULL));                   /* the tenth touch */

    pe_re2_burn_begin(&b);
    says(1, 0, 0, 0);
    assert(pe_re2_burn_zombie(&b, PE_RE2_BURN_ACID, 1, &arm, say, NULL) && b.melts && !b.alight && !arm);
    says(0, 0, 0, 0);
    assert(!pe_re2_burn_zombie(&b, PE_RE2_BURN_ACID, 1, &arm, say, NULL) && !arm);            /* no second arm */
    says(255, 0, 100, 0);
    assert(pe_re2_burn_step(&b, 1, &turn, say, NULL) == 1 && turn == -64 + 64 - 50);
    pe_re2_burn_begin(&b);
    says(2, 4, 2, 0);
    assert(pe_re2_burn_zombie(&b, PE_RE2_BURN_ACID, 1, &arm, say, NULL) && arm == 12);
    pe_re2_burn_begin(&b);
    says(2, 4, 1, 0);
    assert(pe_re2_burn_zombie(&b, PE_RE2_BURN_ACID, 1, &arm, say, NULL) && arm == 9);
}

static void moth_and_spider(void) {
    PeRe2Burn b;
    pe_re2_burn_begin(&b);
    assert(!pe_re2_burn_moth(&b, PE_RE2_BURN_ACID) && !pe_re2_burn_moth(&b, PE_RE2_BURN_ROUND));
    assert(pe_re2_burn_moth(&b, PE_RE2_BURN_ROUND) && !pe_re2_burn_moth(&b, PE_RE2_BURN_ROUND));
    pe_re2_burn_begin(&b);
    for (int i = 0; i < 4; i++) assert(!pe_re2_burn_moth(&b, PE_RE2_BURN_FLAMES));
    assert(pe_re2_burn_moth(&b, PE_RE2_BURN_FLAMES));

    pe_re2_burn_begin(&b);
    says(12, 12, 12, 12);
    assert(pe_re2_spider_leg(&b, say, NULL) == 4 && pe_re2_spider_leg(&b, say, NULL) == -1);   /* that one is gone */
    for (int i = 0; i < 8; i++) says(i, 0, 0, 0), pe_re2_spider_leg(&b, say, NULL);
    int gone = 0;
    for (int i = 0; i < 8; i++) gone += b.legs >> i & 1;
    assert(gone == 6);                                       /* it keeps two */
}

int main(void) {
    zombie(), moth_and_spider();
    puts("enemy burn ok");
    return 0;
}
