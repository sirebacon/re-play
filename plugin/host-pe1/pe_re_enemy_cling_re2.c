/* RE2's giant moth (EM3A) and G's fourth form (EM34) taking to a wall in the middle of a fight (pe_enemy_cling_re2.h). The
 * moth flies off to one as it is hurt, or has hung on it since before the fight; G meets one in its jump, runs along it and
 * springs off at her, and its jump goes on from there. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "pe_mod_api.h"
#include "re_play_api.h"
#include "pe_re_stage.h"
#include "pe_re_enemy_internal.h"
#include "pe_enemy_cling_re2.h"

#define s_ctl pe_enemy_ctl()
#define s_cur pe_enemy_cur_index()
#define s_v pe_enemy_cur_view()
#define HAS(api, member) ((api) && (api)->struct_size >= offsetof(PeRePlayApi, member) + sizeof (api)->member && (api)->member)

enum { FLOOR_IS = 1800, HANGS_ABOVE = 1000 };

typedef struct {
    int away, limit, doomed, over, floor, level;
    unsigned type;
    double at[3];
    PeRe2Moth moth;
    int clings;
    PeRe2G4Cling g;
} Cling;
static Cling s_cling[PE_ENEMY_FOES];
static Cling *cling_of(const Foe *f) { return &s_cling[f - pe_enemy_foes()]; }

static const PeRePlayApi *re_api(void) { return pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION); }
static int rnd_byte(void) { return (int)(pe_enemy_rnd() * 256) & 0xFF; }

int pe_enemy_moth_away(const Foe *f) { return f->kind == PE_RE2_MOTH && cling_of(f)->away; }
int pe_enemy_moth_dying(const Foe *f) { return pe_enemy_moth_away(f) && cling_of(f)->doomed; }
/* A hit that would kill it up there: it dies once it is down. 1 to leave it a life until then. */
int pe_enemy_moth_lives(Foe *f, int damage, int hp) {
    if (!pe_enemy_moth_away(f)) return 0;
    if (damage >= hp) cling_of(f)->doomed = 1;
    return cling_of(f)->doomed;
}

/* As it joins the fight */
void pe_enemy_cling_begin(Foe *f) {
    if (f->kind != PE_RE2_MOTH && f->kind != PE_RE2_G4) return;
    Cling *k = cling_of(f);
    *k = (Cling){.limit = 2};
    f->springs = 0;
    const PeReEnemyPlacement *e = f->slot >= 0 && f->per > 0 && pe_re_stage_collision()->count ? pe_enemy_placement(f->slot) : NULL;
    if (!e) { k->limit = 0; return; }                       /* (PE's Fights page has none of RE2's walls) */
    k->floor = -FLOOR_IS * e->floor, k->level = e->floor, k->type = e->behaviour;
    if (f->kind != PE_RE2_MOTH || !(e->behaviour & PE_RE2_MOTH_ON_WALL) || k->floor - e->y < HANGS_ABOVE || pe_enemy_off_clip(f) < 0) return;
    pe_re2_moth_hangs(&k->moth, (int[3]){e->x, e->y, e->z}, e->dir, 1);
    k->away = 1;
}

/* ---- the moth ---- */

int pe_enemy_moth_goes(Foe *f) {
    if (f->kind != PE_RE2_MOTH) return 0;
    Cling *k = cling_of(f);
    const PeRePlayApi *api = re_api();
    int32_t at[3];
    int her[2];
    if (k->over) return 1;
    pe_enemy_g5_to_room(f, s_v->aya_x, s_v->aya_z, 0, at);
    her[0] = at[0], her[1] = at[2];
    if (!k->away) {
        if (!s_v->hurt || (f->dmg.limbs & PE_LIMB_WINGS) || f->dmg.grounded || pe_enemy_off_clip(f) < 0 ||
            !pe_re2_moth_flees(s_v->hp, s_v->hp_max, &k->limit)) return 0;
        pe_enemy_g5_to_room(f, f->x, f->z, 0, at);
        pe_re2_moth_goes(&k->moth, (int[3]){at[0], k->floor - (int)lround(f->lift * f->per), at[2]}, (f->facing - 0x400) & 0xFFF, her);
        k->away = 1, f->settling = 0;
        s_ctl->spend_turn(s_cur);
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s makes for a wall", f->pack->name);
    }
    PeRe2Moth *m = &k->moth;
    const PeRe2MothView v = {.room = pe_re_stage_collision(), .floor = (unsigned)k->level, .ground = k->floor, .her = {her[0], her[1]},
                             .hit = s_v->hurt || k->doomed, .freed = 1, .frames = pe_enemy_off_frames, .ctx = f, .rnd = rnd_byte};
    const PeRe2MothStep s = pe_re2_moth_step(m, &v);
    if (s.sound >= 0) pe_enemy_foe_sound(f, s.sound);
    pe_enemy_off_stands(f, m->pos, k->floor, m->dir, k->at);
    pe_enemy_off_shows(f, s.move, s.frame);
    if (s.down) {
        k->type &= ~(unsigned)PE_RE2_MOTH_ON_WALL;
        if (f->slot >= 0 && HAS(api, battle_foe_stands)) api->battle_foe_stands((uint8_t)f->slot, k->floor, m->dir, k->type, 0);
        if (k->doomed) {
            /* EM3A.C Em3a_Die, Em3a_Dead, Em3a_Die_nml00, Em3a_Die_nml10, Em3a_Die_nml20,
             * Em3a_Die_fire, Em3a_Die_H2SO4, Em3a_Die_spark, Em3a_Die_gnml, Em3a_Pl_to_die. */
            const int weapon = pe_enemy_weapon_on(f);
            const uint32_t eff = (weapon == 10 || weapon == 15) ? 0x91000u :
                                 weapon == 11 ? 0x31000u :
                                 weapon == 14 ? 0x41000u :
                                 (weapon == 9 || weapon == 16 || weapon == 17) ? 0x21000u : 0x12000u;
            pe_enemy_foe_blood(f, eff, 0, 0);
            k->over = 1, s_ctl->defeat(s_cur);
        }
        else {
            k->away = 0, f->state = ST_IDLE, f->settling = f->pack->altitude > 0;
            pe_enemy_restart(f, f->pack->role[PE_ANIM_IDLE], 1);
        }
    }
    return 1;
}
void pe_enemy_moth_place(Foe *f) {
    if (!pe_enemy_moth_away(f) || !f->actor || !(cling_of(f)->moth.tilt || cling_of(f)->moth.rock)) return;
    double m[3][3];
    pe_re2_moth_matrix(&cling_of(f)->moth, m);
    pe_enemy_off_lies(f, m, cling_of(f)->at);
}

/* ---- G's fourth form ---- */

static int bearing(const Foe *f) {
    const int by = (pe_enemy_want_facing() - f->facing) & 0xFFF;
    return by >= 0x800 ? by - 0x1000 : by;
}
static int clip_of(const Foe *f, const char *name) {
    for (int i = 0; i < f->pack->anims; i++) if (!strcmp(f->pack->anim[i].name, name)) return i;
    return -1;
}

int pe_enemy_g4_clings(Foe *f) {
    if (f->kind != PE_RE2_G4) return 0;
    Cling *k = cling_of(f);
    PeJumpState *j = &f->jump;
    if (!k->clings) {
        const PeRe2RoomCollision *room = pe_re_stage_collision();
        if (f->springs || f->slot < 0 || !room->count || (j->phase != PE_JUMP_AIR && j->phase != PE_JUMP_FALL)) return 0;
        int32_t at[3];
        pe_enemy_g5_to_room(f, f->x, f->z, 0, at);
        const int dir = (f->facing - 0x400) & 0xFFF;
        const double a = dir * PE_ENEMY_PI / 2048;
        const int next[2] = {at[0] + (int)lround(cos(a) * j->spd), at[2] - (int)lround(sin(a) * j->spd)};
        const int side = pe_re2_g4_meets(room, (unsigned)k->level, (int[3]){at[0], -j->rise, at[2]}, next, bearing(f));
        if (side < 0) return 0;
        pe_re2_g4_clings(&k->g, side, dir, j->rise);
        const int clip = clip_of(f, k->g.move == 16 ? "cling_alt" : "cling");
        if (clip < 0) return 0;
        k->clings = 1;
        pe_enemy_restart(f, clip, 0);
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s catches a wall, %d up", f->pack->name, j->rise);
    }
    int go;
    const int frames = f->pack->anim[f->anim].frames, own = (int)lround(frames * 30.0 / f->pack->fps);
    const int off = pe_re2_g4_cling_step(&k->g, bearing(f), own, rnd_byte(), &go);
    pe_enemy_set_frame(k->g.shows * f->pack->fps / 30.0);
    f->facing = (k->g.dir + 0x400) & 0xFFF, s_ctl->face(s_cur, f->facing);
    if (go) pe_enemy_step_along(f, go / f->per);
    j->rise = k->g.rise;
    s_ctl->set_lift(s_cur, (int)lround(j->rise / f->per));
    if (off) {
        const int fall = clip_of(f, pe_jump_clip_name(PE_JUMP_FALL));
        k->clings = 0, f->springs = 1;
        j->phase = j->was = PE_JUMP_FALL, j->spd = k->g.speed, j->spd_y = PE_RE2_G4_FALLS_AT, j->add = 0;
        if (fall >= 0) pe_enemy_restart(f, fall, 0);
    }
    return 1;
}
