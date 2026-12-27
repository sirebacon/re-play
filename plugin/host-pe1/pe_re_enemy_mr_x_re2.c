#include <stdlib.h>
#include "pe_re_enemy_internal.h"
#include "pe_enemy_mr_x_re2.h"
#include "pe_re_enemy_limbs_re2.h"

static PeRe2MrX reactions[PE_ENEMY_FOES];

static PeRe2MrX *reaction(const Foe *f) {
    return &reactions[f - pe_enemy_foes()];
}

void pe_enemy_mr_x_begin(Foe *f) {
    if (f->kind == 0x2A) *reaction(f) = (PeRe2MrX){0};
}

int pe_enemy_mr_x_lives(Foe *f, int damage, int hp) {
    if (f->kind != 0x2A || damage < hp || !pe_enemy_joined_has(f, "mr_x", 0, 10)) return 0;
    PeRe2MrX *x = reaction(f);
    if (damage == hp && !x->at_reserve) {
        x->at_reserve = 1;
        return 1;
    }
    pe_re2_mr_x_hit(x, -1, 0, 0, 0);
    return f->dying = 1;
}

/* Em2a_Damage. A non-reacting hit leaves the current attack and its frame intact. */
int pe_enemy_mr_x_step(Foe *f, int hurt) {
    if (f->kind != 0x2A) return 0;
    PeRe2MrX *x = reaction(f);
    if (hurt && !f->dying) {
        const int front = abs(pe_enemy_cur_view()->aya_bearing) <= 0x400;
        const unsigned choice = x->remaining ? 0 : (unsigned)(pe_enemy_rnd() * 256);
        const unsigned variant = !front && (x->remaining ? !x->selected : !(choice % 4))
                               ? (unsigned)(pe_enemy_rnd() * 256) : 0;
        if (pe_re2_mr_x_hit(x, 0, front, choice, variant)) {
            if (f->holding) pe_enemy_let_go(f);
            f->state = ST_STAGGER;
            f->attack = 0;
            f->blow = NULL;
            f->move = -1;
        }
    }
    if (!x->move) return 0;
    const PeImpMove *m = pe_enemy_source_move(f, 0, x->move);
    if (!m || x->frame >= (int)m->frames) {
        x->move = 0;
        if (f->dying) {
            pe_enemy_ctl()->set_death_pose(pe_enemy_cur_index(), 60);
            pe_enemy_ctl()->defeat(pe_enemy_cur_index());
            return 1;
        }
        pe_enemy_idle(f);
        return 0;
    }
    if (f->dying && !x->frame && f->holding) pe_enemy_let_go(f);
    if (x->move == 4 || x->move == 5) pe_enemy_turn_by(f, pe_enemy_want_facing(), 8);
    pe_enemy_joined_show(f, "mr_x", 0, x->move, x->frame++);
    return 1;
}
