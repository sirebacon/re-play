/* How a zombie comes at her: EM10.C Em10_mv01, mv02, mv0e, mv10 (pe_enemy_gait_re2.h). */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "pe_enemy_gait_re2.h"
#include "pe_enemy_rush_re2.h"

enum { LONG = 50, SHORT = 19 };
static int s_rnd, s_seq[64], s_n, s_at;
static int rnd(void *ctx) { (void)ctx; return s_at < s_n ? s_seq[s_at++] : s_rnd; }
static void rolls(int n, const int *seq, int then) { memcpy(s_seq, seq, sizeof *seq * (size_t)n), s_n = n, s_at = 0, s_rnd = then; }
static int16_t s_speed[3 * LONG];
static int frames_of(int own, int move, void *ctx) { (void)move, (void)ctx; return own ? LONG : SHORT; }
static const int16_t *speed_of(int own, int move, void *ctx) { (void)own, (void)move, (void)ctx; return s_speed; }
static PeRe2GaitView at(double dist, int bearing) {
    return (PeRe2GaitView){.dist = dist, .bearing = bearing, .way = bearing, .frames = frames_of, .speed = speed_of};
}
static PeRe2GaitStep goes(PeRe2Gait *g, const PeRe2GaitView *v) { PeRe2GaitStep s; pe_re2_gait_step(g, v, &s, rnd, NULL); return s; }

/* half of them have the one walk and half the other */
static void walks(void) {
    int n[3] = {0};
    for (int i = 0; i < 256; i++) {
        PeRe2Gait g;
        rolls(1, (int[]){i}, 0);
        pe_re2_gait_begin(&g, rnd, NULL);
        assert(g.walk == 0 || g.walk == 2);
        n[g.walk]++;
    }
    assert(n[0] == 128 && n[2] == 128);
}

/* it goes as far as its move does, from whatever frame it began at, and round again */
static void travels(void) {
    PeRe2Gait g = {.walk = 2};
    PeRe2GaitView v = at(6000, 0);
    rolls(0, NULL, 7);
    int along = 0, last = 0;
    for (int i = 0; i < 2 * LONG; i++) {
        const PeRe2GaitStep s = goes(&g, &v);
        assert(s.own == 1 && s.move == 2 && !s.takes && !s.sick);
        assert(!i ? s.frame == 7 && !s.go[0] : s.frame == (last + 1) % LONG);
        assert(i < 1 || s.go[0] == (s.frame ? 10 : 0));
        along += s.go[0], last = s.frame;
    }
    assert(along == (2 * LONG - 1) * 10 - 2 * 10);
}

/* 8 a turn, 0x10 more within 3000, and past 5000 the other way half the time */
static void turning(void) {
    PeRe2Gait g = {0};
    PeRe2GaitView v = at(4000, 0x300);
    rolls(0, NULL, 6);
    assert(goes(&g, &v).turn == 8 && goes(&g, &v).turn == 8);
    v = at(2900, 0x300);
    assert(goes(&g, &v).turn == 0x18);
    v = at(2900, -0x300);
    assert(goes(&g, &v).turn == -0x18);
    v = at(4000, 3);
    assert(goes(&g, &v).turn == 3);
    v = at(5001, 0x300), g.timer[3] = 1;
    assert(goes(&g, &v).turn == -8);
    v.dist = 5000;
    assert(goes(&g, &v).turn == 8);
    /* a quick one, or one alight, leaves out a frame in three, and turns as it does */
    v.hurries = 1, g.frame = 0;
    int shown[4], turned = 0;
    for (int i = 0; i < 4; i++) { const PeRe2GaitStep s = goes(&g, &v); shown[i] = s.frame, turned += s.turn; }
    assert(shown[0] == 0 && shown[1] == 1 && shown[2] == 3 && shown[3] == 4 && turned == 8 * 4 + 8 * 2);
}

/* arms out near and before it, and back once they have been out long enough */
static void reaching(void) {
    PeRe2Gait g = {.walk = 2};
    PeRe2GaitView v = at(1999, 0x100);
    rolls(0, NULL, 6);
    PeRe2GaitStep s = goes(&g, &v);
    assert(s.move == 2 && g.does == PE_RE2_GAIT_REACHES);
    s = goes(&g, &v);
    assert(s.move == 6 && s.cries == 10 && s.turn == 0x10);
    int n = 1;
    while (g.does == PE_RE2_GAIT_REACHES) goes(&g, &v), n++;
    assert(n == 180 + 6 + 1);
    /* not while another has her, nor out of its sight, nor from 2000 */
    for (int k = 0; k < 3; k++) {
        g = (PeRe2Gait){0};
        v = at(k == 2 ? 2000 : 1500, k == 1 ? 0x300 : 0), v.held = k == 0;
        goes(&g, &v);
        assert(g.does == PE_RE2_GAIT_WALKS);
    }
    v = at(2400, 0x500), v.runs = 1, g = (PeRe2Gait){.does = PE_RE2_GAIT_WALKS};   /* she runs: from further, and further round */
    rolls(0, NULL, 7);                                                               /* (every roll against its turning on her) */
    goes(&g, &v);
    assert(g.does == PE_RE2_GAIT_REACHES);
    v = at(1500, 0), v.held = 1;                                                    /* another takes her: it only walks */
    goes(&g, &v);
    assert(g.does == PE_RE2_GAIT_WALKS);
    /* against a wall it turns off for a while */
    g = (PeRe2Gait){.does = PE_RE2_GAIT_REACHES}, v = at(1900, 0x200), v.walled = 1;
    int away = 0;
    rolls(0, NULL, 0);
    for (int i = 0; i < 52; i++) away += goes(&g, &v).turn < 0;
    assert(away == 5);
}

static int turns_in(int does, double dist, int bearing, int fires, int walks_) {
    int n = 0;
    for (int a = 0; a < 4; a++)
        for (int b = 0; b < 2; b++) {
            PeRe2Gait g = {.does = does, .begun = 1, .timer = {999, 999, 99, 0}};
            PeRe2GaitView v = at(dist, bearing);
            v.fires = fires, v.walks = walks_;
            rolls(2, fires && does == PE_RE2_GAIT_WALKS ? (int[]){a, b} : (int[]){b, 1}, 1);
            const PeRe2GaitStep s = goes(&g, &v);
            n += !s.own && s.move == PE_RE2_GAIT_TURN_MOVE;
        }
    return n;                                    /* of 8 */
}
/* off to its side, she moves or fires: it turns at once and lunges */
static void lunges(void) {
    assert(!turns_in(PE_RE2_GAIT_WALKS, 2000, 0x3FF, 1, 0) && !turns_in(PE_RE2_GAIT_WALKS, 2000, 0x800, 0, 0));
    assert(turns_in(PE_RE2_GAIT_WALKS, 3499, 0x800, 1, 0) == 2 && !turns_in(PE_RE2_GAIT_WALKS, 3500, 0x800, 1, 0));
    assert(turns_in(PE_RE2_GAIT_WALKS, 2499, 0x800, 0, 1) == 4 && !turns_in(PE_RE2_GAIT_WALKS, 2500, 0x800, 0, 1));
    assert(turns_in(PE_RE2_GAIT_WALKS, 2499, 0x800, 1, 0) == 5);
    assert(turns_in(PE_RE2_GAIT_REACHES, 2999, -0x500, 0, 1) == 4 && !turns_in(PE_RE2_GAIT_REACHES, 3000, -0x500, 0, 1));

    PeRe2Gait g = {.does = PE_RE2_GAIT_TURNS};
    int bearing = 0x700, turns = 0, caught = 0, n = 0;
    while (g.does == PE_RE2_GAIT_TURNS) {
        PeRe2GaitView v = at(2000, bearing);
        const PeRe2GaitStep s = goes(&g, &v);
        assert(s.move == PE_RE2_GAIT_TURN_MOVE && s.frame == n++ && !s.go[0] && !s.takes);
        assert(s.cries == (n == 1 ? 10 : 0));
        assert(s.turn == (n == 1 ? 0x20 + 0xBE : g.does == PE_RE2_GAIT_TURNS ? 0xBE : 0));
        bearing -= s.turn, turns++;
    }
    assert(turns == 9 && bearing < 0x140 && bearing > 0);      /* 0x700 less 0x20, then 0xBE a frame */
    for (int i = 0; i < SHORT; i++) {
        PeRe2GaitView v = at(1200, 0x100);
        assert(g.does == PE_RE2_GAIT_LUNGES);
        const PeRe2GaitStep s = goes(&g, &v);
        assert(s.move == PE_RE2_GAIT_LUNGE_MOVE && s.frame == i && s.turn == 0x20 && s.go[0] == (i ? 10 : 0));
        caught += s.takes;
        assert(s.takes == (i >= 1 && i <= 10));
    }
    assert(caught == 10 && g.does == PE_RE2_GAIT_WALKS);
}

/* her partner in its way: sick, and then not again for 60 frames */
static void sick(void) {
    PeRe2Gait g = {0};
    PeRe2GaitView v = at(4000, 0);
    v.partner = 1;
    rolls(0, NULL, 6);
    goes(&g, &v);
    int let = 0, n = 0, i = 0;
    for (; i < 400 && n < 2; i++) {
        const PeRe2GaitStep s = goes(&g, &v);
        if (!s.sick) continue;
        assert(s.frame == 10 && !s.own && s.move == PE_RE2_GAIT_SICK_MOVE && !s.go[0]);
        if (n++) assert(i - let == SHORT + 60 - 1 || i - let == SHORT + 60);
        let = i;
    }
    assert(n == 2);
}

/* a hit is over */
static void after(void) {
    PeRe2Gait g = {.does = PE_RE2_GAIT_WALKS, .begun = 1, .frame = 9};
    rolls(0, NULL, 0);
    pe_re2_gait_after(&g, PE_RE2_RUSH_SWAYED, 1000, 0x800, rnd, NULL);
    assert(g.does == PE_RE2_GAIT_WALKS && g.begun && g.frame == 9);                 /* it only walks on */
    rolls(0, NULL, 1);
    pe_re2_gait_after(&g, PE_RE2_RUSH_SWAYED, 1000, 0x3FF, rnd, NULL);
    assert(g.does == PE_RE2_GAIT_REACHES);
    pe_re2_gait_after(&g, PE_RE2_RUSH_SWAYED, 9000, 0x400, rnd, NULL);
    assert(g.does == PE_RE2_GAIT_TURNS);
    pe_re2_gait_after(&g, PE_RE2_RUSH_REELED, 2999, 900, rnd, NULL);
    assert(g.does == PE_RE2_GAIT_TURNS);
    pe_re2_gait_after(&g, PE_RE2_RUSH_REELED, 3000, 900, rnd, NULL);
    assert(g.does == PE_RE2_GAIT_REACHES);
    pe_re2_gait_after(&g, PE_RE2_RUSH_JERKED, 1000, 0x800, rnd, NULL);
    assert(g.does == PE_RE2_GAIT_REACHES);

    PeRe2GaitStep s;
    PeRe2GaitView v = at(1000, 0);
    g = (PeRe2Gait){.does = PE_RE2_GAIT_WALKS, .begun = 1, .frame = 9, .base = {80, 0}};
    assert(pe_re2_gait_sways(&g, &v, &s) && s.go[0] == 5 && s.frame == 9 && g.frame == 10);   /* half its pace */
    g.does = PE_RE2_GAIT_LUNGES;
    assert(!pe_re2_gait_sways(&g, &v, &s));
}

/* standing about in the room */
static void idles(void) {
    PeRe2Idle g = {0};
    int cry, n = 0;
    rolls(0, NULL, 0);                                       /* 300 frames, and a walk of 150 */
    while (pe_re2_idle_step(&g, 9000, 1, &cry, rnd, NULL) == PE_RE2_IDLE_STANDS) assert(!cry && ++n < 999);
    assert(n == 299 && g.does == PE_RE2_IDLE_WALKS);
    for (n = 0; g.does == PE_RE2_IDLE_WALKS; n++) assert(pe_re2_idle_step(&g, 3000, 0, &cry, rnd, NULL) == PE_RE2_IDLE_WALKS);
    assert(n == 150 && pe_re2_idle_step(&g, 9000, 1, &cry, rnd, NULL) == PE_RE2_IDLE_STANDS);
    PeRe2Idle walk = {.does = PE_RE2_IDLE_WALKS, .walks = 99};
    g = walk;
    assert(pe_re2_idle_step(&g, 7499, 0, &cry, rnd, NULL) == PE_RE2_IDLE_WALKS);
    assert(pe_re2_idle_step(&g, 7500, 1, &cry, rnd, NULL) == PE_RE2_IDLE_WALKS);
    assert(pe_re2_idle_step(&g, 7499, 1, &cry, rnd, NULL) == PE_RE2_IDLE_NOTICES && g.does == PE_RE2_IDLE_STANDS);
    g = walk;
    assert(pe_re2_idle_step(&g, 2999, 0, &cry, rnd, NULL) == PE_RE2_IDLE_NOTICES);
    g = (PeRe2Idle){0};
    rolls(0, NULL, 1);                                       /* never a walk: a moan each 302 frames */
    for (n = 0; !(pe_re2_idle_step(&g, 9000, 1, &cry, rnd, NULL), cry); n++) assert(n < 999);
    assert(cry == 11 && n == 301 && g.stands == 301 && g.does == PE_RE2_IDLE_STANDS);
}

int main(void) {
    for (int i = 0; i < LONG; i++) s_speed[3 * i] = (int16_t)(10 * i);
    walks(), travels(), turning(), reaching(), lunges(), sick(), after(), idles();
    puts("ok: a zombie walks, reaches, turns, lunges and is sick as RE2's");
    return 0;
}
