#ifndef PE_ENEMY_MR_X_FLAME_RE2_H
#define PE_ENEMY_MR_X_FLAME_RE2_H
#include <stdint.h>
typedef void (*PeMrXEffect)(void *ctx, uint32_t bit, int dir, unsigned part, const int16_t offset[3]);
void pe_re2_mr_x_flame(int weapon, int facing, PeMrXEffect effect, void *ctx);
#endif
