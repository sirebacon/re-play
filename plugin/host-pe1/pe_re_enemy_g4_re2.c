/* G's fourth form on the ledges of its room in a fight (pe_enemy_g4_re2.h): EM34.C Em34_pos_set each frame, the ledge
 * branches of Em34_mv03_br, its jumps up and across (Em34_mv10) and down beside her (Em34_mv0b's fifth way), and its
 * prowl up on a ledge (Em34_mv03). Only in the room RE2 made them for (its beast, Type 1), and only where the fight
 * holds that room's walls. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "pe_mod_api.h"
#include "re_play_api.h"
#include "pe_re_stage.h"
#include "pe_re_walls.h"
#include "pe_re_enemy_internal.h"
#include "pe_enemy_g4_re2.h"

#define s_ctl pe_enemy_ctl()
#define s_cur pe_enemy_cur_index()
#define s_v pe_enemy_cur_view()

enum {
    ON_LEDGE = 20, JUMPING = 21,                /* its memo while up there, and while it jumps */
    SEES = 0x2000, STANDS_ON = 0x400,           /* the walls' classes: Root_ck's line to her, Sca_get_ground's */
    STAYS_DOWN = 3,                             /* the Type whose room has no ledges */
    SWIPE = 0,                                  /* the move it lands on beside her with (routine 4) */
};

typedef struct {
    int ready, jumping, turn;
    PeG4Ledge l;
    PeG4Jump j;
} G4;
static G4 s_g4[PE_ENEMY_FOES];
static G4 *g4_of(const Foe *f) { return &s_g4[f - pe_enemy_foes()]; }

static int rnd_byte(void) { return (int)(pe_enemy_rnd() * 256) & 0xFF; }
static int clip(const Foe *f, const char *name) { return pe_enemy_find_anim(f->pack, name); }
static int off(int bearing, int cone) { return ((bearing + cone) & 0xFFF) >= cone * 2; }
static int over(const Foe *f) {   /* its clip is at its end */
    return s_v->clip_done || (f->anim >= 0 && f->frame >= f->pack->anim[f->anim].frames - 1);
}
static int rise_of(const Foe *f) { return f->per > 0 ? (int)lround(f->lift * f->per) : 0; }
static void lift_to(const Foe *f, int rise) { s_ctl->set_lift(s_cur, f->per > 0 ? (int)lround(rise / f->per) : 0); }

/* its place and facing as RE2 has them */
static void here(const Foe *f, int pos[2], int *dir) {
    int32_t at[3];
    pe_enemy_g5_to_room(f, f->x, f->z, 0, at);
    pos[0] = at[0], pos[1] = at[2];
    if (dir) *dir = (f->facing - 0x400) & 0xFFF;
}
static int ground_at(int x, int z, int rise) {
    const PeRe2RoomCollision *room = pe_re_stage_collision();
    const int pos[3] = {x, -rise, z};
    return -pe_re_walls_ground(room, pos, 0, STANDS_ON, NULL);
}
/* the facing that looks at a spot */
static int facing_to(const int pos[2], const int to[2]) {
    return ((int)lround(atan2(to[0] - pos[0], to[1] - pos[1]) * 2048 / acos(-1.0))) & 0xFFF;
}

void pe_enemy_g4_ledge_begin(Foe *f) {
    if (f->kind != 0x34) return;
    G4 *g = g4_of(f);
    memset(g, 0, sizeof *g);
    const PeReEnemyPlacement *e = f->slot >= 0 ? pe_enemy_placement(f->slot) : NULL;
    g->ready = e && (e->behaviour & 1) && (e->behaviour & 0xFFF) != STAYS_DOWN && f->per > 0 &&
               f->habit != pe_enemy_habit_g4_upright() && pe_re_stage_collision()->count &&
               clip(f, "leap_start") >= 0 && clip(f, "leap") >= 0;
}

void pe_enemy_g4_pounces(Foe *f) {
    if (f->kind == 0x34 && g4_of(f)->ready) pe_g4_ledge_pounced(&g4_of(f)->l);
}

static int begins(Foe *f, G4 *g, int way, const PeG4Spots *sp) {
    const int n = way == PE_G4_DOWN ? pe_g4_drop_spot(sp, rnd_byte()) : pe_g4_jump_spot(sp, rnd_byte());
    const int windup = clip(f, way == PE_G4_DOWN ? "leap_up" : "leap_start");
    if (n < 0 || windup < 0) return 0;
    int to[2];
    if (way == PE_G4_DOWN) pe_g4_down_spot(n, to);
    else pe_g4_up_spot(n, to), pe_g4_ledge_jumps(&g->l);
    pe_g4_jump_begin(&g->j, way, to, rise_of(f));
    g->jumping = 1, f->memo = JUMPING, f->state = ST_BACK_OFF;
    pe_enemy_restart(f, windup, 0);
    pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s jumps %s to (%d, %d)", f->pack->name,
               way == PE_G4_DOWN ? "down" : way == PE_G4_ACROSS ? "across" : "up", to[0], to[1]);
    return 1;
}

/* A frame of its jump; 2 once it lands on its swipe */
static int jumps(Foe *f, G4 *g, int may) {
    PeG4Jump *j = &g->j;
    int pos[2];
    here(f, pos, NULL);
    const int down = j->way == PE_G4_DOWN, was = j->phase;
    const PeG4JumpStep s = pe_g4_jump_step(j, pos, over(f), over(f), ground_at(pos[0], pos[1], j->rise));
    if (s.off) pe_enemy_foe_sound(f, 2);
    if (s.clip == PE_G4_RISES && clip(f, "leap") >= 0) pe_enemy_restart(f, clip(f, "leap"), 0);
    if (s.clip == PE_G4_FALLS && clip(f, "leap_fall") >= 0) pe_enemy_restart(f, clip(f, "leap_fall"), 0);
    if (s.clip == PE_G4_LANDS && clip(f, down ? "high_land" : "leap_land") >= 0)
        pe_enemy_restart(f, clip(f, down ? "high_land" : "leap_land"), 0);
    if (s.landed) pe_enemy_foe_sound(f, j->rise >= PE_G4_LEDGE ? 4 : 3);
    /* its turns: at the spot as it winds up and leaves (Goto00 0x10, 0x40), then at her (0x20; 0x100 jumping down) */
    if (!down && was == PE_G4_WINDS_UP) pe_enemy_turn_by(f, facing_to(pos, j->to), j->frame < 19 ? 0x10 : 0x40);
    else if (was == PE_G4_RISES || was == PE_G4_FALLS || (down && was == PE_G4_WINDS_UP && j->frame >= 18))
        pe_enemy_turn_by(f, pe_enemy_want_facing(), down ? 0x100 : 0x20);
    if (!down && was == PE_G4_WINDS_UP && j->frame < 19) pe_enemy_step_travel(f);   /* (Spd_get: the wind-up's own) */
    if (s.go[0] || s.go[1]) {
        if (down) pe_enemy_go_by_walls(f, s.go[0] / f->per, s.go[1] / f->per);
        else pe_enemy_go(s.go[0] / f->per, s.go[1] / f->per);
    }
    lift_to(f, j->rise);
    if (s.landed && !down) pe_g4_ledge_landed(&g->l, j->rise);
    if (s.landed && down) g->l.on_ledge = 0;
    if (j->phase != PE_G4_LANDED) return 1;
    g->jumping = 0;
    f->memo = g->l.on_ledge ? ON_LEDGE : 0, f->state = ST_IDLE;
    g->turn = (rnd_byte() & 0xF) + 1;
    /* down beside her, it swipes (Em34_mv0b sends it to routine 4) */
    if (down && may && pe_enemy_start_move(f, SWIPE)) return 2;
    return 1;
}

/* Up on its ledge between jumps (Em34_mv03): it prowls, turning at her by 8 and a few more a frame */
static void prowls(Foe *f, G4 *g) {
    const int walk = f->pack->role[PE_ANIM_WALK];
    f->state = ST_WALK;
    if (walk >= 0 && f->anim != walk) pe_enemy_restart(f, walk, 1);
    pe_enemy_turn_by(f, pe_enemy_want_facing(), 8 + g->turn);
    pe_enemy_step_travel(f);
    int32_t at[3];
    pe_enemy_g5_to_room(f, f->x + f->go_x, f->z + f->go_z, 0, at);
    if (ground_at(at[0], at[2], PE_G4_LEDGE) < PE_G4_LEDGE) f->go_x = f->go_z = 0;   /* (it keeps to its ledge) */
    lift_to(f, PE_G4_LEDGE);
}

int pe_enemy_g4_ledges(Foe *f, int may) {
    if (f->kind != 0x34 || !g4_of(f)->ready || s_v->aya_hp <= 0) return 0;
    G4 *g = g4_of(f);
    pe_g4_ledge_frame(&g->l);
    if (g->jumping) return jumps(f, g, may);
    if (f->state == ST_LEAP || f->state == ST_ATTACK || (f->memo && f->memo != ON_LEDGE)) return 0;
    if (g->l.on_ledge && f->memo != ON_LEDGE) g->l.on_ledge = 0;   /* (something else had it down) */
    int pos[2], dir, her[2];
    int32_t at[3];
    here(f, pos, &dir);
    pe_enemy_g5_to_room(f, s_v->aya_x, s_v->aya_z, 0, at);
    her[0] = at[0], her[1] = at[2];
    const int pick = (rnd_byte() >> (rnd_byte() & 3)) & 1;
    PeG4LedgeView v = {.dist = (int)(s_v->aya_dist * f->per)};
    pe_g4_spots(&v.spots, pos, dir, her, g->l.on_ledge, pick);
    const int b = s_v->aya_bearing;
    v.off0 = off(b, 1524), v.off1 = off(b, 712), v.off2 = off(b, 0x338);
    const int rise = g->l.on_ledge ? PE_G4_LEDGE : 0;
    const int eye[3] = {pos[0], -(rise + (int)f->neck_up), pos[1]}, hers[3] = {her[0], -(int)pe_re_stage_aya_neck_up(), her[1]};
    v.sees = !pe_re_walls_between(pe_re_stage_collision(), eye, hers, SEES, 1);
    const int go = pe_g4_ledge_choose(&g->l, &v, rnd_byte);
    if (go == PE_G4_UP || go == PE_G4_ACROSS || go == PE_G4_DOWN) return begins(f, g, go, &v.spots);
    if (!g->l.on_ledge) return 0;                  /* the floor's own ways: its jump at her waits for the fight's pace */
    if (go == PE_G4_POUNCE && may && pe_enemy_start_leap(f)) {
        f->jump.rise = PE_G4_LEDGE, f->memo = 0;   /* from up there */
        g->l.on_ledge = 0;
        return 2;
    }
    prowls(f, g);
    return 1;
}

/* ---- its neck (Em34_kubi) ---- */

void pe_enemy_g4_neck(Foe *f, int anim, int frame) {
    static const double joint[3] = {0, 0, 0};
    const PeEnemyPack *p = f->pack;
    if (f->kind != 0x34 || !f->shape.on || anim < 0 || anim >= p->anims || p->bones <= PE_RE2_G4_NECK) return;
    const int last = p->anim[anim].frames - 1;
    const int16_t *turns = p->anim[anim].data + (size_t)(frame < 0 ? 0 : frame > last ? last : frame) * (3 + 3 * (size_t)p->bones) + 3;
    const int clip = turns[3 * PE_RE2_G4_NECK + 1];
    int how = PE_RE2_NECK_FOLLOWS, her = 0;
    double at[3], x, z, hx, hz, up;
    const int state = pe_enemy_player_state();
    if (f->g5 == PE_G5_DIES || f->hp <= 0) how = PE_RE2_NECK_AHEAD;
    else if (f->holding || (pe_enemy_her_foe() == f && (state == PE_RE_PLAYER_HELD || state == PE_RE_PLAYER_DIED || state == PE_RE_PLAYER_DIED_HELD)))
        how = PE_RE2_NECK_STAYS;
    else if (s_ctl->bone_point(s_cur, PE_RE2_G4_NECK, joint, at) || pe_re_stage_battle_point(1, at[0], at[2], &x, &z) ||
             (!pe_re_stage_battle_player_part(8, &hx, &hz, &up) &&                     /* PLAYER.C: Neck_no 8 */
              pe_re_stage_battle_point(1, s_v->aya_x, s_v->aya_z, &hx, &hz)))
        how = PE_RE2_NECK_STAYS;
    else her = (int)lrint(atan2(-(hz - z), hx - x) * 2048 / PE_ENEMY_PI) - (f->facing - 0x400) - turns[1];
    pe_re2_shape_g4_neck(&f->shape, &f->shaping, how, her & 0xFFF, clip);
}
