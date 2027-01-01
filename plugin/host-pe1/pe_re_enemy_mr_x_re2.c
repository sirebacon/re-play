#include <stdlib.h>
#include <math.h>
#include "pe_re_stage.h"
#include "re_play_api.h"
#include "pe_mod_api.h"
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

/* Where he lies is where the room finds him afterwards (Em2a_dm_down keeps his work as it is) */
static void lies_here(const Foe *f) {
    const PeRePlayApi *api = pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION);
    const PeReEnemyPlacement *placed = pe_enemy_placement(f->slot);
    if (!placed || !api || api->struct_size < offsetof(PeRePlayApi, battle_foe_stands) + sizeof api->battle_foe_stands ||
        !api->battle_foe_stands) return;
    api->battle_foe_stands((uint8_t)f->slot, placed->y, f->facing - 0x400, pe_enemy_placed_type(f->slot), 0);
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
    if (f->dying) lies_here(f);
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
    if (looking) {
        pe_enemy_turn_by(f, f->facing + turn, abs(turn));
        if (pe_re_stage_shown_camera() <= 0) return 1;
    }
    else {
        int escape = 0;
        const PeReEnemyPlacement *placement = pe_enemy_placement(f->slot);
        if (placement) {
            int32_t pos[3];
            pe_enemy_g5_to_room(f, f->x, f->z, 0, pos);
            const PeRe2Collider *wall;
            if (pe_re_walls_at(pe_re_stage_collision(), pos[0], pos[2], 0x2BC, 0x400,
                               1u << (placement->floor & 31), &wall, 1)) {
                const int dx = wall->x0 + (wall->x1 - wall->x0) / 2 - pos[0];
                const int dz = wall->z0 + (wall->z1 - wall->z0) / 2 - pos[2];
                const int centre = (int)lround(atan2(-dz, dx) * 2048 / PE_ENEMY_PI);
                escape = pe_re2_mr_x_escape(walk, 1, pe_re_walls_side(wall, pos), f->facing - 0x400, centre);
            }
        }
        pe_enemy_turn_by(f, f->facing + way, turn);
        if (escape) pe_enemy_face(f, (f->facing + escape) & 0xFFF);
    }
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
    FieldActor *aya = g_PlayerEntity;
    if (aya && f->per > 0) {
        int32_t at[3], origin[3];
        pe_enemy_g5_to_room(f, aya->pos_x / 65536.0, aya->pos_z / 65536.0, 0, at);
        pe_enemy_g5_to_room(f, f->x, f->z, f->lift, origin);
        int height = origin[1];
        pe_re2_mr_x_cri_position(pose->move, f->facing - 0x400, pe_enemy_her_way() - 0x400, origin, at, &height);
        double place[3];
        pe_enemy_g5_from_room(f, at, place);
        aya->pos_x = (s32)lround(place[0] * 65536);
        aya->pos_z = (s32)lround(place[2] * 65536);
        pe_enemy_ctl()->set_lift(pe_enemy_cur_index(), (int)lround(-height / f->per));
    }
    if (pose->move == 12 && pose->frame == 0x31) pe_enemy_foe_blood(f, 0x2800, 12, 0);
    if (pose->move == 12 && pose->frame == 0x2C) {
        const PeRePlayApi *api = pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION);
        if (api && api->struct_size >= offsetof(PeRePlayApi, battle_shake) + sizeof api->battle_shake && api->battle_shake) {
            api->battle_shake(0, 4, 255, 255, 0);
            api->battle_shake(1, 10, 255, 255, 0);
            api->battle_shake(1, 8, 255, 40, 10);
            api->battle_shake(0, 3, 255, 255, 46);
            api->battle_shake(1, 16, 200, 90, 46);
            api->battle_shake(1, 40, 100, 40, 62);
        }
    }
    if (pose->move != 12) pe_enemy_turn_by(f, pe_enemy_want_facing() + 0x60, 0x30);
    if (pose->move == 12 && (pose->frame == 0x2E || pose->frame == 0x31)) pe_enemy_foe_sound(f, 2);
    return 1;
}
