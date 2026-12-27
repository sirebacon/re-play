#include <assert.h>
#include "pe_enemy_mr_x_where_re2.h"

int main(void) {
    /* Em2a_where */
    assert(pe_re2_mr_x_where_step(0x800) == 0);
    assert(pe_re2_mr_x_where_step(0x400) == -8);
    assert(pe_re2_mr_x_where_step(-0x400) == 8);
    return 0;
}
