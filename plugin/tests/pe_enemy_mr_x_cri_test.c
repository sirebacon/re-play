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
    return 0;
}
