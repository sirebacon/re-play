/* A standing zombie's way to Aya in a fight (enemy/pe_enemy_gait_re2.h has RE2's rules): its walk, the one with its arms
 * out, its turn and lunge, and its being sick at her partner; and what the one that bit her to death does next. A pack
 * keeps its walks in one clip, "walks", and the rest in "falls" (PeReBattleClip.then). */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "pe_re_enemy_internal.h"
#include "pe_re_enemy_limbs_re2.h"
#include "pe_enemy_gait_re2.h"
#include "pe_enemy_grab_re2.h"
#include "pe_re_stage.h"
#include "pe_mod_api.h"

enum { HEAD = 8, QUICK_KIND = 0x11, VOMIT = 0xA001000, VOMIT_SOUND = 5, CROWD = 960, FEEDS = 24 };

typedef struct {
    PeRe2Gait g;
    unsigned at;                               /* the frame it was last its own master in */
    double her[2], meant[2];                   /* where she was, and where its last step should have put it */
    int seen, stepped;
    double from[2];                            /* the kill: where it stood */
} Gait;
static Gait s_gait[PE_ENEMY_FOES];
static Gait *gait_of(const Foe *f) { return &s_gait[f - pe_enemy_foes()]; }
static int rnd256(void *ctx) { (void)ctx; return (int)(pe_enemy_rnd() * 256) & 0xFF; }

static int frames_of(int own, int move, void *ctx) {
    const PeImpMove *m = pe_enemy_source_move(ctx, own, move);
    return m ? (int)m->frames : 0;
}
static const int16_t *speed_of(int own, int move, void *ctx) {
    const PeImpMove *m = pe_enemy_source_move(ctx, own, move);
    return m ? m->speed : NULL;
}
static int stands(const Foe *f) {
    return f->slot >= 0 && f->kind >= 0x10 && f->kind <= 0x1F && f->per > 0 && !f->habit->crawls && !f->habit->blows && !f->halves &&
           !f->dying && !f->dmg.crawling;
}
int pe_enemy_gait_has(const Foe *f) {
    return stands(f) && pe_enemy_joined_has(f, "walks", 1, 0) && pe_enemy_joined_has(f, "walks", 1, 2) &&
           pe_enemy_joined_has(f, "walks", 1, 4) && pe_enemy_joined_has(f, "walks", 1, 6) &&
           pe_enemy_falls_has(f, PE_RE2_GAIT_TURN_MOVE) && pe_enemy_falls_has(f, PE_RE2_GAIT_LUNGE_MOVE);
}
void pe_enemy_gait_begin(Foe *f) {
    Gait *k = gait_of(f);
    memset(k, 0, sizeof *k);
    pe_re2_gait_begin(&k->g, rnd256, NULL);
}

static void shows(Foe *f, const PeRe2GaitStep *s) {
    if (s->own) pe_enemy_joined_show(f, "walks", 1, s->move, s->frame);
    else pe_enemy_falls_show(f, s->move, s->frame);
}
static PeRe2GaitView looks(Foe *f, Gait *k, int way) {
    const PeEnemyFoeView *v = pe_enemy_cur_view(), *with = pe_enemy_partner_view(pe_enemy_cur_index());
    const int went = k->seen && hypot(v->aya_x - k->her[0], v->aya_z - k->her[1]) * f->per > 1;
    const int runs = went && pe_re_stage_player_running();
    k->her[0] = v->aya_x, k->her[1] = v->aya_z, k->seen = 1;
    return (PeRe2GaitView){
        .dist = v->aya_dist * f->per, .bearing = v->aya_bearing, .way = way, .held = pe_enemy_grab_busy(f), .fires = pe_enemy_player_fired(),
        .runs = runs, .walks = went && !runs, .hurries = f->burn.alight || f->kind == QUICK_KIND,
        .walled = k->stepped && hypot(f->x - k->meant[0], f->z - k->meant[1]) * f->per > 4,
        .partner = with && with->aya_dist * f->per < 2000 && with->aya_bearing >= -0x100 && with->aya_bearing < 0x100 &&
                   pe_enemy_falls_has(f, PE_RE2_GAIT_SICK_MOVE),
        .frames = frames_of, .speed = speed_of, .ctx = f};
}
/* As far as its move goes, short of her body */
static void steps(Foe *f, Gait *k, const PeRe2GaitStep *s) {
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    const double room = v->aya_dist - (pe_enemy_aya_body()->w + pe_enemy_body_for(f)->box[0].w) / f->per;
    double by = s->go[0] / f->per;
    if (by > 0 && abs(v->aya_bearing) < 0x400 && by > room) by = room > 0 ? room : 0;
    k->stepped = by > 0 && pe_enemy_walk_clear(f, by, CROWD / f->per);
    if (by < 0) pe_enemy_step_along(f, by);
    if (k->stepped) {
        const double a = f->facing * PE_ENEMY_PI / 2048;
        k->meant[0] = f->x + sin(a) * by, k->meant[1] = f->z + cos(a) * by;
    }
}

int pe_enemy_gait_grabs(const Foe *f) {
    const Gait *k = gait_of(f);
    return k->g.does != PE_RE2_GAIT_TURNS && k->g.does != PE_RE2_GAIT_LUNGES && k->g.does != PE_RE2_GAIT_SICK;
}

/* A frame of it. `may`: it may take her now. 1 as it does */
int pe_enemy_gait_step(Foe *f, int way, int may) {
    Gait *k = gait_of(f);
    if (f->frames != k->at + 1) pe_re2_gait_again(&k->g), k->stepped = 0;
    k->at = f->frames;
    const PeRe2GaitView see = looks(f, k, way);
    const int was = k->g.does;
    PeRe2GaitStep s;
    pe_re2_gait_step(&k->g, &see, &s, rnd256, NULL);
    if (s.takes && may && pe_re2_zombie_takes(see.dist - (PE_RE2_GAIT_REACH - 1200), see.bearing, (f->dmg.limbs & PE_LIMB_ARM_R) != 0,
                                              (f->dmg.limbs & PE_LIMB_ARM_L) != 0) && pe_enemy_grabs(f)) {
        pe_re2_gait_again(&k->g);
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s catches her as it lunges (%.0f off)", f->pack->name, see.dist);
        return 1;
    }
    if (s.own == 0 && s.move == PE_RE2_GAIT_TURN_MOVE && !s.frame)
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s turns on her (%.0f off, %d to its side)", f->pack->name, see.dist, see.bearing);
    if (k->g.does != was && k->g.does == PE_RE2_GAIT_REACHES) pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s reaches for her (%.0f off)", f->pack->name, see.dist);
    f->state = ST_WALK, f->attack = 0, f->blow = NULL, f->move = -1;
    if (s.turn) pe_enemy_face(f, (f->facing + s.turn) & 0xFFF);
    steps(f, k, &s);
    shows(f, &s);
    if (s.cries) pe_enemy_flinch_cries(f, s.cries);
    if (s.sick) {
        pe_enemy_foe_blood(f, VOMIT, HEAD, 0), pe_enemy_foe_sound(f, VOMIT_SOUND);
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s is sick", f->pack->name);
    }
    return 0;
}

/* Hit, it treads on: with the sway half as far as it would, driven by a bolt nowhere. 0: it wasn't walking */
int pe_enemy_gait_treads(Foe *f, int goes) {
    Gait *k = gait_of(f);
    if (!pe_enemy_gait_has(f)) return 0;
    const PeRe2GaitView see = looks(f, k, 0);
    PeRe2GaitStep s;
    if (!pe_re2_gait_sways(&k->g, &see, &s)) { pe_re2_gait_again(&k->g); return 0; }
    k->at = f->frames;
    if (goes) steps(f, k, &s);
    shows(f, &s);
    return 1;
}
void pe_enemy_gait_after(Foe *f, int after) {
    Gait *k = gait_of(f);
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    pe_re2_gait_after(&k->g, after, v->aya_dist * f->per, v->aya_bearing, rnd256, NULL);
    k->at = f->frames;
}

/* ---- her last one ---- */

/* Em10_mv08: she died in its hands; it goes down on her and tears at her. By the frame, both about the point they
 * stood at as it began. 0: it is over (its moves on the floor, with her, are the room's) */
int pe_enemy_gait_feeds(Foe *f, int age) {
    Gait *k = gait_of(f);
    const PeImpMove *m = pe_enemy_source_move(f, 0, FEEDS);
    if (!m || !pe_enemy_falls_has(f, FEEDS)) return 0;
    if (!age) {
        k->from[0] = f->x, k->from[1] = f->z;
        pe_enemy_foe_sound(f, rnd256(NULL) & 1 ? 10 : 11);
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s feeds on her", f->pack->name);
    }
    const int on = age < (int)m->frames, frame = on ? age : (int)m->frames - 1;
    const int16_t *now = m->data + (size_t)frame * (3 + 3 * (size_t)f->pack->bones), *was = m->data;
    const double a = f->facing * PE_ENEMY_PI / 2048, sn = sin(a), cs = cos(a), dx = now[0] - was[0], dz = now[2] - was[2];
    f->state = ST_STAGGER, f->attack = 0, f->blow = NULL, f->move = -1;
    pe_enemy_falls_show(f, FEEDS, frame);
    pe_enemy_go(k->from[0] + (sn * dx - cs * dz) / f->per - f->x, k->from[1] + (cs * dx + sn * dz) / f->per - f->z);
    return on;
}
