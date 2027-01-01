/* RE2's crow in the air, in a made-up room */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_enemy_crow_re2.h"

static PeRe2RoomCollision s_room;
static unsigned s_seed;
static int rnd(void) { return (s_seed = s_seed * 1103515245u + 12345u) >> 16 & 0xFF; }
static int frames(void *ctx, int move) {
    static const int k_n[] = {15, 4, 21, 16, 10, 8, 24, 33, 16, 6, 40, 40};
    (void)ctx;
    return k_n[move];
}
static PeRe2Collider wall(int x0, int z0, int x1, int z1) {
    return (PeRe2Collider){x0, z0, x1, z1, 0, 4 << 6, 0x1F, 0x8400, (uint16_t)(s_room.count + 1)};
}
static void room(int half) {
    const int out = half + 1000;
    s_room.count = 0;
    s_room.entries[s_room.count] = wall(-out, -out, -half, out), s_room.count++;
    s_room.entries[s_room.count] = wall(half, -out, out, out), s_room.count++;
    s_room.entries[s_room.count] = wall(-out, -out, out, -half), s_room.count++;
    s_room.entries[s_room.count] = wall(-out, half, out, out), s_room.count++;
}
static PeRe2CrowView view(const PeRe2CrowFlight *c, int x, int z) {
    PeRe2CrowView v = {.room = &s_room, .her = {x, 0, z}, .dist = (int)hypot(x - c->pos[0], z - c->pos[2]), .alive = 1, .may = 1,
                       .frames = frames, .rnd = rnd};
    v.touches = v.dist < 450 + c->radius && -c->pos[1] < 3310;
    return v;
}

/* it pecks: its body goes by what its foot would have moved, so the foot stays, and it ends where it stood (Em21_foot_set) */
static void pecks(void) {
    int down = 0;
    room(9000);
    for (unsigned seed = 1; seed < 60 && !down; seed++) {
        PeRe2CrowFlight c;
        s_seed = seed;
        pe_re2_crow_begin(&c, 0, (int[3]){0, -2500, 0}, 0, 0);
        for (int i = 0; i < 4000; i++) {
            PeRe2CrowView v = view(&c, 8500, 0);
            const int x = c.pos[0], z = c.pos[2];
            v.stride[0] = 3, v.stride[1] = -2;
            const int at = c.at;
            pe_re2_crow_step(&c, &v);
            if (c.does != PE_RE2_CROW_WAITS) break;
            if (c.pos[0] == x - 3 && c.pos[2] == z + 2) down++;
            else assert((c.pos[0] == x && c.pos[2] == z) || (c.pos[0] == 0 && c.pos[2] == 0 && at != c.at));
        }
    }
    assert(down > 20);
}

/* it sits where it is until she is near, runs or shoots; then it is up and stays in the room */
static void wakes(void) {
    room(9000);
    for (int why = 0; why < 4; why++) {
        PeRe2CrowFlight c;
        s_seed = 5 + (unsigned)why;
        pe_re2_crow_begin(&c, 0, (int[3]){0, -250, 0}, 0, 0);
        for (int i = 0; i < 600; i++) {
            PeRe2CrowView v = view(&c, 5000, 0);
            pe_re2_crow_step(&c, &v);
            assert(c.does == PE_RE2_CROW_WAITS && c.pos[1] == -250 && !c.pos[0]);
        }
        int left = 0, most = 0;
        for (int i = 0; i < 400; i++) {
            PeRe2CrowView v = view(&c, why == 1 ? 1700 : 5000, 0);
            v.may = 0, v.runs = why == 2, v.shot = why == 3;
            pe_re2_crow_step(&c, &v);
            left |= c.does == PE_RE2_CROW_TAKES_OFF;
            if (-c.pos[1] > most) most = -c.pos[1];
            assert(abs(c.pos[0]) < 9000 && abs(c.pos[2]) < 9000);
        }
        assert(left == (why > 0) && (why ? most > 1500 : most == 250));
    }
}

/* one placed high up glides down, and can't be hit at first */
static void glides(void) {
    PeRe2CrowFlight c;
    room(9000);
    pe_re2_crow_begin(&c, 0x40, (int[3]){-6000, -4000, 0}, 0, 0);
    int glided = 0;
    for (int i = 0; i < 60 && c.does != PE_RE2_CROW_FLIES; i++) {
        PeRe2CrowView v = view(&c, -4500, 0);
        const PeRe2CrowStep s = pe_re2_crow_step(&c, &v);
        assert(c.does != PE_RE2_CROW_TAKES_OFF);
        if (c.does == PE_RE2_CROW_GLIDES && ++glided <= 12 && glided > 1) assert(s.safe && c.pos[1] == -4000 && s.move == 6);
        if (glided > 15) assert(!s.safe);
    }
    assert(glided > 12 && c.pos[1] > -4000 && !c.glides);
}

/* flat out into a wall it drops, and gets up; along one it turns away */
static void walls(void) {
    int dropped = 0, landed = 0;
    room(9000);
    for (unsigned seed = 1; seed < 40; seed++) {
        PeRe2CrowFlight c;
        s_seed = seed;
        pe_re2_crow_begin(&c, 0, (int[3]){7000, -2500, 0}, 0, 1);
        c.speed = 290;
        for (int i = 0; i < 300; i++) {
            PeRe2CrowView v = view(&c, 8500, 0);
            v.may = 0;
            const int was = c.does;
            const PeRe2CrowStep s = pe_re2_crow_step(&c, &v);
            if (was != PE_RE2_CROW_DROPS && c.does == PE_RE2_CROW_DROPS) dropped++, assert(s.sound == 3 && s.move == 9);
            if (was == PE_RE2_CROW_DROPS && s.sound == 5) landed++, assert(c.pos[1] == -250);
            assert(c.pos[0] <= 8651 && c.wall <= 12);
        }
    }
    assert(dropped > 5 && landed > 5);
}

/* it goes for her when she is before it, not when another has her; and flies into her only at speed */
static void her(void) {
    int took = 0, dived = 0;
    room(9000);
    for (unsigned seed = 1; seed < 80; seed++) {
        PeRe2CrowFlight c;
        s_seed = seed * 77;
        pe_re2_crow_begin(&c, 0, (int[3]){-3000, -2500, 0}, 0, 1);
        PeRe2CrowView v = view(&c, 1000, 0);
        v.taken = 1;
        PeRe2CrowStep s = pe_re2_crow_step(&c, &v);
        assert(!s.takes && c.does != PE_RE2_CROW_DIVES);
        pe_re2_crow_begin(&c, 0, (int[3]){-3000, -2500, 0}, 0, 1);
        v.taken = 0;
        s = pe_re2_crow_step(&c, &v);
        took += s.takes, dived += c.does == PE_RE2_CROW_DIVES;
        assert(!s.takes || pe_re2_crow_at_her(&c));
    }
    assert(took > 50 && dived > 0 && dived < 20);
    /* told that one has her they come and flutter about her; told it is done they leave */
    PeRe2CrowFlight c;
    s_seed = 9;
    pe_re2_crow_begin(&c, 0, (int[3]){-3000, -2500, 0}, 0, 1);
    pe_re2_crow_tell(&c, 0);
    int came = 0;
    for (int i = 0; i < 200 && !came; i++) {
        PeRe2CrowView v = view(&c, 1000, 0);
        v.taken = 1;
        const PeRe2CrowStep s = pe_re2_crow_step(&c, &v);
        assert(!s.takes && !s.hits);
        came = c.does == PE_RE2_CROW_PECKS;
    }
    assert(came);
    pe_re2_crow_tell(&c, 1);
    pe_re2_crow_begin(&c, 0, (int[3]){-3000, -2500, 0}, 0, 1);
    pe_re2_crow_let_go(&c, 1, rnd);
    assert(c.does == PE_RE2_CROW_FLIES && !pe_re2_crow_at_her(&c));
}

/* shot it falls to the ground, away from her; it gets up, or with its last it stays */
static void shot(void) {
    room(9000);
    for (int last = 0; last < 2; last++) {
        PeRe2CrowFlight c;
        double m[3][3];
        s_seed = 3;
        pe_re2_crow_begin(&c, 0, (int[3]){0, -3000, 0}, 0, 1);
        pe_re2_crow_shot(&c, (int[3]){2000, 0, 0}, last);
        int over = 0, down = 0, rolled = 0;
        for (int i = 0; i < 100 && !over && c.does == PE_RE2_CROW_IS_SHOT; i++) {
            PeRe2CrowView v = view(&c, 2000, 0);
            v.may = 0;
            over = pe_re2_crow_step(&c, &v).over;
            down |= c.pos[1] == -250, rolled |= c.roll != 0;
        }
        assert(down && rolled && !c.roll && (c.at == 6 || !last) && !over && c.pos[0] < -500);
        pe_re2_crow_matrix(&c, m);
        assert(fabs(m[0][0] - cos(c.dir * acos(-1.0) / 2048)) < 1e-9 && fabs(m[1][1] - 1) < 1e-9);
    }
}

/* Em21_dead_normal: a while still, then a kick or a few beats, and longer still each time; over at last. Counts its
 * twitches and frames until it is */
static int dead(unsigned seed, int hurry, int *twitches) {
    PeRe2CrowFlight c;
    s_seed = seed, *twitches = 0;
    pe_re2_crow_begin(&c, 0, (int[3]){0, -3000, 0}, 0, 1);
    pe_re2_crow_shot(&c, (int[3]){2000, 0, 0}, 1);
    int kicks = 0, still = 0, at = 0, waits = 0;
    for (int i = 0; i < 2000; i++) {
        PeRe2CrowView v = view(&c, 2000, 0);
        v.may = 0, v.hurry = hurry;
        const PeRe2CrowStep s = pe_re2_crow_step(&c, &v);
        kicks += c.at == 5;
        if (c.at == 6 && at != 6) {
            assert(c.timer <= 150 && c.cnt == c.timer && (at != 5 || (c.timer >= 25 && c.timer < 57)));
            waits = c.timer, still = 0;
        }
        if (c.at == 6) still++;
        if (c.at == 7 && at == 6) {
            ++*twitches;
            assert(still == waits + 1);
            assert(waits > 90 ? c.frame == 11 && c.cnt == 6 : (c.frame == 0 && c.cnt == 12) || (c.frame == 11 && c.cnt == 7));
        }
        at = c.at;
        if (s.over) { assert(kicks); return i; }
    }
    assert(!"it never lies still");
    return 0;
}
static void twitches(void) {
    int n;
    for (unsigned seed = 1; seed < 300; seed++) {
        const int all = dead(seed, 0, &n);
        assert(n >= 4 && n <= 13);                         /* 25 to 56 and 10 to 25 more each time, until over 150 */
        const int once = dead(seed, 1, &n);
        assert(n == 1 && once < all);                      /* the fight waits for it alone */
    }
}

/* Em21_dm: the row for each weapon */
static void rows(void) {
    static const uint8_t k_is[20] = {[5] = PE_RE2_CROW_BLOWN, [6] = PE_RE2_CROW_BLOWN, [7] = PE_RE2_CROW_THROWN, [8] = PE_RE2_CROW_THROWN,
                                     [9] = PE_RE2_CROW_BLOWN, [10] = PE_RE2_CROW_BLOWN, [11] = PE_RE2_CROW_BLOWN,
                                     [12] = PE_RE2_CROW_BOLTED, [17] = PE_RE2_CROW_BLOWN};
    for (int w = 1; w < 20; w++) assert(pe_re2_crow_death(w) == (k_is[w] ? k_is[w] : PE_RE2_CROW_IS_SHOT));
}
/* One at `x` killed with `weapon` from `from` */
static PeRe2CrowFlight killed(unsigned seed, int x, int up, int weapon, int from) {
    PeRe2CrowFlight c;
    s_seed = seed;
    pe_re2_crow_begin(&c, 0, (int[3]){x, -up, 0}, 700, 1);
    c.death = (uint8_t)pe_re2_crow_death(weapon);
    pe_re2_crow_shot(&c, (int[3]){from, 0, 0}, 1);
    return c;
}
static PeRe2CrowStep goes_on(PeRe2CrowFlight *c, int from, int flying, int hurry) {
    PeRe2CrowView v = view(c, from, 0);
    v.may = 0, v.flying = flying, v.hurry = hurry;
    return pe_re2_crow_step(c, &v);
}

/* Em21_dm01: all of it comes off at once, by limbs, and it is over when the last part is down */
static void blown(void) {
    unsigned any = 0, all = ~0u;
    room(9000);
    for (unsigned seed = 1; seed < 200; seed++) {
        PeRe2CrowFlight c = killed(seed, 0, 3000, 5, 2000);
        const PeRe2CrowStep s = goes_on(&c, 2000, 0, 0);
        assert(s.blown && (s.heading & 0xFFF) == 0x800 && s.blood == 3 && s.feathers >= 8 && s.feathers <= 11 && s.sound < 0);
        static const unsigned k_limb[5] = {0x6, 0x38, 0x1C0, 0x800, 0x1000};
        for (int i = 0; i < 5; i++) assert((s.burst & k_limb[i]) == 0 || (s.burst & k_limb[i]) == k_limb[i]);
        any |= s.burst, all &= s.burst;
        assert(pe_re2_crow_beaten(&c));
        for (int i = 0; i < 20; i++) {
            const PeRe2CrowStep n = goes_on(&c, 2000, 1, 1);
            assert(!n.over && !n.blown && c.pos[1] == -3000);
        }
        assert(goes_on(&c, 2000, 0, 0).over);
    }
    assert(any == (1u << PE_RE2_CROW_PARTS) - 1 && all == 0x601);
    /* one already falling from a lesser shot comes apart as well, one that is dead doesn't */
    PeRe2CrowFlight c = killed(1, 0, 3000, 2, 2000);
    c.last = 0;
    goes_on(&c, 2000, 0, 0);
    assert(c.does == PE_RE2_CROW_IS_SHOT);
    c.death = PE_RE2_CROW_BLOWN;
    pe_re2_crow_shot(&c, (int[3]){2000, 0, 0}, 1);
    assert(c.does == PE_RE2_CROW_BLOWN && goes_on(&c, 2000, 0, 0).blown);
    pe_re2_crow_shot(&c, (int[3]){2000, 0, 0}, 1);
    assert(!goes_on(&c, 2000, 1, 0).blown);
}

/* Em21_dm03: 600 a frame straight back; into a wall it bounces off by 20 a frame and drops */
static void thrown(void) {
    room(9000);
    PeRe2CrowFlight c = killed(4, 0, 1500, 7, 2000);
    PeRe2CrowStep s = goes_on(&c, 2000, 0, 0);
    assert(s.sound == 3 && s.move == 9 && s.feathers >= 5 && s.feathers <= 8 && c.pos[0] == -600 && !c.pos[2]);
    int landed = 0, n = 0;
    while (!s.over && n++ < 200) s = goes_on(&c, 2000, 0, 0), landed += s.sound == 5;
    assert(landed == 1 && s.over && s.move == 11 && c.pos[1] == -250 && c.pos[0] < -6000 && c.pos[0] > -9000);
    int cried = 0;
    c = killed(4, -7000, 4000, 8, 2000), s.over = 0, landed = n = 0;
    while (!s.over && n++ < 200) s = goes_on(&c, 2000, 0, 0), landed += s.sound == 5, cried += s.sound == 3;
    assert(landed == 1 && cried == 2 && c.pos[1] == -250 && c.pos[0] > -8950 && c.pos[0] < -8000);
}

/* Em21_dm02, Em21_dead_bow */
static void bolted(void) {
    double m[3][3];
    int least = 99, most = 0;
    for (unsigned seed = 1; seed < 200; seed++) {
        for (int hurry = 0; hurry < 2; hurry++) {
            room(9000);
            PeRe2CrowFlight c = killed(seed, -6000, 3000, 12, 1000);
            PeRe2CrowStep s = goes_on(&c, 1000, 0, hurry);
            /* half of 800 a frame along the floor, and up after it */
            assert(s.sound == 3 && s.feathers >= 3 && s.feathers <= 6 && c.pos[0] <= -6360 && c.pos[0] >= -6400 && c.pos[1] < -3000);
            int n = 0, beats = 0, at = 0, hung[3] = {0};
            while (!s.over && n++ < 3000) {
                const int was = c.does;
                s = goes_on(&c, 1000, 0, hurry);
                if (c.does != PE_RE2_CROW_PINNED) { assert(c.does == PE_RE2_CROW_BOLTED); continue; }
                if (was != PE_RE2_CROW_PINNED) {
                    memcpy(hung, c.pos, sizeof hung);
                    assert(s.move == 4 && s.frame == 3 && c.pos[0] < -8800 && c.pos[1] < -1500 && pe_re2_crow_beaten(&c));
                    assert((c.roll & 0x7FF) == 0x400 && !c.dir);                 /* a wall across x */
                    pe_re2_crow_matrix(&c, m);
                    assert(fabs(m[1][1]) < 1e-9 && fabs(fabs(m[0][1]) - 1) < 1e-9);
                }
                if (c.at == 2 && at != 2) beats++, assert(c.cnt >= 5 && c.cnt <= 40 && !(c.cnt % 5));
                if (c.at == 1 || c.at == 2) assert(!memcmp(hung, c.pos, sizeof hung));
                at = c.at;
            }
            assert(s.over && c.pos[1] == -250 && !c.roll && !c.pitch && s.move == 11);
            if (hurry) assert(beats == 1);
            else least = beats < least ? beats : least, most = beats > most ? beats : most;
        }
    }
    assert(least >= 4 && most <= 13 && most > least);
    /* a wall across z has it the other way */
    room(9000);
    PeRe2CrowFlight c = killed(2, 0, 3000, 12, 1000);
    c = (PeRe2CrowFlight){0};
    pe_re2_crow_begin(&c, 0, (int[3]){0, -3000, -6000}, 0, 1);
    c.death = PE_RE2_CROW_BOLTED, pe_re2_crow_shot(&c, (int[3]){0, 0, 1000}, 1);
    for (int n = 0; n < 60 && c.does != PE_RE2_CROW_PINNED; n++) {
        PeRe2CrowView v = view(&c, 0, 1000);
        pe_re2_crow_step(&c, &v);
    }
    assert(c.does == PE_RE2_CROW_PINNED && c.pos[2] < -8800 && (c.pitch & 0x7FF) == 0x400 && !c.roll);
    /* no wall near: it comes down, slides and twitches as any other */
    room(29000);
    c = killed(3, 0, 1500, 12, 5000);
    int n = 0, twitched = 0;
    PeRe2CrowStep s = {0};
    while (!s.over && n++ < 3000) s = goes_on(&c, 5000, 0, 0), assert(c.does != PE_RE2_CROW_PINNED), twitched |= c.does == PE_RE2_CROW_IS_SHOT && c.at == 7;
    assert(s.over && twitched && c.pos[1] == -250 && c.pos[0] < -3000);
}

int main(void) {
    pecks(), wakes(), glides(), walls(), her(), shot(), twitches(), rows(), blown(), thrown(), bolted();
    puts("crow ok");
    return 0;
}
