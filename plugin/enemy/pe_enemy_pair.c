/* See pe_enemy_pair.h */
#include <math.h>
#include <string.h>
#include "pe_enemy_pair.h"

void pe_pair_clear(PePairPath *p) { memset(p, 0, sizeof *p); }

int pe_pair_add(PePairPath *p, int step, const int16_t *travel, int frames) {
    if (step < 0 || step >= PE_PAIR_STEPS || !travel || frames <= 0 || frames > PE_PAIR_FRAMES - p->used) return -1;
    p->from[step] = (short)p->used, p->frames[step] = (short)frames;
    for (int i = 0; i < frames; i++) p->at[p->used + i][0] = travel[3 * i], p->at[p->used + i][1] = travel[3 * i + 2];
    p->used += frames;
    return 0;
}

int pe_pair_at(const PePairPath *p, int step, int frame, double out[2]) {
    if (step < 0 || step >= PE_PAIR_STEPS || !p->frames[step]) return 0;
    const int last = p->frames[step] - 1;
    const short *at = p->at[p->from[step] + (frame < 0 ? 0 : frame > last ? last : frame)];
    out[0] = at[0], out[1] = at[1];
    return 1;
}

void pe_pair_lay(const double at[2], int facing, double per, double out[2]) {
    const double a = facing * 3.14159265358979323846 / 2048, s = sin(a), c = cos(a), x = at[0], z = at[1];
    out[0] = (s * x - c * z) / per, out[1] = (c * x + s * z) / per;
}
