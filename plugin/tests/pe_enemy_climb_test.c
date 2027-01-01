/* RE2's lickers off the floor, in a made-up room */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_enemy_climb_re2.h"

enum { CLIMBED = 0x8200, SOLID = 0x8400 };
/* the way it faces, on the ground plan */
static int heading(const PeOnSurface *b) {
    double way[3];
    pe_on_surface_way(b, 0, (double[3]){1, 0, 0}, way);
    return (int)lround(atan2(-way[2], way[0]) * 2048 / acos(-1.0)) & 0xFFF;
}
static PeRe2RoomCollision s_room;

static PeRe2Collider wall(int x0, int z0, int x1, int z1, unsigned id) {
    static uint16_t slot;
    return (PeRe2Collider){x0, z0, x1, z1, 0, 4 << 6, 0xF, (uint16_t)id, ++slot};    /* four floors high */
}
static int frames(void *ctx, int move) { (void)ctx; return move == 0x11 || move == 0x10 ? 50 : move == 0x12 || move == 0xC ? 8 : 20; }
/* what walks goes 100 a frame; the rest stand */
static void travel(void *ctx, int move, int frame, int16_t out[3]) {
    (void)ctx;
    memset(out, 0, 3 * sizeof *out);
    if (move == 0 || move == 1) out[0] = (int16_t)(100 * (frame + 1));
    if (move == 0x1B) out[2] = (int16_t)(-67 * (frame + 1));               /* sideways, down its wall */
}
static PeRe2ClimbView view(void) {
    return (PeRe2ClimbView){.room = &s_room, .her = {20000, 0, 0}, .dist = 20000, .alive = 1, .frames = frames, .travel = travel};
}
static void faces(const PeOnSurface *b, int x, int y, int z) {
    double m[3][3];
    pe_on_surface_matrix(b, m);
    assert(fabs(m[0][0] - x) < 1e-9 && fabs(m[1][0] - y) < 1e-9 && fabs(m[2][0] - z) < 1e-9);
}

static void surfaces(void) {
    PeOnSurface b = {{0}, 0, {{0}}};
    pe_on_surface_floor(&b);
    assert(pe_on_surface_which(&b) == PE_RE_ON_FLOOR);
    faces(&b, 1, 0, 0);
    b.facing = 0x400;                                      /* a quarter turn faces -z */
    faces(&b, 0, 0, -1);
    assert(heading(&b) == 0x400 && !pe_on_surface_bearing(&b, (int[3]){0, 0, -500}));
    assert(pe_on_surface_bearing(&b, (int[3]){500, 0, 0}) == -0x400);
    b.facing = 0;
    pe_on_surface_tips(&b, 2, 1);                          /* on a wall to its -x, head down */
    assert(pe_on_surface_which(&b) == PE_RE_ON_WALL_X_PLUS);
    faces(&b, 0, 1, 0);
    pe_on_surface_tips(&b, 2, 1);
    assert(pe_on_surface_which(&b) == PE_RE_ON_CEILING);
    /* on each, a step toward a thing lessens how far off it is: Goto00_super's signs */
    static const int k_tip[6][2] = {{0, 0}, {0, 2}, {2, -1}, {2, 1}, {0, 1}, {0, -1}};
    for (int on = 0; on < 6; on++) {
        pe_on_surface_floor(&b);
        pe_on_surface_tips(&b, k_tip[on][0], k_tip[on][1]);
        assert(pe_on_surface_which(&b) == on);
        for (int f = 0; f < 0x1000; f += 0x155) {
            const int to[3] = {700, -900, 400};
            b.facing = f;
            for (int i = 0; i < 80; i++) pe_on_surface_face_by(&b, pe_on_surface_bearing(&b, to), 0x40);
            double m[3][3], along = 0, flat = 0;
            pe_on_surface_matrix(&b, m);
            for (int i = 0; i < 3; i++) {
                const double off = on < 2 ? i == 1 : on < 4 ? i == 0 : i == 2;
                along += m[i][0] * to[i] * !off, flat += to[i] * to[i] * !off;
            }
            assert(along > 0.99 * sqrt(flat));
        }
    }
}

/* one hanging lets go when it hears her, and lands the right way up, a quarter turn's facing */
static void hanging(void) {
    PeRe2Climber c;
    PeRe2ClimbView v = view();
    s_room = (PeRe2RoomCollision){.ceiling = -5400};
    assert(!pe_re2_climb_begin(&c, PE_RE2_LICKER, 0x0000, (int[3]){0, 0, 0}, 0, 0));
    assert(!pe_re2_climb_begin(&c, PE_RE2_LICKER, 0x0010, (int[3]){0, 0, 0}, 0, 0));
    assert(pe_re2_climb_begin(&c, PE_RE2_LICKER, 0x0502, (int[3]){100, -5400, 200}, 959, 0) && c.does == PE_RE2_HANGS);
    assert(pe_on_surface_which(&c.on) == PE_RE_ON_CEILING);
    v.dist = 2000;
    for (int i = 0; i < 100; i++) assert(!pe_re2_climb_step(&c, &v).landed && c.on.pos[1] == -5400);
    v.dist = 9000, v.walks = 1;                            /* a step that far off is not heard */
    pe_re2_climb_step(&c, &v);
    assert(!c.at);
    v.dist = 2900;
    PeRe2ClimbStep s = pe_re2_climb_step(&c, &v);
    assert(c.at == 1 && s.move == 3);
    v.walks = 0;
    int n = 0, was = c.on.pos[1], let_go = 0, landing = 0;
    do {
        s = pe_re2_climb_step(&c, &v), n++;
        assert(c.on.pos[1] >= was && c.on.pos[1] <= 0);
        was = c.on.pos[1], let_go |= s.move == 0x12, landing |= s.move == 0x13;
    } while (!s.landed && n < 200);
    assert(s.landed && let_go && landing && c.does == PE_RE2_ON_FLOOR && !c.on.pos[1] && !(c.on.facing & 0x3FF));
    /* the stronger kind has it on other moves; one held for the script waits for its word */
    int word = 5;
    v = view(), v.loud = 1, v.free0 = &word;
    assert(pe_re2_climb_begin(&c, PE_RE2_LICKER2, 0x0503, (int[3]){0, -5400, 0}, 0, 0) && c.does == PE_RE2_SCENE);
    for (int i = 0; i < 50; i++) assert(!pe_re2_climb_step(&c, &v).landed && !word && c.on.pos[1] == -5400);
    word = 1;
    assert(pe_re2_climb_step(&c, &v).freed);
    s = pe_re2_climb_step(&c, &v);
    assert(s.move == 0xC && c.on.pos[1] > -5400);
    for (n = 0; !s.landed && n < 200; n++) s = pe_re2_climb_step(&c, &v);
    assert(s.landed && s.move == 0xD);
}

/* nearly dead: to the wall, up it, and over her along the ceiling */
static void climbing(void) {
    PeRe2Climber c;
    PeRe2ClimbView v = view();
    s_room = (PeRe2RoomCollision){.count = 2, .ceiling = -7200};
    s_room.entries[0] = wall(-9000, -9000, -8000, 9000, CLIMBED);
    s_room.entries[1] = wall(-9000, -30000, 20000, -20000, CLIMBED);
    assert(pe_re2_climb_may(PE_RE2_LICKER, 0x10, 49, 4) && !pe_re2_climb_may(PE_RE2_LICKER, 0x10, 50, 4) &&
           !pe_re2_climb_may(PE_RE2_LICKER, 0, 20, 0) && !pe_re2_climb_may(PE_RE2_LICKER2, 0x10, 20, 0));
    pe_re2_climb_starts(&c, PE_RE2_LICKER, (int[3]){-4000, 0, 0}, 0x400, 0);
    v.her[0] = 3000, v.dist = 7000;
    int on_wall = 0, on_ceiling = 0, turned = 0, n = 0;
    PeRe2ClimbStep s = {0};
    for (; !s.landed && n < 3000; n++) {
        const int was = pe_on_surface_which(&c.on), x = c.on.pos[0], turning = c.does == PE_RE2_CLIMBS && c.at == 3 && !c.there;
        s = pe_re2_climb_step(&c, &v);
        const int on = pe_on_surface_which(&c.on);
        if (turning && was == on && !c.there) turned++, assert(abs(abs(c.on.pos[0] - x) - 0x30) < 2);   /* Wall_turning */
        v.dist = (int)hypot(c.on.pos[0] - v.her[0], c.on.pos[2] - v.her[2]);
        if (on == PE_RE_ON_WALL_X_PLUS) {
            on_wall = 1;
            assert(abs(c.on.pos[0] + 8000) < 60);           /* against the wall it found, the nearest */
            if (was == on) assert(!c.unhurt);
        }
        if (on == PE_RE_ON_CEILING && c.does == PE_RE2_CREEPS) {
            if (!on_ceiling) assert(abs(c.on.pos[1] + 7200) < 60 && c.on.pos[0] > -8000);
            on_ceiling = 1;
        }
        assert(c.on.pos[1] <= 0 && c.on.pos[1] >= -7300);
    }
    assert(turned > 3);
    assert(on_wall && on_ceiling && s.landed && fabs(c.on.pos[0] - 3000.0) < 2600);
    /* with no wall to climb it stays on the floor */
    s_room.count = 0;
    pe_re2_climb_starts(&c, PE_RE2_LICKER, (int[3]){0, 0, 0}, 0, 0);
    for (n = 0, s = (PeRe2ClimbStep){0}; !s.landed && n < 100; n++) s = pe_re2_climb_step(&c, &v);
    assert(s.landed);
}

/* round a block and into a corner, until it hears her */
static void patrol(void) {
    PeRe2Climber c;
    PeRe2ClimbView v = view();
    s_room = (PeRe2RoomCollision){.count = 1, .ceiling = -7200};
    s_room.entries[0] = wall(-8000, -8000, 0, 8000, CLIMBED);
    assert(pe_re2_climb_begin(&c, PE_RE2_LICKER, 0x0101, (int[3]){0, -3000, 0}, 0x400, 0) && c.does == PE_RE2_PATROLS);
    c.wall = s_room.entries[0].slot;
    int sides = 0;
    for (int i = 0; i < 4000; i++) {
        assert(!pe_re2_climb_step(&c, &v).landed && c.on.pos[1] == -3000);
        sides |= 1 << c.side;
        if (c.at != 1) continue;
        static const int k_on[4] = {PE_RE_ON_WALL_X_PLUS, PE_RE_ON_WALL_Z_MINUS, PE_RE_ON_WALL_X_MINUS, PE_RE_ON_WALL_Z_PLUS};
        assert(pe_on_surface_which(&c.on) == k_on[c.side]);
        assert(c.on.pos[c.side & 1 ? 2 : 0] == pe_re_walls_edge(&s_room.entries[0], c.side));
    }
    assert(sides == 15);                                   /* all the way round */
    /* another wall across its way: onto that */
    s_room.count = 2, s_room.entries[1] = wall(-1000, -9000, 9000, -8000, CLIMBED);
    pe_re2_climb_begin(&c, PE_RE2_LICKER, 0x0101, (int[3]){0, -3000, 0}, 0x400, 0);
    c.wall = s_room.entries[0].slot;
    for (int i = 0; i < 2000 && c.side != PE_RE_SIDE_Z_PLUS; i++) pe_re2_climb_step(&c, &v);
    assert(c.side == PE_RE_SIDE_Z_PLUS && c.on.pos[2] == -8000 && pe_on_surface_which(&c.on) == PE_RE_ON_WALL_Z_PLUS);
    /* a shot: down the wall and off its foot, on the floor beside it */
    v.loud = 1;
    PeRe2ClimbStep s = pe_re2_climb_step(&c, &v);
    int n = 0;
    for (; !s.landed && n < 1000; n++) s = pe_re2_climb_step(&c, &v);
    assert(s.landed && !c.on.pos[1] && c.on.pos[2] == -8000 + 0x64F && !(c.on.facing & 0x3FF));
}

static void hurt(void) {
    PeRe2ClimbView v = view();
    s_room = (PeRe2RoomCollision){.ceiling = -7200};
    for (int kind = PE_RE2_LICKER; kind <= PE_RE2_LICKER2; kind += 2)
        for (int dead = 0; dead < 2; dead++) {
            PeRe2Climber c;
            PeRe2ClimbStep s = {0};
            pe_re2_climb_begin(&c, kind, 0x0502, (int[3]){0, -5400, 0}, 0, 0);
            assert(pe_re2_climb_hit(&c, dead) && !pe_re2_climb_hit(&c, 0));
            int n = 0, sound = 0;
            for (; !s.landed && !s.over && n < 400; n++) s = pe_re2_climb_step(&c, &v), sound |= 1 << (s.sound + 1);
            assert(!c.on.pos[1] && s.landed == !dead && s.over == dead && sound & 1 << 8 && !!(sound & 1 << 9) == dead);
            assert(s.move == (dead ? 0xB : kind == PE_RE2_LICKER ? 0x16 : 0x10));
        }
    /* Em22_die_leap, Em24_die_wall_v, Em22_die_wall, Em22_die_wall_v */
    for (int kind = PE_RE2_LICKER; kind <= PE_RE2_LICKER2; kind += 2) {
        PeRe2Climber leap;
        pe_re2_climb_leap_hit(&leap, kind, (int[3]){0, -2000, 0}, 0, 0, 1);
        PeRe2ClimbStep pose = pe_re2_climb_step(&leap, &v);
        assert(pose.move == (kind == PE_RE2_LICKER ? 25 : 19));
        assert(leap.on.pos[1] == -2000 + 0x546 + 0x30);
        for (int i = 0; !pose.over && i < 200; ++i) pose = pe_re2_climb_step(&leap, &v);
        assert(pose.over && pose.move == 11 && !leap.on.pos[1]);
    }
    /* Em24_dm_fall */
    for (int side = 0; side < 4; side++) {
        PeRe2Climber wall_hit;
        pe_re2_climb_begin(&wall_hit, PE_RE2_LICKER2, 0x0502, (int[3]){0, -5400, 0}, 0, 0);
        wall_hit.wall = 1;
        wall_hit.side = side;
        wall_hit.way = 2;
        assert(pe_re2_climb_hit(&wall_hit, 0));
        const PeRe2ClimbStep pose = pe_re2_climb_step(&wall_hit, &v);
        assert(pose.move == (side < 2 ? 17 : 18));
    }
    PeRe2Climber c;
    pe_re2_climb_begin(&c, PE_RE2_LICKER, 0, (int[3]){0, 0, 0}, 0, 0);
    assert(!pe_re2_climb_hit(&c, 1));                      /* on the floor it is the host's */
    pe_re2_climb_starts(&c, PE_RE2_LICKER, (int[3]){0, 0, 0}, 0, 0);
    c.unhurt = c.on_way_up = 1;
    assert(!pe_re2_climb_hit(&c, 0) && pe_re2_climb_hit(&c, 1));
}

static void turns_away(void) {
    int state = 0;
    s_room = (PeRe2RoomCollision){.count = 1};
    s_room.entries[0] = wall(2000, -5000, 3000, 5000, SOLID);
    assert(pe_re2_licker_turns_away(&s_room, 0, (int[3]){0, 0, 0}, 0, 12, &state) == -12);   /* square to it */
    assert(pe_re2_licker_turns_away(&s_room, 0, (int[3]){0, 0, 0}, 0x100, 12, &state) == -12);   /* and goes on so */
    assert(!pe_re2_licker_turns_away(&s_room, 0, (int[3]){0, 0, 0}, 0x800, 12, &state) && !state);
    assert(pe_re2_licker_turns_away(&s_room, 0, (int[3]){0, 0, 0}, 0x100, 12, &state) == 12);
}

/* its word and facing begin it again just as it is */
static void words(void) {
    for (unsigned code = 0; code < 6; code++)
        for (int tips = 0; tips < 4; tips++) {
            PeRe2Climber c, again;
            double was[3][3], now[3][3];
            pe_re2_climb_begin(&c, PE_RE2_LICKER, 0x4001 | code << 8, (int[3]){1, 2, 3}, 0x155, 0);
            pe_on_surface_tips(&c.on, 1, tips);
            pe_on_surface_matrix(&c.on, was);
            const unsigned word = pe_re2_climb_word(&c, 0x4011);
            assert((word & 0xF0FF) == 0x4011);
            pe_on_surface_matrix(&c.on, now);
            pe_re2_climb_begin(&again, PE_RE2_LICKER, word, c.on.pos, c.on.facing, 0);
            assert(!memcmp(&again.on, &c.on, sizeof c.on));
            for (int i = 0; i < 9; i++) assert(fabs(was[i / 3][i % 3] - now[i / 3][i % 3]) < 0.002);
        }
}

/* Em22_search_lv0 and lv1: a step is heard at first only under 3000; once it listens, under 5000. A shot or a run is heard
 * at any range. */
static void listens(void) {
    const PeRe2ClimbView step = {.alive = 1, .dist = 4000, .walks = 1}, far = {.alive = 1, .dist = 6000, .walks = 1},
                         near = {.alive = 1, .dist = 2000, .walks = 1}, run = {.alive = 1, .dist = 20000, .loud = 1},
                         still = {.alive = 1, .dist = 1000};
    assert(pe_re2_licker_hears(&near) && !pe_re2_licker_hears(&step) && pe_re2_licker_hears(&run) && !pe_re2_licker_hears(&still));
    assert(pe_re2_licker_listens(&step) && !pe_re2_licker_listens(&far) && pe_re2_licker_listens(&run) && !pe_re2_licker_listens(&still));
    const PeRe2ClimbView dead = {.dist = 100, .walks = 1, .loud = 1};
    assert(!pe_re2_licker_listens(&dead));
}

int main(void) {
    listens();
    words();
    surfaces();
    hanging();
    climbing();
    patrol();
    hurt();
    turns_away();
    puts("ok");
    return 0;
}
