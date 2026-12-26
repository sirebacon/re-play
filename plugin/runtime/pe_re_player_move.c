/* Kneeling and dropping (pe_re_player_move.h). RE2's are PLAYER.C pl_mv06 and pl_mv09. */
#include "pe_re_player_move.h"

enum { STANDS, DOWN, TAKES, UP };

int pe_re_kneel_start(PeReKneel *k, int frames) {
    if (k->step != STANDS || frames <= 0) return 0;
    *k = (PeReKneel){.step = DOWN, .frames = (uint16_t)frames};
    return 1;
}

int pe_re_kneel_frame(PeReKneel *k, int waits) {
    switch (k->step) {
    case DOWN:
        if (++k->frame < k->frames) return 0;
        k->step = TAKES, k->frame = (uint16_t)(k->frames - 1);
        return 1;
    case TAKES:
        if (!waits) k->step = UP, k->frame = 0;
        return 0;
    case UP:
        if (++k->frame >= k->frames) *k = (PeReKneel){0};
        return 0;
    default: return 0;
    }
}

int pe_re_kneel_clip(const PeReKneel *k, unsigned *frame, int *reverse) {
    if (k->step == STANDS) return 0;
    *frame = k->frame, *reverse = k->step == UP;
    return 1;
}

int pe_re_drop_at(const PeRePlayerMoveRule *rule, int n) {
    int down = rule->drop_first;
    for (int i = 0; i <= n; i++) down += (rule->drop_from + i) * rule->drop_add;
    return down;
}

int pe_re_drop_frames(const PeRePlayerMoveRule *rule, int down) {
    int n = 0;
    while (n < 600 && pe_re_drop_at(rule, n) <= down - rule->drop_near) n++;
    return n + 1;
}
