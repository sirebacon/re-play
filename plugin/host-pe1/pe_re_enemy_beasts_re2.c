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
#include "re2_events.h"
#include "pe_re_enemy_internal.h"
#include "pe_enemy_dog_death_re2.h"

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
    return f->pack->role[move == PE_RE2_DOG_HURT ? PE_ANIM_HURT : move == PE_RE2_DOG_STAND ? PE_ANIM_IDLE : PE_ANIM_WALK];
}
static void at_frame(const Foe *f, int frame) { pe_enemy_set_frame(frame * f->pack->fps / 30.0); }

/* What the frames it has shown since the last look are marked with: its steps and what it makes of eating, and the
 * blood (re2_events.h) */
static void dog_marks(Foe *f) {
    char asset[PE_IMP_ID_MAX], id[PE_IMP_ID_MAX], why[120];
    const unsigned move = (unsigned)f->dog.clip, was = f->dog_marked;
    unsigned frame = (unsigned)(f->frame * 30.0 / f->pack->fps);
    if (pe_imp_enemy_kind_asset("re2", 0x20, asset, sizeof asset) || snprintf(id, sizeof id, "%s/own", asset) >= (int)sizeof id) return;
    const PeImpAnimation *a = pe_re_clips(pe_enemy_import_store(), id, why, sizeof why);
    if (!a || move >= a->moves || !a->move[move].event) return;
    if (s_v->clip_done && a->move[move].frames > frame) frame = a->move[move].frames - 1;   /* the pack's last can stand for two */
    const unsigned at = move << 16 | frame;
    if (at == was) return;
    f->dog_marked = at;
    const unsigned from = at > was && was >> 16 == move && frame - (was & 0xFFFF) < 4 ? (was & 0xFFFF) + 1 : frame;   /* skipped ones too */
    for (unsigned i = from; i <= frame && i < a->move[move].frames; i++) {
        const unsigned marks = a->move[move].event[i];
        cry(f, (int)(marks >> PE_RE2_EVENT_SOUND_SHIFT) - 1);
        if (marks & PE_RE2_EVENT_BLOOD) effect_at(f, PE_RE2_DOG_HEAD, 0x11000, f->facing);
        if (marks & PE_RE2_EVENT_BLOOD_MORE && !(rnd_byte() & 3))
            effect_at(f, PE_RE2_DOG_HEAD, rnd_byte() & 1 ? 0x9010800 : 0x9000800, (f->facing + (rnd_byte() << 2) - 0x200) & 0xFFF);
    }
}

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

void pe_enemy_beast_bit(Foe *f, const PeReFieldBlow *blow) {
    if (f->kind != 0x20) return;
    const int type = pe_enemy_placed_type(f->slot);
    pe_re2_dog_begin(&f->dog, type < 0 ? 0u : (unsigned)type, rnd_byte);
    pe_re2_dog_bit(&f->dog, blow->up, blow->ahead, blow->rising);
    f->state = ST_ABOUT, f->dog_x = f->x, f->dog_z = f->z, f->dog_asked = 0;
}

int pe_enemy_dog_down(const Foe *f) { return f->dog.does == PE_RE2_DOG_IS_HURT; }

/* 1 as it leaps */
static int step_dog(Foe *f, int may) {
    const PeRePlayApi *api = re_api();
    PeRe2Dog *d = &f->dog;
    if (f->state != ST_ABOUT) {
        const int type = pe_enemy_placed_type(f->slot);
        pe_re2_dog_begin(d, type < 0 ? 0u : (unsigned)type, rnd_byte);
        f->state = ST_ABOUT, f->dog_x = f->x, f->dog_z = f->z, f->dog_asked = 0;
    }
    if ((f->dog_kill || d->does == PE_RE2_DOG_GATHERS || d->does == PE_RE2_DOG_EATS) && s_v->aya_hp > 0) {   /* she was revived under it */
        f->dog_kill = d->rise = d->airborne = d->spd = 0;
        d->does = PE_RE2_DOG_RUNS, d->at = 0;
    }
    const int state = pe_enemy_player_state(), partner = pe_enemy_at_partner(), me = pe_enemy_cur_index();
    const int open = partner ? pe_enemy_partner_open(me) : s_v->aya_hp > 0 && (state == PE_RE_PLAYER_FREE || state == PE_RE_PLAYER_LET_GO);
    const double came = hypot(f->x - f->dog_x, f->z - f->dog_z) * f->per;
    double head[2];
    /* RE2 asks for the way as it prowls, runs, wheels and flees; the rest of the time it keeps the last */
    double goal[2] = {s_v->aya_x, s_v->aya_z}, way[2] = {s_v->aya_x, s_v->aya_z};
    const int prowls = d->does == PE_RE2_DOG_PROWLS, flees = d->does == PE_RE2_DOG_FLEES && d->at;
    if (prowls) goal[0] += d->off_x / f->per, goal[1] += d->off_z / f->per;
    if (flees) goal[0] = f->dog_goal[0], goal[1] = f->dog_goal[1];
    if (prowls || flees || d->does == PE_RE2_DOG_RUNS || d->does == PE_RE2_DOG_WHEELS)
        pe_enemy_route(f, goal[0], goal[1], flees ? f->dog_area : -1, way);
    const int by = bearing_to(f, way[0], way[1]);
    PeRe2DogView v = {
        .dist = (int)(s_v->aya_dist * f->per), .bearing = off(s_v->aya_bearing),
        .prowl_bearing = by, .way_bearing = by, .goal_bearing = by, .head_dist = 1 << 20,
        .life = pe_enemy_life200(), .partner = partner,
        .her_facing = partner ? off(pe_enemy_partner_facing(me) - f->facing) : g_PlayerEntity ? off(pe_enemy_her_way() - f->facing) : 0,
        .can_bite = open && (may || d->does == PE_RE2_DOG_LEAPS), .waits = open && !may,
        .runs = pe_re_stage_player_running(), .fires = pe_enemy_player_fired(),
        .still = f->dog_asked > 0 && came < f->dog_asked * 0.1, .walled = f->dog_asked > 0 && came < f->dog_asked * 0.5,
        .count = (int)(f->frame * 30.0 / f->pack->fps), .clip_done = s_v->clip_done, .hit = s_v->hurt != 0 || f->knocked,
        .weapon = pe_enemy_weapon_on(f), .kept_down = f->out > 0};
    f->knocked = 0;
    if (!pe_enemy_part_xz(f, PE_RE2_DOG_HEAD, 0, head))
        v.head_dist = (int)(hypot(head[0] - s_v->aya_x, head[1] - s_v->aya_z) * f->per);
    const Foe *all = pe_enemy_foes();
    for (int i = 0; i < PE_ENEMY_FOES; i++)
        if (&all[i] != f && all[i].used && all[i].kind == f->kind && all[i].hp > 0) v.others = 1, v.alarm |= all[i].dog_leapt;
    f->dog_x = f->x, f->dog_z = f->z;
    dog_marks(f);
    const PeRe2DogStep s = pe_re2_dog_step(d, &v, rnd_byte);
    f->move = d->clip;
    if (s.flees) {
        f->dog_area = rnd_byte();
        if (!HAS(api, battle_walk_area) || api->battle_walk_area((unsigned)f->dog_area, &f->dog_goal[0], &f->dog_goal[1])) {
            f->dog_area = -1;
            f->dog_goal[0] = 2 * f->x - s_v->aya_x, f->dog_goal[1] = 2 * f->z - s_v->aya_z;   /* the room has none: away from her */
        }
    }
    dog_body(f, &s);
    /* Set_blood of types 0 and 5 (the hit's own, pe_enemy_foe_blood, is the first of the three), and one time in four a 2 or 3 */
    for (int i = 1; i < s.spurts; i++) effect_at(f, rnd_byte() & 0xF, 0x11000, f->facing + (i > 1 ? (rnd_byte() << 2) - 0x200 : 0));
    if (s.spurts && !(rnd_byte() & 3)) effect_at(f, rnd_byte() & 0xF, rnd_byte() & 1 ? 0x9020800 : 0x9010800, f->facing + (rnd_byte() << 2) - 0x200);
    if (s.bites == 1) pe_enemy_land(f, PE_RE2_DOG_DAMAGE, 0, 1);
    if (s.bites == 2) {
        f->move = PE_RE2_DOG_KILL;
        if (!pe_enemy_land(f, PE_BLOW_KILLS, 0, 1)) d->bitten = 0;   /* the game didn't take it */
    }
    if (!s.leaps) return 0;
    f->dog_leapt = 1;
    s_ctl->spend_turn(s_cur);
    pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s leaps (Aya at %d)", f->pack->name, v.dist);
    return 1;
}

/* Em20_Die_nml: leave the dog alive until its last pose has been drawn. */
int pe_enemy_beast_lives(Foe *f, int damage, int hp) {
    if (f->kind != 0x20 || damage < hp || pe_enemy_find_anim(f->pack, "dog_18") < 0 || dog_clip(f, PE_RE2_DOG_HURT) < 0) return 0;
    return f->dying = 1;
}

/* EM20.C Em20_Die_nml, Em20_Die_fire, Em20_Die_H2SO4, Em20_Die_spark, Em20_Die_bang, Em20_Die_gnml,
 * Em20_Dead, Ck_Died: elemental/explosive death burst and final defeat pose. */
int pe_enemy_dog_death(Foe *f) {
    if (f->dying == 1) {
        const int player = g_PlayerEntity ? pe_enemy_her_way() : f->facing;
        const int weapon = pe_enemy_weapon_on(f);
        pe_re2_dog_death_begin(&f->dog, player - f->facing, rnd_byte());
        pe_enemy_restart(f, dog_clip(f, PE_RE2_DOG_HURT), 0);
        cry(f, 7);
        const uint32_t eff = (weapon == 10 || weapon == 15) ? 0x91000u :
                             weapon == 11 ? 0x31000u :
                             weapon == 14 ? 0x41000u :
                             (weapon == 9 || weapon == 16 || weapon == 17) ? 0x21000u : 0x11000u;
        pe_enemy_foe_blood(f, eff, 0, 0);
        f->dying = 2;
        return 1;
    }
    PeRe2DogStep step;
    const int frame = (int)(f->frame * 30.0 / f->pack->fps);
    if (pe_re2_dog_death_step(&f->dog, frame, s_v->clip_done, &step)) {
        s_ctl->set_death_pose(s_cur, 1);
        s_ctl->defeat(s_cur);
    } else dog_body(f, &step);
    return 1;
}

/* Where a clip has its body on `frame` (ahead, and to its side), in RE2 units (EM_SUB.C get_null_pos) */
int pe_enemy_clip_root(unsigned kind, const char *set, unsigned move, int frame, double out[2]) {
    char asset[PE_IMP_ID_MAX], id[PE_IMP_ID_MAX], why[120];
    if (pe_imp_enemy_kind_asset("re2", kind, asset, sizeof asset) || snprintf(id, sizeof id, "%s/%s", asset, set) >= (int)sizeof id) return -1;
    const PeImpAnimation *a = pe_re_clips(pe_enemy_import_store(), id, why, sizeof why);
    if (!a || move >= a->moves || !a->move[move].frames || !a->move[move].speed) return -1;
    const int last = (int)a->move[move].frames - 1;
    const int16_t *at = a->move[move].speed + 3 * (size_t)(frame > last ? last : frame < 0 ? 0 : frame);
    out[0] = at[0], out[1] = at[2];
    return 0;
}

/* Killing her from the front (Em20_Move_critical, PLDIE_EM): she lies as it brings her down, both placed by
 * their clips about one point. 0 once it is over. */
int pe_enemy_dog_devours(Foe *f) {
    if (f->dog.does == PE_RE2_DOG_EATS) return 0;
    if (f->dog_kill) dog_marks(f);
    const int age = f->dog_kill++;
    FieldActor *aya = g_PlayerEntity;
    PeRe2DogStep s;
    const int on = pe_re2_dog_kill_step(&f->dog, age, age > 0 && s_v->clip_done, &s);
    const double a = f->facing * PE_ENEMY_PI / 2048, sn = sin(a), cs = cos(a);
    double root[2];
    const int count = age ? (int)(f->frame * 30.0 / f->pack->fps) : 0;
    if (!age) f->dog_base[0] = f->x, f->dog_base[1] = f->z, f->dog_root[0] = f->dog_root[1] = 0;
    if (f->dog.at == 0 && !pe_enemy_clip_root(0x20, "own", PE_RE2_DOG_KILL, count, root)) {         /* it stays, the point moves */
        f->dog_base[0] = f->x - (sn * root[0] - cs * root[1]) / f->per;
        f->dog_base[1] = f->z - (cs * root[0] + sn * root[1]) / f->per;
    } else if (f->dog.at == 1 && !pe_enemy_clip_root(0x20, "own", PE_RE2_DOG_KILL + 1, s.clip >= 0 ? 0 : count, root)) {   /* then it moves */
        if (s.clip < 0) {
            const double dx = root[0] - f->dog_root[0], dz = root[1] - f->dog_root[1];
            pe_enemy_go((sn * dx - cs * dz) / f->per, (cs * dx + sn * dz) / f->per);
        }
        f->dog_root[0] = root[0], f->dog_root[1] = root[1];
    }
    if (aya) {
        pe_enemy_her_turned(f->facing + 0x800);
        if (!pe_enemy_clip_root(0x20, "sub1", 0, age, root)) {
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

/* A dog with nothing of its own left to do to her: the one that killed her eats, the others come to her body */
void pe_enemy_dog_after(Foe *f, int killer) {
    const int d = f->dog.does;
    if (killer) {
        const PeRe2DogStep s = pe_re2_dog_eat_step(&f->dog, rnd_byte);
        if (s.clip < 0) dog_marks(f), pe_enemy_step_travel(f);
        dog_body(f, &s);
        return;
    }
    if (f->state != ST_ABOUT || (d != PE_RE2_DOG_PROWLS && d != PE_RE2_DOG_RUNS && d != PE_RE2_DOG_GATHERS)) {
        step_dog(f, 0);                                                          /* what it is at, first */
        return;
    }
    double way[2];
    int touches = 0;
    const Foe *all = pe_enemy_foes();
    for (int i = 0; i < PE_ENEMY_FOES; i++)
        if (&all[i] != f && all[i].used && all[i].hp > 0 && !all[i].lift &&
            hypot(all[i].x - f->x, all[i].z - f->z) < f->pack->radius + all[i].pack->radius) touches = 1;
    pe_enemy_route(f, s_v->aya_x, s_v->aya_z, -1, way);
    const PeRe2DogView v = {.dist = (int)(s_v->aya_dist * f->per), .bearing = off(s_v->aya_bearing), .way_bearing = bearing_to(f, way[0], way[1])};
    if (d == PE_RE2_DOG_GATHERS) dog_marks(f);
    const PeRe2DogStep s = pe_re2_dog_gather_step(&f->dog, &v, touches, rnd_byte);
    dog_body(f, &s);
    if (d != f->dog.does) pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s comes to her body (at %d)", f->pack->name, v.dist);
}

int pe_enemy_beast_is(const Foe *f) { return f->kind == 0x20 || f->kind == 0x3B; }
int pe_enemy_beast_step(Foe *f, int may) { return f->kind == 0x20 ? step_dog(f, may) : step_larva(f, may); }
