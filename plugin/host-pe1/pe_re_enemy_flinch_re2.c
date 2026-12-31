/* How a standing zombie takes Aya's hits in a fight (enemy/pe_enemy_flinch_re2.h has RE2's rules): it sways and walks on,
 * reels, goes down and gets up again, is driven back by a bolt or jerks under a machine gun, and then may throw itself at
 * her (enemy/pe_enemy_rush_re2.h).
 * One thrown off her knocks another over, and one that lay in the room gets up as the fight begins. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "pe_re_enemy_internal.h"
#include "pe_re_enemy_limbs_re2.h"
#include "pe_enemy_flinch_re2.h"
#include "pe_enemy_limbs_re2.h"
#include "pe_enemy_rush_re2.h"
#include "pe_mod_api.h"
#include "pe_re_gesture.h"

#define CONST3(m) ((const double (*)[3])(m))
enum { CHEST = 0, HIPS = 1, FLAMETHROWER = 16, NO_NEW_NERVE = 0x40 };   /* its Type's bit */

typedef struct {
    int down, reels, doomed;
    int wakes, leaves;                         /* it gets up from where it lay; the frame + 1 of its getting up from a meal */
    PeRe2Reel reel;
    PeRe2Shove shove;
    PeRe2Thrown thrown;
    PeRe2Nerve nerve;
    PeRe2Sway sway;
    PeRe2Fall fall;
    PeRe2Push push;
    PeRe2Jerk jerk;
    PeRe2Rush rush;
    double from;                               /* the way it is driven, in the field */
    int quiet;                                 /* frames before it may cry out again (EM10.C's 150) */
    double lean;                               /* its chest's, this frame */
    int eases;                                 /* the frames it still comes out of the pose below, its parts' turns on their parents */
    double held[PE_ENEMY_MAX_BONES][3][3], held_at[3], stood[2];
} Flinch;
static void keeps_pose(const Foe *f, Flinch *k);
static Flinch s_flinch[PE_ENEMY_FOES];
static Flinch *flinch_of(const Foe *f) { return &s_flinch[f - pe_enemy_foes()]; }
static int rnd256(void *ctx) { (void)ctx; return (int)(pe_enemy_rnd() * 256) & 0xFF; }

static int frames_of(int move, void *ctx) {
    const PeImpMove *m = pe_enemy_source_move(ctx, 0, move);
    return m ? (int)m->frames : 1;
}
static int can_fall(const Foe *f) {
    static const int k_moves[] = {1, 2, 22, 23, 8, 9};
    for (int i = 0; i < 6; i++) if (!pe_enemy_falls_has(f, k_moves[i])) return 0;
    return 1;
}
static int can_jerk(const Foe *f) {
    for (int m = PE_RE2_JERK_FIRST; m <= PE_RE2_JERK_LAST; m++) if (!pe_enemy_falls_has(f, m)) return 0;
    return 1;
}
static int can_reel(const Foe *f) { return pe_enemy_falls_has(f, PE_RE2_REEL_FRONT) && pe_enemy_falls_has(f, PE_RE2_REEL_BACK); }
static int on_its_feet(const Foe *f) {
    return f->slot >= 0 && f->kind >= 0x10 && f->kind <= 0x1F && f->per > 0 && !f->habit->crawls && !f->halves && !f->dying && !f->dmg.crawling;
}

void pe_enemy_flinch_begin(Foe *f) {
    Flinch *k = flinch_of(f);
    memset(k, 0, sizeof *k);
    const int type = pe_enemy_placed_type(f->slot);
    pe_re2_nerve_begin(&k->nerve, type >= 0 && type & NO_NEW_NERVE, rnd256, NULL);
}

/* Damage_cnt 0x80: nothing hurts it as it goes down */
int pe_enemy_flinch_safe(const Foe *f) {
    const Flinch *k = flinch_of(f);
    return k->fall.stage == PE_RE2_FALL_FALLING || k->doomed || (k->wakes && k->down) || k->rush.on;
}
/* Its last hit as it lies or gets up: it dies there. 1 to leave it a life until then */
int pe_enemy_flinch_lives(Foe *f, int damage, int hp) {
    Flinch *k = flinch_of(f);
    if (k->doomed || !k->fall.stage || damage < hp) return k->doomed;
    pe_re2_fall_dies(&k->fall);
    return k->doomed = 1;
}

static void sways(Foe *f, Flinch *k, int weapon) {
    pe_re2_sway_begin(&k->sway, abs(pe_enemy_cur_view()->aya_bearing) < 0x400, weapon == FLAMETHROWER);
    if (weapon == FLAMETHROWER) return;                    /* (a hit every few frames) */
    pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s sways", f->pack->name);
}

/* `dx` along its facing, `dz` across it (Add_speedXZ) */
static void goes_on(Foe *f, double dx, double dz) {
    const double yaw = ((f->facing + f->pack->yaw) & 0xFFF) * PE_ENEMY_PI / 2048;
    if (dx || dz) pe_enemy_go_by_walls(f, (cos(yaw) * dx + sin(yaw) * dz) / f->per, (-sin(yaw) * dx + cos(yaw) * dz) / f->per);
}
/* As far along as the move itself goes in that frame, and `push` more along its facing (RE2's Spd_get and Add_speedXZ) */
static void travels(Foe *f, const PeImpMove *m, int frame, double push) {
    double dx = push, dz = 0;
    if (m && m->speed && frame < (int)m->frames) {
        const int16_t *now = m->speed + 3 * frame;
        dx += now[0] - (frame ? now[-3] : 0), dz += now[2] - (frame ? now[-1] : 0);
    }
    goes_on(f, dx, dz);
}

static int lies(Foe *f, Flinch *k) {
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    const PeEnemyControlApi *ctl = pe_enemy_ctl();
    const int me = pe_enemy_cur_index(), was = k->fall.stage;
    int frame = 0;
    if (f->out > 0 && was == PE_RE2_FALL_LYING) k->fall.wait = 1;                  /* (what she threw keeps it down) */
    if (v->hurt && was == PE_RE2_FALL_RISING) sways(f, k, pe_enemy_weapon());     /* Em10_dm07: it goes on getting up */
    const int move = pe_re2_fall_step(&k->fall, v->hurt, &frame, frames_of, rnd256, f);
    if (move < 0) {
        k->down = 0;
        if (k->doomed) { ctl->set_death_pose(me, 60), ctl->defeat(me); return 1; }
        pe_enemy_idle(f);
        return 0;
    }
    if (was != k->fall.stage && k->fall.stage == PE_RE2_FALL_RISING) pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s gets up", f->pack->name);
    pe_enemy_falls_show(f, move, frame);
    f->state = ST_STAGGER, f->attack = 0, f->blow = NULL, f->move = -1;
    if (was != PE_RE2_FALL_LYING && was != PE_RE2_FALL_DIES) travels(f, pe_enemy_source_move(f, 0, move), frame, 0);
    return 1;
}

/* The field's way from her (or her partner, whose shot it was) to it */
static double off_her(const Foe *f) { return (f->facing + pe_enemy_cur_view()->aya_bearing + 0x800) * PE_ENEMY_PI / 2048; }
static void cries_out(Foe *f, Flinch *k, int se) {
    if (k->quiet > 0) return;
    pe_enemy_foe_sound(f, se), k->quiet = 150;
}
void pe_enemy_flinch_cries(Foe *f, int se) { cries_out(f, flinch_of(f), se); }
static void stops_for(Foe *f, Flinch *k) {
    k->reels = k->down = k->sway.on = k->push.on = k->jerk.on = k->reel.on = k->shove.on = k->thrown.on = k->leaves = 0;
    f->attack = 0, f->blow = NULL, f->move = -1;
}
/* Em10_mv0d. Nothing hurts it until it lies there; catching her it is one on the floor (its Type made 1) */
static int rushes(Foe *f, Flinch *k) {
    const PeImpMove *m = pe_enemy_source_move(f, 0, PE_RE2_RUSH_MOVE);
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    int go[2], turns, takes;
    const int frame = pe_re2_rush_step(&k->rush, m ? (int)m->frames : 1, m ? m->speed : NULL, go, &turns, &takes);
    f->state = ST_STAGGER;
    pe_enemy_falls_show(f, PE_RE2_RUSH_MOVE, frame);
    goes_on(f, go[0], go[1]);
    if (turns) pe_enemy_turn_by(f, f->facing + v->aya_bearing, turns);
    if (takes && v->aya_hp > 0 && !pe_enemy_grab_busy(f) && pe_re2_rush_takes(v->aya_dist * f->per, v->aya_bearing)) {
        k->rush.on = 0;
        f->habit = pe_enemy_habit_on_floor(f->kind), f->crawl_turn = 0;
        pe_enemy_ctl()->set_death(pe_enemy_cur_index(), pe_enemy_find_anim(f->pack, "crawl_die"));
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s catches her leg as it lands", f->pack->name);
        pe_enemy_grabs_from_floor(f);
    } else if (!k->rush.on) {
        k->down = 1;
        pe_re2_nerve_missed(&k->nerve, rnd256, NULL), pe_re2_fall_lies(&k->fall, 0, rnd256, NULL);
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s lands on its face", f->pack->name);
    }
    return 1;
}
/* A hit is over: 1 when it answers with that */
static int throws_itself(Foe *f, Flinch *k, int after) {
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    if (v->aya_hp <= 0 || pe_enemy_grab_busy(f) || !can_fall(f) || !pe_enemy_falls_has(f, PE_RE2_RUSH_MOVE) ||
        pe_enemy_find_anim(f->pack, "crawl_hold") < 0 ||
        !pe_re2_rush_starts(after, v->aya_dist * f->per, v->aya_bearing, rnd256, NULL)) return 0;
    stops_for(f, k);
    k->nerve.gone = 0;
    pe_re2_rush_begin(&k->rush);
    cries_out(f, k, rnd256(NULL) & 1 ? 10 : 11);
    f->state = ST_STAGGER;
    pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s throws itself at her", f->pack->name);
    return 1;
}
static int answers(Foe *f, Flinch *k, int after) {
    if (throws_itself(f, k, after)) return 1;
    pe_enemy_gait_after(f, after);
    return 0;
}
/* Em10_dm01. It is still reeling (`reels`) until it stands: hit in it, it goes down */
static int reeling(Foe *f, Flinch *k) {
    const int move = k->reel.move;
    int push = 0;
    const int frame = pe_re2_reel_step(&k->reel, &push, frames_of, f);
    f->state = ST_STAGGER;
    pe_enemy_falls_show(f, move, frame);
    /* (where its first frame has it already is no step for one that stands with her in its arms) */
    if (!f->lost || frame) travels(f, pe_enemy_source_move(f, 0, move), frame, push);
    if (k->reel.on) return 1;
    k->reels = 0, pe_re2_nerve_reeled(&k->nerve, rnd256, NULL);
    if (f->lost || !answers(f, k, PE_RE2_RUSH_REELED)) pe_enemy_idle(f);
    return 1;
}
static int begins_reel(Foe *f, Flinch *k) {
    const int bearing = pe_enemy_cur_view()->aya_bearing, front = abs(bearing) < 0x400;
    stops_for(f, k);
    k->reels = 1;
    pe_re2_reel_begin(&k->reel, front);
    pe_enemy_turn_by(f, f->facing + bearing, 0x10);
    cries_out(f, k, rnd256(NULL) & 1 ? 12 : 13);
    pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s reels", f->pack->name);
    return reeling(f, k);
}
/* Em10_mv0b */
static int shoved(Foe *f, Flinch *k) {
    const int move = k->shove.move;
    int push = 0;
    const int frame = pe_re2_shove_step(&k->shove, &push, frames_of, rnd256, f);
    travels(f, NULL, 0, push);
    if (frame == PE_RE2_SHOVE_FALLS) {
        k->down = 1, pe_re2_fall_from(&k->fall, k->shove.back);
        cries_out(f, k, rnd256(NULL) & 1 ? 12 : 13);
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s goes down", f->pack->name);
        return lies(f, k);
    }
    f->state = ST_STAGGER;
    pe_enemy_falls_show(f, move, frame);
    if (!k->shove.on) pe_enemy_idle(f);
    return 1;
}
/* Em10_mv03, once she is free of it */
static int thrown(Foe *f, Flinch *k) {
    int slower = 0;
    const int frame = pe_re2_thrown_step(&k->thrown, &slower, frames_of(PE_RE2_THROWN_MOVE, f), rnd256, f);
    if (frame == PE_RE2_THROWN_FALLS) {
        k->down = 1, pe_re2_fall_from(&k->fall, 1);
        cries_out(f, k, rnd256(NULL) & 1 ? 12 : 13);
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s goes down", f->pack->name);
        return lies(f, k);
    }
    f->state = ST_STAGGER;
    pe_enemy_falls_show(f, PE_RE2_THROWN_MOVE, frame);
    if (frame >= PE_RE2_THROWN_FREE || !pe_enemy_pair_goes(f, PE_PAIR_PARTS, frame))
        travels(f, pe_enemy_source_move(f, 0, PE_RE2_THROWN_MOVE), frame, -slower);
    if (!k->thrown.on) pe_enemy_idle(f);
    return 1;
}
int pe_enemy_flinch_thrown(Foe *f) {
    Flinch *k = flinch_of(f);
    if (!on_its_feet(f) || !can_fall(f) || !pe_enemy_falls_has(f, PE_RE2_THROWN_MOVE)) return 0;
    stops_for(f, k);
    k->thrown = (PeRe2Thrown){.on = 1};
    return thrown(f, k);
}
/* (RE-Play's own: in RE2 whoever it held always throws it off, pe_enemy_flinch_thrown) */
int pe_enemy_flinch_lets_slip(Foe *f) {
    Flinch *k = flinch_of(f);
    if (!on_its_feet(f) || !can_reel(f)) return 0;
    keeps_pose(f, k);
    stops_for(f, k);
    k->reels = 1;
    pe_re2_reel_begin(&k->reel, 1);
    return reeling(f, k);
}
/* It goes down as from a hit that drops it (Em10_dm00) */
int pe_enemy_flinch_knocked(Foe *f) {
    Flinch *k = flinch_of(f);
    if (!on_its_feet(f) || !can_fall(f)) return 0;
    if (k->down) return 1;
    k->rush.on = 0;
    stops_for(f, k);
    k->down = 1;
    pe_re2_fall_begin(&k->fall, rnd256, NULL);
    cries_out(f, k, rnd256(NULL) & 1 ? 12 : 13);
    f->state = ST_STAGGER;
    return 1;
}
int pe_enemy_flinch_down(const Foe *f) { return flinch_of(f)->down; }
/* `by`: the one thrown against it (Cdir_ck: facing the same way, it is thrown on its back) */
int pe_enemy_flinch_shoved(Foe *f, const Foe *by) {
    Flinch *k = flinch_of(f);
    if (!on_its_feet(f) || f->holding || k->down || k->rush.on || !can_reel(f) || !can_fall(f) || !pe_enemy_falls_has(f, 13)) return 0;
    stops_for(f, k);
    pe_re2_shove_begin(&k->shove, ((f->facing - by->facing + 0x400) & 0xFFF) < 0x800, rnd256, NULL);
    f->state = ST_STAGGER;
    if (rnd256(NULL) & 1) cries_out(f, k, 12);
    return 1;
}
/* It comes into the fight from the floor or its meal. 1 when it does */
int pe_enemy_flinch_wakes(Foe *f, int type) {
    Flinch *k = flinch_of(f);
    if (!on_its_feet(f)) return 0;
    if (type == 8 && pe_enemy_falls_has(f, PE_RE2_ZOMBIE_LEAVES_MEAL)) k->leaves = 1;
    else if ((type == 2 || type == 4) && can_fall(f)) k->wakes = k->down = 1, pe_re2_fall_wakes(&k->fall, type == 2, rnd256, NULL);
    else return 0;
    f->state = ST_STAGGER;
    return 1;
}
static int leaves_meal(Foe *f, Flinch *k) {
    f->state = ST_STAGGER;
    pe_enemy_falls_show(f, PE_RE2_ZOMBIE_LEAVES_MEAL, k->leaves - 1);
    if (++k->leaves > frames_of(PE_RE2_ZOMBIE_LEAVES_MEAL, f)) k->leaves = 0, pe_enemy_idle(f);
    return 1;
}
/* Em10_dm04. It treads on in its walk; the bolt's own way is the one from her to it */
static int driven(Foe *f, Flinch *k) {
    const int walk = f->pack->role[PE_ANIM_WALK], by = pe_re2_push_step(&k->push);
    f->state = ST_WALK;
    if (!pe_enemy_gait_treads(f, 0) && walk >= 0) pe_enemy_play(f, walk, 1);
    pe_enemy_go(sin(k->from) * by / f->per, cos(k->from) * by / f->per);
    if (!k->push.on) pe_enemy_idle(f);
    return 1;
}
/* Em10_dm08 */
static int jerks(Foe *f, Flinch *k) {
    const int move = k->jerk.move, frame = pe_re2_jerk_step(&k->jerk, frames_of, f);
    f->state = ST_STAGGER;
    pe_enemy_falls_show(f, move, frame);
    if (!k->jerk.on && !answers(f, k, PE_RE2_RUSH_JERKED)) pe_enemy_idle(f);
    return 1;
}
static int begins_jerk(Foe *f, Flinch *k) {
    int back, aside, turn;
    stops_for(f, k);
    pe_re2_jerk_begin(&k->jerk, &back, &aside, &turn, rnd256, NULL);
    k->from = off_her(f);
    const double s = sin(k->from), c = cos(k->from);
    pe_enemy_go((s * back + c * aside) / f->per, (c * back - s * aside) / f->per);
    pe_enemy_face(f, (f->facing + turn) & 0xFFF);
    pe_enemy_turn_by(f, f->facing - turn + pe_enemy_cur_view()->aya_bearing, 0x10);
    cries_out(f, k, 12);
    return jerks(f, k);
}

/* 1 while this is all it does. `takes`: a hit now can move it (it isn't at her throat). 0 leaves the hit to its hurt clip;
 * *walks: it sways, but goes about its business */
int pe_enemy_flinch_step(Foe *f, int takes, double pace, int *walks) {
    Flinch *k = flinch_of(f);
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    k->lean = 0, *walks = 0;
    if (k->quiet > 0) k->quiet--;
    if (!on_its_feet(f)) { k->sway.on = k->push.on = k->jerk.on = k->reel.on = k->shove.on = k->thrown.on = k->rush.on = k->leaves = k->down = 0, k->fall.stage = PE_RE2_FALL_OVER; return 0; }
    if (k->reels && f->state != ST_STAGGER) k->reels = 0, pe_re2_nerve_reeled(&k->nerve, rnd256, NULL);
    if (k->rush.on) return rushes(f, k);
    if (k->down) {                             /* (its last frame shown, it is told to stand) */
        const int busy = lies(f, k);
        if (k->sway.on) k->lean = pe_re2_sway_step(&k->sway);
        if (busy) return 1;
        k->wakes = 0;
        k->sway.on = 0, k->lean = 0;
    } else if (v->hurt && takes) {
        const int weapon = pe_enemy_weapon(), life = v->hp_max > 0 ? (int)((long long)v->hp * f->pack->hp / v->hp_max) : 0;
        int how = pe_re2_nerve_hit(&k->nerve, weapon, pe_re2_shot_column(v->aya_dist * f->per), life, rnd256, NULL);
        if (how == PE_RE2_DROPS && !can_fall(f)) how = PE_RE2_REELS;
        if (how == PE_RE2_JERKS && !can_jerk(f)) how = PE_RE2_REELS;
        k->sway.on = k->push.on = k->jerk.on = k->reel.on = k->shove.on = k->thrown.on = k->leaves = 0;
        if (how == PE_RE2_PUSHED) {
            stops_for(f, k);
            pe_re2_push_begin(&k->push), k->from = off_her(f);
            cries_out(f, k, rnd256(NULL) & 1 ? 12 : 13);
            pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s is driven back by a bolt", f->pack->name);
            return driven(f, k);
        }
        if (how == PE_RE2_JERKS) {
            pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s jerks", f->pack->name);
            return begins_jerk(f, k);
        }
        if (how == PE_RE2_DROPS) {
            k->reels = 0, k->down = 1;
            pe_re2_fall_begin(&k->fall, rnd256, NULL);
            pe_enemy_foe_sound(f, rnd256(NULL) & 1 ? 12 : 13);
            pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s goes down", f->pack->name);
            return lies(f, k);
        }
        if (how != PE_RE2_SWAYS && can_reel(f)) return begins_reel(f, k);
        if (how != PE_RE2_SWAYS) { k->reels = 1; return 0; }
        sways(f, k, weapon);
        f->state = ST_WALK, f->attack = 0, f->blow = NULL, f->move = -1;
    }
    if (k->leaves) return leaves_meal(f, k);
    if (k->reel.on) return reeling(f, k);
    if (k->shove.on) return shoved(f, k);
    if (k->thrown.on) return thrown(f, k);
    if (k->push.on) return driven(f, k);
    if (k->jerk.on) return jerks(f, k);
    if (!k->sway.on) return 0;
    if (f->state != ST_IDLE && f->state != ST_WALK) { k->sway.on = 0; return 0; }
    const int held = k->sway.at < PE_RE2_SWAY_HELD;
    k->lean = pe_re2_sway_step(&k->sway);
    if (!k->sway.on && answers(f, k, PE_RE2_RUSH_SWAYED)) return rushes(f, k);
    *walks = 1;
    if (!held) return 0;
    const int walk = f->pack->role[PE_ANIM_WALK];
    pe_enemy_turn_by(f, f->facing + v->aya_bearing, 0x10);
    if (pe_enemy_gait_treads(f, 1)) return 1;
    if (walk >= 0) pe_enemy_play(f, walk, 1);
    pe_enemy_step_along(f, pace / 2);
    return 1;
}

static void leans(void *ctx, int part, double on[3][3]) {
    const double a = *(const double *)ctx * PE_ENEMY_PI / 2048, c = cos(a), s = sin(a);
    if (part == CHEST)                         /* M * Rz(a) */
        for (int r = 0; r < 3; r++) {
            const double x = on[r][0], y = on[r][1];
            on[r][0] = x * c + y * s, on[r][1] = y * c - x * s;
        }
    else if (part == HIPS)                     /* Rz(-a) * M */
        for (int k = 0; k < 3; k++) {
            const double x = on[0][k], y = on[1][k];
            on[0][k] = x * c + y * s, on[1][k] = y * c - x * s;
        }
}
enum { EASES = 9 };
static double eased(const Flinch *k) { const double t = 1 - (double)k->eases / (EASES + 1); return t * t * (3 - 2 * t); }
static void eases(void *ctx, int part, double on[3][3]) {
    const Flinch *k = ctx;
    pe_re_gesture_between(k->held[part], CONST3(on), eased(k), on);
}
/* The pose it is in now, for the next to come out of */
static void keeps_pose(const Foe *f, Flinch *k) {
    PeEnemyBone3 b[PE_ENEMY_MAX_BONES];
    k->eases = 0;
    for (int i = 0; i < f->pack->bones; i++) {
        const int up = f->pack->bone[i].parent;
        if (up >= i || pe_enemy_limbs_bone(f, i, &b[i])) return;
        for (int r = 0; r < 3; r++)
            for (int c = 0; c < 3; c++)
                k->held[i][r][c] = up < 0 ? b[i].m[r][c] : b[up].m[0][r] * b[i].m[0][c] + b[up].m[1][r] * b[i].m[1][c] + b[up].m[2][r] * b[i].m[2][c];
    }
    memcpy(k->held_at, b[0].at, sizeof k->held_at);
    k->stood[0] = f->x, k->stood[1] = f->z;
    k->eases = EASES;
}
void pe_enemy_flinch_seen(const Foe *f, double at[2]) {
    const Flinch *k = flinch_of(f);
    at[0] = f->x, at[1] = f->z;
    if (k->eases <= 0 || !k->reel.on) return;
    at[0] = k->stood[0] + (f->x - k->stood[0]) * eased(k), at[1] = k->stood[1] + (f->z - k->stood[1]) * eased(k);
}
void pe_enemy_flinch_place(Foe *f) {
    Flinch *k = flinch_of(f);
    PeEnemyBone3 now;
    if (k->eases > 0 && k->reel.on && !pe_enemy_limbs_bone(f, 0, &now)) {
        double at[3];
        for (int c = 0; c < 3; c++) at[c] = k->held_at[c] + (now.at[c] - k->held_at[c]) * eased(k);
        pe_enemy_limbs_turn(f, eases, k, at);
        k->eases--;
        return;
    }
    k->eases = 0;
    if (k->lean) pe_enemy_limbs_turn(f, leans, &k->lean, NULL);
}

/* Unified RE2 elemental & weapon hit-reaction effects (spawned on v->hurt):
 * - Fire:      Em10_Firedm, Em20_Dmg_fire, Em25_dm_fire, Em25_dm_fire2, Em28_firedm, Em2e_dmg_fire2,
 *              Em30_firedm, Em31_firedm, Em33_dmg_fire, Em34_firedm, Em36_firedm,
 *              Em3a_dmg_fire10, Em3a_dmg_fire2, Em3a_dmg_fire30
 * - Acid:      Em10_Ryudm, Em20_Dmg_H2SO4, Em28_ryudm, Em30_ryudm, Em31_ryudm, Em33_dmg_H2SO4,
 *              Em34_ryudm, Em36_ryudm, Em3a_dmg_H2SO4
 * - Sparkshot: Em10_Spdm, Em20_Dmg_spark, Em25_dm_spark, Em28_spdm, Em2e_dmg_spark, Em30_spdm,
 *              Em31_spdm, Em33_dmg_spark, Em34_spdm, Em36_spdm, Em3a_dmg_spark
 * - Explosive/Grenade/Combo/Type17:
 *              Em10_Tudm, Em20_Dmg_combo00, Em20_Dmg_gnml, Em25_dm_combo, Em25_dm_gnml, Em28_bomdm, Em28_bom2dm,
 *              Em2e_dmg_gnml, Em30_bomdm, Em30_dm_type17, Em31_bomdm, Em31_dm_type17, Em34_bomdm, Em34_dm_type17,
 *              Em36_bomdm, Em3a_dmg_combo, Em3a_dmg_gnml
 * - Hit dispatch & player-hit / flinch / recoil:
 *              Em10_pldm00, Em20_Damage, Em20_Dmg_nml2, Em20_Dmg_nml20, Em20_Dmg_nml30, Em20_Dmg_nml40,
 *              Em20_Pl_to_dmg, Set_dmghit, Em21_Damage, Em22_dm_fall_v, Em25_Damage, Em25_dm_nml, Em25_dm_ftl00,
 *              Em25_dm_ftl110, Em25_dm_ftl112, Dm_eff_disp, Em2b_Damage, Em2e_Damage, Em2e_Pl_dmg00,
 *              Em2e_Pl_dmg10, Em2e_Pl_dmg20, Em2f_dmg_oki, Em30_Damage, Em30_pldm00, Em31_pldm00, Em33_Damage,
 *              Em33_Pl_to_dmg, Em33_Pl_to_dmg2, Em33_pldmg_push, Em36_Damage, Em36_dm00, Em3a_Damage,
 *              Em3a_dmg_nml, Em3a_dmg_ftl, Em3a_dmg_ftl00, Dmg_ftl00_0, Esc_dmg_ck. */
void pe_enemy_elemental_hit(Foe *f) {
    const int w = pe_enemy_weapon_on(f);
    if (w == 10 || w == 15) pe_enemy_foe_blood(f, 0x91000u, 0, 0);
    else if (w == 11) pe_enemy_foe_blood(f, 0x31000u, 0, 0);
    else if (w == 14) pe_enemy_foe_blood(f, 0x41000u, 0, 0);
    else if (w == 9 || w == 12 || w == 16 || w == 17) pe_enemy_foe_blood(f, 0x21000u, 0, 0);
    else if (w == 13) pe_enemy_foe_blood(f, 0x11000u, 0, 0);
}
