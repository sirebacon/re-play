#include <assert.h>
#include "pe_enemy_mr_x_cri_re2.h"

int main(void) {
    /* Em2a_cri */
    PeRe2MrXCri c = {0};
    for (int age = 0; age < 7; age++) {
        pe_re2_mr_x_cri_step(&c, age, 0);
        assert(c.move == 2 && c.frame == age);
    }
    pe_re2_mr_x_cri_step(&c, 7, 0);
    assert(c.move == 12 && c.frame == 9);
    for (int age = 8; age <= 61; age++) pe_re2_mr_x_cri_step(&c, age, 0);
    assert(c.move == 13 && c.frame == 0);
    for (int age = 62; age <= 210; age++) pe_re2_mr_x_cri_step(&c, age, 0);
    assert(c.frame == 0x74);
    const int origin[3] = {0, 0, 0};
    int at[3] = {0, 0, 300}, height = 0;
    pe_re2_mr_x_cri_position(2, 0, 0, origin, at, &height);
    assert(at[0] == 300 && at[2] == 300 && height == 25);
    pe_re2_mr_x_cri_position(12, 0, 0, origin, at, &height);
    assert(at[0] == 550 && height == 25);
    at[0] = 1900;
    at[2] = 270;
    pe_re2_mr_x_cri_position(12, 0, 0x800, origin, at, &height);
    assert(at[0] == 2000 && at[2] == 270 && height == 26);
    pe_re2_mr_x_cri_position(13, 0, 0x800, origin, at, &height);
    assert(at[0] == 2000 && height == 27);
    return 0;
}
