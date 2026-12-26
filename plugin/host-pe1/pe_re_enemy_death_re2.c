/* A standing zombie's death on PE's battles (enemy/pe_enemy_death_re2.h has RE2's rules). It keeps a sliver of life
 * until it is over, as its head and arms are still in the air, and one in four that only dropped crawls on. */
#include <math.h>
#include <stdlib.h>
#include "pe_re_enemy_internal.h"
#include "pe_re_enemy_limbs_re2.h"
#include "pe_enemy_death_re2.h"
#include "pe_mod_api.h"
#include "re_play_api.h"

static PeRe2Death s_death[PE_ENEMY_FOES];
static PeRe2Death *death_of(const Foe *f) { return &s_death[f - pe_enemy_foes()]; }
static int rnd256(void *ctx) { (void)ctx; return (int)(pe_enemy_rnd() * 256) & 0xFF; }

static int clip_for(const Foe *f, int move) {
    static const char *const k_clip[] = {NULL, "fall_forward", "fall_back", "cut_front", "cut_back"};
    return move == PE_RE2_DEATH_WALKS ? f->pack->role[PE_ANIM_WALK] : pe_enemy_find_anim(f->pack, k_clip[move]);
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

int pe_enemy_dying(const Foe *f) { return f->dying || pe_enemy_halves_safe(f); }

int pe_enemy_death_lives(Foe *f, int damage, int hp) {
    if (f->dying) return 1;
    if (damage < hp || f->slot < 0 || f->kind < 0x10 || f->kind > 0x1F || f->habit->crawls || f->halves || f->per <= 0) return 0;
    const int lying = f->state == ST_ENTER && f->anim >= 0 && f->anim != pe_enemy_find_anim(f->pack, "start_standing");
    if (lying || f->pack->role[PE_ANIM_WALK] < 0) return 0;             /* (Em10_die05's, from where it lies) */
    for (int move = PE_RE2_DEATH_WALKS; move <= PE_RE2_DEATH_HIT_BACK; move++)
        if (clip_for(f, move) < 0 || !pe_enemy_source_move(f, move == PE_RE2_DEATH_WALKS, move)) return 0;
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
        pe_enemy_limbs_dies(f, to_her(f) - 0x400 + 0x800, 0, 0);
    } else {
        pe_enemy_foe_blood(f, 0xBB8, 8, rnd256(NULL) << 4), pe_enemy_foe_blood(f, 0x1F40, 0, (rnd256(NULL) << 4) - (rnd256(NULL) << 4));
        pe_enemy_foe_blood(f, (uint32_t)(rnd256(NULL) + 0xFA0) << 2 | 0x8000000, 0, rnd256(NULL) << 4);
        pe_enemy_limbs_dies(f, f->facing - 0x400 + 0x800, d->arm, d->other_arm);
    }
}

int pe_enemy_death_step(Foe *f) {
    if (!f->dying) return 0;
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
    const int news = pe_re2_death_step(d, &p, frames_of, rnd256, f), clip = clip_for(f, p.move);
    if (news & PE_RE2_DEATH_BEGINS) begins(f, d);
    if (d->stage && !(news == PE_RE2_DEATH_OVER && !p.move)) {
        if (f->anim != clip) pe_enemy_play(f, clip, 0);
        ctl->set_frame(me, p.frame);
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
    if (dx || dz) pe_enemy_go((cos(yaw) * dx + sin(yaw) * dz) / f->per, (-sin(yaw) * dx + cos(yaw) * dz) / f->per);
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
