/* RE2's dog (EM20) and moth larvae (EM3B) on PE's battles: what each sees, and what its rules' step
 * (pe_enemy_dog_re2.h, pe_enemy_larva_re2.h) does to its body, its clips, its sounds and Aya. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pe_mod_api.h"
#include "re_play_api.h"
#include "pe_re_stage.h"
#include "pe_re_clips.h"
#include "pe_imp.h"
#include "pe_imp_enemy.h"
#include "pe_re_enemy_internal.h"

#define s_ctl pe_enemy_ctl()
#define s_cur pe_enemy_cur_index()
#define s_v pe_enemy_cur_view()
#define HAS(api, member) ((api) && (api)->struct_size >= offsetof(PeRePlayApi, member) + sizeof (api)->member && (api)->member)

static const PeRePlayApi *re_api(void) { return pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION); }
static int rnd_byte(void) { return (int)(pe_enemy_rnd() * 256) & 0xFF; }
static int off(int a) { return ((a + 0x800) & 0xFFF) - 0x800; }
static int bearing_to(const Foe *f, double x, double z) {
    return off((int)lrint(atan2(x - f->x, z - f->z) * 2048 / PE_ENEMY_PI) - f->facing);
}
static void go_along(const Foe *f, int dir, double units) {
    const double a = (dir & 0xFFF) * PE_ENEMY_PI / 2048;
    pe_enemy_go(sin(a) * units / f->per, cos(a) * units / f->per);
}

/* its kind's own numbered sound; one the disc hasn't is silent */
static void cry(const Foe *f, int n) {
    const PeRePlayApi *api = re_api();
    if (n >= 0 && HAS(api, battle_sound)) api->battle_sound((unsigned)f->kind, (unsigned)n);
}
/* RE2's effect at one of its parts, `dir` in PE's turn */
static void effect_at(Foe *f, int part, uint32_t bit, int dir) {
    static const double none[3] = {0, 0, 0};
    const PeRePlayApi *api = re_api();
    double at[3];
    if (HAS(api, battle_effect) && f->actor && !s_ctl->bone_point(s_cur, part, none, at))
        api->battle_effect(at[0], at[2], (f->actor->pos_y / 65536.0 - at[1]) * f->per, bit, (dir - 0x400) & 0xFFF);
}

/* ---- the larvae ---- */

/* 1 as it rears up to spit. One of them at a time spits, as RE2's room flag has it. */
static int step_larva(Foe *f, int may) {
    if (f->state != ST_ABOUT) {
        const int type = pe_enemy_placed_type(f->slot);
        pe_re2_larva_begin(&f->larva, type < 0 ? 1u : (unsigned)type);
        f->state = ST_ABOUT, f->move = 0;
        pe_enemy_play(f, f->pack->role[PE_ANIM_IDLE], 1);
    }
    const Foe *all = pe_enemy_foes();
    for (int i = 0; i < PE_ENEMY_FOES; i++)
        if (&all[i] != f && all[i].used && all[i].hp > 0 && all[i].kind == f->kind && pe_re2_larva_has_turn(&all[i].larva)) may = 0;
    const PeRe2LarvaView view = {(int)(s_v->aya_dist * f->per), off(s_v->aya_bearing), may && s_v->aya_hp > 0};
    const PeRe2LarvaStep s = pe_re2_larva_step(&f->larva, &view, rnd_byte);
    if (s.turn) pe_enemy_face(f, (f->facing + s.turn) & 0xFFF);
    if (s.ahead) go_along(f, f->facing, s.ahead);
    if (s.clip == PE_RE2_LARVA_CRAWLS) f->move = 0, pe_enemy_restart(f, f->pack->role[PE_ANIM_IDLE], 1);
    if (s.spits) {
        cry(f, 0);
        effect_at(f, PE_RE2_LARVA_MOUTH, PE_RE2_LARVA_SPIT, f->facing);
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s spits", f->pack->name);
    }
    if (s.clip != PE_RE2_LARVA_REARS) return 0;
    f->move = 1;
    if (f->pack->attacks) pe_enemy_restart(f, f->pack->attack[0].anim, 0);
    s_ctl->spend_turn(s_cur);
    return 1;
}

/* ---- the dog ---- */

/* One of its moves in its pack: added as the fight starts (pe_re_battle_re2.c battle_clips) */
static int dog_clip(const Foe *f, int move) {
    char name[16];
    snprintf(name, sizeof name, "dog_%d", move);
    const int c = pe_enemy_find_anim(f->pack, name);
    if (c >= 0) return c;
    for (int i = 0; i < f->pack->attacks; i++) if (f->pack->attack[i].move == move) return f->pack->attack[i].anim;
    return f->pack->role[move == PE_RE2_DOG_HURT ? PE_ANIM_HURT : PE_ANIM_WALK];
}
static void at_frame(const Foe *f, int frame) { pe_enemy_set_frame(frame * f->pack->fps / 30.0); }

static void dog_body(Foe *f, const PeRe2DogStep *s) {
    if (s->turn) pe_enemy_face(f, (f->facing + s->turn) & 0xFFF);
    if (s->ahead) go_along(f, f->facing + s->along, s->ahead);
    f->dog_asked = s->ahead;
    if (s->clip >= 0) {
        pe_enemy_restart(f, dog_clip(f, s->clip), s->loop);
        if (s->from) at_frame(f, s->from);
    } else if (s->freeze >= 0) at_frame(f, s->freeze);
    if (f->dog.rise > 0 || f->lift) s_ctl->set_lift(s_cur, (int)lround(f->dog.rise / f->per));
    cry(f, s->sound);
}

/* 1 as it leaps */
static int step_dog(Foe *f, int may) {
    const PeRePlayApi *api = re_api();
    PeRe2Dog *d = &f->dog;
    if (f->state != ST_ABOUT) {
        const int type = pe_enemy_placed_type(f->slot);
        pe_re2_dog_begin(d, type < 0 ? 0u : (unsigned)type, rnd_byte);
        f->state = ST_ABOUT, f->dog_x = f->x, f->dog_z = f->z, f->dog_asked = 0;
    }
    if (f->dog_kill && s_v->aya_hp > 0) {   /* she was revived under it */
        f->dog_kill = d->rise = d->airborne = d->spd = 0;
        d->does = PE_RE2_DOG_RUNS, d->at = 0;
    }
    const int state = pe_enemy_player_state(), open = s_v->aya_hp > 0 && (state == PE_RE_PLAYER_FREE || state == PE_RE_PLAYER_LET_GO);
    const double came = hypot(f->x - f->dog_x, f->z - f->dog_z) * f->per;
    double head[2];
    PeRe2DogView v = {
        .dist = (int)(s_v->aya_dist * f->per), .bearing = off(s_v->aya_bearing),
        .prowl_bearing = bearing_to(f, s_v->aya_x + d->off_x / f->per, s_v->aya_z + d->off_z / f->per),
        .goal_bearing = bearing_to(f, f->dog_goal[0], f->dog_goal[1]), .head_dist = 1 << 20,
        .life = pe_enemy_life200(), .her_facing = g_PlayerEntity ? off(g_PlayerEntity->rot_y - f->facing) : 0,
        .can_bite = open && (may || d->does == PE_RE2_DOG_LEAPS), .waits = open && !may,
        .runs = pe_re_stage_player_running(), .fires = pe_enemy_player_fired(),
        .still = f->dog_asked > 0 && came < f->dog_asked * 0.1, .walled = f->dog_asked > 0 && came < f->dog_asked * 0.5,
        .count = (int)(f->frame * 30.0 / f->pack->fps), .clip_done = s_v->clip_done, .hit = s_v->hurt != 0};
    if (!pe_enemy_part_xz(f, PE_RE2_DOG_HEAD, 0, head))
        v.head_dist = (int)(hypot(head[0] - s_v->aya_x, head[1] - s_v->aya_z) * f->per);
    const Foe *all = pe_enemy_foes();
    for (int i = 0; i < PE_ENEMY_FOES; i++)
        if (&all[i] != f && all[i].used && all[i].kind == f->kind && all[i].hp > 0) v.others = 1, v.alarm |= all[i].dog_leapt;
    f->dog_x = f->x, f->dog_z = f->z;
    const PeRe2DogStep s = pe_re2_dog_step(d, &v, rnd_byte);
    f->move = d->clip;
    if (s.flees && (!HAS(api, battle_walk_area) || api->battle_walk_area((unsigned)rnd_byte(), &f->dog_goal[0], &f->dog_goal[1])))
        f->dog_goal[0] = 2 * f->x - s_v->aya_x, f->dog_goal[1] = 2 * f->z - s_v->aya_z;   /* the room has none: away from her */
    dog_body(f, &s);
    if (s.bites == 1) pe_enemy_land(f, PE_RE2_DOG_DAMAGE, 0, 1);
    if (s.bites == 2) {
        f->move = PE_RE2_DOG_KILL;
        if (!pe_enemy_land(f, PE_BLOW_KILLS, 0, 1)) d->bitten = 0;   /* the game didn't take it */
    }
    if (f->dog_doomed && !d->rise) {   /* killed in the air: it is dead once it is down */
        s_ctl->set_lift(s_cur, 0);
        s_ctl->defeat(s_cur);
    }
    if (!s.leaps) return 0;
    f->dog_leapt = 1;
    s_ctl->spend_turn(s_cur);
    pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s leaps (Aya at %d)", f->pack->name, v.dist);
    return 1;
}

/* A hit in the air that would kill it (the game's death can't start off the floor): 1 to leave it a life */
int pe_enemy_beast_lives(Foe *f, int damage, int hp) {
    if (f->kind != 0x20 || damage < hp || (!f->dog.airborne && !f->dog.rise)) return 0;
    f->dog_doomed = 1;
    return 1;
}

/* A clip's root at `frame` (x along its facing, z to its side), in RE2 units */
static int root_at(const char *set, unsigned move, int frame, double out[2]) {
    char asset[PE_IMP_ID_MAX], id[PE_IMP_ID_MAX], why[120];
    if (pe_imp_enemy_kind_asset("re2", 0x20, asset, sizeof asset) || snprintf(id, sizeof id, "%s/%s", asset, set) >= (int)sizeof id) return -1;
    const PeImpAnimation *a = pe_re_clips(pe_enemy_import_store(), id, why, sizeof why);
    if (!a || move >= a->moves || !a->move[move].frames) return -1;
    const int last = (int)a->move[move].frames - 1;
    const int16_t *at = a->move[move].data + (size_t)(frame > last ? last : frame) * (3 + 3 * (size_t)a->bones);
    out[0] = at[0], out[1] = at[2];
    return 0;
}

/* Killing her from the front (Em20_Move_critical, PLDIE_EM): she lies as it brings her down, both placed by
 * their clips about one point. 0 once it is over. */
int pe_enemy_dog_devours(Foe *f) {
    const int age = f->dog_kill++;
    FieldActor *aya = g_PlayerEntity;
    PeRe2DogStep s;
    const int on = pe_re2_dog_kill_step(&f->dog, age, age > 0 && s_v->clip_done, &s);
    const double a = f->facing * PE_ENEMY_PI / 2048, sn = sin(a), cs = cos(a);
    double root[2];
    const int count = age ? (int)(f->frame * 30.0 / f->pack->fps) : 0;
    if (!age) f->dog_base[0] = f->x, f->dog_base[1] = f->z, f->dog_root[0] = f->dog_root[1] = 0;
    if (f->dog.at == 0 && !root_at("own", PE_RE2_DOG_KILL, count, root)) {         /* it stays, the point moves */
        f->dog_base[0] = f->x - (sn * root[0] - cs * root[1]) / f->per;
        f->dog_base[1] = f->z - (cs * root[0] + sn * root[1]) / f->per;
    } else if (f->dog.at == 1 && !root_at("own", PE_RE2_DOG_KILL + 1, s.clip >= 0 ? 0 : count, root)) {   /* then it moves */
        if (s.clip < 0) {
            const double dx = root[0] - f->dog_root[0], dz = root[1] - f->dog_root[1];
            pe_enemy_go((sn * dx - cs * dz) / f->per, (cs * dx + sn * dz) / f->per);
        }
        f->dog_root[0] = root[0], f->dog_root[1] = root[1];
    }
    if (aya) {
        aya->rot_y = (short)((f->facing + 0x800) & 0xFFF);
        if (!root_at("sub1", 0, age, root)) {
            aya->pos_x = (s32)lround((f->dog_base[0] + (sn * root[0] - cs * root[1]) / f->per) * 65536);
            aya->pos_z = (s32)lround((f->dog_base[1] + (cs * root[0] + sn * root[1]) / f->per) * 65536);
        }
    }
    dog_body(f, &s);
    if (age >= 0x62 && age < 0x68)   /* her throat: three of its blood a frame, 18 in all */
        for (int i = 0; i < 3; i++)
            effect_at(f, PE_RE2_DOG_HEAD, 0x11000, (i ? f->facing + 0x400 + (rnd_byte() << 3) : f->facing) & 0xFFF);
    return on;
}

int pe_enemy_beast_is(const Foe *f) { return f->kind == 0x20 || f->kind == 0x3B; }
int pe_enemy_beast_step(Foe *f, int may) { return f->kind == 0x20 ? step_dog(f, may) : step_larva(f, may); }
