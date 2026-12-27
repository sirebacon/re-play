#include "pe_enemy_mr_x_re2.h"

/* EM2A.C Em2a_Damage, Em2a_damage_ck. S_rnd in EM2A_SUB.C selects one hit in each group of four. */
int pe_re2_mr_x_hit(PeRe2MrX *x, int life, int front, unsigned choice, unsigned variant) {
    if (life < 0) {
        x->move = 10;                                      /* Em2a_dm_down */
    } else {
        if (!x->remaining) {
            x->remaining = 4;
            x->selected = choice % 4;
        }
        x->remaining--;
        if (x->selected) {
            x->selected--;
            return 0;                                      /* Em2a_dm_no: resume the interrupted routine */
        }
        x->selected = x->remaining;
        x->move = front ? 9 : 4 + (int)(variant & 1);       /* Em2a_dm_b, Em2a_dm_f */
    }
    x->frame = 0;
    return x->move;
}

/* Em2a_dm_down: the first signal is consumed. The second releases the first frame of move 11. */
int pe_enemy_mr_x_down(int step, int signal, int ended) {
    if (step == PE_X_WAIT || step == PE_X_FIRST) return step + !!signal;
    if (step == PE_X_PLAY && ended) return PE_X_DOWN;
    return step;
}
