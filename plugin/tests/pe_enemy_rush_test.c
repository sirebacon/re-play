/* EM10.C Em10_mv0d (pe_enemy_rush_re2.h). */
#include <assert.h>
#include <stdio.h>
#include "pe_enemy_flinch_re2.h"
#include "pe_enemy_rush_re2.h"

static int s_rnd, s_asked;
static int rnd(void *ctx) { (void)ctx; s_asked++; return s_rnd; }
static int frames_of(int move, void *ctx) { (void)move, (void)ctx; return 10; }

/* 1 time in 16 after a sway and 4 after a reel, within 4000; 8 after a jerk, within 5000 */
static void starts(void) {
    static const int k_in[] = {16, 4, 8}, k_far[] = {4000, 4000, 5000};
    for (int after = 0; after < 3; after++) {
        int n = 0;
        for (s_rnd = 0; s_rnd < 256; s_rnd++) n += pe_re2_rush_starts(after, k_far[after] - 1, 0, rnd, NULL);
        assert(n == 256 / k_in[after]);
        s_rnd = 0;
        assert(!pe_re2_rush_starts(after, k_far[after], 0, rnd, NULL));
        assert(pe_re2_rush_starts(after, 100, -0x200, rnd, NULL) && pe_re2_rush_starts(after, 100, 0x1FF, rnd, NULL));
        s_asked = 0;
        assert(!pe_re2_rush_starts(after, 100, 0x200, rnd, NULL) && !pe_re2_rush_starts(after, 100, -0x201, rnd, NULL) && !s_asked);
    }
}

static void goes(void) {
    enum { FRAMES = 30 };
    int16_t speed[3 * FRAMES];
    for (int i = 0; i < FRAMES; i++) speed[3 * i] = (int16_t)(100 * i), speed[3 * i + 1] = 7, speed[3 * i + 2] = (int16_t)(-10 * i);
    PeRe2Rush r;
    pe_re2_rush_begin(&r);
    int along = 0, across = 0;
    for (int i = 0; i < FRAMES; i++) {
        int go[2], turn, takes;
        assert(r.on && pe_re2_rush_step(&r, FRAMES, speed, go, &turn, &takes) == i);
        assert(takes == (i >= 17 && i < FRAMES - 1));
        assert(turn == (takes ? 0 : i ? 0x10 : 0x90));
        /* two frames' way in one, and a quarter of it again in the next */
        assert(go[0] == (i < 2 ? 0 : i & 1 ? 50 : 200) && go[1] == (i < 2 ? 0 : -20));
        along += go[0], across += go[1];
    }
    assert(!r.on && along == 14 * 250 && across == -28 * 20);
    int go[2], turn, takes;
    pe_re2_rush_begin(&r);
    assert(!pe_re2_rush_step(&r, 1, NULL, go, &turn, &takes) && !r.on && !go[0] && !takes);
    assert(pe_re2_rush_takes(1799, 0xFF) && pe_re2_rush_takes(0, -0x100));
    assert(!pe_re2_rush_takes(1800, 0) && !pe_re2_rush_takes(100, 0x100) && !pe_re2_rush_takes(100, -0x101));
}

/* missed: it lies on its face (move 23) with its nerve whole again, and gets up from there (move 8) */
static void misses(void) {
    PeRe2Fall d;
    PeRe2Nerve n = {.nerve = -4, .gone = 1};
    int frame, rose = 0;
    s_rnd = 5;
    pe_re2_fall_lies(&d, 0, rnd, NULL);
    pe_re2_nerve_missed(&n, rnd, NULL);
    assert(n.nerve == 21 && !n.gone);
    for (int i = 0; i < 400; i++) {
        const int move = pe_re2_fall_step(&d, 0, &frame, frames_of, rnd, NULL);
        if (move < 0) { assert(rose); break; }
        assert(move == (d.stage == PE_RE2_FALL_LYING || !rose ? 23 : 8) || move == 8);
        rose |= move == 8;
    }
    assert(rose && d.stage == PE_RE2_FALL_OVER);
}

int main(void) {
    starts(), goes(), misses();
    puts("ok: a hit zombie throws itself at her, and lies on its face when it misses, as RE2's");
    return 0;
}
