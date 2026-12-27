#include "pe_enemy_mr_x_where_re2.h"

/* EM2A.C Em2a_where: the direction from the player to him, not the reverse. */
int pe_re2_mr_x_where_step(int bearing) {
    const int away = ((bearing + 0x800) & 0xFFF);
    return away > 0x800 ? -8 : away ? 8 : 0;
}
