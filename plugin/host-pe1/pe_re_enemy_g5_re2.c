/* G's last form (EM36) and its four arms (EM37): tunnel lanes, scenes, arm AI, and arm posing/tinting.
 * Split from pe_re_enemy_rules.c so RE2's G5-specific choreography lives in its own module. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pe_mod_api.h"
#include "re_play_api.h"
#include "pe_re_stage.h"
#include "pe_enemy_scene_re2.h"
#include "pe_enemy_arm_re2.h"
#include "pe_enemy_g5_re2.h"
#include "pe_re_clips.h"
#include "pe_imp.h"
#include "pe_imp_enemy.h"
#include "pe_re_enemy_internal.h"

#define MOD_ID PE_ENEMY_MOD_ID
#define PE_PI PE_ENEMY_PI
#define TURN_STEP PE_ENEMY_TURN_STEP
#define FOES PE_ENEMY_FOES
#define s_ctl pe_enemy_ctl()
#define s_cur pe_enemy_cur_index()
#define s_v pe_enemy_cur_view()
#define s_foe pe_enemy_foes()
#define rnd pe_enemy_rnd
#define go pe_enemy_go
#define play pe_enemy_play
#define restart pe_enemy_restart
#define idle pe_enemy_idle
#define turn_by pe_enemy_turn_by
#define want_facing pe_enemy_want_facing
#define step_along pe_enemy_step_along
#define pack_anim pe_enemy_find_anim
#define land pe_enemy_land
#define bleed pe_enemy_bleed
#define part_xz pe_enemy_part_xz
#define leaves_for_scene pe_enemy_leaves_for_scene
#define grab_busy pe_enemy_grab_busy
#define hit_with pe_enemy_hit_with
#define s_pace (*pe_enemy_pace())
#define step_shape pe_enemy_step_shape
#define import_store pe_enemy_import_store

typedef struct { RenderNativeTag tag; u32 color, xy0, xy1, xy2; } Flat3;

static int turn_diff(int from, int to) { return ((to - from + 0x800) & 0xFFF) - 0x800; }
static int dir_xz(double fx, double fz, double tx, double tz) {
    return (int)lrint(atan2(tx - fx, tz - fz) * 4096.0 / (2 * PE_PI)) & 0xFFF;
}

static const PeRePlayApi *re_api(void) { return pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION); }

/* ---- G's arms, drawn ---- */

/* The room's units and axes for a place in the battle (its own scale and origin where no room is held), y up
 * from the floor there and down in the room. G's arms live in them. */
void pe_enemy_g5_to_room(const Foe *f, double x, double z, double up, int32_t out[3]) {
    double rx, rz;
    if (pe_re_stage_battle_point(1, x, z, &rx, &rz)) rx = x * f->per, rz = z * f->per;
    out[0] = (int32_t)lround(rx), out[1] = (int32_t)lround(-up * f->per), out[2] = (int32_t)lround(rz);
}
#define to_room pe_enemy_g5_to_room
void pe_enemy_g5_from_room(const Foe *f, const int32_t at[3], double out[3]) {
    if (pe_re_stage_battle_point(0, at[0], at[2], &out[0], &out[2])) out[0] = at[0] / f->per, out[2] = at[2] / f->per;
    out[1] = at[1] / f->per;
}
#define from_room pe_enemy_g5_from_room
/* `rel` RE2 units from its root, in the field from where its root is: turned as PE turns its pack */
void pe_enemy_g5_arm_out(const Foe *f, const double rel[3], double out[3]) {
    const double y = ((f->facing + f->pack->yaw) & 0xFFF) * 2 * PE_PI / 4096.0;
    out[0] = (cos(y) * rel[0] + sin(y) * rel[2]) / f->per;
    out[1] = rel[1] / f->per;
    out[2] = (-sin(y) * rel[0] + cos(y) * rel[2]) / f->per;
}

/* The arms share one pack, whose skin PE hangs stiffly on one bone. RE2 bends it, a pose for each arm, so an
 * arm's own is written over the pack's corners just before PE draws it; `rest` keeps them as built. */
static struct {
    PeEnemyPack *pack;
    PeEnemyVertex *rest;
} s_arm_skin;

#define arm_out pe_enemy_g5_arm_out
const PeEnemyPack *pe_enemy_g5_arm_skin_pack(void) { return s_arm_skin.pack; }
void pe_enemy_g5_arm_skin_off(void) {
    if (!s_arm_skin.rest) return;
    memcpy(s_arm_skin.pack->vertex, s_arm_skin.rest, (size_t)s_arm_skin.pack->vertices * sizeof *s_arm_skin.rest);
    free(s_arm_skin.rest);
    memset(&s_arm_skin, 0, sizeof s_arm_skin);
}
void pe_enemy_g5_arm_skin_on(const PeEnemyPack *pack) {
    if (s_arm_skin.pack == pack) return;
    pe_enemy_g5_arm_skin_off();
    const size_t size = (size_t)pack->vertices * sizeof *pack->vertex;
    if (size && (s_arm_skin.rest = malloc(size)))
        memcpy(s_arm_skin.rest, pack->vertex, size), s_arm_skin.pack = (PeEnemyPack *)(uintptr_t)pack;
}

/* its corners as RE2 poses them, in the pack's frame; PE then turns them by its bone 0 on the clip's first
 * frame, so that is taken off first */
void pe_enemy_g5_arm_pose(const Foe *f, const FieldActor *a) {
    PeEnemyPack *p = s_arm_skin.pack;
    const int idle = p ? p->role[PE_ANIM_IDLE] : -1;
    if (!p || p != f->pack || idle < 0 || f->per <= 0) return;
    const int16_t *d = p->anim[idle].data;
    const double x = d[3] * PE_PI / 2048, y = d[4] * PE_PI / 2048, z = d[5] * PE_PI / 2048;
    const double cx = cos(x), sx = sin(x), cy = cos(y), sy = sin(y), cz = cos(z), sz = sin(z);
    const double m[3][3] = {{cy * cz, -cy * sz, sy},
                            {cx * sz + sx * sy * cz, cx * cz - sx * sy * sz, -sx * cy},
                            {sx * sz - cx * sy * cz, sx * cz + cx * sy * sz, cx * cy}};
    const double yaw = ((f->facing + p->yaw) & 0xFFF) * 2 * PE_PI / 4096.0;
    double at[3], off[3];
    from_room(f, f->limb.pos, at);             /* the game may have stopped its actor short of there */
    at[0] -= a->pos_x / 65536.0, at[1] += f->lift, at[2] -= a->pos_z / 65536.0;
    off[0] = cos(yaw) * at[0] - sin(yaw) * at[2], off[1] = at[1], off[2] = sin(yaw) * at[0] + cos(yaw) * at[2];
    PeGArmJoint j[PE_G_ARM_JOINTS];
    pe_g_arm_joints(&f->limb, j);
    for (int i = 0; i < p->vertices; i++) {
        const PeEnemyVertex *r = &s_arm_skin.rest[i];
        const double rest[3] = {r->x * f->per, r->y * f->per, r->z * f->per};
        double to[3] = {0, 0, 0}, q[3];
        if (f->limb.size[0] > 0) pe_g_arm_skin(&f->limb, j, rest, to);
        for (int k = 0; k < 3; k++) q[k] = to[k] / f->per + off[k] - d[k];
        p->vertex[i] = (PeEnemyVertex){(int16_t)lround(m[0][0] * q[0] + m[1][0] * q[1] + m[2][0] * q[2] + p->bone[0].x),
                                       (int16_t)lround(m[0][1] * q[0] + m[1][1] * q[1] + m[2][1] * q[2] + p->bone[0].y),
                                       (int16_t)lround(m[0][2] * q[0] + m[1][2] * q[1] + m[2][2] * q[2] + p->bone[0].z),
                                       0, PE_ENEMY_NO_BONE};
    }
}

/* PE lights an enemy in greys only. An arm that darkens (Poly_rgb) has its colours put into what PE drew of it:
 * its triangles are those that came before the heads the drawing lists had until then. */
static struct {
    int on, slot;
    const Foe *plant;          /* only find out which triangles are this one's */
    s32 frame;
    uint8_t rgb[3];
    uintptr_t head[0x1000];
} s_tint;
static void tint_from_here(const Foe *plant) {
    s_tint.on = 1, s_tint.plant = plant, s_tint.slot = g_ActiveDrawSlot, s_tint.frame = g_BattleFrameCounter;
    for (int z = 0; z < 0x1000; z++) s_tint.head[z] = D_800B0E38.ordering[s_tint.slot][z].address;
}
void pe_enemy_g5_arm_tint_begin(const Foe *f) {
    if (f->limb.size[0] <= 0 || (f->limb.rgb[0] == 0x80 && f->limb.rgb[1] == 0x80 && f->limb.rgb[2] == 0x80)) return;
    pe_enemy_body_tint(f->limb.rgb);
}
void pe_enemy_body_tint(const uint8_t rgb[3]) {
    memcpy(s_tint.rgb, rgb, sizeof s_tint.rgb);
    tint_from_here(NULL);
}
void pe_enemy_tint_finds(const Foe *f) { tint_from_here(f); }
void pe_enemy_g5_arm_tint_end(void) {
    if (!s_tint.on) return;
    s_tint.on = 0;
    if (s_tint.slot != g_ActiveDrawSlot || s_tint.frame != g_BattleFrameCounter) return;   /* that list is gone */
    uintptr_t own[2] = {UINTPTR_MAX, 0};
    for (int z = 0; z < 0x1000; z++) {
        uintptr_t at = D_800B0E38.ordering[s_tint.slot][z].address;
        for (int n = 0; at && at != s_tint.head[z] && n < PE_ENEMY_MAX_TRIANGLES; n++) {
            Flat3 *t = (Flat3 *)at;            /* a textured triangle starts as a flat one does: tag, colour */
            if (t->tag.length == 7 && t->color >> 24 == 0x24 && s_tint.plant) {
                own[0] = at < own[0] ? at : own[0], own[1] = at > own[1] ? at : own[1];
            } else if (t->tag.length == 7 && t->color >> 24 == 0x24) {
                u32 c = 0x24u << 24;
                for (int k = 0; k < 3; k++) c |= ((t->color >> 8 * k & 0xFF) * s_tint.rgb[k] / 0x80) << 8 * k;
                t->color = c;
            }
            at = t->tag.address;
        }
    }
    if (s_tint.plant) pe_enemy_ivy_drew(s_tint.plant, s_tint.slot, own);
}

/* ---- G's last form in its tunnel ---- */


/* RE2 units between Aya and its mouth, 900 past its second body (Em37_K_mv01) */
double pe_enemy_g5_mouth_from_aya(const Foe *f) {
    const double a = f->facing * 2 * PE_PI / 4096.0, out = (f->reach_out + 900) / f->per;
    return hypot(f->x + sin(a) * out - s_v->aya_x, f->z + cos(a) * out - s_v->aya_z) * f->per;
}

/* EM36.C: it faces up the tunnel (its Cdir_y stays 0) and never turns. It lunges (Em36_mv01: move 5, half as far
 * again as the move goes, up to x 12000, then move 2 to frame 85), rests while its arms swing (Em36_mv00), and
 * then lunges again or backs off (Em36_mv03). Its mouth bites by itself, whatever the body does (Em37_K). */

int pe_enemy_g5_in_room(const Foe *f, double *x) {
    double z;
    return !pe_re_stage_battle_point(1, f->x + f->go_x, f->z + f->go_z, x, &z);
}

/* Snd_se_enem: one of its own sounds, by RE2's number (its pack has only a blow's, a hurt's and a death's) */
void pe_enemy_g5_cry(void *ctx, int n) {
    const Foe *f = ctx;
    const PeRePlayApi *api = re_api();
    static int told;
    if (n < 0 || !api || api->struct_size < offsetof(PeRePlayApi, battle_sound) + sizeof api->battle_sound || !api->battle_sound) return;
    if (api->battle_sound((unsigned)f->kind, (unsigned)n) && told++ < 8)
        pe_mod_log(MOD_ID, "battle: %s has no sound %d", f->pack->name, n);
}

/* ---- G's arms ---- */

static unsigned arm_rnd(void *ctx) { (void)ctx; return (unsigned)(rnd() * 256); }
static void arm_sound(void *ctx, int n) {              /* G's set, which its arms use too (EM36.C, EM37.C) */
    const PeRePlayApi *api = re_api();
    (void)ctx;
    if (n >= 0 && api && api->struct_size >= offsetof(PeRePlayApi, battle_sound) + sizeof api->battle_sound && api->battle_sound)
        api->battle_sound(0x36, (unsigned)n);
}
static void arm_shake(void *ctx, int motor, int frames, int from, int to, int delay) {
    const PeRePlayApi *api = re_api();
    (void)ctx;
    if (api && api->struct_size >= offsetof(PeRePlayApi, battle_shake) + sizeof api->battle_shake && api->battle_shake)
        api->battle_shake(motor, frames, from, to, delay);
}
static void arm_blood(void *ctx, uint32_t bit, int dir, int joint, const int16_t ofs[3]) {
    const Foe *f = ctx;
    const PeRePlayApi *api = re_api();
    if (!api || api->struct_size < offsetof(PeRePlayApi, battle_effect) + sizeof api->battle_effect || !api->battle_effect) return;
    PeGArmJoint j[PE_G_ARM_JOINTS];
    double rel[3], to[3], at[3];
    pe_g_arm_joints(&f->limb, j);
    for (int r = 0; r < 3; r++)
        rel[r] = j[joint].t[r] + j[joint].m[r][0] * ofs[0] + j[joint].m[r][1] * ofs[1] + j[joint].m[r][2] * ofs[2];
    arm_out(f, rel, to);
    from_room(f, f->limb.pos, at);
    api->battle_effect(at[0] + to[0], at[2] + to[2], -(at[1] + to[1]) * f->per, bit, dir);
}
static PeGArmHost arm_host(Foe *f) { return (PeGArmHost){f, arm_rnd, arm_sound, arm_blood, arm_shake}; }

/* the arms on G's body, by their number; how many of them it has sent that aren't back */
static int arms_of(const Foe *g, PeGArm *arm[PE_G_ARMS]) {
    int out = 0;
    memset(arm, 0, PE_G_ARMS * sizeof *arm);
    for (int i = 0; i < FOES; i++) {
        Foe *a = &s_foe[i];
        if (a->used && a->habit == pe_enemy_habit_of(0x37) && a->parent >= 0 && &s_foe[a->parent] == g) arm[a->limb.no] = &a->limb, out += a->limb.busy;
    }
    return out;
}
static int arms_out(const Foe *g) {
    PeGArm *arm[PE_G_ARMS];
    return arms_of(g, arm);
}
/* It sends one of its arms (Em36_set_em37_1set), with RE-Play's gap kept between one attack and the next */
static void lane_sends(Foe *f, double dist) {
    static const char *const how[] = {[PE_G_ARM_SWEEPS] = "sweep", [PE_G_ARM_STABS] = "stab"};
    const unsigned now = (unsigned)g_BattleFrameCounter;
    if (s_v->aya_hp <= 0 || grab_busy(f) || !pe_attack_ready(&s_pace, now)) return;
    PeGArm *arm[PE_G_ARMS];
    const PeGArmHost h = arm_host(f);
    arms_of(f, arm);
    if (dist < 7000) f->row = 0;
    const int n = pe_g_arms_send(arm, f->row, (int)dist, &h);
    if (n < 0) return;
    pe_attack_started(&s_pace, now);
    pe_mod_log(MOD_ID, "battle: %s sends arm %d to %s", f->pack->name, n, how[arm[n]->act]);
}

static void lane_clip(Foe *f, int lane, const char *name) {
    const int clip = name ? pack_anim(f->pack, name) : -1;
    f->lane = lane, f->lane_at = f->lane_left = f->lane_speed = f->lane_quiet = 0;
    restart(f, clip >= 0 ? clip : f->pack->role[PE_ANIM_IDLE], !name);
}

/* A kind's own moves, from the disc */
static const PeImpAnimation *own_moves(int kind, unsigned move) {
    char why[120], asset[PE_IMP_ID_MAX], moves[PE_IMP_ID_MAX];
    if (pe_imp_enemy_kind_asset("re2", (unsigned)kind, asset, sizeof asset) ||
        snprintf(moves, sizeof moves, "%s/own", asset) >= (int)sizeof moves) return NULL;
    const PeImpAnimation *a = pe_re_clips(import_store(), moves, why, sizeof why);
    return a && move < a->moves && a->move[move].frames ? a : NULL;
}
/* How far move `move` has carried it by its frame n */
static int own_travel(const Foe *f, unsigned move, int n) {
    const PeImpAnimation *a = own_moves(f->kind, move);
    if (!a || !a->move[move].speed) return 0;
    const int last = (int)a->move[move].frames - 1;
    return n < 0 ? 0 : a->move[move].speed[3 * (n < last ? n : last)];
}
static int lunge_travel(const Foe *f, int n) { return own_travel(f, 5, n); }
/* How low its root is on frame n of move `move` (+ down; Pos_y of its part 0), 0 when it can't be read */
static int own_root_y(const Foe *f, unsigned move, int n) {
    const PeImpAnimation *a = own_moves(f->kind, move);
    if (!a || !a->move[move].data) return 0;
    const int last = (int)a->move[move].frames - 1;
    return a->move[move].data[(size_t)(n < 0 ? 0 : n < last ? n : last) * (3 + 3 * (size_t)a->bones) + 1];
}

/* Em36_mv_quake: the pad shakes while it moves: harder past 120 a frame. RE2 asks for 3 frames and a fade again on
 * every frame of it; what comes of that is one long shake with a fade after its last frame, asked for here. */
static void g_quakes(Foe *f) {
    static const struct { int over, power, fade; } k[2] = {{120, 150, 30}, {20, 100, 20}};
    for (int i = 0; i < 2; i++) {
        const int on = f->pace > k[i].over;
        if (on) arm_shake(f, 1, 1, k[i].power, k[i].power, 0);
        else if (f->shook >> i & 1) arm_shake(f, 1, 2, k[i].power, k[i].power, 0), arm_shake(f, 1, k[i].fade, k[i].power, 0, 2);
        f->shook = (f->shook & ~(1 << i)) | on << i;
    }
}

void pe_enemy_g5_step_lane(Foe *f, int may) {
    double x = 0;
    pe_enemy_g5_in_room(f, &x);
    const double dist = s_v->aya_dist * f->per;
    const PeGArmHost arms = arm_host(f);
    PeGArm *arm[PE_G_ARMS];
    arms_of(f, arm);
    f->facing = PE_G5_LANE_FACING, s_ctl->face(s_cur, f->facing);
    if (f->bite == PE_RE2_G5_SWAYS && !f->mouth_rest && !f->shaping.mode && may && s_v->aya_hp > 0 &&
        dist < f->habit->still.reach && abs(s_v->aya_bearing) < f->habit->still.cone) {
        pe_re2_shape_g5_bite(&f->shaping), f->blow_done = f->cried = 0;
        pe_attack_started(&s_pace, (unsigned)g_BattleFrameCounter);
        s_ctl->spend_turn(s_cur);
    }
    switch (f->lane) {
    case PE_G5_LANE_ARRIVES:
        lane_clip(f, PE_G5_LANE_RESTS, NULL);
        f->lane_left = 120 + (int)(rnd() * 32);
        if (x < 8000 || dist > 11000) {
            if (!arms_out(f)) { lane_clip(f, PE_G5_LANE_LUNGES, "lunge"); break; }
            f->lane_left = 10, f->lane_quiet = 1;
        }
        f->row = pe_g_arms_row((int)dist, &arms); /* fall through */
    case PE_G5_LANE_RESTS: {
        const PeImpAnimation *own = own_moves(f->kind, 0);
        if (own && !(++f->lane_at % (int)own->move[0].frames) && rnd() < 0.75) pe_enemy_g5_cry(f, 9);   /* its move is over */
        if (!(f->lane_left & 0xF) && !f->lane_quiet) lane_sends(f, dist);
        if (f->lane_left && --f->lane_left) break;
        f->lane_quiet = 1;
        if (arms_out(f)) break;
        int lunges = 0;
        if (rnd() < 0.75 && x < 10000) lunges = 1;
        if (dist > 10000) lunges = 1;
        if (x > 9000 && rnd() < 0.5) lunges = 0;
        if (x < 7000 && rnd() < 0.5) lunges = 1;
        if (lunges) lane_clip(f, PE_G5_LANE_LUNGES, "lunge");
        else lane_clip(f, PE_G5_LANE_BACKS_OFF, "rear"), f->row = pe_g_arms_row(7000, &arms);
        break;
    }
    case PE_G5_LANE_LUNGES: {
        const int step = lunge_travel(f, f->lane_at) - lunge_travel(f, f->lane_at - 1);
        if (f->lane_at == 0) f->order = pe_g_arms_order(&arms);
        pe_g_arms_lunge(arm, f->order, 0, f->lane_at);             /* its arms haul it along */
        if (f->lane_at == 0) pe_enemy_g5_cry(f, 10);
        if (f->lane_at == 55) pe_enemy_g5_cry(f, 9);
        if (f->lane_at == 90) pe_enemy_g5_cry(f, 11);
        f->pace = step + (step >> 1);
        if (x < PE_G5_LANE_END) step_along(f, f->pace / f->per);
        f->lane_at++;
        if (s_v->clip_done) lane_clip(f, PE_G5_LANE_REARS, "rear");
        break;
    }
    case PE_G5_LANE_REARS:
        if (f->lane_at == 0) pe_enemy_g5_cry(f, 10);
        if (++f->lane_at >= 85) f->lane = PE_G5_LANE_ARRIVES;
        pe_g_arms_lunge(arm, f->order, 1, f->lane_at);
        if (f->lane_at == 25) pe_enemy_g5_cry(f, 9);
        break;
    case PE_G5_LANE_BACKS_OFF:                                   /* it gathers pace for 50 frames, and loses it */
        if (f->lane_at == 0) pe_enemy_g5_cry(f, 11);
        if (!f->lane_quiet && ++f->lane_speed == 50) f->lane_quiet = 1, pe_enemy_g5_cry(f, 11);
        if (f->lane_quiet == 1 && !--f->lane_speed) f->lane_quiet = 2, pe_enemy_g5_cry(f, 10);
        f->pace = f->lane_speed;
        if (x > 4000) step_along(f, -f->lane_speed / f->per);
        if (!(f->lane_at++ & 0x1F)) lane_sends(f, dist);
        if (s_v->clip_done) f->lane = PE_G5_LANE_ARRIVES;
        break;
    }
    g_quakes(f);
}

/* Its mouth's bite, each frame: as it reaches, the body goes with it, and it lands within 1500 of her */
void pe_enemy_g5_lane_bite(Foe *f) {
    if (f->bite == PE_RE2_G5_REACHES) {
        double x;
        const int lean = (f->shaping.t0 - 0x100) >> 3;
        if (pe_enemy_g5_in_room(f, &x) && x + lean <= PE_G5_LANE_END) step_along(f, lean / f->per);
        f->reach_out = f->reach_out + 500 > 3700 ? 3700 : f->reach_out + 500;
        if (!f->blow_done && s_v->aya_hp > 0 && pe_enemy_g5_mouth_from_aya(f) < 1500) {
            f->blow_done = 1;
            f->own_blow = (PeBlow){0, f->habit->still.damage, f->habit->still.poison, 0, 0};
            f->blow = &f->own_blow;
            hit_with(f, 1);
            f->blow = NULL;
        }
    } else if (f->bite == PE_RE2_G5_DRAWS_BACK) f->reach_out = f->reach_out - 15 < 2200 ? 2200 : f->reach_out - 15;
    else if (f->bite == PE_RE2_G5_SHAKES && !f->cried) f->cried = 1, pe_enemy_g5_cry(f, 10);
}

/* ---- G's last form: its scenes (pe_enemy_scene_re2.h) ---- */

/* Esp_call: RE2's own blood at that place on its part, turned `dir`; a fleck where RE-Play's effects can't run */
void pe_enemy_g5_burst(void *ctx, uint32_t bit, int dir, unsigned part, const int16_t ofs[3]) {
    Foe *f = ctx;
    const PeRePlayApi *api = re_api();
    if (f != &s_foe[s_cur]) return;
    const double local[3] = {ofs[0] / f->per, ofs[1] / f->per, ofs[2] / f->per};
    double at[3];
    if (f->actor && api && api->struct_size >= offsetof(PeRePlayApi, battle_effect) + sizeof api->battle_effect &&
        api->battle_effect && !s_ctl->bone_point(s_cur, (int)part, local, at) &&
        !api->battle_effect(at[0], at[2], (f->actor->pos_y / 65536.0 - at[1]) * f->per, bit, dir & 0xFFF))
        return;
    bleed(f, 1);
}
/* a scene's shakes of the pad */
static void scene_shakes(int which) {
    const PeRePlayApi *api = re_api();
    int n = 0;
    const PeSceneShake *s = pe_g_scene_shakes(which, &n);
    if (!api || api->struct_size < offsetof(PeRePlayApi, battle_shake) + sizeof api->battle_shake || !api->battle_shake) return;
    for (int i = 0; i < n; i++) api->battle_shake(s[i].large, s[i].frames, s[i].from, s[i].to, s[i].delay);
}
/* The death it plays before it is beaten (EM28.C, EM34.C and EM36.C die00); NULL: only its clip. G's fourth form
 * upright changes instead, and a pack with a form to come goes on to that. */
static const PeStage *death_of(const Foe *f, int *n) {
    if (f->kind == 0x36) { *n = pe_g5_death_stages; return pe_g5_death; }
    if (f->slot < 0 && f->pack->next_form[0]) return NULL;
    if (f->kind == 0x28) { *n = pe_adult_g_death_stages; return pe_adult_g_death; }
    if (f->kind == 0x34 && f->habit != pe_enemy_habit_g4_upright()) { *n = pe_g4_death_stages; return pe_g4_death; }
    return NULL;
}

/* the scene's clips are all in its pack (the battle adds them from its moves) */
int pe_enemy_g5_can(const Foe *f, const PeStage *list, int n) {
    if (!list || !f->shape.on || f->per <= 0) return 0;
    for (int i = 0; i < n; i++)
        if ((list[i].clip && pack_anim(f->pack, list[i].clip) < 0) || (list[i].again_clip && pack_anim(f->pack, list[i].again_clip) < 0) ||
            (list[i].alt_clip && pack_anim(f->pack, list[i].alt_clip) < 0))
            return 0;
    return 1;
}
static unsigned g5_move_of(const Foe *f, const char *clip) {
    int n = 0;
    const PeG5SceneClip *c = pe_g_scene_clips(f->kind, &n);
    for (int i = 0; clip && i < n; i++) if (!strcmp(c[i].name, clip)) return c[i].move;
    return 0;
}

void pe_enemy_g5_begin(Foe *f, int scene) {
    f->g5 = scene, f->g5_at = 0, f->lane = PE_G5_LANE_NONE, f->state = ST_IDLE;
    pe_stage_begin(&f->g5_run);
    pe_mod_log(MOD_ID, "battle: %s %s", f->pack->name, scene == PE_G5_ENTERS ? "comes in" : scene == PE_G5_TAKES ? "takes Aya" : "dies");
}

/* A frame of the adult G's or the fourth form's death */
static void dying_stage(Foe *f, int mark) {
    const PeReShapeHost h = {f, arm_rnd, pe_enemy_g5_burst, NULL};
    const int frame = (int)s_v->frame;
    switch (mark) {
    case PE_ADULT_MARK_FALLS: pe_re2_shape_adult_g_falls(&f->shaping, &h, f->g5_at); return;
    case PE_ADULT_MARK_SWELLS:
        if (pe_re2_shape_adult_g_swells(&f->shape, &f->shaping, &h, frame)) pe_stage_next(&f->g5_run);
        break;
    case PE_ADULT_MARK_WOBBLES:
        pe_enemy_adult_g_births(f);
        if (pe_re2_shape_adult_g_wobbles(&f->shape, &f->shaping, &h)) pe_stage_next(&f->g5_run);
        break;
    case PE_G4_MARK_FALLS: pe_re2_shape_g4_falls(&f->shape, &f->shaping, &h, f->g5_at); break;
    case PE_G4_MARK_SWELLS:
        if (pe_re2_shape_g4_swells(&f->shape, &f->shaping, &h)) pe_stage_next(&f->g5_run);
        break;
    case PE_G4_MARK_STILL:
        s_ctl->set_frame(s_cur, s_v->frame);
        if (pe_re2_shape_g4_still(&f->shaping)) pe_stage_next(&f->g5_run);
        break;
    default: return;
    }
    if (f->kind == 0x34) {   /* its root's height is a share of its move's (Parts0_pos_y) */
        const int y = own_root_y(f, (unsigned)f->g5_move, f->g5_at % (f->pack->anim[f->anim].frames > 0 ? f->pack->anim[f->anim].frames : 1));
        s_ctl->set_lift(s_cur, (int)lround(-y * (f->shape.root_y - 0x1000) / 4096.0 / f->per));
    }
    pe_enemy_wear_shape(f, &f->shape);
}

/* A frame of the scene it plays: 1 while it goes on */
static int g5_stage(Foe *f, const PeStage *list, int n) {
    PeStageDo d;
    if (!pe_stage_step(list, n, &f->g5_run, s_v->clip_done, rnd(), &d)) return 0;
    const PeStage *st = d.stage;
    if (d.start) {
        restart(f, d.clip ? pack_anim(f->pack, d.clip) : f->pack->role[d.role], d.loop);
        f->g5_at = 0, f->g5_move = (int)g5_move_of(f, d.clip);
    } else f->g5_at++;
    if (st->hold) s_ctl->set_frame(s_cur, 0);
    if (st->mark == PE_G5_MARK_SLOW) s_ctl->set_frame(s_cur, f->g5_at / 2.0);   /* (JointMove every other frame) */
    if (st->travel) {                                                            /* Spd_get, Add_speedXZ */
        const int step = own_travel(f, (unsigned)f->g5_move, f->g5_at) - own_travel(f, (unsigned)f->g5_move, f->g5_at - 1);
        f->pace = step;
        step_along(f, step / f->per);
    }
    if (f->kind == 0x36) g_quakes(f);
    for (int c = 0; c < d.fired; c++) {
        const PeStageCue *q = d.cue[c];
        if (q->what == PE_CUE_SOUND) pe_enemy_g5_cry(f, q->value);
        if (q->what == PE_CUE_MOUTH) pe_re2_shape_g5_mouth(&f->shaping, q->value);
        if (q->what == PE_CUE_EYES) pe_re2_shape_g5_hold_eyes(&f->shaping);
        if (q->what == PE_CUE_SHAKE) scene_shakes(q->value);
    }
    if (f->kind != 0x36) { dying_stage(f, st->mark); return 1; }
    const PeReShapeHost h = {f, arm_rnd, pe_enemy_g5_burst, NULL};
    if (st->mark == PE_G5_MARK_BLEEDS) f->shaping.facing = (int16_t)f->facing, pe_re2_shape_g5_bleeds(&f->shaping, &h, f->g5_at);
    if (st->mark == PE_G5_MARK_SLOW || st->mark == PE_G5_MARK_SINK) pe_re2_shape_g5_darkens(&f->shape, &f->shaping);
    PeGArm *arm[PE_G_ARMS];                                /* and what it has its arms do */
    arms_of(f, arm);
    if (list == pe_g5_entrance) pe_g_arms_enter(arm, f->g5_run.at, f->g5_run.frame - 1);
    if (list == pe_g5_death && f->g5_run.at < 2) {         /* (its Move_cnt, once its clip has moved on) */
        const PeGArmHost h = arm_host(f);
        const int n = pe_g_arms_die(arm, f->g5_at + 1, &h);
        if (n >= 0) pe_mod_log(MOD_ID, "battle: arm %d of %s dies", n, f->pack->name);
    }
    int16_t *rise = &f->shape.weight[2][1];
    if (st->mark == PE_G5_MARK_RISE)   /* how far its root has gone since it started to come in */
        *rise = pe_re2_shape_g5_rise(own_root_y(f, (unsigned)f->g5_move, f->g5_at) - own_root_y(f, 1, 0)), pe_re_shape_move(&f->shape, 2);
    if (st->mark == PE_G5_MARK_FLAT) *rise = 0, pe_re_shape_move(&f->shape, 2);
    if (st->mark == PE_G5_MARK_SINK) {
        if (pe_re2_shape_g5_sink(&f->shape)) pe_stage_next(&f->g5_run);
        s_ctl->set_lift(s_cur, (int)lround(-pe_re2_shape_g5_sunk(&f->shape) / f->per));   /* its body goes down */
    }
    return 1;
}

/* The game's own mark on a foe that can't be aimed at (Battle_BuildTargetList) */
enum { NO_TARGET = 0x4000 };
static void aimable(Foe *f, int on) {
    if (!f->actor) return;
    BattleEntity *e = (BattleEntity *)f->actor;
    if (on) e->entityFlags &= ~NO_TARGET;
    else e->entityFlags |= NO_TARGET;
}

/* With nothing left to fight but a dying boss Aya's bar stays empty: a full one would only stop the fight on
 * the game's NO TARGET box. She can still walk. */
static void bar_waits(const Foe *dying) {
    Combatant *aya = g_PlayerEntity ? (Combatant *)g_PlayerEntity->state : NULL;
    for (int i = 0; i < FOES; i++)
        if (s_foe[i].used && &s_foe[i] != dying && s_foe[i].hp > 0 && s_foe[i].g5 != PE_G5_DIES) return;
    if (aya) aya->atb = 0;
}

/* Its scene for this frame: 1 while one has it (its own rules wait) */
/* Em36_die_wait: killed mid-move in the tunnel, it finishes the move first, bleeding */
static int finishes_first(Foe *f) {
    if (!f->g5_due || f->lane == PE_G5_LANE_NONE || f->g5 == PE_G5_DIES || f->g5 == PE_G5_GONE) return 0;
    const int lunges = f->lane == PE_G5_LANE_LUNGES || f->lane == PE_G5_LANE_REARS;
    if (!pe_g5_finishes_first(lunges, f->lane == PE_G5_LANE_BACKS_OFF, f->state == ST_STAGGER)) return 0;
    PeG5Burst b[PE_G5_BURSTS_MOST];
    const int n = pe_g5_dying_bursts(f->g5_waited++, b);
    const int16_t x = (int16_t)(0x80 - rnd() * 256), y = (int16_t)(0x80 - rnd() * 256), z = (int16_t)(0x80 - rnd() * 256);
    for (int i = 0; i < n; i++) {
        const int16_t ofs[3] = {(int16_t)(x + b[i].ofs[0]), (int16_t)(y + b[i].ofs[1]), z};
        const uint32_t bit = (rnd() < 0.5 ? 0x10000u : 0) | ((uint32_t)(rnd() * 256) << 2) + PE_G5_BURST;
        pe_enemy_g5_burst(f, bit, f->facing, (unsigned)b[i].part, ofs);
    }
    return 1;
}

int pe_enemy_g5_step(Foe *f) {
    if (f->g5_due && f->g5 != PE_G5_DIES && f->g5 != PE_G5_GONE && f->state != ST_LEAP && !finishes_first(f)) {   /* (a jump is finished first) */
        if (f->holding) pe_enemy_let_go(f);
        f->g5_due = 0, pe_enemy_g5_begin(f, PE_G5_DIES);
        aimable(f, 0);                                   /* no bullets wasted on it as it dies */
    }
    if (f->g5 == PE_G5_ENTERS && !g5_stage(f, pe_g5_entrance, pe_g5_entrance_stages)) {
        f->g5 = PE_G5_FIGHT, f->lane = PE_G5_LANE_ARRIVES;
        idle(f);
    }
    int n = 0;
    const PeStage *death = death_of(f, &n);
    if (f->g5 == PE_G5_DIES) bar_waits(f);
    if (f->g5 == PE_G5_DIES && !g5_stage(f, death, n)) {
        f->g5 = PE_G5_GONE;
        aimable(f, 1);                                   /* the game ends it as any other */
        leaves_for_scene();   /* its sunk pose holds for the fade */
    }
    return f->g5 != PE_G5_FIGHT;
}

/* Em36_mv00_br: Aya down within 6000 in front of it, up the tunnel (x past 9000), and it isn't dying */
int pe_enemy_g5_takes(const Foe *f) {
    double x;
    return f->used && f->kind == 0x36 && f->hp > 0 && !f->g5 && f->per > 0 && pe_enemy_g5_can(f, pe_g5_swallow, pe_g5_swallow_stages) &&
           pe_enemy_g5_in_room(f, &x) && x > 9000 && hypot(s_v->aya_x - f->x, s_v->aya_z - f->z) * f->per < 6000 &&
           abs(turn_diff(f->facing, dir_xz(f->x, f->z, s_v->aya_x, s_v->aya_z))) <= 128;
}

/* mv04: it takes her (pe_re_enemy_boss_kill_re2.c has them where their clips do) and chews, until its mouth is open less than 6000 */
int pe_enemy_g5_swallow(Foe *f) {
    if (f->g5 != PE_G5_TAKES) pe_enemy_g5_begin(f, PE_G5_TAKES), pe_enemy_takes_her(f);
    step_shape(f);
    if (!g5_stage(f, pe_g5_swallow, pe_g5_swallow_stages)) {
        if (f->shape.weight[2][0] < 6000) pe_re2_shape_g5_mouth(&f->shaping, PE_RE2_G5_MOUTH_SWAYS);
        pe_enemy_fin_set_over(1);
        return PE_CONTROL_DONE;
    }
    if (f->g5_run.at) return PE_CONTROL_DONE;
    pe_enemy_boss_goes(f, f->g5_at, 0);
    if (f->g5_at >= 16 && f->g5_at < 30)
        pe_enemy_foe_blood(f, (uint32_t)(((int)(rnd() * 256) & 1) << 16 | ((int)(rnd() * 256) * 8 + 0x17D0)), 4, 0);
    return PE_CONTROL_DONE;
}

/* A blow that would kill it plays its death instead, which leaves it alive until that is over */
int pe_enemy_g5_lives(Foe *f, int damage, int hp) {
    int n = 0;
    const PeStage *death = death_of(f, &n);
    if (f->g5 == PE_G5_GONE || !pe_enemy_g5_can(f, death, n)) return 0;
    if (damage >= hp) f->g5_due = 1;
    return 1;
}

/* Em37_mv03 and Em37_pldm01: she is turned to 0x280 or 0xD80 by the arm's side, and flies backward at 800 a frame and
 * 100 more down the room's x */
static void throw_her(Foe *f, const PeGArm *a, const int32_t at[3]) {
    const int turned = a->no < 2 ? 0x280 : 0xD80;
    const double t = turned * PE_PI / 2048;
    const int32_t ahead[3] = {at[0] + (int32_t)lround(cos(t) * 4096), at[1], at[2] - (int32_t)lround(sin(t) * 4096)};
    const int32_t flies[3] = {at[0] - (int32_t)lround(cos(t) * 4096 + 512), at[1], at[2] + (int32_t)lround(sin(t) * 4096)};
    double from[3], to[3], end[3];
    from_room(f, at, from), from_room(f, ahead, to), from_room(f, flies, end);
    f->throw_x = (end[0] - from[0]) * f->per / 4096, f->throw_z = (end[2] - from[2]) * f->per / 4096;
    if (g_PlayerEntity) g_PlayerEntity->rot_y = (short)(dir_xz(from[0], from[2], to[0], to[2]) & 0xFFF);
}

/* A frame of G's arm: its own rules (pe_enemy_arm_re2.h), on RE2's own moves. One on its own, on PE's Fights
 * page, which RE2 hasn't, waves about and sweeps when Aya is as near as its tip goes. */
void pe_enemy_g5_step_arm(Foe *f) {
    enum { TIP = 9366 };
    PeGArm *a = &f->limb;
    char why[120];
    const PeImpAnimation *moves = pe_re_clips(import_store(), "re2:enemy/em37/own", why, sizeof why);
    const Foe *g = f->parent >= 0 ? &s_foe[f->parent] : NULL;
    if (f->frames == 1) restart(f, f->pack->role[PE_ANIM_IDLE], 0);
    s_ctl->set_frame(s_cur, 0);                            /* its pose is its own (pose_arm) */
    if (g && g->g5 == PE_G5_DIES) f->g5 = PE_G5_DIES;            /* it dies with G: nothing left to fight */
    if (g) f->facing = g->facing, s_ctl->face(s_cur, f->facing);
    else if (f->slot >= 0) return;                         /* G hasn't placed it yet */
    else {
        const unsigned now = (unsigned)g_BattleFrameCounter;
        to_room(f, f->x, f->z, 0, a->pos);
        if (a->act == PE_G_ARM_IN) pe_g_arm_do(a, PE_G_ARM_WAVES, 0);
        if (a->act == PE_G_ARM_WAVES && a->step > 2) {
            turn_by(f, want_facing(), TURN_STEP);
            if (s_v->ready && s_v->aya_hp > 0 && s_v->aya_dist * f->per < TIP && pe_attack_ready(pe_enemy_pace(), now))
                pe_g_arm_do(a, PE_G_ARM_SWEEPS, 0), pe_attack_started(pe_enemy_pace(), now), s_ctl->spend_turn(s_cur);
        }
    }
    int32_t aya[3];
    to_room(f, s_v->aya_x, s_v->aya_z, 0, aya);
    const int pstate = pe_enemy_player_state();
    const PeGArmView v = {aya[0], aya[2], f->touched, pstate == PE_RE_PLAYER_STRUCK || pstate == PE_RE_PLAYER_HELD,
                          s_v->aya_hp > 0, !g || (g->hp > 0 && g->g5 != PE_G5_DIES)};
    const PeGArmHost h = arm_host(f);
    const int hit = pe_g_arm_step(a, moves, &v, &h);
    if (hit) {
        enum { FAR = 6000 };                               /* a sweep that meets her further out throws her */
        const int far = a->act == PE_G_ARM_SWEEPS && s_v->aya_dist * f->per > FAR;
        f->move = far ? PE_RE_BLOW_THROWN : a->act == PE_G_ARM_STABS && a->again ? PE_RE_BLOW_AGAIN : a->move;
        if (far) throw_her(f, a, aya);
        f->own_blow = (PeBlow){.move = f->move, .damage = hit};
        f->blow = &f->own_blow;
        hit_with(f, f->pack->attacks ? f->pack->attack[0].power : 1);
        f->blow = NULL;
    }
    double at[3];
    from_room(f, a->pos, at);
    go(at[0] - s_v->x, at[2] - s_v->z);
    f->lift = (int)lround(-at[1]);
    s_ctl->set_lift(s_cur, f->lift);
}
