/* RE2's crows (EM21) on PE's battles: a fight takes one up where its room had it, sitting or on the wing, and its own rules
 * (pe_enemy_crow_re2.h) go on from there. A fight here sees to its clips, sounds and feathers, to the others hearing of
 * what one of them does, and to its body tumbling as it is shot down. Its hold on her head is its grip. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "pe_mod_api.h"
#include "re_play_api.h"
#include "pe_re_stage.h"
#include "pe_re_walls.h"
#include "pe_enemy_limbs_re2.h"
#include "pe_re_enemy_limbs_re2.h"
#include "pe_re_enemy_internal.h"
#include "pe_enemy_crow_re2.h"

#define s_ctl pe_enemy_ctl()
#define s_cur pe_enemy_cur_index()
#define s_v pe_enemy_cur_view()
#define HAS(api, member) ((api) && (api)->struct_size >= offsetof(PeRePlayApi, member) + sizeof (api)->member && (api)->member)

enum { FLOOR_IS = 1800, FOOT = 11, FEATHER = 0xC000800, SHE_IS_THIS_WIDE = PE_RE_PLAYER_WIDTH, SHE_IS_THIS_HIGH = 3060, STOPS_IT = 0x400,
       UP_ALREADY = 400, ITS_FORM = 0xF };

typedef struct {
    int on, over, held, safe;
    int level, floor;                /* the floor the fight is on, and its height in the room */
    unsigned type, ticks;
    double at[3], foot[2];
    int footed;
    PeRe2CrowFlight c;
} Crow;
static Crow s_crow[PE_ENEMY_FOES];
static Crow *crow_of(const Foe *f) { return &s_crow[f - pe_enemy_foes()]; }

static const PeRePlayApi *re_api(void) { return pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION); }
static int rnd_byte(void) { return (int)(pe_enemy_rnd() * 256) & 0xFF; }

int pe_enemy_crow_flies(const Foe *f) { return f->kind == PE_RE2_CROW && crow_of(f)->on; }
int pe_enemy_crow_unhurt(const Foe *f) { return pe_enemy_crow_flies(f) && crow_of(f)->safe; }
int pe_enemy_crow_dying(const Foe *f) { return pe_enemy_crow_flies(f) && crow_of(f)->c.last; }

int pe_enemy_crow_beaten(const Foe *f) { return pe_enemy_crow_dying(f) && pe_re2_crow_beaten(&crow_of(f)->c); }

/* A hit that would kill it: it dies once it is on the ground (Em21_dm00) and has twitched there (Em21_dead_normal),
 * or as the weapon has it (Em21_dm). 1 to leave it a life until then. */
int pe_enemy_crow_lives(Foe *f, int damage, int hp) {
    if (!pe_enemy_crow_flies(f)) return 0;
    PeRe2CrowFlight *c = &crow_of(f)->c;
    if (damage >= hp && !c->last) {
        const int weapon = pe_enemy_weapon_on(f);
        c->last = 1, c->death = (uint8_t)pe_re2_crow_death(weapon);
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s is shot dead with weapon %d", f->pack->name, weapon);
    }
    return c->last;
}

/* As it joins the fight */
void pe_enemy_crow_begin(Foe *f) {
    if (f->kind != PE_RE2_CROW) return;
    Crow *k = crow_of(f);
    *k = (Crow){0};
    const PeRe2RoomCollision *room = pe_re_stage_collision();
    const PeReEnemyPlacement *e = f->slot >= 0 && f->per > 0 && room->count ? pe_enemy_placement(f->slot) : NULL;
    if (!e || pe_enemy_off_clip(f) < 0) return;
    const int pos[3] = {e->x, e->y, e->z};
    const int over = pe_re_walls_ground(room, pos, PE_RE2_CROW_SITS_UP, STOPS_IT, NULL) - PE_RE2_CROW_SITS_UP - e->y;
    k->on = 1, k->level = e->floor, k->floor = -FLOOR_IS * e->floor, k->type = e->behaviour;
    pe_re2_crow_begin(&k->c, e->behaviour, pos, e->dir, (e->behaviour & ITS_FORM) || over > UP_ALREADY);
}

/* ---- what its rules ask ---- */

static int route(void *ctx, int area, int out[2]) {
    Foe *f = ctx;
    Crow *k = crow_of(f);
    const PeRePlayApi *api = re_api();
    int32_t her[3], to[3];
    double at[3], x, z;
    pe_enemy_g5_to_room(f, s_v->aya_x, s_v->aya_z, 0, her);
    pe_enemy_g5_from_room(f, (int32_t[3]){k->c.pos[0], 0, k->c.pos[2]}, at);
    if (HAS(api, battle_route) && api->battle_route(!(k->ticks % 7), at[0], at[2], s_v->aya_x, s_v->aya_z, area, &x, &z) == 1) {
        pe_enemy_g5_to_room(f, x, z, 0, to);
        out[0] = to[0], out[1] = to[2];
        return 1;
    }
    if (area < 0) out[0] = her[0], out[1] = her[2];
    return area < 0;
}
/* how far its foot went since the last frame */
static void stride(const Foe *f, Crow *k, int out[2]) {
    PeEnemyBone3 foot;
    int32_t at[3];
    out[0] = out[1] = 0;
    if (pe_enemy_limbs_bone(f, FOOT, &foot)) return;
    pe_enemy_g5_to_room(f, foot.at[0], foot.at[2], 0, at);
    const double off[2] = {at[0] - k->c.pos[0], at[2] - k->c.pos[2]};
    for (int i = 0; i < 2; i++) {
        if (k->footed && fabs(off[i] - k->foot[i]) < 400) out[i] = (int)lround(off[i] - k->foot[i]);
        k->foot[i] = off[i];
    }
    k->footed = 1;
}
/* What one of them does the others hear of (Em21_set_flg_all) */
static void tells_all(int it_is_done) {
    const Foe *all = pe_enemy_foes();
    for (int i = 0; i < PE_ENEMY_FOES; i++)
        if (all[i].used && all[i].hp > 0 && pe_enemy_crow_flies(&all[i])) pe_re2_crow_tell(&s_crow[i].c, it_is_done);
}
static int another_has_her(const Foe *f) {
    const Foe *all = pe_enemy_foes();
    for (int i = 0; i < PE_ENEMY_FOES; i++)
        if (&all[i] != f && all[i].used && all[i].hp > 0 && pe_enemy_crow_flies(&all[i]) &&
            (all[i].gripping || pe_re2_crow_at_her(&s_crow[i].c))) return 1;
    return 0;
}
/* It keeps the fight: nothing else is left to beat, or it lies in the last place another could come into */
static int waited_for(const Foe *f) {
    const Foe *all = pe_enemy_foes();
    int others = 0, in = 0;
    for (int i = 0; i < PE_ENEMY_FOES; i++) {
        in += all[i].used;
        others += &all[i] != f && all[i].used && all[i].hp > 0 && !pe_enemy_dying(&all[i]);
    }
    return !others || in >= PE_RE_BATTLE_MAX_FOES;
}
static void her_place(const Foe *f, const Crow *k, int out[3]) {
    int32_t at[3];
    pe_enemy_g5_to_room(f, s_v->aya_x, s_v->aya_z, 0, at);
    out[0] = at[0], out[1] = k->floor, out[2] = at[2];
}

/* After a frame of its grip: it is where that put it; and once that is over it flies on */
void pe_enemy_crow_grips(Foe *f) {
    if (!pe_enemy_crow_flies(f)) return;
    Crow *k = crow_of(f);
    int32_t at[3];
    pe_enemy_g5_to_room(f, f->x + f->go_x, f->z + f->go_z, 0, at);
    k->c.pos[0] = at[0], k->c.pos[1] = k->floor - (int)lround(f->lift * f->per), k->c.pos[2] = at[2];
    k->c.dir = (f->facing - 0x400) & 0xFFF, k->c.has_her = 1, k->footed = 0;
    if (f->holding && !k->held) k->held = 1, tells_all(0);
    const int shot = s_v->hurt || k->c.last;
    if (shot && f->gripping) {
        if (f->holding) pe_enemy_let_go(f);
        f->gripping = f->holding = 0;
    }
    if (f->gripping) return;
    f->settling = 0;
    if (k->held) tells_all(1);
    pe_re2_crow_let_go(&k->c, k->held, rnd_byte);
    k->held = 0;
    if (shot) {
        int her[3];
        her_place(f, k, her);
        pe_re2_crow_shot(&k->c, her, k->c.last);
    }
}

/* A frame of it: 1 as it attacks */
int pe_enemy_crow_step(Foe *f, int may) {
    Crow *k = crow_of(f);
    PeRe2CrowFlight *c = &k->c;
    const PeRePlayApi *api = re_api();
    if (k->over) return 0;
    PeRe2CrowView v = {.room = pe_re_stage_collision(), .floor = (unsigned)k->level, .dist = (int)(s_v->aya_dist * f->per),
                       .runs = pe_re_stage_player_running(), .shot = pe_enemy_player_fired(), .alive = s_v->aya_hp > 0, .may = may,
                       .hurry = c->last && waited_for(f), .flying = pe_enemy_limbs_flying(f), .taken = pe_enemy_grab_busy(f) || another_has_her(f), .player = HAS(api, player) ? api->player() : 0,
                       .press = (g_FieldPadPressed & PE_PAD_GACHA) != 0, .frames = pe_enemy_off_frames, .route = route, .ctx = f, .rnd = rnd_byte};
    her_place(f, k, v.her);
    v.touches = v.dist < SHE_IS_THIS_WIDE + c->radius && v.her[1] - c->pos[1] < SHE_IS_THIS_HIGH + PE_RE2_CROW_SITS_UP;
    stride(f, k, v.stride);
    k->ticks++;
    if (s_v->hurt || (c->last && !pe_re2_crow_done_for(c))) {
        pe_re2_crow_shot(c, v.her, c->last);
        pe_enemy_foe_blood(f, 0x12800, 0, 0);
    }
    const int did = c->does, was = c->at;
    const PeRe2CrowStep s = pe_re2_crow_step(c, &v);
    int began = did != PE_RE2_CROW_DIVES && c->does == PE_RE2_CROW_DIVES;
    k->safe = s.safe;
    if (s.sound >= 0) pe_enemy_foe_sound(f, s.sound);
    if (s.blown) pe_enemy_limbs_crow(f, PE_RE2_CROW_PARTS, s.burst, s.heading);
    if (did != PE_RE2_CROW_PINNED && c->does == PE_RE2_CROW_PINNED) pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s is pinned to the wall", f->pack->name);
    for (int i = 0; i < s.blood; i++) pe_enemy_foe_blood(f, 0x12800, 0, rnd_byte() << 4);
    if (c->last && c->does == PE_RE2_CROW_IS_SHOT && was < 6 && c->at == 6) pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s lies dead, twitching", f->pack->name);
    for (int i = 0; i < s.feathers; i++) pe_enemy_foe_blood(f, FEATHER, 0, rnd_byte() << 4);
    pe_enemy_off_stands(f, c->pos, k->floor, c->dir, k->at);
    pe_enemy_off_shows(f, s.move, s.frame);
    if (HAS(api, battle_foe_stands)) api->battle_foe_stands((uint8_t)f->slot, c->pos[1], c->dir, c->glides ? k->type : k->type & ~0x40u, 0);
    if (s.over) {
        k->over = 1;
        s_ctl->set_death_pose(s_cur, 1), s_ctl->defeat(s_cur);
        return 0;
    }
    if (s.takes) {
        if (pe_enemy_start_grip(f)) return 1;               /* (which spends its turn) */
        pe_re2_crow_let_go(c, 0, rnd_byte);
        return 0;
    }
    if (s.hits) pe_enemy_staggers_her(f, PE_RE2_CROW_HITS);
    if (began || s.hits) s_ctl->spend_turn(s_cur), began = 1;
    return began;
}

void pe_enemy_crow_place(Foe *f) {
    if (!pe_enemy_crow_flies(f) || !f->actor || crow_of(f)->c.does == PE_RE2_CROW_BLOWN) return;
    if (!crow_of(f)->c.roll && !crow_of(f)->c.pitch) return;
    double m[3][3];
    pe_re2_crow_matrix(&crow_of(f)->c, m);
    pe_enemy_off_lies(f, m, crow_of(f)->at);
}
