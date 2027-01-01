/* RE2's giant spider on the ceiling and walls, in a made-up room */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_enemy_spider_re2.h"

static PeRe2RoomCollision s_room;
static unsigned s_seed;
static int rnd(void) { return (s_seed = s_seed * 1103515245u + 12345u) >> 16 & 0xFF; }
static int frames(void *ctx, int move) { (void)ctx; return move == 0xE ? 32 : move == 0xC ? 30 : 17; }
static PeRe2Collider wall(int x0, int z0, int x1, int z1) {
    return (PeRe2Collider){x0, z0, x1, z1, 0, 4 << 6, 0x1F, 0x8400, (uint16_t)(s_room.count + 1)};
}
/* 16000 square, its floors four up */
static void room(void) {
    s_room.count = 0;
    s_room.entries[s_room.count] = wall(-9000, -9000, -8000, 9000), s_room.count++;
    s_room.entries[s_room.count] = wall(8000, -9000, 9000, 9000), s_room.count++;
    s_room.entries[s_room.count] = wall(-9000, -9000, 9000, -8000), s_room.count++;
    s_room.entries[s_room.count] = wall(-9000, 8000, 9000, 9000), s_room.count++;
}
static PeRe2SpiderView view(const PeRe2SpiderClimb *c, int x, int z) {
    return (PeRe2SpiderView){.room = &s_room, .her = {x, 0, z}, .dist = (int)hypot(x - c->pos[0], z - c->pos[2]), .may = 1,
                             .stride = 40, .frames = frames, .rnd = rnd};
}
static void lies(const PeRe2SpiderClimb *c, int axis, const double want[3]) {
    double m[3][3];
    pe_re2_spider_matrix(c, m);
    for (int i = 0; i < 3; i++) assert(fabs(m[i][axis] - want[i]) < 1e-6);
}
/* its word and facing bring back the same body, and its angles draw it */
static void same_again(const PeRe2SpiderClimb *c, unsigned type) {
    PeRe2SpiderClimb again;
    double a[3][3], b[3][3];
    int facing;
    const unsigned word = pe_re2_spider_word(c, type, &facing);
    pe_re2_spider_resume(&again, word, c->pos, facing, &s_room);
    pe_re2_spider_matrix(c, a), pe_re2_spider_matrix(&again, b);
    for (int i = 0; i < 9; i++) assert(fabs(a[i / 3][i % 3] - b[i / 3][i % 3]) < 1e-6);
    assert(again.place == c->place && (c->place != PE_RE2_SPIDER_WALL || (again.side == c->side && again.wall)));
}

static void placed(void) {
    PeRe2SpiderClimb c;
    assert(!pe_re2_spider_begin(&c, 0, (int[3]){0}, 0x123));
    assert(pe_re2_spider_begin(&c, 0x43, (int[3]){0, -7200, 0}, 0x400) && c.place == PE_RE2_SPIDER_CEILING && c.tough);
    lies(&c, 1, (double[3]){0, -1, 0});                    /* feet up; its head the way it doesn't go */
    lies(&c, 0, (double[3]){0, 0, 1});
    assert(c.down == -5950);
    /* on each wall, head down, its feet to the wall */
    static const int k_out[4][2] = {{1, 0}, {0, -1}, {-1, 0}, {0, 1}};
    for (int side = 0; side < 4; side++) {
        assert(pe_re2_spider_begin(&c, 0x40u + 4 + (unsigned)side * 2, (int[3]){0, -3600, 0}, 0) && c.side == side && !c.tough);
        lies(&c, 0, (double[3]){0, 1, 0});
        lies(&c, 1, (double[3]){-k_out[side][0], 0, -k_out[side][1]});
        assert(c.down == -5950);
    }
    pe_re2_spider_begin(&c, 9, (int[3]){0, -1800, 0}, 0);
    assert(c.down == -3960);
}

/* From each wall it turns to her side of it, runs that way, takes 20 when it gets to her, and goes back up */
static void walls(void) {
    static const int k_at[4][2] = {{-7970, 0}, {0, 7970}, {7970, 0}, {0, -7970}};
    for (int side = 0; side < 4; side++) {
        for (int way = -1; way <= 1; way += 2) {
            PeRe2SpiderClimb c;
            const int her[2] = {k_at[side][0] * 7 / 8 + (side & 1 ? way * 4000 : 0), k_at[side][1] * 7 / 8 + (side & 1 ? 0 : way * 4000)};
            pe_re2_spider_begin(&c, 0x20u + 4 + (unsigned)side * 2, (int[3]){k_at[side][0], -2400, k_at[side][1]}, 0);
            int hits = 0, best = 99999, up = 0;
            for (int f = 0; f < 3000 && c.place == PE_RE2_SPIDER_WALL; f++) {
                PeRe2SpiderView v = view(&c, her[0], her[1]);
                const PeRe2SpiderStep s = pe_re2_spider_step(&c, &v);
                if (!hits && v.dist < best) best = v.dist;
                hits += s.hits;
                if (!(f % 37)) same_again(&c, 0x20);
                up = c.pos[1];
            }
            assert(hits == 20 && best < 2000 && c.place == PE_RE2_SPIDER_CEILING);
            assert(up <= c.down && !c.crosses && !c.turns_over && c.no_wall);
        }
    }
}

/* On the ceiling it comes after her, drips and spits, and takes to a wall she stands by; two never cross at once */
static void ceiling(void) {
    int drips = 0, spits = 0, walled = 0, back = 0;
    for (s_seed = 1; s_seed < 12; s_seed += 1) {
        const unsigned seed = s_seed;
        PeRe2SpiderClimb c;
        pe_re2_spider_begin(&c, 0x42, (int[3]){0, -7200, 0}, 0);
        int was = c.place;
        for (int f = 0; f < 6000; f++) {
            PeRe2SpiderView v = view(&c, 6800, 500);
            const PeRe2SpiderStep s = pe_re2_spider_step(&c, &v);
            assert(abs(c.pos[0]) <= 8000 && abs(c.pos[2]) <= 8000);
            drips += s.spit == 0x1D0A1000, spits += s.spit && s.spit != 0x1D0A1000;
            if (c.place != was && c.place == PE_RE2_SPIDER_WALL) walled++, assert(c.side == 2 && c.pos[1] == -5950);
            if (c.place != was && c.place == PE_RE2_SPIDER_CEILING) back++, assert(c.pos[1] == -7200);     /* back at its height */
            was = c.place;
            assert(c.place != PE_RE2_SPIDER_FLOOR && !s.landed);
            if (!(f % 97)) same_again(&c, 0x42);
        }
        s_seed = seed;
    }
    assert(drips && spits && walled && back);
    /* the other one crossing holds it off */
    PeRe2SpiderClimb c;
    pe_re2_spider_begin(&c, 0x42, (int[3]){0, -7200, 0}, 0);
    for (int f = 0; f < 6000; f++) {
        PeRe2SpiderView v = view(&c, 6800, 500);
        v.other.is = v.other.crosses = 1, v.other.x = -9000;
        pe_re2_spider_step(&c, &v);
        assert(c.place == PE_RE2_SPIDER_CEILING);
    }
}

static void falls(void) {
    PeRe2SpiderClimb c;
    /* a light hit only stings; a heavy one drops it, but not a tough one */
    pe_re2_spider_begin(&c, 0x42, (int[3]){0, -7200, 0}, 0x200);
    assert(pe_re2_spider_hit(&c, 0, 0, 0) == PE_RE2_SPIDER_FLINCHES);
    pe_re2_spider_begin(&c, 0x43, (int[3]){0, -7200, 0}, 0x200);
    assert(pe_re2_spider_hit(&c, 1, 0, 0) == PE_RE2_SPIDER_FLINCHES);
    for (int from = 0; from < 5; from++)
        for (int dies = 0; dies < 2; dies++) {
            pe_re2_spider_begin(&c, from ? 0x42u + (unsigned)from * 2 : 0x42, (int[3]){0, -5000, 0}, 0x200);
            assert(pe_re2_spider_hit(&c, 1, 0, dies) == PE_RE2_SPIDER_FALLS);
            int f = 0, landed = 0, over = 0, y = c.pos[1];
            for (; f < 200 && !landed && !over; f++) {
                PeRe2SpiderView v = view(&c, 3000, 0);
                const PeRe2SpiderStep s = pe_re2_spider_step(&c, &v);
                assert(c.pos[1] >= y || c.pos[1] == 0);
                y = c.pos[1], landed = s.landed, over = s.over;
            }
            assert(y == 0 && landed == !dies && over == dies && c.place == PE_RE2_SPIDER_FLOOR && !c.roll);
            lies(&c, 1, (double[3]){0, 1, 0});
            if (!from) assert(c.dir == 0x200);
        }
    /* going from ceiling to wall nothing puts it off but its death */
    pe_re2_spider_begin(&c, 0x42, (int[3]){0, -5000, 0}, 0);
    c.turns_over = 1;
    assert(pe_re2_spider_hit(&c, 1, 0, 0) == PE_RE2_SPIDER_GOES_ON && pe_re2_spider_hit(&c, 0, 0, 1) == PE_RE2_SPIDER_FALLS);
}

/* Em25_Set_child: 6 to 9 from one killed by a heavy round, 1 or 2 shaken off it up there, none otherwise */
static int s_byte;
static int byte(void) { return s_byte; }
static void death(void) {
    /* Em25_Die_ftl00, Em25_Die_nml00, Em25_Die_nml102 and Em25_Dead. */
    for (int landed = 0; landed <= 1; ++landed) {
        for (int heavy = 0; heavy <= 1; ++heavy) {
            PeRe2SpiderDeath d;
            s_byte = heavy ? 31 : 0;
            pe_re2_spider_death_begin(&d, heavy, landed, byte);
            assert(d.move == 12 && d.frame == (landed ? 180 : 0));
            assert(d.dead_at == (heavy && !landed ? 12 : 180));
            while (d.frame < 205) assert(!pe_re2_spider_death_step(&d));
            const int pause = 30 + s_byte;
            for (int i = 1; i < pause; ++i) {
                assert(!pe_re2_spider_death_step(&d));
                assert(d.move == 12 && d.frame == 205);
            }
            assert(!pe_re2_spider_death_step(&d) && d.move == 13 && d.frame == 0);
            for (int i = 0; i < 68; ++i) assert(pe_re2_spider_death_step(&d) == (i == 67));
        }
    }
}

/* EM25_S0.C Em25_Die_nml00 and Em25_Die_nml102 leave it lying at Life 1 (Die_weak) but for Em25_Die_ftl00 and
 * Em25_Die_H2SO4's No_redie; Em25_Dead twitches it every 30 to 61 frames; a shot at it then is Em25_Die_nml30 or
 * Em25_Die_ftl30, with Em25_Set_child's young (none from the Sparkshot, Dmg_type 14) */
static void weak_body(void) {
    for (int w = 1; w < 20; ++w)
        for (int landed = 0; landed <= 1; ++landed) {
            const int heavy = pe_re2_spider_heavy(w) || w == 9;
            assert(pe_re2_spider_redies(w, landed) == (w != 11 && (landed || !heavy)));
        }
    PeRe2SpiderDeath d;
    s_byte = 0;
    pe_re2_spider_death_begin(&d, 0, 0, byte);
    d.weak = pe_re2_spider_redies(2, 0);
    assert(d.weak && pe_re2_spider_body(&d));
    for (int i = 0; i < 2000; ++i) assert(!pe_re2_spider_death_step(&d));   /* it lies, twitching, and the fight stays */
    int twitches = 0;
    for (int i = 0; i < 2000; ++i) {
        pe_re2_spider_death_step(&d);
        twitches += d.move == 13 && d.frame == 1;
    }
    assert(twitches == 2000 / (68 + 30));                                    /* a twitch, 30 frames still, again */
    s_byte = 3;
    assert(pe_re2_spider_death_again(&d, 2) == 4 && !pe_re2_spider_body(&d) && d.move == 13 && d.frame == 0);
    assert(pe_re2_spider_death_again(&d, 2) == 0);                           /* a second death is its last */
    for (int i = 0; i < 68; ++i) assert(pe_re2_spider_death_step(&d) == (i == 67));
    for (int w = 1; w < 20; ++w) {
        pe_re2_spider_death_begin(&d, 0, 1, byte);
        d.weak = 1;
        s_byte = 0;
        const int n = pe_re2_spider_death_again(&d, w);
        assert(n == (w == 14 ? 0 : pe_re2_spider_heavy(w) || w == 9 ? 6 : 1));
    }
    pe_re2_spider_death_begin(&d, 1, 0, byte);                               /* not weak: one twitch ends it */
    assert(!pe_re2_spider_body(&d) && pe_re2_spider_death_again(&d, 2) == 0);
}

static void young(void) {
    for (int w = 1; w < 20; w++) {
        const int heavy = w == 5 || w == 6 || w == 7 || w == 8 || w == 17;
        assert(pe_re2_spider_heavy(w) == heavy);
        for (s_byte = 0; s_byte < 256; s_byte++) {
            for (int aloft = 0; aloft < 2; aloft++) assert(pe_re2_spider_young(w, aloft, 1, byte) == (heavy ? 6 + (s_byte & 3) : 0));
            assert(pe_re2_spider_young(w, 1, 0, byte) == (heavy ? 1 + (s_byte & 1) : 0) && !pe_re2_spider_young(w, 0, 0, byte));
        }
    }
    /* Em26_Mv_fall: 40 faster every frame, 800 at the most */
    PeRe2YoungFall f = {.up = 7200};
    int n = 1, was = 7200;
    for (int spd = 40; !pe_re2_young_falls(&f, 0); n++, spd += spd < 800 ? 40 : 0) assert(was - f.up == spd), was = f.up;
    assert(!f.up && n == 19);                              /* 40 * (1 + ... + 19) = 7600 */
    f = (PeRe2YoungFall){.up = 100};
    assert(!pe_re2_young_falls(&f, 50) && f.up == 60 && pe_re2_young_falls(&f, 50) && f.up == 50);      /* onto water */
}

int main(void) {
    room();
    placed();
    walls();
    ceiling();
    falls();
    death();
    weak_body();
    young();
    puts("ok");
    return 0;
}
