#include <assert.h>
#include "pe_enemy_mr_x_walk_re2.h"

int main(void) {
    /* Em2a_walk, Em2a_walkf */
    PeRe2MrXWalk walk = {0};
    assert(pe_re2_mr_x_walk_step(&walk, 0, 0x157C) == 0x30 && walk.move == 1);
    assert(pe_re2_mr_x_walk_step(&walk, 0, 0x157D) == 0x20 && walk.move == 8);
    assert(pe_re2_mr_x_walk_step(&walk, 0, 0xED8) == 0x20);
    assert(pe_re2_mr_x_walk_step(&walk, 0, 0xED7) == 0x30);
    assert(pe_re2_mr_x_walk_step(&walk, 0x100, 0x1964) == 0x30);
    assert(pe_re2_mr_x_walk_step(&walk, 0x100, 0x1965) == 0x20);
    return 0;
}
