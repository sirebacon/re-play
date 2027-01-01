/* The parts an enemy has lost, on it alone, and the loose ones in the air (enemy/pe_enemy_limbs_re2.h has
 * RE2's rules). The game keeps one model for all of a kind, so each body's own is put on only while it is drawn. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pe_re_enemy_limbs_re2.h"
#include "pe_enemy_limbs_re2.h"
#include "pe_enemy_stump_re2.h"
#include "pe_re_stage.h"
#include "pe_mod_api.h"
#include "re_play_api.h"

enum { LIMB_VERTICES = 1024, PIECES = 13 };
enum { BY_SHOT = 1, BY_HAND, BY_ACID, LEG_BY_ACID, LEG_BY_SHOT, HEAD_BURSTS, ARM_BLOWN, CROW_BURSTS, CROW_FALLS, PLANT_BREAKS, HEAD_KICKED };
typedef struct {
    int how, wait;                         /* BY_*, 0 with no piece; the frames until it comes off */
    PeRe2Loose loose;                      /* its state 0 until then */
    int heading;                           /* HEAD_BURSTS, CROW_*: the way it goes */
    uint32_t tint;                         /* HEAD_BURSTS: its colour as it bursts (PE_RE2_HEAD_*) */
    PeReScatter scatter;                   /* BURSTS: its faces as the room draws them apart, */
    uint32_t shown;                        /* the vsync they last were, 0 while drawn whole on the body */
} Piece;
typedef struct {
    int arm_life, lost;                    /* EM10.C D_life_c, and whether an arm is gone (its flags 0x20 and 0x40) */
    Piece piece[PIECES];
    unsigned stumps;                       /* PE_RE2_STUMP_*: the torn parts it wears */
    double hand[3], from_her[3];           /* HELD: its hand from its joint, and where she keeps that */
    int turned;                            /* each part moved from where its pose has it */
    struct { double m[3][3], at[3]; } by[PE_ENEMY_MAX_BONES];
    PeEnemyBone3 to[PE_ENEMY_MAX_BONES];
    int count;                             /* their corners as they stand now, for the model's own places */
    uint16_t index[LIMB_VERTICES];
    PeEnemyVertex at[LIMB_VERTICES];
} Limbs;
static Limbs s_limbs[PE_ENEMY_FOES];
/* The pack being drawn, its own mesh kept while it wears another */
static struct {
    PeEnemyPack *pack;
    PeEnemyVertex *vertex, *own_vertex;
    PeEnemyTriangle *triangle, *own_triangle;
    int own_vertices, own_triangles, vertex_room, triangle_room;
} s_worn;
enum { ZOMBIE = 0x10, ZOMBIES = 16 };
static struct { char source[128]; PeRe2Stumps mesh; } s_stumps[ZOMBIES];   /* each kind's, made as one comes in */

typedef PeEnemyBone3 Bone;
#define bone_now pe_enemy_limbs_bone
static const PeRePlayApi *re_api(void) { return pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION); }

static Limbs *limbs_of(const Foe *f) { return &s_limbs[f - pe_enemy_foes()]; }

static int list_scatters(PeReScatter *out, int most);
void pe_enemy_limbs_begin(const Foe *f) {
    Limbs *l = limbs_of(f);
    memset(l, 0, sizeof *l);
    pe_re_stage_scatters(list_scatters);
    l->arm_life = PE_RE2_ZOMBIE_ARM_LIFE;
}

/* ---- drawing ---- */

/* Each lost part shrinks into the joint where the limb came off */
static void fold(PeEnemyPack *p, uint32_t parts) {
    int32_t at[PE_ENEMY_MAX_BONES][3];
    int top[PE_ENEMY_MAX_BONES];
    for (int b = 0; b < p->bones; b++) {
        const PeEnemyBone *bone = &p->bone[b];
        const int gone = b < 32 && (parts >> b & 1);
        at[b][0] = bone->x, at[b][1] = bone->y, at[b][2] = bone->z;
        for (int c = 0; c < 3 && bone->parent >= 0; c++) at[b][c] += at[bone->parent][c];
        top[b] = !gone ? -1 : bone->parent >= 0 && top[bone->parent] >= 0 ? top[bone->parent] : b;
    }
    for (int i = 0; i < p->vertices; i++) {
        PeEnemyVertex *v = &p->vertex[i];
        if (v->bone >= p->bones || top[v->bone] < 0) continue;
        const int b = top[v->bone];
        *v = (PeEnemyVertex){(int16_t)at[b][0], (int16_t)at[b][1], (int16_t)at[b][2], (uint8_t)b, PE_ENEMY_NO_BONE};
    }
}

static void turn_corners(PeEnemyPack *p, const Limbs *l) {
    for (int i = 0; i < p->vertices; i++) {
        PeEnemyVertex *v = &p->vertex[i];
        if (v->bone >= p->bones) continue;
        const double own[3] = {v->x, v->y, v->z};
        int16_t *const out[3] = {&v->x, &v->y, &v->z};
        for (int r = 0; r < 3; r++) {
            const double q = l->by[v->bone].at[r] + l->by[v->bone].m[r][0] * own[0] + l->by[v->bone].m[r][1] * own[1] + l->by[v->bone].m[r][2] * own[2];
            *out[r] = (int16_t)lrint(q > 32767 ? 32767 : q < -32768 ? -32768 : q);
        }
    }
}

void pe_enemy_limbs_drawn(void) {
    PeEnemyPack *p = s_worn.pack;
    if (p) p->vertex = s_worn.own_vertex, p->triangle = s_worn.own_triangle, p->vertices = s_worn.own_vertices, p->triangles = s_worn.own_triangles;
    s_worn.pack = NULL;
}

static const PeRe2Stumps *stumps_of(const Foe *f) {
    const int k = f->kind - ZOMBIE;
    return k >= 0 && k < ZOMBIES && s_stumps[k].mesh.triangles && !strcmp(s_stumps[k].source, f->pack->source) ? &s_stumps[k].mesh : NULL;
}
void pe_enemy_limbs_ready(const Foe *f) {
    const int k = f->kind - ZOMBIE;
    if (k < 0 || k >= ZOMBIES || f->slot < 0 || !strcmp(s_stumps[k].source, f->pack->source)) return;
    const PeImpModel *model = pe_re_stage_enemy_model(f->kind);
    if (!model) return;
    pe_re2_stumps_free(&s_stumps[k].mesh);
    snprintf(s_stumps[k].source, sizeof s_stumps[k].source, "%s", f->pack->source);
    if (pe_re2_stumps_make(&s_stumps[k].mesh, f->pack, model)) pe_mod_log("pe_re_play", "battle: %s has no torn parts", f->pack->name);
}

static int room_for(int vertices, int triangles) {
    if (vertices > s_worn.vertex_room) {
        PeEnemyVertex *more = realloc(s_worn.vertex, (size_t)vertices * sizeof *more);
        if (!more) return 0;
        s_worn.vertex = more, s_worn.vertex_room = vertices;
    }
    if (triangles > s_worn.triangle_room) {
        PeEnemyTriangle *more = realloc(s_worn.triangle, (size_t)triangles * sizeof *more);
        if (!more) return 0;
        s_worn.triangle = more, s_worn.triangle_room = triangles;
    }
    return 1;
}

void pe_enemy_limbs_draw(const Foe *f, uint32_t unseen) {
    const Limbs *l = limbs_of(f);
    PeEnemyPack *p = (PeEnemyPack *)(uintptr_t)f->pack;
    pe_enemy_limbs_drawn();
    if (!p || p->bones > PE_ENEMY_MAX_BONES || (!f->dmg.hidden_parts && !unseen && !l->count && !l->stumps && !l->turned)) return;
    const PeRe2Stumps *torn = l->stumps ? stumps_of(f) : NULL;
    if (torn && (p->vertices + torn->vertices > PE_ENEMY_MAX_VERTICES || p->triangles + torn->triangles > PE_ENEMY_MAX_TRIANGLES)) torn = NULL;
    if (!room_for(p->vertices + (torn ? torn->vertices : 0), p->triangles + (torn ? torn->triangles : 0))) return;
    s_worn.pack = p, s_worn.own_vertex = p->vertex, s_worn.own_triangle = p->triangle;
    s_worn.own_vertices = p->vertices, s_worn.own_triangles = p->triangles;
    if (torn) {
        int vertices, triangles;
        pe_re2_stumps_wear(torn, p, l->stumps, s_worn.vertex, &vertices, s_worn.triangle, &triangles);
        p->triangle = s_worn.triangle, p->vertices = vertices, p->triangles = triangles;
    } else memcpy(s_worn.vertex, p->vertex, (size_t)p->vertices * sizeof *p->vertex);
    p->vertex = s_worn.vertex;
    fold(p, f->dmg.hidden_parts | unseen);
    if (l->turned && (f->used || pe_enemy_dying(f))) turn_corners(p, l);
    /* (one that plays its death itself holds the pose it was beaten in) */
    for (int i = 0; (f->used || pe_enemy_dying(f)) && i < l->count; i++)
        if (l->index[i] < p->vertices && !(p->vertex[l->index[i]].bone < 32 && (unseen >> p->vertex[l->index[i]].bone & 1))) p->vertex[l->index[i]] = l->at[i];
}

/* ---- the loose parts ---- */

/* How a part stands now, its step this frame counted in */
int bone_now(const Foe *f, int part, Bone *b) {
    static const double none[3] = {0, 0, 0};
    enum { ARM = 512 };
    const PeEnemyControlApi *ctl = pe_enemy_ctl();
    if (ctl->bone_point(pe_enemy_cur_index(), part, none, b->at)) return -1;
    for (int c = 0; c < 3; c++) {
        double local[3] = {0, 0, 0}, end[3];
        local[c] = ARM;
        if (ctl->bone_point(pe_enemy_cur_index(), part, local, end)) return -1;
        for (int r = 0; r < 3; r++) b->m[r][c] = (end[r] - b->at[r]) / ARM;
    }
    b->at[0] += f->go_x, b->at[2] += f->go_z;
    return 0;
}
static void to_local(const Bone *b, const double world[3], double out[3]) {
    for (int c = 0; c < 3; c++) {
        out[c] = 0;
        for (int r = 0; r < 3; r++) out[c] += b->m[r][c] * (world[r] - b->at[r]);
    }
}
static void to_world(const double at[3], const double m[3][3], const double local[3], double out[3]) {
    for (int r = 0; r < 3; r++) out[r] = at[r] + m[r][0] * local[0] + m[r][1] * local[1] + m[r][2] * local[2];
}
static double floor_of(const Foe *f) { return f->actor ? f->actor->pos_y / 65536.0 : 0; }
static void loose_at(const Foe *f, const PeRe2Loose *o, double out[3]) {
    out[0] = o->at[0] / f->per, out[1] = floor_of(f) + o->at[1] / f->per, out[2] = o->at[2] / f->per;
}
static void put_loose(const Foe *f, PeRe2Loose *o, const double at[3]) {
    o->at[0] = (int32_t)lround(at[0] * f->per), o->at[1] = (int32_t)lround((at[1] - floor_of(f)) * f->per);
    o->at[2] = (int32_t)lround(at[2] * f->per);
}

static void rest_of(const PeEnemyPack *p, int part, double out[3]) {
    out[0] = out[1] = out[2] = 0;
    for (int up = part; up >= 0; up = p->bone[up].parent) out[0] += p->bone[up].x, out[1] += p->bone[up].y, out[2] += p->bone[up].z;
}
/* Corner `i` at `w` in the field, as a place on the bone that carries it */
static void put_corner(Limbs *l, int i, const PeEnemyVertex *v, const Bone *now, const double w[3], const double rest[3]) {
    double q[3];
    to_local(now, w, q);
    for (int k = 0; k < 3; k++) {
        q[k] += rest[k];
        q[k] = q[k] > 32767 ? 32767 : q[k] < -32768 ? -32768 : q[k];
    }
    l->index[l->count] = (uint16_t)i;
    l->at[l->count++] = (PeEnemyVertex){(int16_t)lrint(q[0]), (int16_t)lrint(q[1]), (int16_t)lrint(q[2]), v->bone, PE_ENEMY_NO_BONE};
}

/* Its corners where the loose part is, as places on the bones that carry them */
static void place_loose(const Foe *f, Limbs *l, const PeRe2Loose *o) {
    const PeEnemyPack *p = f->pack;
    Bone now[3];
    double at[3], rest[3][3];
    const int first = o->part, n = o->last - first + 1;
    if (n < 1 || n > 3 || o->last >= p->bones) return;
    for (int b = 0; b < n; b++) {
        if (bone_now(f, first + b, &now[b])) return;
        rest_of(p, first + b, rest[b]);
    }
    loose_at(f, o, at);
    for (int i = 0; i < p->vertices && l->count < LIMB_VERTICES; i++) {
        const PeEnemyVertex *v = &p->vertex[i];
        const int b = (int)v->bone - first;
        if (b < 0 || b >= n) continue;
        const double own[3] = {v->x - rest[b][0], v->y - rest[b][1], v->z - rest[b][2]};
        double w[3], q[3];
        to_world(now[b].at, (const double (*)[3])now[b].m, own, w);
        to_local(&now[0], w, q);
        to_world(at, (const double (*)[3])o->m, q, w);
        put_corner(l, i, v, &now[b], w, rest[b]);
    }
}
void pe_enemy_limbs_put(const Foe *f, int part, const Bone *now, const Bone *to) {
    const PeEnemyPack *p = f->pack;
    Limbs *l = limbs_of(f);
    double rest[3];
    if (part < 0 || part >= p->bones) return;
    rest_of(p, part, rest);
    for (int i = 0; i < p->vertices && l->count < LIMB_VERTICES; i++) {
        const PeEnemyVertex *v = &p->vertex[i];
        if (v->bone != part) continue;
        const double own[3] = {v->x - rest[0], v->y - rest[1], v->z - rest[2]};
        double w[3];
        to_world(to->at, (const double (*)[3])to->m, own, w);
        put_corner(l, i, v, now, w, rest);
    }
}

/* What each corner moves by is kept in its part's own space, as the pack has it: torn parts and folded ones go along */
void pe_enemy_limbs_turn(const Foe *f, void (*turns)(void *ctx, int part, double on[3][3]), void *ctx, const double root[3]) {
    const PeEnemyPack *p = f->pack;
    Limbs *l = limbs_of(f);
    Bone now[PE_ENEMY_MAX_BONES], *const to = l->to;
    for (int b = 0; b < p->bones; b++) {
        const int up = p->bone[b].parent;
        double on[3][3], rest[3], out[3];
        if (up >= b || bone_now(f, b, &now[b])) return;
        to[b] = now[b];
        if (up < 0 && root) memcpy(to[b].at, root, sizeof to[b].at);
        if (up >= 0) {
            for (int r = 0; r < 3; r++)
                for (int c = 0; c < 3; c++)
                    on[r][c] = now[up].m[0][r] * now[b].m[0][c] + now[up].m[1][r] * now[b].m[1][c] + now[up].m[2][r] * now[b].m[2][c];
            double at[3];
            to_local(&now[up], now[b].at, at);
            to_world(to[up].at, (const double (*)[3])to[up].m, at, to[b].at);
        } else memcpy(on, now[b].m, sizeof on);
        turns(ctx, b, on);
        for (int r = 0; r < 3; r++)
            for (int c = 0; c < 3; c++)
                to[b].m[r][c] = up < 0 ? on[r][c] : to[up].m[r][0] * on[0][c] + to[up].m[r][1] * on[1][c] + to[up].m[r][2] * on[2][c];
        rest_of(p, b, rest);
        to_local(&now[b], to[b].at, out);
        for (int r = 0; r < 3; r++) {
            l->by[b].at[r] = rest[r] + out[r];
            for (int c = 0; c < 3; c++) {
                l->by[b].m[r][c] = now[b].m[0][r] * to[b].m[0][c] + now[b].m[1][r] * to[b].m[1][c] + now[b].m[2][r] * to[b].m[2][c];
                l->by[b].at[r] -= l->by[b].m[r][c] * rest[c];
            }
        }
    }
    l->turned = 1;
}
/* A part's own corners at `size` of theirs (4096ths) about its joint, what hangs on it staying where it is */
void pe_enemy_limbs_sized(const Foe *f, int part, const int size[3]) {
    Limbs *l = limbs_of(f);
    double rest[3];
    if (!l->turned || part < 0 || part >= f->pack->bones) return;
    rest_of(f->pack, part, rest);
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) {
            const double was = l->by[part].m[r][c], now = was * size[c] / 4096;
            l->by[part].m[r][c] = now, l->by[part].at[r] += (was - now) * rest[c];
        }
}
int pe_enemy_limbs_turned(const Foe *f, int part, Bone *b) {
    const Limbs *l = limbs_of(f);
    if (!l->turned) return bone_now(f, part, b);
    *b = l->to[part];
    return 0;
}

static int rnd256(void *ctx) { (void)ctx; return (int)(pe_enemy_rnd() * 256) & 0xFF; }
static void bleed_at(const Foe *f, const PeRe2Loose *o, uint32_t effect) {
    const PeRePlayApi *api = re_api();
    double at[3];
    loose_at(f, o, at);
    if (api && api->struct_size >= offsetof(PeRePlayApi, battle_effect) + sizeof api->battle_effect && api->battle_effect)
        api->battle_effect(at[0], at[2], (floor_of(f) - at[1]) * f->per, effect, rnd256(NULL) << 4);
}
static int walled(void *ctx, const int32_t at[3]) {
    const Foe *f = ctx;
    const PeRePlayApi *api = re_api();
    return api && api->struct_size >= offsetof(PeRePlayApi, battle_round_inside) + sizeof api->battle_round_inside &&
           api->battle_round_inside && api->battle_round_inside(at[0] / f->per, at[2] / f->per, -at[1], 100) == 1;
}

static void comes_off(const Foe *f, int how, int part, int last, int wait) {
    Limbs *l = limbs_of(f);
    int k = 0;
    while (k < PIECES - 1 && l->piece[k].how) k++;
    l->piece[k] = (Piece){how, wait, {.part = part, .last = last}};
}
static void loses_arm(Foe *f, int arm) {
    limbs_of(f)->lost = arm;
    f->dmg.limbs |= arm == PE_RE2_ZOMBIE_ARM_R ? PE_LIMB_ARM_R : PE_LIMB_ARM_L;
}
static const char *arm_name(int arm) { return arm == PE_RE2_ZOMBIE_ARM_R ? "right" : "left"; }

/* EM10.C Em10_Damage: a shot on a standing zombie's middle. The arm is off at once; the rest waits for its think. */
void pe_enemy_limbs_shot(Foe *f, int damage, int bearing) {
    Limbs *l = limbs_of(f);
    const int arm = pe_re2_arm_shot(&l->arm_life, l->lost, damage, bearing);
    if (!arm) return;
    loses_arm(f, arm), comes_off(f, BY_SHOT, arm + 1, arm + 2, 0);
    if (rnd256(NULL) & 1 && f->kind != 0x1E) l->stumps |= arm == PE_RE2_ZOMBIE_ARM_R ? PE_RE2_STUMP_ARM_R : PE_RE2_STUMP_ARM_L;
    pe_mod_log("pe_re_play", "battle: a shot takes %s's %s arm off", f->pack->name, arm_name(arm));
}

/* A wound kept while she was away (EM10.C keeps D_life_c's lost arm, flags 0x20/0x40, in the work for the visit) */
unsigned pe_enemy_limbs_kept(const Foe *f) {
    const Limbs *l = limbs_of(f);
    const int arm_hurt = PE_RE2_ZOMBIE_ARM_LIFE - l->arm_life;   /* 0 for arms as they came in */
    return (unsigned)(l->lost & 0xff) | (l->stumps & 0xffu) << 8 | (unsigned)(arm_hurt > 0 ? arm_hurt & 0xff : 0) << 16;
}
void pe_enemy_limbs_keep(Foe *f, unsigned kept) {
    Limbs *l = limbs_of(f);
    const int arm = (int)(kept & 0xff);
    if (arm == PE_RE2_ZOMBIE_ARM_R || arm == PE_RE2_ZOMBIE_ARM_L) l->lost = arm;
    l->stumps = kept >> 8 & 0xff;
    l->arm_life = PE_RE2_ZOMBIE_ARM_LIFE - (int)(kept >> 16 & 0xff);
}

/* EM10.C Em10_mv03: she tears one off as she breaks free */
void pe_enemy_limbs_break_free(Foe *f) {
    const int arm = pe_re2_arm_torn(limbs_of(f)->lost, rnd256, NULL);
    if (!arm) return;
    loses_arm(f, arm), comes_off(f, BY_HAND, arm, arm + 2, 0);
    pe_mod_log("pe_re_play", "battle: Aya tears %s's %s arm off", f->pack->name, arm_name(arm));
}

/* EM10.C Em10_dm01: acid eats through one, and its forearm and hand drop off, each on its own */
void pe_enemy_limbs_melt(Foe *f, int arm) {
    if (f->dmg.limbs & (arm == PE_RE2_ZOMBIE_ARM_R ? PE_LIMB_ARM_R : PE_LIMB_ARM_L)) return;
    loses_arm(f, arm);
    comes_off(f, BY_ACID, arm + 1, arm + 1, PE_RE2_MELTS), comes_off(f, BY_ACID, arm + 2, arm + 2, PE_RE2_MELTS);
    pe_mod_log("pe_re_play", "battle: acid eats through %s's %s arm", f->pack->name, arm_name(arm));
}

/* EM25_S0.C Em25_dm_H2SO4 (the lower half of the leg), Foot_break_set (both) */
void pe_enemy_limbs_spider(Foe *f, int leg, int acid) {
    const int part = 2 * leg + 3;
    if (!acid) comes_off(f, LEG_BY_SHOT, part, part, 0);
    comes_off(f, acid ? LEG_BY_ACID : LEG_BY_SHOT, part + 1, part + 1, 0);
    pe_mod_log("pe_re_play", "battle: %s takes %s's leg %d", acid ? "acid" : "a shot", f->pack->name, leg);
}

/* Em10_die02 and 03: its head bursts, going `heading`, in colour `tint`; one arm comes off whole, or both. What a lost
 * arm left goes too */
void pe_enemy_limbs_dies(Foe *f, int heading, uint32_t tint, int arm, int other) {
    if (!(f->dmg.limbs & PE_LIMB_HEAD)) {
        comes_off(f, HEAD_BURSTS, 8, 8, 0);
        for (int k = 0; k < PIECES; k++)
            if (limbs_of(f)->piece[k].how == HEAD_BURSTS) limbs_of(f)->piece[k].heading = heading, limbs_of(f)->piece[k].tint = tint;
        f->dmg.limbs |= PE_LIMB_HEAD;
    }
    if (arm) limbs_of(f)->stumps |= PE_RE2_STUMP_BODY;
    if (arm && f->dmg.limbs & PE_LIMB_ARM_L) f->dmg.hidden_parts |= 7u << PE_RE2_ZOMBIE_ARM_L;
    else if (arm) loses_arm(f, PE_RE2_ZOMBIE_ARM_L), comes_off(f, ARM_BLOWN, PE_RE2_ZOMBIE_ARM_L, PE_RE2_ZOMBIE_ARM_L + 2, 0);
    if (other && !(f->dmg.limbs & PE_LIMB_ARM_R))
        loses_arm(f, PE_RE2_ZOMBIE_ARM_R), comes_off(f, ARM_BLOWN, PE_RE2_ZOMBIE_ARM_R, PE_RE2_ZOMBIE_ARM_R + 2, 0);
}
/* Em10_mv03: the head of one on the floor, as she gets away from it: stamped on it bursts, kicked it comes off */
void pe_enemy_limbs_head_goes(Foe *f, int stamped) {
    if (f->dmg.limbs & PE_LIMB_HEAD) return;
    f->dmg.limbs |= PE_LIMB_HEAD;
    comes_off(f, stamped ? HEAD_BURSTS : HEAD_KICKED, 8, 8, 0);
    for (int k = 0; k < PIECES; k++)
        if (limbs_of(f)->piece[k].how == HEAD_BURSTS) limbs_of(f)->piece[k].heading = f->facing - 0x400, limbs_of(f)->piece[k].tint = PE_RE2_HEAD_DIE03;
}
int pe_enemy_limbs_head_rolls(const Foe *f) {
    for (int k = 0; k < PIECES; k++) if (limbs_of(f)->piece[k].how == HEAD_KICKED) return 1;
    return 0;
}
/* Em21_dm01: a crow comes apart, those parts in `burst` flying off along `heading` and the others falling */
void pe_enemy_limbs_crow(Foe *f, int parts, unsigned burst, int heading) {
    Limbs *l = limbs_of(f);
    for (int k = 0; k < parts && k < PIECES; k++)
        l->piece[k] = (Piece){burst >> k & 1 ? CROW_BURSTS : CROW_FALLS, 0, {.part = k, .last = k}, heading};
    pe_mod_log("pe_re_play", "battle: %s is blown apart", f->pack->name);
}
/* EM2E.C Break_parts */
void pe_enemy_limbs_breaks(Foe *f, int first, int last) {
    for (int part = first; part <= last; part++) comes_off(f, PLANT_BREAKS, part, part, 0);
}
int pe_enemy_limbs_flying(const Foe *f) {
    for (int k = 0; k < PIECES; k++) if (limbs_of(f)->piece[k].how) return 1;
    return 0;
}
/* Em10_die00: acid has eaten its head loose, 30 frames on */
void pe_enemy_limbs_head_melts(Foe *f) {
    if (f->dmg.limbs & PE_LIMB_HEAD) return;
    f->dmg.limbs |= PE_LIMB_HEAD, comes_off(f, BY_ACID, 8, 8, 30);
}

static void begin_loose(Foe *f, Limbs *l, Piece *p) {
    const int part = p->loose.part, last = p->loose.last, way = f->facing - 0x400;
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    Bone b, hand;
    if (part >= 0 && last < 32) f->dmg.hidden_parts |= ((2u << (last - part)) - 1) << part;
    if (bone_now(f, part, &b) || bone_now(f, last, &hand)) { p->how = 0; return; }
    const double (*m)[3] = (const double (*)[3])b.m;
    PeRe2Loose at = {0};
    put_loose(f, &at, b.at);
    switch (p->how) {
    case BY_SHOT:
        pe_enemy_foe_sound(f, 9);
        pe_re2_loose_shot(&p->loose, part - 1, way, m, at.at);
        pe_enemy_foe_blood(f, 0x1F40, part - 1, rnd256(NULL) << 4);
        bleed_at(f, &p->loose, 0x1B58);
        return;
    case BY_ACID: pe_re2_loose_melted(&p->loose, part, way, m, at.at); return;
    case LEG_BY_ACID: pe_re2_loose_spider(&p->loose, part, way, m, at.at); return;
    case LEG_BY_SHOT: pe_re2_loose_burst(&p->loose, part, way, m, at.at); return;
    case HEAD_BURSTS: pe_re2_loose_head(&p->loose, part, p->heading, p->tint, m, at.at); return;
    case HEAD_KICKED: pe_re2_loose_kicked(&p->loose, part, way, m, at.at); return;
    case PLANT_BREAKS: pe_re2_loose_plant(&p->loose, part, way, m, at.at); return;
    case ARM_BLOWN: pe_re2_loose_blown(&p->loose, part, way, m, at.at); return;
    case CROW_BURSTS: case CROW_FALLS:
        pe_re2_loose_crow(&p->loose, part, p->how == CROW_BURSTS, p->heading, m, at.at, rnd256, NULL);
        return;
    default: break;
    }
    /* Em10_ude_down: it hangs on her by its hand, half as far from her and 200 lower */
    pe_enemy_foe_sound(f, 9);
    pe_re2_loose_torn(&p->loose, part, m, at.at);
    to_local(&b, hand.at, l->hand);
    l->from_her[0] = (hand.at[0] - v->aya_x) / 2, l->from_her[2] = (hand.at[2] - v->aya_z) / 2;
    l->from_her[1] = hand.at[1] + 200 / f->per;
    if (hypot(l->from_her[0], l->from_her[2]) * f->per > 800) p->loose.hold = 0;
}

static void step_held(Foe *f, const Limbs *l, PeRe2Loose *o) {
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    if (o->hold-- <= 0) {
        pe_re2_loose_drop(o, pe_enemy_her_way() - 0x400);
        return;
    }
    const double to[3] = {v->aya_x + l->from_her[0], l->from_her[1], v->aya_z + l->from_her[2]}, none[3] = {0, 0, 0};
    double off[3], at[3];
    to_world(none, (const double (*)[3])o->m, l->hand, off);
    for (int k = 0; k < 3; k++) at[k] = to[k] - off[k];
    put_loose(f, o, at);
    const double a = ((rnd256(NULL) & 15) * (o->hold & 1 ? -1 : 1) - 8) * 3.14159265358979323846 / 2048;
    for (int r = 0; r < 3; r++) {   /* it twitches about its length */
        const double x = o->m[r][0], y = o->m[r][1];
        o->m[r][0] = x * cos(a) + y * sin(a), o->m[r][1] = y * cos(a) - x * sin(a);
    }
    if (o->hold & 3) return;
    bleed_at(f, o, (uint32_t)((rnd256(NULL) & 1) << 16 | (rnd256(NULL) + 0xC18)));
    pe_enemy_foe_blood(f, (uint32_t)(rnd256(NULL) & 1) | 0xC18, o->part, 0);
}

/* A bursting part's faces, drawn apart by the room from its kind's model there (the pack keeps no normals), while the
 * part itself stays folded away on the body. 0 when the room has no such model, and it flies whole */
static int scatters(const Foe *f, Piece *p) {
    const PeRe2Loose *o = &p->loose;
    const PeEnemyPack *pack = f->pack;
    const PeImpModel *model = pe_re_stage_enemy_model(f->kind);
    const double k = pack->source_scale * pe_re_stage_scale();   /* the model's units to the pack's, to the fight's room */
    double host[3];
    p->shown = 0;
    if (o->state != PE_RE2_LOOSE_BURSTS || o->part != o->last || !model || model->bones != (uint32_t)pack->bones ||
        (uint32_t)o->part >= model->parts || k <= 0)
        return 0;
    loose_at(f, o, host);
    if (pe_re_stage_battle_place(host, p->scatter.at)) return 0;
    p->scatter.kind = (uint8_t)f->kind, p->scatter.part = (uint8_t)o->part, p->scatter.push = pe_re2_loose_push(o);
    for (int c = 0; c < 3; c++) p->scatter.rgb[c] = (uint8_t)(o->rgb >> 8 * c);
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) p->scatter.m[r][c] = o->m[r][c] * k;
    p->shown = (uint32_t)Psyz_VideoVSync(-1);
    if (!p->shown) p->shown = 1;
    return 1;
}
/* The room asks for them as it draws: of foes still stepped */
static int list_scatters(PeReScatter *out, int most) {
    const uint32_t now = (uint32_t)Psyz_VideoVSync(-1);
    int n = 0;
    for (int i = 0; i < PE_ENEMY_FOES; i++)
        for (int k = 0; k < PIECES && n < most; k++) {
            const Piece *p = &s_limbs[i].piece[k];
            if (p->how && p->shown && p->loose.state == PE_RE2_LOOSE_BURSTS && now - p->shown <= 8) out[n++] = p->scatter;
        }
    return n;
}

/* A frame, once the enemy stands where it is drawn */
void pe_enemy_limbs_step(Foe *f) {
    Limbs *l = limbs_of(f);
    l->count = l->turned = 0;
    if (f->per <= 0) return;
    for (int k = 0; k < PIECES; k++) {
        Piece *p = &l->piece[k];
        PeRe2Loose *o = &p->loose;
        if (!p->how || (!o->state && p->wait-- > 0)) continue;
        if (!o->state) begin_loose(f, l, p);
        else if (o->state == PE_RE2_LOOSE_HELD) step_held(f, l, o);
        if (o->state == PE_RE2_LOOSE_FALLS || o->state == PE_RE2_LOOSE_BURSTS) {
            const int falls = o->state == PE_RE2_LOOSE_FALLS, goes = pe_re2_loose_fall(o, 0, walled, f);
            if (falls && goes != 1) bleed_at(f, o, 2000);
            if (!goes) p->how = 0;
        }
        if (o->state == PE_RE2_LOOSE_ROLLS) {               /* Em10_Kubigoro: blood wherever it strikes, its sound 7 on the floor */
            const int goes = pe_re2_loose_fall(o, 0, walled, f);
            if (goes != 1) bleed_at(f, o, 1000);
            if (!goes || goes == 2) pe_enemy_foe_sound(f, 7);
            if (!goes) p->how = 0;
        }
        if (p->how && o->state && !scatters(f, p)) place_loose(f, l, o);
    }
    pe_enemy_halves_place(f), pe_enemy_death_place(f), pe_enemy_climb_place(f), pe_enemy_crow_place(f), pe_enemy_moth_place(f);
    pe_enemy_flinch_place(f), pe_enemy_flower_place(f), pe_enemy_ivy_place(f), pe_enemy_hits_place(f);
}
