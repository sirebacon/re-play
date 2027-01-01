/* RE2's lickers (EM22, EM24) and giant spider (EM25) off the floor on PE's battles: a fight takes one up where its room had
 * it, on a wall or the ceiling, and its own rules (pe_enemy_climb_re2.h, pe_enemy_spider_re2.h) go on from there. A fight
 * here sees to its clips, sounds, spit and falls, and to its body lying as its surface does. Once down it fights as any. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pe_mod_api.h"
#include "re_play_api.h"
#include "pe_re_stage.h"
#include "pe_re_battle_rules.h"
#include "pe_re_clips.h"
#include "pe_imp.h"
#include "pe_imp_enemy.h"
#include "pe_enemy_limbs_re2.h"
#include "pe_re_enemy_limbs_re2.h"
#include "re2_events.h"
#include "pe_re_enemy_internal.h"
#include "pe_enemy_spider_re2.h"

#define s_ctl pe_enemy_ctl()
#define s_cur pe_enemy_cur_index()
#define s_v pe_enemy_cur_view()
#define HAS(api, member) ((api) && (api)->struct_size >= offsetof(PeRePlayApi, member) + sizeof (api)->member && (api)->member)

enum { FLOOR_IS = 1800, ITS_WORD_ON_FLOOR = 0xF0F0 & ~0x4000 };

typedef struct {
    int off;                         /* it is off the floor */
    int doomed;                      /* the hit it falls from is its last */
    int over;
    int move, frame;                 /* what it shows, for its marks */
    unsigned type;                   /* its Type word now */
    int floor;                       /* the height of the floor the fight is on, in the room */
    int her[2], walked;
    double at[3], foot[3];           /* where it is in the field; and where its foot was, off that */
    PeRe2Climber c;
    PeRe2SpiderClimb spider;
    PeRe2SpiderDeath death;
    int struck;                      /* shot as it lies weak, this frame */
} Climb;
static Climb s_climb[PE_ENEMY_FOES];
static Climb *climb_of(const Foe *f) { return &s_climb[f - pe_enemy_foes()]; }

static const PeRePlayApi *re_api(void) { return pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION); }
static int rnd_byte(void) { return (int)(pe_enemy_rnd() * 256) & 0xFF; }
static int is_spider(const Foe *f) { return f->kind == PE_RE2_SPIDER; }
static int is_climber(const Foe *f) { return is_spider(f) || f->kind == PE_RE2_LICKER || f->kind == PE_RE2_LICKER2; }

int pe_enemy_climb_aloft(const Foe *f) { return is_climber(f) && climb_of(f)->off; }
int pe_enemy_climb_dying(const Foe *f) { return pe_enemy_climb_aloft(f) && climb_of(f)->doomed; }
/* A giant spider lying weak (EM25_S0.C Die_weak): dead but a target, and a shot at it is its second death */
int pe_enemy_spider_body(const Foe *f) { return is_spider(f) && f->dying == 2 && pe_re2_spider_body(&climb_of(f)->death); }
void pe_enemy_spider_struck(Foe *f) {
    if (pe_enemy_spider_body(f)) climb_of(f)->struck = 1;
}
/* it is getting onto its wall (Em22_mv01's Damage_cnt 0x80) */
int pe_enemy_climb_unhurt(const Foe *f) { return pe_enemy_climb_aloft(f) && !is_spider(f) && climb_of(f)->c.unhurt; }

int pe_enemy_climb_leap_hit(Foe *f, int dead) {
    if (f->state != ST_LEAP || f->jump.phase == PE_JUMP_WINDUP || f->jump.phase == PE_JUMP_DONE) return 0;
    if (f->kind != PE_RE2_LICKER && f->kind != PE_RE2_LICKER2) return 0;
    const PeReEnemyPlacement *e = pe_enemy_placement(f->slot);
    if (!e || !pe_enemy_joined_has(f, "off", 1, f->kind == PE_RE2_LICKER ? 25 : 19)) return 0;
    Climb *k = climb_of(f);
    int32_t pos[3];
    pe_enemy_g5_to_room(f, f->x, f->z, f->jump.rise / f->per, pos);
    k->floor = -FLOOR_IS * e->floor;
    k->off = 1;
    k->doomed = dead;
    k->move = -1;
    f->state = ST_STAGGER;
    pe_re2_climb_leap_hit(&k->c, f->kind, pos, f->facing - 0x400, e->floor, dead);
    return 1;
}

/* A hit that would kill it: it dies of the fall. 1 to leave it a life until then. */
int pe_enemy_climb_lives(Foe *f, int damage, int hp) {
    if (!pe_enemy_climb_aloft(f)) {
        if (!is_spider(f) || damage < hp || pe_enemy_off_clip(f) < 0) return 0;
        climb_of(f)->doomed = 1;
        f->dying = 1;
        return 1;
    }
    if (damage >= hp) climb_of(f)->doomed = 1;
    return climb_of(f)->doomed;
}

/* ---- its clips ---- */

static const PeImpAnimation *own_clips(const Foe *f) {
    char asset[PE_IMP_ID_MAX], id[PE_IMP_ID_MAX], why[120];
    if (pe_imp_enemy_kind_asset("re2", f->kind, asset, sizeof asset) || snprintf(id, sizeof id, "%s/own", asset) >= (int)sizeof id) return NULL;
    return pe_re_clips(pe_enemy_import_store(), id, why, sizeof why);
}
int pe_enemy_off_frames(void *ctx, int move) {
    const PeImpAnimation *a = own_clips(ctx);
    return a && move >= 0 && (unsigned)move < a->moves && a->move[move].frames ? (int)a->move[move].frames : 30;
}
static void travel(void *ctx, int move, int frame, int16_t out[3]) {
    const PeImpAnimation *a = own_clips(ctx);
    memset(out, 0, 3 * sizeof *out);
    if (a && move >= 0 && (unsigned)move < a->moves && a->move[move].speed && frame >= 0 && (unsigned)frame < a->move[move].frames)
        memcpy(out, a->move[move].speed + 3 * (size_t)frame, 3 * sizeof *out);
}
static void cry(const Foe *f, int n) {
    const PeRePlayApi *api = re_api();
    if (n >= 0 && HAS(api, battle_sound)) api->battle_sound((unsigned)f->kind, (unsigned)n);
}
/* All it plays up here is one clip of its pack, a move after another (PeReBattleClip.then): where `move` begins, -1 none */
static int begins_at(Foe *f, int move) {
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    unsigned n = 0;
    const PeReBattleClip *c = rules->battle_clips((unsigned)f->kind, -1, &n);
    int at = 0;
    if (!n || (unsigned)move == c->move) return n ? 0 : -1;
    at = pe_enemy_off_frames(f, (int)c->move);
    for (unsigned i = 0; i < c->nthen; i++) {
        if (c->then[i] == move) return at;
        at += pe_enemy_off_frames(f, c->then[i]);
    }
    return -1;
}
int pe_enemy_off_clip(const Foe *f) {
    for (int i = 0; i < f->pack->anims; i++) if (!strcmp(f->pack->anim[i].name, "off")) return i;
    return -1;
}
void pe_enemy_off_shows(Foe *f, int move, int frame) {
    const int anim = pe_enemy_off_clip(f), from = begins_at(f, move);
    if (anim >= 0 && f->anim != anim) pe_enemy_restart(f, anim, 1);
    if (anim >= 0 && from >= 0) pe_enemy_set_frame((from + frame) * f->pack->fps / 30.0);
    f->move = move, f->state = ST_STAGGER, f->attack = 0, f->blow = NULL;
}
static void shows(Foe *f, Climb *k, int move, int frame) {
    pe_enemy_off_shows(f, move, frame);
    if (move == k->move && frame == k->frame) return;
    k->move = move, k->frame = frame;
    const PeImpAnimation *a = own_clips(f);
    if (a && move >= 0 && (unsigned)move < a->moves && a->move[move].event && (unsigned)frame < a->move[move].frames)
        cry(f, (int)(a->move[move].event[frame] >> PE_RE2_EVENT_SOUND_SHIFT) - 1);
}

/* ---- where it is ---- */

/* It is put at `pos` in the room, over the floor at `floor`; `out` is that in the field */
void pe_enemy_off_stands(Foe *f, const int pos[3], int floor, int facing, double out[3]) {
    const int32_t at[3] = {pos[0], pos[1] - floor, pos[2]};
    pe_enemy_g5_from_room(f, at, out);
    pe_enemy_go(out[0] - f->x, out[2] - f->z);
    f->lift = at[1] < 0 ? (int)lround(-at[1] / f->per) : 0;
    s_ctl->set_lift(s_cur, f->lift);
    f->facing = (facing + 0x400) & 0xFFF;          /* PE's 0 is +z */
    s_ctl->face(s_cur, f->facing);
}
static void tells(const Foe *f, const Climb *k, int y, int dir) {
    const PeRePlayApi *api = re_api();
    if (HAS(api, battle_foe_stands)) api->battle_foe_stands((uint8_t)f->slot, y, dir, k->type, k->off && is_spider(f));
}
static void lands(Foe *f, Climb *k) {
    k->off = 0;
    f->state = ST_IDLE;
    f->lift = 0, s_ctl->set_lift(s_cur, 0);
    tells(f, k, k->floor, (f->facing - 0x400) & 0xFFF);
    pe_enemy_restart(f, f->pack->role[PE_ANIM_IDLE], 1);
    pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s is on the floor", f->pack->name);
}
static void dies(Foe *f, Climb *k) {
    if (k->over++) return;
    s_ctl->set_death_pose(s_cur, 1), s_ctl->defeat(s_cur);
}

static int spider_rnd(void *ctx) { (void)ctx; return rnd_byte(); }

/* EM25_S0.C Em25_Die, Em25_Dead, Em25_Die_nml, Em25_Die_nml1010, Em25_Die_nml201, Em25_Die_ftl,
 * Em25_Die_fire, Em25_Die_H2SO4, Em25_Die_spark, Em25_Die_gnml, Die_break_set. Use the same joint bank as the fall. */
int pe_enemy_spider_death(Foe *f) {
    Climb *k = climb_of(f);
    PeRe2SpiderDeath *d = &k->death;
    if (f->dying == 1) {
        const int weapon = pe_enemy_weapon_on(f);
        pe_re2_spider_death_begin(d, pe_re2_spider_heavy(weapon) || weapon == 9, k->off, rnd_byte);
        d->weak = pe_re2_spider_redies(weapon, k->off);
        k->struck = 0;
        f->dying = 2;
        if (d->weak) pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s lies weak, a target still", f->pack->name);
        if (weapon == 10 || weapon == 15) pe_enemy_foe_blood(f, 0x91000u, 0, 0);
        else if (weapon == 11) pe_enemy_foe_blood(f, 0x31000u, 0, 0);
        else if (weapon == 14) pe_enemy_foe_blood(f, 0x41000u, 0, 0);
        else if (weapon == 9 || weapon == 16 || weapon == 17) pe_enemy_foe_blood(f, 0x21000u, 0, 0);
        if (weapon == 11 || weapon == 9 || weapon == 16 || weapon == 17) {
            const int leg = pe_re2_spider_leg(&f->burn, spider_rnd, NULL);
            if (leg >= 0) pe_enemy_limbs_spider(f, leg, weapon == 11);
        }
        if (!k->off) {
            pe_enemy_spider_births(f, pe_re2_spider_young(weapon, 0, 1, rnd_byte), 0, -1);
            f->death_born = 1;
        }
    }
    if (k->struck) {                                       /* Em25_Die_nml30, Em25_Die_ftl30 */
        const int weapon = pe_enemy_weapon_on(f), heavy = pe_re2_spider_heavy(weapon) || weapon == 9;
        k->struck = 0;
        const int young = pe_re2_spider_death_again(d, weapon);
        pe_enemy_foe_blood(f, heavy ? 0x192800u : 0x192000u, heavy ? 19 : 0, 0);   /* blood_id_tbl[1] at its head, [0] */
        pe_enemy_spider_births(f, young, 0, -1);
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s is shot where it lies: %d young", f->pack->name, young);
    }
    shows(f, k, d->move, d->frame);
    if (d->frame == d->dead_at && d->move == 12 && !k->off)
        pe_enemy_foe_blood(f, 0x17D0, d->dead_at == 12 ? 19 : 0, 0);
    if (pe_re2_spider_death_step(d)) dies(f, k);
    return 1;
}

/* As it joins the fight */
void pe_enemy_climb_begin(Foe *f) {
    if (!is_climber(f)) return;
    Climb *k = climb_of(f);
    *k = (Climb){.move = -1};
    const PeReEnemyPlacement *e = f->slot >= 0 && f->per > 0 && pe_re_stage_collision()->count ? pe_enemy_placement(f->slot) : NULL;
    if (!e) return;
    const int pos[3] = {e->x, e->y, e->z};
    k->type = e->behaviour, k->floor = -FLOOR_IS * e->floor;
    if (is_spider(f)) k->off = (e->behaviour & 0xF) > 1 && pe_re2_spider_resume(&k->spider, e->behaviour, pos, e->dir, pe_re_stage_collision());
    else k->off = !(e->behaviour & 0x8000) && pe_re2_climb_begin(&k->c, f->kind, e->behaviour & ~0x4000u, pos, e->dir, e->floor);
    if (k->off) k->c.knows = 1, pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s fights from where it hangs, %d up", f->pack->name, k->floor - e->y);
}

/* ---- a frame of it ---- */

static int licker_steps(Foe *f, Climb *k) {
    int32_t her[3];
    pe_enemy_g5_to_room(f, s_v->aya_x, s_v->aya_z, 0, her);
    const int went = k->walked && (abs(her[0] - k->her[0]) > 1 || abs(her[2] - k->her[1]) > 1);
    k->her[0] = her[0], k->her[1] = her[2], k->walked = 1;
    PeRe2ClimbView v = {.room = pe_re_stage_collision(), .her = {her[0], k->floor, her[2]}, .dist = (int)(s_v->aya_dist * f->per),
                        .alive = s_v->aya_hp > 0, .walks = went, .loud = pe_re_stage_player_running() || pe_enemy_player_fired(),
                        .touched = f->touched, .frames = pe_enemy_off_frames, .travel = travel, .ctx = f};
    if (s_v->hurt || k->doomed) pe_re2_climb_hit(&k->c, k->doomed);
    if (k->c.does == PE_RE2_FALLS && k->c.at == 0) pe_enemy_licker_blood(f, 0);
    const PeRe2ClimbStep s = pe_re2_climb_step(&k->c, &v);
    k->type = pe_re2_climb_word(&k->c, k->type);
    cry(f, s.sound);
    if (s.over) { dies(f, k); return 0; }
    pe_enemy_off_stands(f, k->c.on.pos, k->floor, k->c.on.facing, k->at);
    if (s.landed && !k->doomed) { k->type &= ITS_WORD_ON_FLOOR; lands(f, k); return 0; }
    shows(f, k, s.move, s.frame);
    tells(f, k, k->c.on.pos[1], k->c.on.facing);
    return 0;
}

/* how far its foot went since the last frame (Em25_foot_set) */
static int stride(const Foe *f, Climb *k) {
    PeEnemyBone3 foot;
    double far = 0;
    if (pe_enemy_limbs_bone(f, PE_RE2_SPIDER_FOOT, &foot)) return 0;
    const double at[3] = {f->x, 0, f->z};
    for (int i = 0; i < 3; i += 2) {
        const double off = foot.at[i] - at[i];
        far += (off - k->foot[i]) * (off - k->foot[i]), k->foot[i] = off;
    }
    const double went = sqrt(far) * f->per;
    return went < 1000 ? (int)lround(went) : 0;
}
static void spits(const Foe *f, const Climb *k, const PeRe2SpiderStep *s) {
    static const double k_mouth[3] = {1000, 0, -100};
    const PeRePlayApi *api = re_api();
    double m[3][3], at[3];
    int32_t from[3];
    if (!HAS(api, battle_spit)) return;
    pe_re2_spider_matrix(&k->spider, m);
    for (int r = 0; r < 3; r++)
        from[r] = (int32_t)lround(k->spider.pos[r] + m[r][0] * k_mouth[0] + m[r][1] * k_mouth[1] + m[r][2] * k_mouth[2]);
    from[1] -= k->floor;
    pe_enemy_g5_from_room(f, from, at);
    api->battle_spit((uint8_t)f->slot, at[0], at[2], -from[1], s->spit, s->spit_dir);
}
static int spider_steps(Foe *f, Climb *k, int may) {
    const PeRePlayApi *api = re_api();
    PeRe2SpiderClimb *c = &k->spider;
    int32_t her[3];
    pe_enemy_g5_to_room(f, s_v->aya_x, s_v->aya_z, 0, her);
    PeRe2SpiderView v = {.room = pe_re_stage_collision(), .her = {her[0], k->floor, her[2]}, .dist = (int)(s_v->aya_dist * f->per),
                         .may = may, .shot = pe_enemy_player_fired(), .ground = k->floor, .stride = stride(f, k),
                         .frames = pe_enemy_off_frames, .ctx = f, .rnd = rnd_byte};
    const int at_partner = pe_enemy_at_partner(), me = pe_enemy_cur_index();
    if (at_partner) v.may = pe_enemy_partner_open(me);
    if (pe_enemy_partner_view(me)) {                       /* EM25_S0.C Em25_atck_ck: either of them, the player first */
        if (!at_partner) v.also.may = pe_enemy_partner_open(me), v.also.dist = (int)(pe_enemy_partner_view(me)->aya_dist * f->per);
        else pe_enemy_turns_to(0), v.also.may = may, v.also.dist = (int)(s_v->aya_dist * f->per), pe_enemy_turns_to(1);
        v.also.y = k->floor, v.also.first = at_partner;
    }
    const int deep = HAS(api, battle_water) ? api->battle_water(f->x, f->z) : 0;
    v.water = deep > 0 ? k->floor - deep : 0;
    const Foe *all = pe_enemy_foes();
    for (int i = 0; i < PE_ENEMY_FOES; i++) {
        const Foe *o = &all[i];
        if (o == f || !o->used || o->hp <= 0 || !is_spider(o)) continue;
        int32_t at[3];
        pe_enemy_g5_to_room(o, o->x, o->z, 0, at);
        v.other.is = 1, v.other.x = at[0], v.other.z = at[2];
        v.other.place = pe_enemy_climb_aloft(o) ? s_climb[i].spider.place : PE_RE2_SPIDER_FLOOR;
        v.other.crosses = pe_enemy_climb_aloft(o) && s_climb[i].spider.crosses;
        v.stopped = v.other.place == c->place && hypot(at[0] - c->pos[0], at[2] - c->pos[2]) < 1600;
        break;
    }
    if (s_v->hurt || k->doomed) {
        const int weapon = pe_enemy_weapon_on(f), side = c->place == PE_RE2_SPIDER_WALL ? c->side : -1;
        if (pe_re2_spider_hit(c, pe_re2_spider_heavy(weapon), !pe_re2_shot_column(v.dist), k->doomed) != PE_RE2_SPIDER_GOES_ON) {
            pe_enemy_spider_births(f, pe_re2_spider_young(weapon, 1, k->doomed, rnd_byte), 1, side);
            f->death_born = k->doomed;
        }
    }
    const PeRe2SpiderStep s = pe_re2_spider_step(c, &v);
    int facing;
    k->type = pe_re2_spider_word(c, k->type, &facing);
    cry(f, s.sound);
    if (s.over) {
        f->dying = 1;
        pe_enemy_spider_death(f);
        return 0;
    }
    pe_enemy_off_stands(f, c->pos, k->floor, facing, k->at);
    if (s.landed && !k->doomed) { lands(f, k); return 0; }
    shows(f, k, s.move, s.frame);
    tells(f, k, c->pos[1], facing);
    if (s.spit) spits(f, k, &s);
    if (s.hits) {
        if (s.hits_other) pe_enemy_turns_to(!at_partner);
        pe_enemy_land(f, s.hits, 0, 1);
        pe_enemy_turns_to(at_partner);
    }
    return s.hits || s.spit;
}

/* Its poison reaches her (ESP_R.C Esp_20), whether it is still up there or not */
void pe_enemy_climb_spat(Foe *f, int may) {
    const PeRePlayApi *api = re_api();
    int life = 0, poison = 0;
    if (!is_spider(f) || f->slot < 0 || !HAS(api, battle_spat) || api->battle_spat((uint8_t)f->slot, may, &life, &poison) != 1) return;
    f->move = 11;
    const int at_partner = pe_enemy_at_partner();          /* (it only ever hits the player) */
    pe_enemy_turns_to(0);
    pe_enemy_poison(f, life, poison);
    pe_enemy_turns_to(at_partner);
}

/* Off the floor this is all it does: 1, `*began` as it attacks */
int pe_enemy_climb_step(Foe *f, int may, int *began) {
    if (!pe_enemy_climb_aloft(f)) return 0;
    Climb *k = climb_of(f);
    if (k->over) return 1;
    *began = is_spider(f) ? spider_steps(f, k, may) : licker_steps(f, k);
    return 1;
}

/* EM22.C Em22_mv0f: one on the floor and nearly dead goes for the nearest wall it can climb */
int pe_enemy_climb_starts(Foe *f) {
    if (f->kind != PE_RE2_LICKER || f->slot < 0 || f->lift || climb_of(f)->off || !pe_re_stage_collision()->count) return 0;
    Climb *k = climb_of(f);
    const PeReEnemyPlacement *e = pe_enemy_placement(f->slot);
    enum { ITS_LIFE = 87 };                                  /* Em22_life: what a licker has to begin with */
    const int life = s_v->hp_max > 0 ? (int)((long)s_v->hp * ITS_LIFE / s_v->hp_max) : ITS_LIFE;
    if (!e || !pe_re2_climb_may(f->kind, k->type, life, rnd_byte())) return 0;
    int32_t at[3];
    pe_enemy_g5_to_room(f, f->x, f->z, 0, at);
    pe_re2_climb_starts(&k->c, f->kind, (int[3]){at[0], 0, at[2]}, (f->facing - 0x400) & 0xFFF, e->floor);
    k->off = 1, k->move = -1, k->floor = -FLOOR_IS * e->floor;
    pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s goes for a wall to climb", f->pack->name);
    return 1;
}

/* PE turns an enemy about the upright only: its parts are put where its surface has them */
void pe_enemy_climb_place(Foe *f) {
    if (!pe_enemy_climb_aloft(f) || !f->actor) return;
    const Climb *k = climb_of(f);
    double m[3][3];
    if (is_spider(f)) pe_re2_spider_matrix(&k->spider, m);
    else pe_on_surface_matrix(&k->c.on, m);
    pe_enemy_off_lies(f, m, k->at);
}
/* Its parts as they lie with its body turned by `m` at `was_at` */
void pe_enemy_off_lies(Foe *f, double m[3][3], const double was_at[3]) {
    double by[3][3];
    const double yaw = ((f->facing + f->pack->yaw) & 0xFFF) * PE_ENEMY_PI / 2048, c = cos(yaw), s = sin(yaw);
    const double was[3][3] = {{c, 0, s}, {0, 1, 0}, {-s, 0, c}};
    for (int r = 0; r < 3; r++)
        for (int i = 0; i < 3; i++) by[r][i] = m[r][0] * was[i][0] + m[r][1] * was[i][1] + m[r][2] * was[i][2];
    const double drawn_at[3] = {f->x + f->go_x, f->actor->pos_y / 65536.0 - f->lift, f->z + f->go_z};
    const double at[3] = {was_at[0], f->actor->pos_y / 65536.0 + was_at[1], was_at[2]};
    for (int b = 0; b < f->pack->bones; b++) {
        PeEnemyBone3 drawn, lies;
        if (pe_enemy_limbs_bone(f, b, &drawn)) return;
        for (int r = 0; r < 3; r++) {
            lies.at[r] = at[r];
            for (int i = 0; i < 3; i++) {
                lies.at[r] += by[r][i] * (drawn.at[i] - drawn_at[i]);
                lies.m[r][i] = by[r][0] * drawn.m[0][i] + by[r][1] * drawn.m[1][i] + by[r][2] * drawn.m[2][i];
            }
        }
        pe_enemy_limbs_put(f, b, &drawn, &lies);
    }
}
