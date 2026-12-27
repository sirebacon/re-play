#include "pe_re_enemy_internal.h"
#include "pe_re_enemy_limbs_re2.h"
#include "pe_enemy_licker2_death_re2.h"
#include "pe_mod_api.h"
#include "pe_enemy_licker_hit_re2.h"
#include <math.h>
#include "pe_re_stage.h"
#include "pe_enemy_licker_escape_re2.h"

void pe_enemy_licker_blood(Foe *f, int back) {
    const int weapon = pe_enemy_weapon_on(f);
    PeLickerBlood blood;
    const int count = pe_re2_licker_blood(weapon, back, 0, &blood);
    for (int i = 0; i < count; ++i) {
        pe_re2_licker_blood(weapon, back, (unsigned)(pe_enemy_rnd() * 256), &blood);
        pe_enemy_g5_burst(f, blood.effect, 0, blood.part, blood.local);
    }
}

static PeRe2LickerDeath deaths[PE_ENEMY_FOES];

/* Em22_Die, Em24_Die: wall and ceiling falls already run through the climber. */
int pe_enemy_licker_lives(Foe *f, int damage, int hp) {
    if ((f->kind != 0x22 && f->kind != 0x24) || damage < hp || pe_enemy_climb_aloft(f)) return 0;
    if (pe_enemy_climb_leap_hit(f, 1)) return 1;
    PeRe2LickerDeath *d = &deaths[f - pe_enemy_foes()];
    const int player = g_PlayerEntity ? g_PlayerEntity->rot_y : f->facing + 0x800;
    if (f->kind == 0x22) pe_re2_licker_death_begin(d, f->facing, player, -500);
    else pe_re2_licker2_death_begin(d, f->facing, player, -500);
    if (!pe_enemy_joined_has(f, "off", 1, d->move) || !pe_enemy_joined_has(f, "off", 1, 11)) return 0;
    return f->dying = 1;
}

int pe_enemy_licker_death(Foe *f) {
    PeRe2LickerDeath *d = &deaths[f - pe_enemy_foes()];
    if (f->dying == 1) {
        f->dying = 2;
        pe_enemy_foe_sound(f, 8);
        pe_enemy_licker_blood(f, d->move == 29 || d->move == 21);
    }
    const PeImpMove *m = pe_enemy_source_move(f, 1, d->move);
    if (m) pe_enemy_off_shows(f, d->move, d->frame);
    if (!m || pe_re2_licker_death_step(d, (int)m->frames)) {
        const int me = pe_enemy_cur_index();
        pe_enemy_ctl()->set_death_pose(me, 1);
        pe_enemy_ctl()->defeat(me);
    }
    return 1;
}

static PeRe2LickerHit hits[PE_ENEMY_FOES];
static int dispatch[PE_ENEMY_FOES];

void pe_enemy_licker_begin(Foe *f) {
    if (f->kind != 0x22 && f->kind != 0x24) return;
    const int index = (int)(f - pe_enemy_foes());
    hits[index] = (PeRe2LickerHit){.move = -1};
    dispatch[index] = 0;
}

int pe_enemy_licker_hit(Foe *f, int hurt) {
    if ((f->kind != 0x22 && f->kind != 0x24) || pe_enemy_climb_aloft(f)) return 0;
    if (f->state == ST_LEAP) {
        if (hurt) pe_enemy_climb_leap_hit(f, 0);
        return 0;
    }
    PeRe2LickerHit *hit = &hits[f - pe_enemy_foes()];
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    const int player = f->partner_shot ? pe_enemy_partner_facing(pe_enemy_cur_index()) :
                       g_PlayerEntity ? g_PlayerEntity->rot_y : f->facing + 0x800;
    if (hurt) {
        dispatch[f - pe_enemy_foes()] = 0;
        pe_enemy_foe_sound(f, 7);
        const int weapon = pe_enemy_weapon_on(f);
        const unsigned roll = (unsigned)(pe_enemy_rnd() * 256);
        const unsigned hold = (unsigned)(pe_enemy_rnd() * 256);
        const int reacts = pe_re2_licker_hit(hit, f->kind == 0x24, weapon, f->facing, player, roll, hold);
        pe_enemy_licker_blood(f, reacts && hit->move == 10);
    }
    if (hit->move < 0) return 0;
    const PeImpMove *m = pe_enemy_source_move(f, 1, hit->move);
    if (!m || !pe_enemy_joined_has(f, "off", 1, hit->move)) {
        hit->move = -1;
        pe_enemy_idle(f);
        return 0;
    }
    const int frame = hit->frame, move = hit->move;
    pe_enemy_off_shows(f, move, frame);
    if (!frame && (move == 8 || move == 9 || move == 10)) pe_enemy_turn_by(f, hit->turn, 0x80);
    const int speed = pe_re2_licker_hit_speed(hit);
    if (speed) {
        const double angle = hit->facing * PE_ENEMY_PI / 2048;
        pe_enemy_go(sin(angle) * speed / f->per, cos(angle) * speed / f->per);
    }
    const int rush = move == 30 || (move == 22 && hit->evolved);
    const int turn = rush ? 0x32 : move == 2 ? 0x60 : move == 1 ? 0x10 : move == 0 || move == 6 ? 0x40 : 0;
    if (rush && f->slot >= 0) {
        const PeReEnemyPlacement *placement = pe_enemy_placement(f->slot);
        const PeRe2RoomCollision *room = pe_re_stage_collision();
        const double local[3] = {0, 0, 0};
        double part[3];
        if (placement && room && !pe_enemy_ctl()->bone_point(pe_enemy_cur_index(), 1, local, part)) {
            int32_t pos[3], anchor[3];
            pe_enemy_g5_to_room(f, f->x, f->z, 0, pos);
            pe_enemy_g5_to_room(f, part[0], part[2], 0, anchor);
            const int facing = (f->facing - 0x400) & 0xFFF;
            const double angle = facing * PE_ENEMY_PI / 2048;
            anchor[0] -= (int)lround(500 * cos(angle));
            anchor[2] += (int)lround(500 * sin(angle));
            const PeRe2Collider *wall;
            const int floor = placement->floor;
            const int touching = pe_re_walls_at(room, anchor[0], anchor[2], 0x250, 0x400, 1u << (floor & 31), &wall, 1);
            const int escape = pe_re2_licker_escape(room, floor, pos, facing, touching, &hit->contact, &hit->escape);
            if (hit->contact >= 6) hit->time++;
            if (hit->contact > 20) pe_enemy_face(f, (f->facing + escape) & 0xFFF);
        }
    }
    if (turn && hit->contact <= 20) pe_enemy_turn_by(f, pe_enemy_want_facing(), turn);
    if (m->speed && (rush || move == 0 || move == 1 || move == 2 || move == 16 || move == 22)) {
        const int travel = m->speed[3 * frame] - (frame ? m->speed[3 * frame - 3] : 0);
        pe_enemy_step_along(f, (move == 2 ? travel / 4 : travel) / f->per);
    }
    const int bearing = ((pe_enemy_want_facing() + 0x800 - player + 0x800) & 0xFFF) - 0x800;
    const int distance = (int)(v->aya_dist * f->per);
    const unsigned roll = frame + 1 == (int)m->frames && distance < 2500 && pe_re2_licker_recover(distance, bearing, 0) < 0
                        ? (unsigned)(pe_enemy_rnd() * 256) : 0;
    pe_re2_licker_hit_step(hit, (int)m->frames, distance, bearing, roll);
    if (hit->move < 0) {
        dispatch[f - pe_enemy_foes()] = 1;
        pe_enemy_idle(f);
    }
    return 1;
}

/* Em22_mv0f, Em24_mv0f: the fight grants the next attack turn. */
int pe_enemy_licker_dispatch(Foe *f) {
    if (f->kind != 0x22 && f->kind != 0x24) return -1;
    const int index = (int)(f - pe_enemy_foes());
    if (!dispatch[index]) return -1;
    dispatch[index] = 0;
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    const int evolved = f->kind == 0x24;
    const int distance = (int)(v->aya_dist * f->per);
    const unsigned roll = (unsigned)(pe_enemy_rnd() * 256);
    const unsigned next = (unsigned)(pe_enemy_rnd() * 256);
    const int choice = pe_re2_licker_dispatch(evolved, distance, v->aya_bearing, pe_enemy_life200(), f->wait[0], 0, roll, next);
    if (choice == 10) return pe_enemy_start_leap(f);
    if (choice == 8 || choice == 9) return pe_enemy_start_move(f, choice == 8 ? 7 : evolved ? 15 : 21);
    const int move = choice == 12 ? 6 : choice == 20 ? (evolved ? 22 : 30) : choice == 2 ? 2 : 1;
    hits[index] = (PeRe2LickerHit){.move = move, .evolved = evolved};
    f->state = ST_STAGGER;
    return 0;
}
