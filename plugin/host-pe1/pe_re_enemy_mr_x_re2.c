#include <stdlib.h>
#include "pe_enemy_mr_x_flame_re2.h"
#include "pe_enemy_mr_x_where_re2.h"
#include "pe_enemy_mr_x_cri_re2.h"
#include "pe_enemy_mr_x_walk_re2.h"
#include "pe_re_enemy_internal.h"
#include "pe_enemy_mr_x_re2.h"
#include "pe_re_enemy_limbs_re2.h"

static PeRe2MrXWalk walks[PE_ENEMY_FOES];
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
void pe_enemy_mr_x_effect(Foe *f) {
    if (f->kind == 0x2A) pe_re2_mr_x_flame(pe_enemy_weapon_on(f), f->facing - 0x400, pe_enemy_g5_burst, f);
}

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

/* Em2a_walk: use the move's own travel and the route already chosen by the fight. */
int pe_enemy_mr_x_walk(Foe *f, int way) {
    if (f->kind != 0x2A || !pe_enemy_joined_has(f, "mr_x", 0, 1)) return 0;
    PeRe2MrXWalk *walk = &walks[f - pe_enemy_foes()];
    if (f->state != ST_WALK) *walk = (PeRe2MrXWalk){0};
    const int distance = (int)(pe_enemy_cur_view()->aya_dist * f->per);
    const int looking = pe_enemy_cur_view()->aya_hp <= 0;
    if (looking && walk->move != 1) *walk = (PeRe2MrXWalk){.move = 1};
    const int turn = looking ? pe_re2_mr_x_where_step(way)
                             : pe_re2_mr_x_walk_step(walk, pe_enemy_placed_type(f->slot), distance);
    const PeImpMove *m = pe_enemy_source_move(f, 0, walk->move);
    if (!m) return 0;
    f->state = ST_WALK;
    if (looking) pe_enemy_turn_by(f, f->facing + turn, abs(turn));
    else pe_enemy_turn_by(f, f->facing + way, turn);
    const int frame = walk->frame;
    pe_enemy_joined_show(f, "mr_x", 0, walk->move, frame);
    if (!looking && m->speed) {
        const int travel = m->speed[3 * frame] - (frame ? m->speed[3 * frame - 3] : 0);
        pe_enemy_walk_clear(f, travel / f->per, 0);
    }
    walk->frame = (frame + 1) % (int)m->frames;
    return 1;
}

/* Em2a_cri: the last swing and the pose it holds through the death scene. */
int pe_enemy_mr_x_finish(Foe *f, int age) {
    static PeRe2MrXCri poses[PE_ENEMY_FOES];
    PeRe2MrXCri *pose = &poses[f - pe_enemy_foes()];
    const PeImpMove *previous = pe_enemy_source_move(f, 0, pose->move);
    pe_re2_mr_x_cri_step(pose, age, previous && pose->frame + 1 >= (int)previous->frames);
    const PeImpMove *m = pe_enemy_source_move(f, 0, pose->move);
    if (!m || pose->frame >= (int)m->frames) return 0;
    pe_enemy_joined_show(f, "mr_x", 0, pose->move, pose->frame);
    if (pose->move != 12) pe_enemy_turn_by(f, pe_enemy_want_facing() + 0x60, 0x30);
    if (pose->move == 12 && (pose->frame == 0x2E || pose->frame == 0x31)) pe_enemy_foe_sound(f, 2);
    return 1;
}
