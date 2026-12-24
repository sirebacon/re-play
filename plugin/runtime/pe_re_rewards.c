#include "pe_re_rewards.h"

#include <string.h>

static const uint8_t k_mark[5] = {'R', 'P', 'R', 'W', 1};    /* the last is the version */

void pe_re_rewards_encode(const PeReRewards *r, uint8_t out[PE_RE_REWARDS_BYTES]) {
    memcpy(out, k_mark, sizeof k_mark);
    for (int i = 0; i < 4; i++) {
        out[5 + i] = (uint8_t)(r->items >> 8 * i);
        out[9 + i] = (uint8_t)(r->unlocked >> 8 * i);
    }
}

int pe_re_rewards_decode(const uint8_t *bytes, unsigned n, PeReRewards *r) {
    *r = (PeReRewards){0};
    if (n != PE_RE_REWARDS_BYTES || memcmp(bytes, k_mark, sizeof k_mark)) return -1;
    for (int i = 0; i < 4; i++) {
        r->items |= (uint32_t)bytes[5 + i] << 8 * i;
        r->unlocked |= (uint32_t)bytes[9 + i] << 8 * i;
    }
    return 0;
}
