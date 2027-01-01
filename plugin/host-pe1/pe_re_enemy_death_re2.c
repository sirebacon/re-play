/* A standing zombie's death on PE's battles, and a swimming spider's (enemy/pe_enemy_death_re2.h has RE2's rules).
 * It keeps a sliver of life until it is over, as its head and arms are still in the air, and one in four that only
 * dropped crawls on. */
#include <math.h>
#include <stdlib.h>
#include "pe_re_enemy_internal.h"
#include "pe_re_enemy_limbs_re2.h"
#include "pe_enemy_death_re2.h"
#include "pe_enemy_limbs_re2.h"
#include "pe_mod_api.h"
#include "re_play_api.h"

enum { SMALL_SPIDER = 0x26 };

static PeRe2Death s_death[PE_ENEMY_FOES];
static PeRe2Sink s_sink[PE_ENEMY_FOES];
static PeRe2Death *death_of(const Foe *f) { return &s_death[f - pe_enemy_foes()]; }
static int rnd256(void *ctx) { (void)ctx; return (int)(pe_enemy_rnd() * 256) & 0xFF; }

static int has(const Foe *f, int move) {
    return pe_enemy_source_move(f, move == PE_RE2_DEATH_WALKS, move) &&
           (move == PE_RE2_DEATH_WALKS ? f->pack->role[PE_ANIM_WALK] >= 0 : pe_enemy_falls_has(f, move));
}
static int frames_of(int move, void *ctx) {
    const PeImpMove *m = pe_enemy_source_move(ctx, move == PE_RE2_DEATH_WALKS, move);
    return m ? (int)m->frames : 1;
}
static int turn_to(int from, int to) { return ((to - from + 2048) & 0xFFF) - 2048; }
static int to_her(const Foe *f) { return (f->facing + pe_enemy_cur_view()->aya_bearing) & 0xFFF; }
static int in_water(const Foe *f) {
    const PeRePlayApi *api = pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION);
    return api && api->struct_size >= offsetof(PeRePlayApi, battle_water) + sizeof api->battle_water && api->battle_water &&
           api->battle_water(f->x, f->z) > 0;
}

int pe_enemy_dying(const Foe *f) { return f->dying || pe_enemy_halves_safe(f) || pe_enemy_climb_dying(f) || pe_enemy_crow_dying(f) || pe_enemy_moth_dying(f) || pe_enemy_ivy_dying(f); }

int pe_enemy_death_lives(Foe *f, int damage, int hp) {
    if (damage > 0) pe_enemy_spider_struck(f);
    if (f->dying || pe_enemy_licker_lives(f, damage, hp) || pe_enemy_mr_x_lives(f, damage, hp)) return 1;
    if (damage >= hp && f->kind == 0x30 && f->per > 0 && f->pack->role[PE_ANIM_HURT] >= 0 &&
        pe_enemy_find_anim(f->pack, "hurt_back") >= 0 && pe_enemy_find_anim(f->pack, "death_turn") >= 0 &&
        pe_enemy_find_anim(f->pack, "death_lunge") >= 0 && pe_enemy_find_anim(f->pack, "die_swipe") >= 0)
        return f->dying = 1;
    if (damage >= hp && (pe_enemy_g3_death_ready(f) || pe_enemy_g2_death_ready(f))) return f->dying = 1;
    if (f->kind == 0x27 && damage >= hp && pe_enemy_find_anim(f->pack, "young_flat") >= 0) return f->dying = 1;
    if (f->kind == SMALL_SPIDER) return f->dying = damage >= hp && f->per > 0 && f->swims && f->state != ST_LEAP;
    if (damage < hp || f->slot < 0 || f->kind < 0x10 || f->kind > 0x1F || f->habit->crawls || f->halves || f->per <= 0) return 0;
    const int lying = f->state == ST_ENTER && f->anim >= 0 && f->anim != pe_enemy_find_anim(f->pack, "start_standing");
    if (lying || f->pack->role[PE_ANIM_WALK] < 0) return 0;             /* (Em10_die05's, from where it lies) */
    for (int move = PE_RE2_DEATH_WALKS; move <= PE_RE2_DEATH_HIT_BACK; move++)
        if (!has(f, move)) return 0;
    f->dying = 1;
    return 1;
}

static void begins(Foe *f, PeRe2Death *d) {
    static const char *const k_how[] = {"drops", "is thrown back", "loses its head", "is blown apart"};
    pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s %s", f->pack->name, k_how[d->how]);
    if (f->holding) pe_enemy_let_go(f);
    if (d->how == PE_RE2_DIES_DROPS || d->how == PE_RE2_DIES_THROWN) {
        pe_enemy_foe_sound(f, rnd256(NULL) & 1 ? 13 : 11);
        pe_enemy_foe_blood(f, 0x1FA0, d->how == PE_RE2_DIES_DROPS ? 8 : 0, 0);
        if (d->head_melts) pe_enemy_limbs_head_melts(f);
        if (d->how == PE_RE2_DIES_THROWN) {
            pe_enemy_foe_blood(f, 0x17D0, 0, 0);
            for (int i = (rnd256(NULL) & 3) + 1; i; i--) pe_enemy_foe_blood(f, (uint32_t)((rnd256(NULL) << 2) + 0x600) | 0x9020000, 0, 0x200 - (rnd256(NULL) << 2));
        }
        return;
    }
    pe_enemy_foe_sound(f, 2);
    if (d->how == PE_RE2_DIES_HEAD) {
        pe_enemy_foe_blood(f, 0x1F40, 8, 0), pe_enemy_foe_blood(f, 0x8001B58, 8, pe_enemy_cur_view()->aya_bearing);
        pe_enemy_foe_blood(f, 0x21F40, 8, 0);
        pe_enemy_limbs_dies(f, to_her(f) - 0x400 + 0x800, PE_RE2_HEAD_DIE03, 0, 0);
    } else {
        pe_enemy_foe_blood(f, 0xBB8, 8, rnd256(NULL) << 4), pe_enemy_foe_blood(f, 0x1F40, 0, (rnd256(NULL) << 4) - (rnd256(NULL) << 4));
        pe_enemy_foe_blood(f, (uint32_t)(rnd256(NULL) + 0xFA0) << 2 | 0x8000000, 0, rnd256(NULL) << 4);
        pe_enemy_limbs_dies(f, f->facing - 0x400 + 0x800, PE_RE2_HEAD_DIE02, d->arm, d->other_arm);
    }
}

/* EM26.C Em26_Die, Em26_Die10: its move goes on as it sinks */
static int sinks(Foe *f) {
    PeRe2Sink *s = &s_sink[f - pe_enemy_foes()];
    const PeEnemyControlApi *ctl = pe_enemy_ctl();
    const int me = pe_enemy_cur_index();
    if (f->dying == 1) {
        *s = (PeRe2Sink){.lift = f->swims};
        f->dying = 2, f->state = ST_STAGGER, f->attack = 0, f->blow = NULL;
        if (f->holding) pe_enemy_let_go(f);
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s sinks", f->pack->name);
    }
    const int under = pe_re2_sink_step(s);
    ctl->set_lift(me, s->lift > 0 ? (int)lround(s->lift / f->per) : 0);
    if (!under) ctl->set_death_pose(me, 1), ctl->defeat(me);
    return 1;
}

/* PE turns an enemy about the upright only: its parts are put where the turn and roll take them, about the place it
 * stands on */
void pe_enemy_death_place(Foe *f) {
    if (!f->dying || f->kind != SMALL_SPIDER || !f->actor) return;
    const PeRe2Sink *s = &s_sink[f - pe_enemy_foes()];
    const double k = 3.14159265358979323846 / 2048, was = ((f->facing + f->pack->yaw) & 0xFFF) * k, now = was + s->turn * k;
    const double cw = cos(was), sw = sin(was), cn = cos(now), sn = sin(now), cr = cos(s->roll * k), sr = sin(s->roll * k);
    const double from[3][3] = {{cw, 0, sw}, {0, 1, 0}, {-sw, 0, cw}}, to[3][3] = {{cn * cr, -cn * sr, sn}, {sr, cr, 0}, {-sn * cr, sn * sr, cn}};
    const double at[3] = {f->x + f->go_x, f->actor->pos_y / 65536.0 - (s->lift > 0 ? s->lift / f->per : 0), f->z + f->go_z};
    double by[3][3];                                          /* from how it is drawn to how it lies */
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) by[r][c] = to[r][0] * from[c][0] + to[r][1] * from[c][1] + to[r][2] * from[c][2];
    for (int b = 0; b < f->pack->bones; b++) {
        PeEnemyBone3 drawn, lies;
        if (pe_enemy_limbs_bone(f, b, &drawn)) return;
        for (int r = 0; r < 3; r++) {
            lies.at[r] = at[r];
            for (int c = 0; c < 3; c++) {
                lies.at[r] += by[r][c] * (drawn.at[c] - at[c]);
                lies.m[r][c] = by[r][0] * drawn.m[0][c] + by[r][1] * drawn.m[1][c] + by[r][2] * drawn.m[2][c];
            }
        }
        pe_enemy_limbs_put(f, b, &drawn, &lies);
    }
}

/* EM30.C Em30_Die, Em30_die00: the last hit is still dangerous until the claw has passed Aya. */
static int g1_death(Foe *f) {
    const PeEnemyControlApi *ctl = pe_enemy_ctl();
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    const int me = pe_enemy_cur_index();
    PeG1Death *d = &f->g1_death;
    if (f->dying == 1) {
        const int same = g_PlayerEntity && ((g_PlayerEntity->rot_y - f->facing + 0x400) & 0xFFF) < 0x800;
        pe_g1_death_begin(d, same);
        f->dying = 2;
        pe_enemy_restart(f, same ? pe_enemy_find_anim(f->pack, "hurt_back") : f->pack->role[PE_ANIM_HURT], 0);
    }
    const int move = d->move, frame = d->frame;
    const int striking = (move == 4 && frame <= 39) || (move == 8 && frame >= 11 && frame <= 22);
    if (move == 17 || striking)
        pe_enemy_turn_by(f, to_her(f), 16);
    pe_enemy_goes_by(f, move, frame);
    if (striking && v->aya_hp > 0 && pe_enemy_player_state() == PE_RE_PLAYER_FREE) {
        for (int i = 0; i < 2; ++i) {
            const double local[3] = {(i ? 1100 : 500) / f->per, 387 / f->per, 0};
            double point[3];
            if (!ctl->bone_point(me, 6, local, point) && hypot(point[0] - v->aya_x, point[2] - v->aya_z) * f->per < 900 &&
                pe_enemy_land(f, pe_re2_g1_die_blow.damage, 0, 1)) {
                pe_enemy_foe_sound(f, 6);
                break;
            }
        }
    }
    if (pe_g1_death_step(d)) {
        ctl->set_death_pose(me, 1);
        ctl->defeat(me);
        return 1;
    }
    if (move != d->move) {
        const char *name = d->move == 17 ? "death_turn" : d->move == 4 ? "death_lunge" : "die_swipe";
        pe_enemy_restart(f, pe_enemy_find_anim(f->pack, name), 0);
        if (d->move == 4) pe_enemy_foe_sound(f, 3);
    }
    pe_enemy_set_frame(d->frame);
    return 1;
}

/* Unified enemy death dispatcher: Em10_Dead, Em10_pldie00, Em10_water, Em23_Die, Em26_Die, Em28_Die, Em29_Die,
 * Em2a_Die, Em2b_Die, Em30_Die, Em31_Die, Em33_Pl_to_die, Em3b_Die, Em3b_Dead. */
int pe_enemy_death_step(Foe *f) {
    if (!f->dying) return 0;
    if (f->kind == 0x22 || f->kind == 0x24) return pe_enemy_licker_death(f);
    if (f->kind == 0x20) return pe_enemy_dog_death(f);
    if (f->kind == 0x25) return pe_enemy_spider_death(f);
    if (f->kind == 0x27) return pe_enemy_young_death(f);
    if (f->kind == 0x30) return g1_death(f);
    if (f->kind == 0x33) return pe_enemy_g3_death(f);
    if (f->kind == 0x31) return pe_enemy_g2_death(f);
    if (f->kind == 0x2A) return pe_enemy_mr_x_step(f, 0);
    if (f->kind == SMALL_SPIDER) return sinks(f);
    PeRe2Death *d = death_of(f);
    const PeEnemyControlApi *ctl = pe_enemy_ctl();
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    const int me = pe_enemy_cur_index();
    if (f->dying == 1) {
        const int beheaded = f->dmg.limbs & PE_LIMB_HEAD;                /* (RE-Play's headshots) */
        const int her = g_PlayerEntity ? g_PlayerEntity->rot_y : f->facing + 0x800;
        pe_re2_death_begin(d, beheaded ? PE_RE2_DIES_HEAD : pe_re2_zombie_dies(f->killed_by, f->killed_from, rnd256, NULL), f->killed_by,
                           abs(v->aya_bearing) < 0x400, abs(turn_to(f->facing, her)) >= 0x400, rnd256, NULL);
        f->dying = 2, f->state = ST_STAGGER, f->attack = 0, f->blow = NULL, f->move = -1, f->anim = -1;
    }
    PeRe2DeathPose p;
    const int news = pe_re2_death_step(d, &p, frames_of, rnd256, f);
    if (news & PE_RE2_DEATH_BEGINS) begins(f, d);
    if (d->stage && !(news == PE_RE2_DEATH_OVER && !p.move)) {
        const int walk = f->pack->role[PE_ANIM_WALK];
        if (p.move != PE_RE2_DEATH_WALKS) pe_enemy_falls_show(f, p.move, p.frame);
        else {
            if (f->anim != walk) pe_enemy_play(f, walk, 0);
            ctl->set_frame(me, p.frame);
        }
    }
    if (p.turns) {
        const int off = turn_to(f->facing, to_her(f));
        pe_enemy_face(f, (f->facing + (off > p.turns ? p.turns : off < -p.turns ? -p.turns : off)) & 0xFFF);
    }
    double dx = p.push, dz = 0;
    const PeImpMove *m = p.travels ? pe_enemy_source_move(f, p.move == PE_RE2_DEATH_WALKS, p.move) : NULL;
    if (m && m->speed) {
        const int k = p.frame;
        dx += m->speed[3 * k] - (k ? m->speed[3 * k - 3] : 0), dz += m->speed[3 * k + 2] - (k ? m->speed[3 * k - 1] : 0);
    }
    const double yaw = ((f->facing + f->pack->yaw) & 0xFFF) * 3.14159265358979323846 / 2048;
    if (dx || dz) pe_enemy_go_by_walls(f, (cos(yaw) * dx + sin(yaw) * dz) / f->per, (-sin(yaw) * dx + cos(yaw) * dz) / f->per);
    if (news & PE_RE2_DEATH_SPURTS) {
        if (d->how == PE_RE2_DIES_BLOWN)
            for (int i = 0; i < 2; i++) pe_enemy_foe_blood(f, 0x1F40, 0, (rnd256(NULL) << 4) - (rnd256(NULL) << 4));
        else pe_enemy_foe_blood(f, (uint32_t)(rnd256(NULL) << 3) + 0xFD0, 8, rnd256(NULL) << 4);
    }
    if (news & PE_RE2_DEATH_RISES && !in_water(f) && pe_enemy_find_anim(f->pack, "crawl_hold") >= 0) {
        EnemyCombatant *core = f->actor ? (EnemyCombatant *)f->actor->state : NULL;
        const int life = core && f->pack->hp > 0 ? core->hpAliveCap / f->pack->hp : 1;
        if (core) core->hpAlive = life > 0 ? life : 1;
        f->dying = 0, f->habit = pe_enemy_habit_on_floor(f->kind), f->crawl_turn = 0;
        ctl->set_death(me, pe_enemy_find_anim(f->pack, "crawl_die"));
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s was not dead", f->pack->name);
        pe_enemy_idle(f);
    } else if (news & (PE_RE2_DEATH_OVER | PE_RE2_DEATH_RISES)) ctl->set_death_pose(me, 60), ctl->defeat(me);
    return 1;
}
