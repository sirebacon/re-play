#include <assert.h>
#include "pe_enemy_young_walk_re2.h"

static int roll(void) { return 0; }

int main(void) {
    /* Em27_mv01, Em27_mv01_br, Em27_mv02 */
    /* Em27_Move, Em27_Move_type00, Em27_mv00: an idle young stays still. */
    PeYoungWalk w = {0};
    PeYoungStep idle = pe_re2_young_walk_step(&w, 100, 0, 0, 0, 1, 0, roll);
    assert(!idle.speed && !idle.grip && !idle.turn && !w.phase && !w.routine);
    pe_re2_young_walk_begin(&w);
    PeYoungStep s = pe_re2_young_walk_step(&w, 3000, 0, 0, 0x100, 1, 0, roll);
    assert(s.move == 0 && s.speed == 100 && w.timer == 19);
    s = pe_re2_young_walk_step(&w, 2999, 0x80, 0, 0, 1, 0, roll);
    assert(!s.move);
    s = pe_re2_young_walk_step(&w, 2999, 0x7F, 0, 0, 1, 0, roll);
    assert(s.move == 2 && s.speed == 300 && w.height == 180 && s.turn == 40);
    s = pe_re2_young_walk_step(&w, 699, 0, 0, 0, 0, 0, roll);
    assert(!s.grip);
    s = pe_re2_young_walk_step(&w, 699, 0, 0, 0, 1, 0, roll);
    assert(s.grip);
    for (int i = 0; i < 30 && w.routine == 2; i++) s = pe_re2_young_walk_step(&w, 700, 0, 0, 0, 1, 0, roll);
    assert(!s.grip && w.routine == 1 && !w.height);
    /* Em27_mv05, Em27_mv07 */
    w = (PeYoungWalk){.routine = 5, .speed = 1};
    for (int i = 0; i < 2; i++) s = pe_re2_young_walk_step(&w, 3000, 0, 0, 0, 1, 0, roll);
    assert(s.move == 1 && w.phase == 2 && w.timer == 30);
    w = (PeYoungWalk){.routine = 7, .phase = 2, .timer = 60};
    s = pe_re2_young_walk_step(&w, 2500, 0, 0, 0, 1, 0, roll);
    assert(!s.move);
    s = pe_re2_young_walk_step(&w, 2499, 0, 0, 0, 1, 0, roll);
    assert(s.move == 13);
    pe_re2_young_walk_step(&w, 2499, 0, 0, 0, 1, 1, roll);
    assert(w.routine == 1 && w.speed == 100);
    return 0;
}
