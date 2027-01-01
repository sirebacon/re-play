/* RE2's enemies striking in the room (pe_enemy_room_re2.h), against the numbers in their routines (EM22.C, EM24.C,
 * EM25.C, EM28.C, EM2A.C, EM2E.C). */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "pe_enemy_room_re2.h"

static int s_byte;
static int rnd(void) { return s_byte; }
static double s_part[2];
static int s_known = 1;
static int part(void *ctx, int p, double out[2]) { (void)ctx, (void)p; out[0] = s_part[0], out[1] = s_part[1]; return s_known; }

/* one at the origin facing +x with her `dist` ahead */
static PeRe2RoomView ahead(int dist) {
    return (PeRe2RoomView){.dist = dist, .life = 200, .may = 1, .her_x = dist, .walk_frames = 60, .part = part, .rnd = rnd};
}

/* Runs one through its strike, its clips `frames` long: the frame (Move_cnt) it hits on, -1 if it never does */
static int runs(PeRe2Room *r, PeRe2RoomView *v, int frames, int marked_from, PeRe2RoomHit *hit) {
    int cnt = 0, clip = -1, at = -1;
    for (int i = 0; i < 400; i++) {
        const PeRe2RoomStep s = pe_re2_room_step(r, v);
        if (s.clip < 0) return at;
        if (s.clip != clip) clip = s.clip, cnt = 0;
        const int shown = cnt, ended = ++cnt >= frames;
        if (ended) cnt = 0;
        PeRe2RoomHit h;
        if (pe_re2_room_hits(r, v, cnt, ended, marked_from >= 0 && shown >= marked_from, &h)) { assert(at < 0); at = cnt, *hit = h; }
        if (r->does == PE_RE2_ROOM_WALKS) return at;
    }
    assert(0);
    return -1;
}


static void test_licker_claw(void) {
    PeRe2Room r;
    PeRe2RoomHit hit;
    for (int kind = 0x22; kind <= 0x24; kind += 2) {
        PeRe2RoomView v = ahead(1500);
        s_byte = 0;                                        /* it claws one time in four */
        pe_re2_room_begin(&r, kind);
        const PeRe2RoomStep s = pe_re2_room_step(&r, &v);
        assert(s.clip == (kind == 0x22 ? 21 : 15) && s.travels);
        assert(runs(&r, &v, 40, -1, &hit) == 2 && hit.damage == 15);
        assert(r.does == PE_RE2_ROOM_WALKS && r.rest > 0 && r.rest <= 40);
        v = ahead(2900);                                   /* she has stepped back out of its reach */
        pe_re2_room_begin(&r, kind);
        v.dist = 1500, pe_re2_room_step(&r, &v), v.dist = 2900;
        assert(runs(&r, &v, 40, -1, &hit) == -1 && !r.rest);
    }
}

static void test_licker_tongue(void) {
    /* Tongue_hit_l: 2500, 3500, 4600, 4500, 4200 ... by its frames 18 on */
    static const struct { int dist, at; } k[] = {{2499, 17}, {3400, 17}, {4400, 18}};
    PeRe2Room r;
    PeRe2RoomHit hit;
    for (int i = 0; i < 3; i++) {
        PeRe2RoomView v = ahead(4000);
        s_byte = 7;                                        /* the second one always sends its tongue from here */
        pe_re2_room_begin(&r, 0x24);
        const PeRe2RoomStep s = pe_re2_room_step(&r, &v);
        assert(s.clip == 6 && s.back && pe_re2_room_tongue(&r) == 0);
        v.dist = k[i].dist;
        const int at = runs(&r, &v, 40, -1, &hit);
        assert(at == k[i].at && hit.damage == 25 && hit.move == 7);
    }
    PeRe2RoomView v = ahead(4000);
    v.tongue_out = 1;                                      /* one tongue at a time */
    pe_re2_room_begin(&r, 0x24);
    for (int i = 0; i < 200; i++) assert(pe_re2_room_step(&r, &v).clip < 0);
}

static void test_licker_leap(void) {
    PeRe2Room r;
    PeRe2RoomHit hit;
    PeRe2RoomView v = ahead(5500);
    s_byte = 0;                                            /* 5 in 8 from there */
    pe_re2_room_begin(&r, 0x22);
    assert(pe_re2_room_step(&r, &v).clip == 6);
    int up = 0, cnt = 0, clip = -1, at = -1;
    for (int i = 0; i < 300 && r.does == PE_RE2_ROOM_LEAPS; i++) {
        const PeRe2RoomStep s = pe_re2_room_step(&r, &v);
        if (s.clip != clip) clip = s.clip, cnt = 0;
        if (s.hold >= 0) cnt = s.hold;
        if (s.rise > up) up = s.rise;
        v.dist -= s.ahead;
        if (v.dist < 0) v.dist = 0;
        const int ended = ++cnt >= 20;
        if (ended) cnt = 0;
        if (pe_re2_room_hits(&r, &v, cnt, ended, 0, &hit)) at = i, assert(hit.damage == 100 && hit.floor == 40);
    }
    assert(up > 0 && at > 0 && r.does == PE_RE2_ROOM_WALKS);
}

static void test_spider(void) {
    PeRe2Room r;
    PeRe2RoomHit hit;
    PeRe2RoomView v = ahead(2800);
    s_byte = 0;
    pe_re2_room_begin(&r, 0x25);
    PeRe2RoomStep s = pe_re2_room_step(&r, &v);
    assert(s.clip == 4 && s.ahead == 100 && !pe_re2_room_hits(&r, &v, 0, 1, 0, &hit));
    s = pe_re2_room_step(&r, &v);                          /* it faces her already */
    assert(s.clip == 5);
    s = pe_re2_room_step(&r, &v);
    assert(s.ahead == 300 && !pe_re2_room_hits(&r, &v, 1, 0, 0, &hit));
    v.dist = 1499;
    pe_re2_room_step(&r, &v);
    assert(pe_re2_room_hits(&r, &v, 2, 0, 0, &hit) && hit.damage == 20);
    s = pe_re2_room_step(&r, &v);
    assert(s.clip == 7 && s.ahead == 100);
    pe_re2_room_hits(&r, &v, 0, 1, 0, &hit);
    pe_re2_room_step(&r, &v);
    pe_re2_room_hits(&r, &v, 0, 1, 0, &hit);
    assert(r.does == PE_RE2_ROOM_WAITS && r.rest == 15);
    v = ahead(2800);                                       /* a wall ends its charge */
    pe_re2_room_begin(&r, 0x25);
    pe_re2_room_step(&r, &v), pe_re2_room_hits(&r, &v, 0, 1, 0, &hit);
    pe_re2_room_step(&r, &v), pe_re2_room_step(&r, &v);
    v.stopped = 1;
    pe_re2_room_step(&r, &v);
    v.stopped = 0;
    assert(pe_re2_room_step(&r, &v).clip == 7);
}

static void test_by_parts(void) {
    PeRe2Room r;
    PeRe2RoomHit hit;
    PeRe2RoomView v = ahead(3000);
    s_byte = 0;
    s_part[0] = 2100, s_part[1] = 0;                       /* its hand, 900 from her: the hand's 1000 reaches, not its arm's 800 */
    pe_re2_room_begin(&r, 0x28);
    assert(runs(&r, &v, 90, -1, &hit) == 54 && hit.damage == 30 && r.rest == 15);
    s_part[0] = 1900;                                      /* 1100: it misses */
    pe_re2_room_begin(&r, 0x28);
    assert(runs(&r, &v, 90, -1, &hit) == -1);
    v = ahead(1200);                                       /* too near for its arm: it backs off first */
    pe_re2_room_begin(&r, 0x28);
    const PeRe2RoomStep s = pe_re2_room_step(&r, &v);
    assert(s.clip == 1 && s.back && s.ahead < 0);

    s_part[0] = 2100;                                      /* a plant's arms, on the frames its clip marks */
    v = ahead(3000);
    for (int kind = 0x2E; kind <= 0x39; kind += 11) {
        pe_re2_room_begin(&r, kind);
        assert(!pe_re2_room_hits(&r, &v, 0, 0, 0, &hit) || kind);
        assert(runs(&r, &v, 40, 12, &hit) == 13 && hit.damage == 15 && r.rest == 15);
    }
    s_part[0] = 1600;                                      /* its flower within 1500: it has her at once */
    pe_re2_room_begin(&r, 0x2E);
    assert(pe_re2_room_hits(&r, &v, 0, 0, 0, &hit) && hit.move == 9);
    v.may = 0;
    assert(!pe_re2_room_hits(&r, &v, 0, 0, 0, &hit));
    s_known = 0, v.may = 1;                                /* nothing known of its body: nothing hits */
    assert(!pe_re2_room_hits(&r, &v, 0, 0, 0, &hit) && runs(&r, &v, 40, 12, &hit) == -1);
    s_known = 1;
}

static void test_mr_x(void) {
    PeRe2Room r;
    PeRe2RoomHit hit;
    int wait[4] = {0};
    assert(pe_re2_mr_x_choose(wait, 1500, 0x100, 200, 0) == 6 && pe_re2_mr_x_choose(wait, 1500, -0x100, 200, 0) == 7);
    assert(pe_re2_mr_x_choose(wait, 2300, 0, 200, 0) == -1 && pe_re2_mr_x_choose(wait, 3500, 0, 200, 8) == 3);
    assert(pe_re2_mr_x_choose(wait, 1500, 0, 50, 0) == 2);
    wait[PE_RE2_X_PUNCH] = 5;
    assert(pe_re2_mr_x_choose(wait, 1500, 0, 200, 0) == 12);
    /* EM2A Em2a_att_t (his routine 7, move 15) is never set in EM2A.C: no wait, range, facing, life or roll picks it,
     * in a room or in a battle, which chooses with this too */
    for (int w = 0; w < 16; w++)
        for (int dist = 0; dist < 0x1000; dist += 0x40)
            for (int bearing = -0x800; bearing < 0x800; bearing += 0x40)
                for (int life = 0; life <= 200; life += 20)
                    for (int roll = 0; roll < 32; roll += 4) {
                        const int waits[4] = {w & 1, w & 2, w & 4, w & 8};
                        const int move = pe_re2_mr_x_choose(waits, dist, bearing, life, roll);
                        assert(move != 15 && (move == -1 || move == 2 || move == 3 || move == 6 || move == 7 || move == 12));
                    }
    PeRe2RoomView v = ahead(1500);
    s_byte = 0, s_part[0] = 1300, s_part[1] = 0;           /* his fist comes round to her */
    pe_re2_room_begin(&r, 0x2A);
    assert(runs(&r, &v, 30, -1, &hit) == 5 && hit.damage == 20 && r.wait[PE_RE2_X_PUNCH] == 0x23);
    s_part[0] = 0, s_part[1] = 1300;                       /* ... or goes by a quarter turn off */
    pe_re2_room_begin(&r, 0x2A);
    assert(runs(&r, &v, 30, -1, &hit) == -1);
}

/* How many frames till it spits, its clips `frames` long: -1 not within 200. `out` that step */
static int spits(PeRe2Room *r, const PeRe2RoomView *v, int frames, PeRe2RoomStep *out) {
    PeRe2RoomHit hit;
    for (int i = 0, cnt = 0; i < 200; i++) {
        *out = pe_re2_room_step(r, v);
        const int ended = ++cnt >= frames;
        if (ended) cnt = 0;
        assert(!pe_re2_room_hits(r, v, cnt, ended, 0, &hit));   /* whether it hits is the effect's to say */
        if (out->spit) return i;
    }
    return -1;
}

static void test_spits(void) {
    PeRe2Room r;
    PeRe2RoomStep s;
    PeRe2RoomView v = ahead(5000);
    int spat = 0;
    for (s_byte = 0; s_byte < 16; s_byte++) {              /* 3 in 16, 1000 to 6000 off (0x340) */
        pe_re2_room_begin(&r, 0x25);
        pe_re2_room_step(&r, &v);
        const int spit = s_byte == 6 || s_byte == 8 || s_byte == 9;
        assert(r.does == (spit ? PE_RE2_ROOM_SPITS : PE_RE2_ROOM_CHARGES));
        spat += spit;
    }
    assert(spat == 3);
    s_byte = 6;
    pe_re2_room_begin(&r, 0x25);
    assert(!spits(&r, &v, 40, &s) && s.spit == 0x1D081000u && s.clip == 11 && !s.spit_part && s.spit_ofs[0] == 1000 &&
           s.spit_ofs[1] == 0 && s.spit_ofs[2] == -100);
    const int again = spits(&r, &v, 40, &s);               /* its clip out, then 15 frames */
    assert(again >= 39 + 14 && again <= 39 + 17 && pe_re2_room_spit_move(0x25) == 11);
    v.dist = 7000;                                         /* it only charges from there */
    pe_re2_room_begin(&r, 0x25);
    pe_re2_room_step(&r, &v);
    assert(r.does == PE_RE2_ROOM_CHARGES);
    for (int kind = 0x2E; kind <= 0x39; kind += 0x39 - 0x2E) {
        s_byte = 0;                                        /* poison_time_tbl: 30 */
        v = ahead(4000 + 1);
        pe_re2_room_begin(&r, kind);
        assert(spits(&r, &v, 40, &s) == 8 && s.clip == 0 && s.spit_part == 11 && s.sound == 3);
        assert(s.spit == (kind == 0x2E ? 0x1D000C00u : 0x1D080C00u));   /* 8: poison */
        assert(spits(&r, &v, 40, &s) >= 90);               /* 90 frames before the next */
        v.dist = 9001;
        pe_re2_room_begin(&r, kind);
        assert(spits(&r, &v, 40, &s) == -1);
        v.dist = 6000, v.bearing = 0x101;                  /* not facing her */
        assert(spits(&r, &v, 40, &s) == -1);
        v = ahead(3999);                                   /* it swings from there */
        pe_re2_room_begin(&r, kind);
        assert(pe_re2_room_step(&r, &v).clip == 2);
    }
}

static void test_nothing_starts(void) {
    static const int k_kind[] = {0x22, 0x24, 0x25, 0x28, 0x2A, 0x2E, 0x39};
    for (int i = 0; i < 7; i++)
        for (s_byte = 0; s_byte < 256; s_byte += 5) {
            PeRe2Room r;
            PeRe2RoomView v = ahead(3200);
            v.may = 0;                                     /* she has just got away */
            pe_re2_room_begin(&r, k_kind[i]);
            for (int n = 0; n < 60; n++) {
                const PeRe2RoomStep s = pe_re2_room_step(&r, &v);
                assert(!s.spit && (k_kind[i] == 0x25 ? s.clip < 4 : s.clip < 0));   /* the spider stands and turns */
            }
        }
    assert(pe_re2_room_kind(0x22) && pe_re2_room_kind(0x39) && !pe_re2_room_kind(0x10) && !pe_re2_room_kind(0x20) && !pe_re2_room_kind(0x34));
}

int main(void) {
    test_licker_claw();
    test_licker_tongue();
    test_licker_leap();
    test_spider();
    test_by_parts();
    test_mr_x();
    test_spits();
    test_nothing_starts();
    puts("ok: RE2's enemies strike in the room");
    return 0;
}
