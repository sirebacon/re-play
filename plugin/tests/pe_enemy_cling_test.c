/* RE2's moth and G's fourth form on a wall, in a made-up room */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_enemy_cling_re2.h"
#include "pe_enemy_jump_re2.h"

static PeRe2RoomCollision s_room;
static unsigned s_seed = 1;
static int rnd(void) { return (s_seed = s_seed * 1103515245u + 12345u) >> 16 & 0xFF; }
static int frames(void *ctx, int move) {
    static const int k_n[] = {20, 8, 40, 20, 4, 40, 5, 60, 20, 26, 14};
    (void)ctx;
    return k_n[move];
}
static void room(int half) {
    const int out = half + 1000;
    const int box[4][4] = {{-out, -out, -half, out}, {half, -out, out, out}, {-out, -out, out, -half}, {-out, half, out, out}};
    s_room.count = 0;
    for (int i = 0; i < 4; i++, s_room.count++)
        s_room.entries[s_room.count] = (PeRe2Collider){box[i][0], box[i][1], box[i][2], box[i][3], 0, 6 << 6, 0x1F, 0x9400, (uint16_t)(i + 1)};
}
static PeRe2MothView view(void) { return (PeRe2MothView){.room = &s_room, .frames = frames, .rnd = rnd}; }

/* it goes twice in a fight, as it is brought below two thirds and one third */
static void flees(void) {
    int limit = 2;
    assert(!pe_re2_moth_flees(150, 150, &limit) && !pe_re2_moth_flees(100, 150, &limit));
    assert(pe_re2_moth_flees(99, 150, &limit) && !pe_re2_moth_flees(60, 150, &limit) && pe_re2_moth_flees(49, 150, &limit));
    assert(!pe_re2_moth_flees(1, 150, &limit));
}

/* away from her to a wall, on to it, a while there, and down again */
static void to_a_wall(void) {
    int on = 0;
    for (int half = 5000; half <= 9000; half += 500) {
        room(half);
        PeRe2Moth m;
        int hung = 0, down = 0, seen[8] = {0};
        pe_re2_moth_goes(&m, (int[3]){0, 0, 0}, 0, (int[2]){3000, 200});
        assert(m.along == 0x800);
        for (int i = 0; i < 6000 && !down; i++) {
            PeRe2MothView v = view();
            v.her[0] = 3000, v.her[1] = 200;
            const PeRe2MothStep s = pe_re2_moth_step(&m, &v);
            seen[m.does] = 1, down = s.down;
            hung += m.does == PE_RE2_MOTH_HANGS;
            assert(s.frame >= 0 && s.frame < frames(NULL, s.move) && m.pos[1] <= 0 && m.pos[1] > -9000);
            if (m.does == PE_RE2_MOTH_HANGS) {
                double way[3][3];
                pe_re2_moth_matrix(&m, way);
                assert(s.move == 5 || s.move == 8);
                assert(fabs(way[1][0] + 1) < 1e-9 && abs(m.pos[0]) > half - 800);      /* head up, at the wall */
            }
        }
        assert(down && m.does == PE_RE2_MOTH_FIGHTS && m.pos[1] == 0 && !m.tilt && !m.rock);
        assert(seen[PE_RE2_MOTH_FLIES] && (hung ? hung >= 134 && hung <= 167 : seen[PE_RE2_MOTH_SETTLES]));
        on += hung > 0;
    }
    assert(on);
}

/* one placed on its wall waits for its script, or a hit */
static void waits(void) {
    for (int hit = 0; hit < 2; hit++) {
        PeRe2Moth m;
        pe_re2_moth_hangs(&m, (int[3]){-5000, -2900, 0}, 0, 0);
        assert(m.pos[0] == -5000 + 783);
        for (int i = 0; i < 900; i++) {
            const PeRe2MothView v = view();
            assert(!pe_re2_moth_step(&m, &v).down && m.does == PE_RE2_MOTH_HANGS && m.pos[1] == -2900);
        }
        int down = 0, sound = 0;
        for (int i = 0; i < 200 && !down; i++) {
            PeRe2MothView v = view();
            v.hit = hit, v.freed = !hit;
            const PeRe2MothStep s = pe_re2_moth_step(&m, &v);
            down = s.down, sound |= s.sound == 7;
        }
        assert(down && sound && m.pos[1] == 0);
    }
    PeRe2Moth m;
    pe_re2_moth_hangs(&m, (int[3]){-5000, -2900, 0}, 0, 1);
    assert(m.pos[0] == -5000);
}

/* how the room draws it agrees with how a fight does */
static void lies(void) {
    for (int dir = 0; dir < 0x1000; dir += 0x400) {
        PeRe2Moth m;
        double want[3][3];
        int16_t rot[3];
        pe_re2_moth_hangs(&m, (int[3]){0, -2900, 0}, dir, 1);
        pe_re2_moth_matrix(&m, want), pe_re2_moth_lies(&m, rot);
        const double k = acos(-1.0) / 2048, y[3][3] = {{cos(dir * k), 0, sin(dir * k)}, {0, 1, 0}, {-sin(dir * k), 0, cos(dir * k)}};
        const double cx = cos(rot[0] * k), sx = sin(rot[0] * k), cz = cos(rot[2] * k), sz = sin(rot[2] * k);
        const double on[3][3] = {{cz, -sz, 0}, {cx * sz, cx * cz, -sx}, {sx * sz, sx * cz, cx}};
        for (int r = 0; r < 3; r++)
            for (int c = 0; c < 3; c++)
                assert(fabs(on[r][0] * y[0][c] + on[r][1] * y[1][c] + on[r][2] * y[2][c] - want[r][c]) < 1e-9);
    }
}

/* G: only high up, near a wall, and not jumping straight at her */
static void meets(void) {
    room(9000);
    assert(pe_re2_g4_meets(&s_room, 0, (int[3]){7000, -4000, 0}, (int[2]){7400, 0}, 0x200) >= 0);
    assert(pe_re2_g4_meets(&s_room, 0, (int[3]){7000, -4000, 0}, (int[2]){7400, 0}, 0x20) < 0);
    assert(pe_re2_g4_meets(&s_room, 0, (int[3]){7000, -3000, 0}, (int[2]){7400, 0}, 0x200) < 0);
    assert(pe_re2_g4_meets(&s_room, 0, (int[3]){0, -4000, 0}, (int[2]){400, 0}, 0x200) < 0);
}
static void clings(void) {
    for (int side = 0; side < 4; side++)
        for (int dir = 0x40; dir < 0x1000; dir += 0x155) {
            PeRe2G4Cling c;
            int go, n = 0, far = 0, off = 0;
            pe_re2_g4_clings(&c, side, dir, 4000);
            assert(c.move == 7 || c.move == 16);
            const int along = side & 1 ? 0 : 0x400;
            for (; !off; n++) {
                off = pe_re2_g4_cling_step(&c, n >= 22 ? 0x300 : 0, 25, 0x7F, &go);
                far += go;
                if (n == 14) assert(((c.dir - along) & 0x7FF) == 0);         /* it lies along the wall */
            }
            assert(n == 25 && c.rise == 4000 - 8 * 147 && far == 400 + 360 + 320 + 280 + 240 + 200 + 160 + 120 + 80 + 40 && c.speed == 300);
            assert(((c.dir - along) & 0x7FF) == (c.move == 16 ? 0x180 : 0));
        }
    assert(pe_re2_g4_spring.bite[0].damage == 30 && pe_re2_g4_spring.bite[0].below == 1500);
}

int main(void) {
    flees(), to_a_wall(), waits(), lies(), meets(), clings();
    puts("cling ok");
    return 0;
}
