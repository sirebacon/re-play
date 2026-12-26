/* A zombie cut in half (enemy/pe_enemy_halves_re2.c). */
#include <assert.h>
#include <stdio.h>
#include "pe_enemy_halves_re2.h"

static int s_say, s_draws;
static int say(void *ctx) { (void)ctx; s_draws++; return s_say; }

static void cut(void) {
    PeRe2Cut c;
    pe_re2_cut_begin(&c);
    int lands = 0, splits = 0, bleeds = 0, frames = 0, news;
    do {
        news = pe_re2_cut_step(&c, 60, -1000);
        frames++;
        splits += !!(news & PE_RE2_CUT_SPLITS), bleeds += !!(news & PE_RE2_CUT_BLEEDS);
        if (news & PE_RE2_CUT_SPLITS) assert(frames == 20 && c.drop == 10 && c.fall == 15);
        if (c.count == 9) assert(c.swing == 9 && c.tilt[0] == -16 * 36 && c.tilt[1] == 0 && c.tilt[2] == 24 * 36);
        if (news & PE_RE2_CUT_LANDS) { assert(c.drop == 700); if (!lands++) assert(c.fall < 0); }
        assert(c.drop <= 800);
    } while (!(news & PE_RE2_CUT_OVER));
    assert(frames == 60 && splits == 1 && lands == 2 && bleeds == 14);
}

static void legs(void) {
    PeRe2Legs l;
    PeRe2LegsPose p;
    s_say = 0;                                        /* the least walk, then they twitch, and lie still after one round */
    pe_re2_legs_begin(&l, say, NULL);
    assert(l.walk == 0);
    int gone = 0, n = 0;
    for (;; n++) {
        pe_re2_legs_step(&l, 30, 5, 4, &p, say, NULL);
        if (!p.own) break;
        assert(p.stands && p.move == 0 && p.frame == n && p.step == 10 && p.blend == (n < 7 ? (7 - n) * 0x200 : 0));
        gone += p.step;
    }
    assert(n == 11 && gone == 110);                   /* 10 to 41 and one more */
    for (int i = 0; i < 5; i++) {
        assert(p.move == PE_RE2_LEGS_TOPPLE && p.frame == i && p.step == 30 && p.stands == (i < 4));
        pe_re2_legs_step(&l, 30, 5, 4, &p, say, NULL);
    }
    for (int i = 0; i < 4; i++) {
        assert(p.move == PE_RE2_LEGS_TWITCH && p.frame == i && !p.step && !p.stands);
        pe_re2_legs_step(&l, 30, 5, 4, &p, say, NULL);
    }
    assert(p.move == -1);                             /* one time in sixteen it is over */
    for (int i = 0; i < 200; i++) pe_re2_legs_step(&l, 30, 5, 4, &p, say, NULL), assert(p.frame == 0 && !p.blend && !p.step);

    s_say = 1;                                        /* down for good at once */
    pe_re2_legs_begin(&l, say, NULL);
    assert(l.walk == 0);
    for (n = 0; l.state != 8; n++) pe_re2_legs_step(&l, 30, 5, 4, &p, say, NULL);
    assert(n == 12 + 5 + 1 && p.move == -1);

    s_say = 2;                                        /* between its twitches it rests 60 frames and more */
    pe_re2_legs_begin(&l, say, NULL);
    for (n = 0; n < 13 + 5 + 4; n++) pe_re2_legs_step(&l, 30, 5, 4, &p, say, NULL);
    for (n = 0; pe_re2_legs_step(&l, 30, 5, 4, &p, say, NULL), !p.blend && p.frame == 0 && l.state == 7; n++) {}
    assert(n == 62);
}

int main(void) {
    cut(), legs();
    puts("enemy halves ok");
    return 0;
}
