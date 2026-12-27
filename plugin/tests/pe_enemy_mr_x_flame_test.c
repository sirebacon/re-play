#include <assert.h>
#include "pe_enemy_mr_x_flame_re2.h"

static void check(void *ctx, uint32_t bit, int dir, unsigned part, const int16_t offset[3]) {
    const unsigned parts[] = {8, 8, 2, 2, 6, 5, 13};
    const unsigned directions[] = {6834, 5734, 6476, 6476, 6476, 6476, 5256};
    const int x[] = {330, 290, 300, -400, -300, 300, 100};
    unsigned *count = ctx;
    assert(*count < 7 && part == parts[*count] && dir == 0x400);
    assert(bit == (0x5040000 | directions[*count]) && offset[0] == x[*count]);
    ++*count;
}

int main(void) {
    /* Dm_eff_flame */
    unsigned count = 0;
    pe_re2_mr_x_flame(17, 0x400, check, &count);
    assert(!count);
    pe_re2_mr_x_flame(10, 0x400, check, &count);
    assert(count == 7);
    return 0;
}
