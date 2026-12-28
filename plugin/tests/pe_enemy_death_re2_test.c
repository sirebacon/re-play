/* How a zombie dies (enemy/pe_enemy_death_re2.c). */
#include <assert.h>
#include <stdio.h>
#include "pe_enemy_death_re2.h"

static int s_say;
static int say(void *ctx) { (void)ctx; return s_say; }
static int thirty(int move, void *ctx) { (void)ctx; return move == PE_RE2_DEATH_WALKS ? 20 : 30; }

static void kinds(void) {
    s_say = 0;
    assert(pe_re2_zombie_dies(PE_RE2_KILL_MAGNUM, 2, say, NULL) == PE_RE2_DIES_HEAD);
    assert(pe_re2_zombie_dies(PE_RE2_KILL_SHOTGUN, 0, say, NULL) == PE_RE2_DIES_THROWN);
    assert(pe_re2_zombie_dies(PE_RE2_KILL_SHOTGUN, 1, say, NULL) == PE_RE2_DIES_DROPS);
    assert(pe_re2_zombie_dies(PE_RE2_KILL_CUSTOM_SHOTGUN, 0, say, NULL) == PE_RE2_DIES_BLOWN);
    assert(pe_re2_zombie_dies(PE_RE2_KILL_GRENADE, 0, say, NULL) == PE_RE2_DIES_BLOWN);
    assert(pe_re2_zombie_dies(PE_RE2_KILL_GRENADE, 1, say, NULL) == PE_RE2_DIES_DROPS);
    s_say = 1;
    assert(pe_re2_zombie_dies(PE_RE2_KILL_CUSTOM_SHOTGUN, 0, say, NULL) == PE_RE2_DIES_THROWN);
    assert(pe_re2_zombie_dies(PE_RE2_KILL_CUSTOM_SHOTGUN, 1, say, NULL) == PE_RE2_DIES_THROWN);
    assert(pe_re2_zombie_dies(PE_RE2_KILL_CUSTOM_SHOTGUN, 2, say, NULL) == PE_RE2_DIES_DROPS);
    assert(pe_re2_zombie_dies(PE_RE2_KILL_ROCKET, 0, say, NULL) == PE_RE2_DIES_BLOWN);
    assert(pe_re2_zombie_dies(PE_RE2_KILL_OTHER, 0, say, NULL) == PE_RE2_DIES_DROPS);
}

/* Its frames; the last news */
static int runs(PeRe2Death *d, PeRe2DeathPose *first, int *n) {
    PeRe2DeathPose p;
    int news;
    for (*n = 0;; ++*n) {
        news = pe_re2_death_step(d, &p, thirty, say, NULL);
        if (!*n) *first = p, assert(news & PE_RE2_DEATH_BEGINS);
        else assert(!(news & PE_RE2_DEATH_BEGINS));
        assert(p.frame < 30 && *n < 1000);
        if (news & (PE_RE2_DEATH_OVER | PE_RE2_DEATH_RISES)) return news;
    }
}

static void deaths(void) {
    PeRe2Death d;
    PeRe2DeathPose p;
    int n;
    s_say = 0;                       /* forward, and one time in four it was not dead */
    pe_re2_death_begin(&d, PE_RE2_DIES_DROPS, PE_RE2_KILL_OTHER, 1, 1, say, NULL);
    assert(runs(&d, &p, &n) == PE_RE2_DEATH_RISES && n == 29 && p.move == PE_RE2_DEATH_FORWARD);
    s_say = 1;                       /* back, from its tenth frame: dead */
    pe_re2_death_begin(&d, PE_RE2_DIES_DROPS, PE_RE2_KILL_OTHER, 1, 1, say, NULL);
    assert(runs(&d, &p, &n) == PE_RE2_DEATH_OVER && n == 19 && p.move == PE_RE2_DEATH_BACK && p.frame == 10);
    pe_re2_death_begin(&d, PE_RE2_DIES_DROPS, PE_RE2_KILL_BURNS, 1, 1, say, NULL);
    assert(!d.back && d.alive_after);
    pe_re2_death_begin(&d, PE_RE2_DIES_DROPS, PE_RE2_KILL_ACID, 1, 1, say, NULL);
    assert(d.head_melts && !d.alive_after);

    pe_re2_death_begin(&d, PE_RE2_DIES_THROWN, PE_RE2_KILL_SHOTGUN, 1, 1, say, NULL);
    assert(runs(&d, &p, &n) & PE_RE2_DEATH_OVER && p.move == PE_RE2_DEATH_BACK && p.frame == 15 && p.push == -400 && !d.push);

    s_say = 0;                       /* its head off, it falls at once */
    pe_re2_death_begin(&d, PE_RE2_DIES_HEAD, PE_RE2_KILL_MAGNUM, 1, 1, say, NULL);
    assert(runs(&d, &p, &n) == PE_RE2_DEATH_OVER && n == 29 && !d.arm);
    s_say = 1;                       /* or walks on first, 30 frames and more, and falls forward */
    pe_re2_death_begin(&d, PE_RE2_DIES_HEAD, PE_RE2_KILL_MAGNUM, 1, 1, say, NULL);
    assert(runs(&d, &p, &n) == PE_RE2_DEATH_OVER && n == 32 + 29 && p.move == PE_RE2_DEATH_WALKS && p.turns == 8);

    s_say = 0;                       /* blown apart from the front: reels, then the rest of the fall forward */
    pe_re2_death_begin(&d, PE_RE2_DIES_BLOWN, PE_RE2_KILL_ROCKET, 1, 1, say, NULL);
    assert(d.arm && d.other_arm);
    assert(runs(&d, &p, &n) == PE_RE2_DEATH_OVER && n == 30 + 4 && p.move == PE_RE2_DEATH_HIT_FRONT && p.push == 250);
    s_say = 2;                       /* from behind: back */
    pe_re2_death_begin(&d, PE_RE2_DIES_BLOWN, PE_RE2_KILL_ROCKET, 0, 1, say, NULL);
    assert(runs(&d, &p, &n) == PE_RE2_DEATH_OVER && n == 30 + 19 && p.push == -450 && d.back);
}

/* From 240 off the bottom it is under for eight frames, turned a quarter of the way it rolled in each */
static void sinks(void) {
    PeRe2Sink s = {240, 0xFF0, 0};
    int n = 1;
    while (pe_re2_sink_step(&s)) n++;
    assert(n == 8 && s.lift == 0 && s.turn == ((0xFF0 + 8 * 0x20) & 0xFFF) && s.roll == 8 * 0x40);
}

int main(void) {
    kinds(), deaths(), sinks();
    puts("enemy death ok");
    return 0;
}
