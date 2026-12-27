/* How a standing zombie takes Aya's hits in a fight (enemy/pe_enemy_flinch_re2.h has RE2's rules): it sways and walks on,
 * reels, goes down and gets up again, is driven back by a bolt or jerks under a machine gun. The reel is the pack's own
 * hurt clip (pe_re_enemy_rules.c). */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "pe_re_enemy_internal.h"
#include "pe_re_enemy_limbs_re2.h"
#include "pe_enemy_flinch_re2.h"
#include "pe_enemy_limbs_re2.h"
#include "pe_mod_api.h"

enum { CHEST = 0, HIPS = 1, FLAMETHROWER = 16, NO_NEW_NERVE = 0x40 };   /* its Type's bit */

typedef struct {
    int down, reels, doomed;
    PeRe2Nerve nerve;
    PeRe2Sway sway;
    PeRe2Fall fall;
    PeRe2Push push;
    PeRe2Jerk jerk;
    double from;                               /* the way it is driven, in the field */
    int quiet;                                 /* frames before it may cry out again (EM10.C's 150) */
    double lean;                               /* its chest's, this frame */
} Flinch;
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
int pe_enemy_flinch_safe(const Foe *f) { return flinch_of(f)->fall.stage == PE_RE2_FALL_FALLING || flinch_of(f)->doomed; }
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

static int lies(Foe *f, Flinch *k) {
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    const PeEnemyControlApi *ctl = pe_enemy_ctl();
    const int me = pe_enemy_cur_index(), was = k->fall.stage;
    int frame = 0;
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
    const PeImpMove *m = pe_enemy_source_move(f, 0, move);
    if (m && m->speed && was != PE_RE2_FALL_LYING && was != PE_RE2_FALL_DIES) {
        const int16_t *now = m->speed + 3 * frame;
        const double dx = now[0] - (frame ? now[-3] : 0), dz = now[2] - (frame ? now[-1] : 0);
        const double yaw = ((f->facing + f->pack->yaw) & 0xFFF) * PE_ENEMY_PI / 2048;
        pe_enemy_go((cos(yaw) * dx + sin(yaw) * dz) / f->per, (-sin(yaw) * dx + cos(yaw) * dz) / f->per);
    }
    return 1;
}

/* The field's way from her (or her partner, whose shot it was) to it */
static double off_her(const Foe *f) { return (f->facing + pe_enemy_cur_view()->aya_bearing + 0x800) * PE_ENEMY_PI / 2048; }
static void cries_out(Foe *f, Flinch *k, int se) {
    if (k->quiet > 0) return;
    pe_enemy_foe_sound(f, se), k->quiet = 150;
}
static void stops_for(Foe *f, Flinch *k) {
    k->reels = k->down = k->sway.on = k->push.on = k->jerk.on = 0;
    f->attack = 0, f->blow = NULL, f->move = -1;
}
/* Em10_dm04. It treads on in its walk; the bolt's own way is the one from her to it */
static int driven(Foe *f, Flinch *k) {
    const int walk = f->pack->role[PE_ANIM_WALK], by = pe_re2_push_step(&k->push);
    f->state = ST_WALK;
    if (walk >= 0) pe_enemy_play(f, walk, 1);
    pe_enemy_go(sin(k->from) * by / f->per, cos(k->from) * by / f->per);
    if (!k->push.on) pe_enemy_idle(f);
    return 1;
}
/* Em10_dm08 */
static int jerks(Foe *f, Flinch *k) {
    const int move = k->jerk.move, frame = pe_re2_jerk_step(&k->jerk, frames_of, f);
    f->state = ST_STAGGER;
    pe_enemy_falls_show(f, move, frame);
    if (!k->jerk.on) pe_enemy_idle(f);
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
    if (!on_its_feet(f)) { k->sway.on = k->push.on = k->jerk.on = k->down = 0, k->fall.stage = PE_RE2_FALL_OVER; return 0; }
    if (k->reels && f->state != ST_STAGGER) k->reels = 0, pe_re2_nerve_reeled(&k->nerve, rnd256, NULL);
    if (k->down) {                             /* (its last frame shown, it is told to stand) */
        const int busy = lies(f, k);
        if (k->sway.on) k->lean = pe_re2_sway_step(&k->sway);
        if (busy) return 1;
        k->sway.on = 0, k->lean = 0;
    } else if (v->hurt && takes) {
        const int weapon = pe_enemy_weapon(), life = v->hp_max > 0 ? (int)((long long)v->hp * f->pack->hp / v->hp_max) : 0;
        int how = pe_re2_nerve_hit(&k->nerve, weapon, pe_re2_shot_column(v->aya_dist * f->per), life, rnd256, NULL);
        if (how == PE_RE2_DROPS && !can_fall(f)) how = PE_RE2_REELS;
        if (how == PE_RE2_JERKS && !can_jerk(f)) how = PE_RE2_REELS;
        k->sway.on = k->push.on = k->jerk.on = 0;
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
        if (how != PE_RE2_SWAYS) { k->reels = 1; return 0; }
        sways(f, k, weapon);
        f->state = ST_WALK, f->attack = 0, f->blow = NULL, f->move = -1;
    }
    if (k->push.on) return driven(f, k);
    if (k->jerk.on) return jerks(f, k);
    if (!k->sway.on) return 0;
    if (f->state != ST_IDLE && f->state != ST_WALK) { k->sway.on = 0; return 0; }
    const int held = k->sway.at < PE_RE2_SWAY_HELD;
    k->lean = pe_re2_sway_step(&k->sway);
    *walks = 1;
    if (!held) return 0;
    const int walk = f->pack->role[PE_ANIM_WALK];
    if (walk >= 0) pe_enemy_play(f, walk, 1);
    pe_enemy_turn_by(f, f->facing + v->aya_bearing, 0x10);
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
void pe_enemy_flinch_place(Foe *f) {
    Flinch *k = flinch_of(f);
    if (k->lean) pe_enemy_limbs_turn(f, leans, &k->lean);
}
