/* G's first form (EM30) in a battle: pe_enemy_g1_re2.h's rules, which see to all it does, on the controller of
 * pe_re_enemy_rules.c. This one shows its moves, moves and turns it, and says where its claw is. A pack without those
 * moves fights as any other kind does (pe_enemy_g1_has). */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "pe_mod_api.h"
#include "pe_enemy_g1_re2.h"
#include "pe_enemy_limbs_re2.h"
#include "pe_re_enemy_internal.h"
#include "pe_re_enemy_limbs_re2.h"
#include "pe_re_stage.h"
#include "pe_re_walls.h"

#define s_ctl pe_enemy_ctl()
#define s_cur pe_enemy_cur_index()
#define s_v pe_enemy_cur_view()

enum { G1 = 0x30, HER_WALLS = 0x8000, SPARK = 0x1061FA0, STAGE3 = 2, ROOM3 = 3, ROOM9 = 9, LOST = 900 };

typedef struct { PeG1 g; int walled, fled, shows; } Own;
static Own s_own[PE_ENEMY_FOES];
static Own *own_of(const Foe *f) { return &s_own[f - pe_enemy_foes()]; }

static int clip_of(const Foe *f, int move) {
    static const struct { int move; const char *name; } k_named[] = {
        {PE_G1_SWING, "death_lunge"}, {PE_G1_CATCH, "catch"}, {PE_G1_STUCK, "recover_step"}, {PE_G1_SWING_BACK, "die_swipe"},
        {PE_G1_HURT_BACK, "hurt_back"}, {PE_G1_SWING_LOW, "swing_alt"}, {PE_G1_RAGE_WALK, "enraged_walk"}, {PE_G1_RUN, "runs"},
        {PE_G1_JUMP, "jumps"}, {PE_G1_RAGES, "death_turn"}};
    if (move == PE_G1_WALK) return f->pack->role[PE_ANIM_WALK];
    if (move == PE_G1_HURT) return f->pack->role[PE_ANIM_HURT];
    for (unsigned i = 0; i < sizeof k_named / sizeof *k_named; i++)
        if (k_named[i].move == move) return pe_enemy_find_anim(f->pack, k_named[i].name);
    for (int i = 0; i < f->pack->attacks; i++)
        if (f->pack->attack[i].move == move) return f->pack->attack[i].anim;
    return -1;
}
int pe_enemy_g1_has(const Foe *f) {
    if (f->kind != G1 || f->per <= 0 || !f->pack) return 0;
    static const int k_all[] = {PE_G1_WALK, PE_G1_SWIPE, PE_G1_SWING, PE_G1_CATCH, PE_G1_STUCK, PE_G1_SWING_BACK, PE_G1_HURT_BACK,
                                PE_G1_HURT, PE_G1_SWING_LOW, PE_G1_RAGE_WALK, PE_G1_RUN, PE_G1_JUMP, PE_G1_RAGES};
    for (unsigned i = 0; i < sizeof k_all / sizeof *k_all; i++)
        if (clip_of(f, k_all[i]) < 0 || !pe_enemy_source_move(f, 1, k_all[i])) return 0;
    return 1;
}
void pe_enemy_g1_begin(Foe *f) {
    if (f->kind != G1) return;
    memset(own_of(f), 0, sizeof(Own));
    pe_g1_begin(&own_of(f)->g);
}

/* ---- what its rules ask ---- */

static int frames(void *ctx, int move) {
    const PeImpMove *m = pe_enemy_source_move(ctx, 1, move);
    return m && m->frames ? (int)m->frames : 1;
}
static int draws(void *ctx) { return (void)ctx, (int)(pe_enemy_rnd() * 256) & 0xFF; }
static int hand(const Foe *f, int x, double out[3]) {
    const double local[3] = {x / f->per, (x ? PE_G1_HAND_Y : 0) / f->per, 0};
    return !s_ctl->bone_point(s_cur, PE_G1_HAND, local, out);
}
static int near_her(void *ctx, int x, int near) {
    const Foe *f = ctx;
    double p[3];
    return hand(f, x, p) && hypot(p[0] - s_v->aya_x, p[2] - s_v->aya_z) * f->per < near;
}
static int hits(void *ctx, int damage) {
    Foe *f = ctx;
    if (!pe_enemy_land(f, damage == PE_G1_KILLS ? PE_BLOW_KILLS : damage, 0, 1)) return 0;
    return f->blow_done = 1;
}
static int in_wall(void *ctx, int x, int down, int radius) {
    const PeRe2RoomCollision *room = pe_re_stage_collision();
    double p[3], at[3];
    if (!room || !hand(ctx, x, p) || pe_re_stage_battle_place(p, at)) return 0;
    const int pos[3] = {(int)at[0], (int)at[1] + down, (int)at[2]};
    return pos[1] > 0 || pe_re_walls_inside(room, pos, radius, HER_WALLS);
}

static int bearing_of(const Foe *f, double x, double z) {
    const int to = (int)lrint(atan2(x - f->x, z - f->z) * 4096.0 / (2 * PE_ENEMY_PI));
    return ((to - f->facing + 0x800) & 0xFFF) - 0x800;
}
static PeG1View sees(Foe *f, int way, int may) {
    PeG1View v = {.dist = (int)(s_v->aya_dist * f->per), .bearing = s_v->aya_bearing, .way = way, .may = may,
                  .reeling = pe_enemy_player_state() != PE_RE_PLAYER_FREE, .alive = s_v->aya_hp > 0, .walled = own_of(f)->walled,
                  .facing = (f->facing - 0x400) & 0xFFF, .frames = frames, .rnd = draws, .near_her = near_her, .hits = hits,
                  .in_wall = in_wall, .ctx = f};
    double x, z;
    if (!pe_re_stage_battle_point(1, f->x, f->z, &x, &z)) v.x = (int)x, v.z = (int)z, v.unseen = pe_re_stage_battle_hides(x, z);
    return v;
}

/* ---- and does ---- */

static void shows(Foe *f, const PeG1Frame *s) {
    const int clip = clip_of(f, s->move);
    if (f->anim != clip || (!s->frame && !s->back)) pe_enemy_restart(f, clip, 0);
    pe_enemy_set_frame(s->frame * f->pack->fps / 30.0);
}
static void moves(Foe *f, const PeG1Frame *s, int way) {
    Own *o = own_of(f);
    if (s->to_way) pe_enemy_turn_by(f, f->facing + way, s->to_way);
    if (s->to_her) pe_enemy_turn_by(f, pe_enemy_want_facing(), s->to_her);
    if (s->to_heading) pe_enemy_turn_by(f, o->g.heading + 0x400, s->to_heading);
    if (s->spin) pe_enemy_face(f, (f->facing + s->spin) & 0xFFF);
    double step[2];
    const int swing = s->move == PE_G1_SWING || s->move == PE_G1_SWING_LOW || s->move == PE_G1_SWING_BACK;
    const double whole = s->back ? -1 : 1, ahead = whole / (1 << s->half);
    pe_enemy_goes_part(f, (unsigned)s->move, s->frame, ahead, swing ? ahead : whole, s->more, step);
    o->walled = !s->through && pe_re_stage_battle_slide(f->x, f->z, pe_enemy_body_width(f), step);
    pe_enemy_go(step[0], step[1]);
}
static void does(Foe *f, const PeG1Frame *s, int way) {
    for (int i = 0; i < 2; i++) if (s->sound[i] >= 0) pe_enemy_foe_sound(f, s->sound[i]);
    /* (each of the sparks a little off the last) */
    int x = 800, y = PE_G1_HAND_Y, z = 0;
    for (int i = 0; i < s->sparks; i++) {
        if (i == 1) x += 0x40 - (draws(NULL) & 0x7F);
        if (i == 2) y += 0x80 - (draws(NULL) & 0xFF);
        if (i == 3) z += 0x40 - (draws(NULL) & 0x7F);
        pe_enemy_blood_off(f, SPARK, PE_G1_HAND, x, y, z);
    }
    moves(f, s, way);
    shows(f, s);
}

static int attacks(int doing) { return doing == PE_G1_SWINGS || doing == PE_G1_SWINGS_LOW || doing == PE_G1_SWIPES || doing == PE_G1_CATCHES; }
static const char *doing(int does) {
    static const char *const k[] = {"", "walks", "swings", "swipes", "goes to catch her", "backs off", "pulls its claw out",
                                    "swings low", "rages", "runs for it", "flinches", "dies"};
    return k[does];
}
static void tells(Foe *f) {
    Own *o = own_of(f);
    if (o->shows == o->g.does) return;
    o->shows = o->g.does;
    pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s %s%s", f->pack->name, doing(o->g.does), o->g.rage ? " (enraged)" : "");
}

/* A frame of it (EM30.C EM_MAIN): 1 when it has started an attack */
int pe_enemy_g1_step(Foe *f, int way, int may) {
    Own *o = own_of(f);
    if (s_v->hurt) {
        const int life = s_v->hp_max > 0 ? (int)ceil((double)s_v->hp * PE_G1_LIFE / s_v->hp_max) : 0;
        if (pe_g1_hit(&o->g, pe_enemy_weapon_on(f), pe_re2_shot_column(s_v->aya_dist * f->per), life, pe_enemy_her_along(f->facing)))
            pe_enemy_hits_flinched(f);
    }
    if (s_v->aya_hp <= 0 && !attacks(o->g.does)) { pe_enemy_idle(f); return 0; }
    const PeG1View v = sees(f, way, may);
    const PeG1Frame s = pe_g1_step(&o->g, &v);
    tells(f);
    f->move = s.move;
    if (s.began) {
        f->blow = NULL, f->blow_done = 0, f->attacks_started++, f->from = v.dist;
        s_ctl->spend_turn(s_cur);
    }
    f->state = attacks(o->g.does) ? ST_ATTACK : o->g.does == PE_G1_FLINCHES ? ST_STAGGER : o->g.does == PE_G1_BACKS ? ST_BACK_OFF : ST_WALK;
    does(f, &s, way);
    return s.began;
}

/* ---- its end ---- */

static void is_gone(Foe *f) { s_ctl->set_death_pose(s_cur, 1), s_ctl->defeat(s_cur); }

/* The edges it can run for are its own rooms' */
static int knows_the_room(const Foe *f, PeG1 *g) {
    double x, z;
    const PeImpRoomLogic *room = pe_re_stage_battle_room();
    if (!room || room->stage != STAGE3 || (room->room != ROOM3 && room->room != ROOM9) ||
        pe_re_stage_battle_point(1, f->x, f->z, &x, &z)) return 0;
    pe_g1_flees_in(g, room->room == ROOM3, (int)x, (int)z);
    return 1;
}

/* Em30_Die, Em30_die00, Em30_mv08: it strikes once more, then runs for the edge and jumps. It is beaten as it has gone. */
int pe_enemy_g1_death(Foe *f) {
    Own *o = own_of(f);
    if (f->dying == 1) {
        f->dying = 2, f->state = ST_STAGGER, f->attack = 0, f->blow = NULL;
        pe_g1_dies(&o->g, pe_enemy_her_along(f->facing));
    }
    int way = s_v->aya_bearing;
    if (o->g.does == PE_G1_FLEES) {
        if (!o->fled && !knows_the_room(f, &o->g)) { is_gone(f); return 1; }
        if (o->fled++ > LOST) {
            pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s finds no way out", f->pack->name);
            is_gone(f);
            return 1;
        }
    }
    PeG1View v = sees(f, way, 0);
    if (o->g.does == PE_G1_FLEES) {
        int x, z;
        double to[2], turn[2];
        pe_g1_spot(&o->g, &x, &z);
        if (!pe_re_stage_battle_point(0, x, z, &to[0], &to[1])) pe_enemy_route(f, to[0], to[1], -1, turn), v.way = way = bearing_of(f, turn[0], turn[1]);
    }
    const int was = o->g.step;
    const PeG1Frame s = pe_g1_step(&o->g, &v);
    tells(f);
    if (o->g.does == PE_G1_FLEES && o->g.step == 4 && was != 4) pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s jumps off at %d, %d", f->pack->name, v.x, v.z);
    f->move = s.move;
    does(f, &s, way);
    if (o->g.over) is_gone(f);
    return 1;
}
