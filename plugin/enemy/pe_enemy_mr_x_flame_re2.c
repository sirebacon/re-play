#include "pe_enemy_mr_x_flame_re2.h"

/* EM2A_SUB.C Dm_eff, Dm_eff_flame. Each flame starts in the local frame of its part. */
void pe_re2_mr_x_flame(int weapon, int facing, PeMrXEffect effect, void *ctx) {
    static const struct {
        unsigned part, direction;
        int16_t offset[3];
    } flames[] = {
        {8, 6834, {330, 100, 200}}, {8, 5734, {290, -300, -300}},
        {2, 6476, {300, 0, 0}}, {2, 6476, {-400, 0, 0}},
        {6, 6476, {-300, -400, 0}}, {5, 6476, {300, -100, 0}},
        {13, 5256, {100, 100, 0}}
    };
    if (weapon != 10) return;
    for (unsigned i = 0; i < sizeof flames / sizeof *flames; ++i)
        effect(ctx, 0x5040000 | flames[i].direction, facing, flames[i].part, flames[i].offset);
}
