/* What a hit leaves on RE2's enemies for some frames, in PE's battles: the rules are enemy/pe_enemy_hits_re2.h and
 * pe_enemy_adult_arm_re2.h; here the effects go to the room's pool and the parts to where they are drawn. */
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "pe_re_enemy_internal.h"
#include "pe_re_enemy_limbs_re2.h"
#include "pe_enemy_hits_re2.h"
#include "pe_enemy_adult_arm_re2.h"
#include "pe_enemy_burn_re2.h"
#include "pe_mod_api.h"
#include "re_play_api.h"

enum { ALLIGATOR = 0x23, ADULT_G = 0x28, G4 = 0x34, MOTH = 0x3A, BITE_TAKES = 60 };
typedef struct {
    PeRe2Hits hits;
    PeRe2Wings wings;
    int lights, burns_away;        /* the moth: a flame round has it, and burns its wings off, once it is down */
    uint32_t wing_parts;
    PeRe2Arm arm;
    int poses;                     /* its arm still moves with its clip */
    double shoulder[3];
    PeEnemyBone3 as[PE_RE2_ADULT_ARM_PARTS];   /* each segment's turn, and its joint on the one before */
} Hits;
static Hits s_hits[PE_ENEMY_FOES];
static Hits *hits_of(const Foe *f) { return &s_hits[f - pe_enemy_foes()]; }
#define HAS(api, member) ((api) && (api)->struct_size >= offsetof(PeRePlayApi, member) + sizeof (api)->member && (api)->member)
static const PeRePlayApi *re_api(void) { return pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION); }

static int turn_of(double x, double z) { return (int)lround(-atan2(z, x) * 2048 / PE_ENEMY_PI) & 0xFFF; }
static double floor_of(const Foe *f) { return f->actor ? f->actor->pos_y / 65536.0 : 0; }

static int roll(void *ctx) { (void)ctx; return (int)(pe_enemy_rnd() * 256) & 0xFF; }
static int has(void *ctx, unsigned part) { return !(((const Foe *)ctx)->dmg.hidden_parts >> part & 1); }
static void by(void *ctx, uint32_t effect, int dir, unsigned part, int from, const int ofs[3]) {
    const Foe *f = ctx;
    const PeRePlayApi *api = re_api();
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    PeEnemyBone3 b;
    if (!HAS(api, battle_effect) || (from != PE_RE2_BY_FEET && pe_enemy_limbs_bone(f, (int)part, &b))) return;
    const double x = from == PE_RE2_BY_PART ? b.at[0] : v->x, z = from == PE_RE2_BY_PART ? b.at[2] : v->z;
    const double up = from == PE_RE2_BY_FEET ? 0 : (floor_of(f) - b.at[1]) * f->per;
    api->battle_effect(x + ofs[0] / f->per, z + ofs[2] / f->per, up - ofs[1], effect, dir & 0xFFF);
}
static void her(void *ctx, uint32_t effect, int dir, const int ofs[3]) {
    const Foe *f = ctx;
    const PeRePlayApi *api = re_api();
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    if (HAS(api, battle_effect)) api->battle_effect(v->aya_x + ofs[0] / f->per, v->aya_z + ofs[2] / f->per, -ofs[1], effect, dir & 0xFFF);
}
/* RE2's held button is the burst she is firing: her modes 6 to 11, a round and its recoil at each of three heights */
static int she_fires(void) {
    const BattleEntity *her = (const BattleEntity *)g_PlayerEntity;
    return her && her->actionMode >= 6 && her->actionMode <= 11;
}
static PeRe2HitHost host_of(Foe *f) {
    return (PeRe2HitHost){f, roll, has, pe_enemy_g5_burst, by, her, .facing = f->facing - 0x400, .fires = she_fires(),
                          .along = g_PlayerEntity && ((g_PlayerEntity->rot_y + 0x800 - f->facing + 0x400) & 0xFFF) < 0x800};   /* (hers is 0 at -z, a foe's at +z) */
}

void pe_enemy_hits_begin(Foe *f) { memset(hits_of(f), 0, sizeof(Hits)); }

unsigned pe_enemy_hits_hurt(Foe *f) {
    Hits *h = hits_of(f);
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    const PeRe2HitHost host = host_of(f);
    const int weapon = pe_enemy_weapon_on(f), dead = f->hp <= 0 || pe_enemy_climb_dying(f);
    if (f->per <= 0) return 0;
    if (f->kind == MOTH && !dead && !pe_enemy_moth_away(f) && !(f->dmg.limbs & PE_LIMB_WINGS)) pe_re2_wings_hit(&h->wings, weapon);
    return pe_re2_hit(&h->hits, f->kind, weapon, dead, turn_of(v->aya_x - v->x, v->aya_z - v->z), &host);
}

void pe_enemy_hits_flinched(Foe *f) {
    pe_re2_hits_flinched(&hits_of(f)->hits, abs(pe_enemy_cur_view()->aya_bearing) < 0x400 ? PE_RE2_FLINCH_FRONT : PE_RE2_FLINCH_BEHIND);
}

void pe_enemy_hits_landed(Foe *f, int damage) {
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    if (f->kind == ALLIGATOR && damage == BITE_TAKES) pe_re2_hits_bite(&hits_of(f)->hits, turn_of(v->x - v->aya_x, v->z - v->aya_z));
    /* EM34.C Em34_Tume_color: the claw that struck her is bloody from then on, its right (move 3) or its left */
    if (f->kind == G4 && f->habit != pe_enemy_habit_g4_upright() && f->shape.on && (f->move == 3 || f->move == 4))
        f->shape.stained |= 1u << (f->move == 3 ? 19 : 14);
}

/* ---- the moth ---- */

void pe_enemy_hits_wings(Foe *f, int how, int gone, uint32_t parts) {
    Hits *h = hits_of(f);
    const PeRe2HitHost host = host_of(f);
    if (how == PE_RE2_BURN_FLAMES && !gone) { pe_re2_wings_touched(&h->wings, f->facing - 0x400, &host); return; }
    if (how != PE_RE2_BURN_ROUND && !gone) return;
    h->lights = 1;
    if (gone) h->burns_away = 1, h->wing_parts = parts, f->dmg.hidden_parts &= ~parts;   /* there until they have shrunk */
}
static void wings_step(Foe *f, Hits *h, const PeRe2HitHost *host) {
    const int facing = f->facing - 0x400;
    if (h->lights && pe_enemy_moth_away(f)) pe_re2_wings_falling(facing, host);
    else if (h->lights) pe_re2_wings_burn(&h->wings, h->burns_away), h->lights = 0;
    if (pe_re2_wings_step(&h->wings, facing, host)) f->dmg.hidden_parts |= h->wing_parts, h->burns_away = 0;
}
/* Wing_set: turned about x alone, in place of what its clip has */
static void wing_turns(void *ctx, int part, double on[3][3]) {
    const PeRe2Wings *w = ctx;
    if (part < PE_RE2_WINGS || part >= PE_RE2_WINGS + PE_RE2_WING_PARTS) return;
    const double a = (part < PE_RE2_WINGS + 2 ? -w->angle : w->angle) * PE_ENEMY_PI / 2048;
    const double turned[3][3] = {{1, 0, 0}, {0, cos(a), -sin(a)}, {0, sin(a), cos(a)}};
    memcpy(on, turned, sizeof turned);
}
static void wings_place(Foe *f, PeRe2Wings *w) {
    if (!w->angle || pe_enemy_moth_away(f) || f->pack->bones < PE_RE2_WINGS + PE_RE2_WING_PARTS) return;
    pe_enemy_limbs_turn(f, wing_turns, w, NULL);
    const int size[3] = {w->size, w->size, w->size};
    for (int i = 0; w->size && i < PE_RE2_WING_PARTS; i++) pe_enemy_limbs_sized(f, PE_RE2_WINGS + i, size);
}

/* ---- the adult G's arm ---- */

static int arm_poses(const Foe *f, PeEnemyBone3 as[PE_RE2_ADULT_ARM_PARTS], double joint[3]) {
    PeEnemyBone3 b[PE_RE2_ADULT_ARM_PARTS];
    for (int i = 0; i < PE_RE2_ADULT_ARM_PARTS; i++) if (pe_enemy_limbs_bone(f, PE_RE2_ADULT_ARM + i, &b[i])) return 0;
    if (joint) memcpy(joint, b[0].at, sizeof b[0].at);
    for (int i = 0; i < PE_RE2_ADULT_ARM_PARTS; i++) {
        as[i] = b[i];
        for (int c = 0; c < 3; c++) {
            as[i].at[c] = 0;
            for (int r = 0; i && r < 3; r++) as[i].at[c] += b[i - 1].m[r][c] * (b[i].at[r] - b[i - 1].at[r]);
        }
    }
    return 1;
}
/* Em28_dm00's moves: 2 as it comes off, 9 while G holds the wound, 11 as the next may grow */
void pe_enemy_hits_arm(Foe *f, int move) {
    Hits *h = hits_of(f);
    if (move == 2 && f->pack->bones >= PE_RE2_ADULT_ARM + PE_RE2_ADULT_ARM_PARTS && arm_poses(f, h->as, h->shoulder))
        pe_re2_arm_drops(&h->arm), h->poses = 1;
    else if (move == 9) h->poses = 0;
    else if (move == 11) pe_re2_arm_due(&h->arm);
}
/* Where each segment is drawn, and its axes */
static void arm_at(const Foe *f, const Hits *h, const PeEnemyBone3 as[PE_RE2_ADULT_ARM_PARTS], const double joint[3],
                   PeEnemyBone3 to[PE_RE2_ADULT_ARM_PARTS]) {
    const PeRe2Arm *a = &h->arm;
    const int grows = a->stage == PE_RE2_ARM_GROWS, flat = a->stage == PE_RE2_ARM_MELTS || a->stage == PE_RE2_ARM_FADES;
    for (int i = 0; i < PE_RE2_ADULT_ARM_PARTS; i++) {
        for (int r = 0; r < 3; r++) {
            to[i].at[r] = i ? to[i - 1].at[r] : joint[r] + (r == 1 && !grows ? a->down / f->per : 0);
            for (int c = 0; i && c < 3; c++) to[i].at[r] += as[i - 1].m[r][c] * as[i].at[c] * (grows ? a->size[i - 1][c] / 4096.0 : 1);
        }
    }
    for (int i = 0; i < PE_RE2_ADULT_ARM_PARTS; i++)
        for (int r = 0; r < 3; r++)
            for (int c = 0; c < 3; c++)
                to[i].m[r][c] = a->stage == PE_RE2_ARM_GONE ? 0 : as[i].m[r][c] * (grows ? a->size[i][c] : flat ? a->size[i][r] : 4096) / 4096.0;
}
static void arm_now(const Foe *f, Hits *h, PeEnemyBone3 to[PE_RE2_ADULT_ARM_PARTS]) {
    PeEnemyBone3 live[PE_RE2_ADULT_ARM_PARTS];
    double joint[3];
    const int ok = arm_poses(f, live, joint);
    if (ok && h->arm.stage != PE_RE2_ARM_GROWS && h->poses) memcpy(h->as, live, sizeof live);
    if (ok && h->arm.stage == PE_RE2_ARM_GROWS) arm_at(f, h, live, joint, to);
    else arm_at(f, h, h->as, h->shoulder, to);
}
static void arm_bleeds(void *ctx, uint32_t effect, int turn, int segment, const int16_t ofs[3]) {
    Foe *f = ctx;
    Hits *h = hits_of(f);
    const PeRePlayApi *api = re_api();
    const int dir = f->facing - 0x400 + turn;
    if (segment < 0) { pe_enemy_g5_burst(f, effect, dir, PE_RE2_ADULT_ARM, ofs); return; }
    PeEnemyBone3 to[PE_RE2_ADULT_ARM_PARTS];
    arm_now(f, h, to);
    double at[3];
    for (int r = 0; r < 3; r++) {
        at[r] = to[segment].at[r];
        for (int c = 0; c < 3; c++) at[r] += to[segment].m[r][c] * ofs[c] / f->per;
    }
    if (HAS(api, battle_effect)) api->battle_effect(at[0], at[2], (floor_of(f) - at[1]) * f->per, effect, dir & 0xFFF);
}
static void arm_step(Foe *f, Hits *h) {
    enum { ARM = (1 << PE_RE2_ADULT_ARM_PARTS) - 1 };
    const uint32_t arm = (uint32_t)ARM << PE_RE2_ADULT_ARM;
    if (h->arm.stage == PE_RE2_ARM_ON || f->hp <= 0) return;   /* (Em28_Die: what there is of it stays as it is) */
    pe_re2_arm_step(&h->arm, (int)lround((floor_of(f) - h->shoulder[1]) * f->per), roll, arm_bleeds, f);
    f->shape.tinted = h->arm.stage ? f->shape.tinted | arm : f->shape.tinted & ~arm;
    f->shape.faint = h->arm.stage == PE_RE2_ARM_FADES ? arm : 0;
    if (h->arm.stage) f->shape.on = 1;
    for (int i = 0; i < PE_RE2_ADULT_ARM_PARTS; i++) memcpy(f->shape.rgb[PE_RE2_ADULT_ARM + i], h->arm.rgb, 3);
}
static void arm_place(const Foe *f, Hits *h) {
    PeEnemyBone3 now, to[PE_RE2_ADULT_ARM_PARTS];
    if (h->arm.stage == PE_RE2_ARM_ON) return;
    arm_now(f, h, to);
    for (int i = 0; i < PE_RE2_ADULT_ARM_PARTS; i++)
        if (!pe_enemy_limbs_bone(f, PE_RE2_ADULT_ARM + i, &now)) pe_enemy_limbs_put(f, PE_RE2_ADULT_ARM + i, &now, &to[i]);
}

/* ---- each frame ---- */

void pe_enemy_hits_step(Foe *f) {
    Hits *h = hits_of(f);
    const PeRe2HitHost host = host_of(f);
    const PeRePlayApi *api = re_api();
    if (f->per <= 0) return;
    pe_re2_hits_step(&h->hits, f->kind, &host);
    if (f->kind == MOTH) wings_step(f, h, &host);
    if (f->kind == ADULT_G) arm_step(f, h);
    if (f->holding && f->kind >= 0x10 && f->kind <= 0x1F && HAS(api, battle_water))
        pe_re2_hold_splashes(f->hold_frame, api->battle_water(f->x, f->z), f->facing - 0x400, &host);
}
void pe_enemy_hits_place(Foe *f) {
    Hits *h = hits_of(f);
    if (f->kind == MOTH) wings_place(f, &h->wings);
    if (f->kind == ADULT_G) arm_place(f, h);
}
int pe_enemy_hits_grey(const Foe *f, uint8_t rgb[3]) {
    const uint8_t grey = hits_of(f)->hits.grey;
    memset(rgb, grey, 3);
    return grey != 0;
}
