/* RE2's cockroaches in their pipe (pe_enemy_roach_re2.h): on its wall, flying at her, clinging, dropping, crushed. */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pe_enemy_roach_re2.h"

static unsigned s_seed;
static int any(void) { return (int)((s_seed = s_seed * 1103515245u + 12345u) >> 16 & 0xFF); }
static int s_fixed;
static int fixed(void) { return s_fixed; }
static int s_her[3];
static int spot(void *ctx, int grip, int out[3]) {
    (void)ctx;
    out[0] = s_her[0], out[1] = s_her[1] - 1000 - 10 * grip, out[2] = s_her[2];
    return 1;
}
static int frames(void *ctx, int move) { (void)ctx, (void)move; return 10; }
static int ground(void *ctx, const int pos[3]) { (void)ctx, (void)pos; return 0; }

static PeRe2RoachView view(const PeRe2Roach *r) {
    PeRe2RoachView v = {.her = {s_her[0], s_her[1], s_her[2]}, .alive = 1, .spot = spot, .frames = frames, .ground = ground, .rnd = any};
    v.dist = (int)hypot(r->pos[0] - s_her[0], r->pos[2] - s_her[2]);
    return v;
}
static int off_the_wall(const PeRe2Roach *r) {
    return abs((int)hypot(r->pos[2] - PE_RE2_PIPE_Z, r->pos[1] - PE_RE2_PIPE_Y) - PE_RE2_PIPE_R);
}
static PeRe2Roach new_one(void) {
    PeRe2Roach r;
    pe_re2_roach_begin(&r, (int[3]){-15000, -3600, -25133}, any);
    return r;
}

int main(void) {
    PeRe2Roaches all = {0};
    PeRe2Roach r = new_one();
    s_her[0] = -8000, s_her[1] = 0, s_her[2] = PE_RE2_PIPE_Z;
    /* it goes on the wall (Em29_Init, Em29_Dir_set), waits and runs about it (Em29_taiki, Em29_run), leaves it only to fly
     * (Em29_fly), and stays between the pipe's ends */
    assert(off_the_wall(&r) < 3);
    int seen[6] = {0}, low = 0, took = 0;
    for (int i = 0; i < 60000; i++) {
        PeRe2RoachView v = view(&r);
        const PeRe2RoachStep s = pe_re2_roach_step(&r, &all, &v);
        seen[r.does] = 1, took += s.took;
        if (r.does <= PE_RE2_ROACH_RUNS) assert(off_the_wall(&r) < 3 && !r.wings && r.grip < 0);
        low |= r.pos[1] > -200;
        assert(r.pos[0] >= -27000 && r.pos[0] <= -7300 && r.pos[1] < 1000);
        assert(all.on_her == (r.does == PE_RE2_ROACH_CLINGS) && !all.fatal);
    }
    assert(low && took > 3 && seen[0] && seen[1] && seen[2] && seen[3] && seen[4] && !seen[5]);
    /* on her it lets go by itself, and far sooner when she presses (Em29_hold), and drops back to the wall (Em29_fall) */
    int held[2] = {0};
    for (int press = 0; press < 2; press++) {
        r = new_one(), all = (PeRe2Roaches){.on_her = 1, .taken = 1}, r.does = PE_RE2_ROACH_CLINGS, r.grip = 0, r.at = r.free = 0;
        while (r.does == PE_RE2_ROACH_CLINGS) {
            PeRe2RoachView v = view(&r);
            v.press = press && held[press] % 2;
            pe_re2_roach_step(&r, &all, &v), held[press]++;
            assert(r.pos[1] == s_her[1] - 1000);
        }
        assert(!all.on_her);
        while (r.does == PE_RE2_ROACH_FALLS) { PeRe2RoachView v = view(&r); pe_re2_roach_step(&r, &all, &v); }
        assert(!all.taken && off_the_wall(&r) < 3);
    }
    assert(held[0] >= 91 && held[0] <= 106 && held[1] < 27);
    /* under her feet it dies (Em29_die1), only as she walks and only down there */
    for (int k = 0; k < 3; k++) {
        r = new_one(), all = (PeRe2Roaches){0};
        r.pos[0] = s_her[0], r.pos[1] = k == 2 ? -3600 : 0, r.pos[2] = PE_RE2_PIPE_Z + 10;
        PeRe2RoachView v = view(&r);
        v.walks = k != 1;
        assert(pe_re2_roach_step(&r, &all, &v).crushed == !k && (r.does == PE_RE2_ROACH_CRUSHED) == !k);
    }
    /* three on her for long enough, and the next is her death: none lets go then, and the others come */
    all = (PeRe2Roaches){.on_her = 3, .time = 226, .taken = 7};
    r = new_one(), r.does = PE_RE2_ROACH_FLIES, r.at = 2, r.grip = 5;
    memcpy(r.pos, s_her, sizeof r.pos), r.pos[1] -= 1050;
    PeRe2RoachView v = view(&r);
    assert(pe_re2_roach_step(&r, &all, &v).took && all.fatal && all.on_her == 4);
    for (int i = 0; i < 300; i++) pe_re2_roach_step(&r, &all, &v);
    assert(r.does == PE_RE2_ROACH_CLINGS);
    PeRe2Roach other = new_one();
    pe_re2_roach_step(&other, &all, &v);
    assert(other.does == PE_RE2_ROACH_FLIES);
    /* no two go for the same place (Em29_sel_hold) */
    all = (PeRe2Roaches){0}, s_fixed = 0;
    v.rnd = fixed;
    uint32_t places = 0;
    for (int i = 0; i < PE_RE2_ROACH_GRIPS; i++) {
        r = new_one(), r.does = PE_RE2_ROACH_FLIES;
        pe_re2_roach_step(&r, &all, &v);
        assert(!(places >> r.grip & 1)), places |= 1u << r.grip;
    }
    assert(places == 0xFFFFFFFFu);
    return 0;
}
