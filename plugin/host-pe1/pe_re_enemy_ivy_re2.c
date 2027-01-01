/* The plant in a fight, and the tentacles on it there and in the room (enemy/pe_enemy_ivy_re2.h has RE2's rules). A pack
 * keeps its moves in one clip, "plant" (PeReBattleClip.then); the tentacles are the room's own model of them, drawn on
 * its parts by the stage. Its facing is its front's: as it turns itself about that goes round, and its reversed moves,
 * which stand the other way, are turned round with it as it joins. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "pe_re_enemy_internal.h"
#include "pe_re_enemy_limbs_re2.h"
#include "pe_enemy_ivy_re2.h"
#include "pe_enemy_limbs_re2.h"
#include "pe_re_stage.h"
#include "pe_re_aya_head.h"
#include "pe_mod_api.h"
#include "re_play_api.h"

#define HAS(api, member) ((api) && (api)->struct_size >= offsetof(PeRePlayApi, member) + sizeof (api)->member && (api)->member)
#define CLIP "plant"
enum { IVY = 0x2E, POISON_IVY = 0x39, VINE = 0x2F, SPIT = 0x1D000C00, BITES = 0x1D030C00, THREE_ARMS = 0x10 };
enum { DIES = 12, DIES_SOUND = 67, DROOPS_AT = 70, HEAD_OFF = 26, NECK_BLEEDS = 32, DRIPS = 69, CATCHES = 8, HOLDS_HER = 1, BITES_HEAD = PE_RE2_IVY_KILLS, SPITS_AT = 16, SPAT_AT = 36, FADED = 60, STEPS_MOST = 4 };

typedef struct {
    int on;
    PeRe2Ivy p;
    double was[2];
    int seen, move, frame;
    int spit;                                  /* its Poison_type */
    int doomed, dead, weapon, near;            /* its last hit: by what, and from the nearest column; frames of its death */
    double angle[PE_ENEMY_MAX_BONES][3];       /* its pose as last shown, before its neck's own turn */
    int posed;
    int pulls, kills, held, since;                    /* taking her head: begun, from a hold, and at which of her frames */
    double base[2];                            /* what her clip's travel is laid from */
    PeEnemyBone3 bone[PE_ENEMY_MAX_BONES];     /* and where that put its parts */
    int placed;
    PeRe2IvyScorch scorch;                     /* fire and sparks on it */
    uintptr_t own[2][2];                       /* its triangles in each of the two frames: the first and last */
} Plant;
static Plant s_plant[PE_ENEMY_FOES];
static Plant *plant_of(const Foe *f) { return &s_plant[f - pe_enemy_foes()]; }

/* what hit it last, RE2's numbers */
enum { BY_GRENADE = 9, BY_FIRE, BY_ACID, BY_SPARK = 14, BY_FLAMES = 16, BY_ROCKET, BY_GATLING = 19 };
enum { DRIP = 0x1D1000, DROP = 0x50800, NECK_BLOOD = 0x40F1400 };       /* EM2E.C blood_id_tbl's 4, 5 and 8 */
enum { ARM_BLOOD = 0x111000, ARM_SMOKE = 0x40F0C00 };       /* EM2F.C blood_id_tbl's first and third */

typedef struct {
    int n, dead, fades;
    PeRe2Loose off[PE_RE2_TENTACLES][PE_RE2_TENTACLE_PARTS];
    PeRe2Tentacle arm[PE_RE2_TENTACLES];
    PeReGrown grown[PE_RE2_TENTACLES];
    uint32_t stepped;                          /* in the room: the vblank its last frame was on */
    uint32_t shown;                            /* in a fight: the vblank its body was last drawn on */
} Arms;
static Arms s_arms[PE_RE_ENEMIES_MAX];

static const PeRePlayApi *re_api(void) { return pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION); }
static int rnd256(void *ctx) { (void)ctx; return (int)(pe_enemy_rnd() * 256) & 0xFF; }
static int off(int turn) { return ((turn + 0x800) & 0xFFF) - 0x800; }
static int dir_of(double x, double z) { return (int)lrint(atan2(-z, x) * 2048 / PE_ENEMY_PI) & 0xFFF; }   /* RE2's: 0 to +x */
static int body_dir(const Foe *f) { return (f->facing - 0x400 + (plant_of(f)->p.back ? 0x800 : 0)) & 0xFFF; }

static int frames_of(int move, void *ctx) {
    const PeImpMove *m = pe_enemy_source_move(ctx, 1, move);
    return m ? (int)m->frames : 0;
}
static const int16_t *speed_of(int move, void *ctx) {
    const PeImpMove *m = pe_enemy_source_move(ctx, 1, move);
    return m ? m->speed : NULL;
}
static int sway_of(int move, int frame, void *ctx) {
    const Foe *f = ctx;
    const PeImpMove *m = pe_enemy_source_move(f, 1, move);
    return m && frame < (int)m->frames ? m->data[(size_t)frame * (3 + 3 * (size_t)f->pack->bones) + 3 + 3 * PE_RE2_IVY_NECK + 1] : 0;
}

/* ---- its tentacles ---- */

static int arm_frames(int move, void *ctx) {
    const PeImpAnimation *a = ctx;
    return a && move < (int)a->moves ? (int)a->move[move].frames : 1;
}
static void grow(unsigned slot) {
    Arms *g = &s_arms[slot];
    const PeReEnemyPlacement *e = pe_enemy_placement((int)slot);
    memset(g, 0, sizeof *g);
    g->n = pe_re2_tentacles_grow(g->arm, e && e->behaviour & THREE_ARMS, rnd256, NULL);
}
static void tell(Arms *g, int what, int side) {
    for (int i = 0; i < g->n; i++) pe_re2_tentacle_told(&g->arm[i], what, side);
}
/* One stands on its part of the plant, turned off its body and leaning (On_Ivyparts; Set_dir, Set_dirz) */
static void stands(PeReGrown *o, const PeRe2Tentacle *t, const double at[3], int body, const PeImpAnimation *moves) {
    const double y = (body + t->dir) * PE_ENEMY_PI / 2048, z = t->tilt * PE_ENEMY_PI / 2048;
    const double m[3][3] = {{cos(y) * cos(z), -cos(y) * sin(z), sin(y)}, {sin(z), cos(z), 0}, {-sin(y) * cos(z), sin(y) * sin(z), cos(y)}};
    o->kind = VINE;
    memcpy(o->at, at, sizeof o->at), memcpy(o->m, m, sizeof o->m);
    o->size = t->size / 4096.0;
    o->tinted = t->rgb[0] != 0x80 || t->rgb[1] != 0x80 || t->rgb[2] != 0x80;
    memcpy(o->rgb, t->rgb, sizeof o->rgb);
    if (!moves || t->move >= (int)moves->moves || !moves->move[t->move].frames) return;
    const PeImpMove *mv = &moves->move[t->move];
    const int frame = t->frame < (int)mv->frames ? t->frame : (int)mv->frames - 1;
    const int16_t *a = mv->data + (size_t)frame * (3 + 3 * (size_t)moves->bones) + 3;
    for (unsigned b = 0; b < PE_RE_GROWN_PARTS && b < moves->bones; b++)
        for (int k = 0; k < 3; k++) o->angle[b][k] = a[3 * b + (unsigned)k];
}
/* J_seq: what is left of the pose before is taken from it, the short way round */
static void eases(PeReGrown *o, const PeReGrown *was, int kept) {
    for (int b = 0; kept > 0 && b < PE_RE_GROWN_PARTS; b++)
        for (int k = 0; k < 3; k++) o->angle[b][k] = (int16_t)((o->angle[b][k] + (off(was->angle[b][k] - o->angle[b][k]) * kept >> 12)) & 0xFFF);
}
/* Its parts come off it, each on its own, from where they are drawn; a frame of those that have */
static void arm_parts(Arms *g, int i, int heading, double floor) {
    PeReGrown *o = &g->grown[i];
    const PeRe2Tentacle *t = &g->arm[i];
    const double size = o->size > 0 ? o->size : 1;
    if (t->apart) {
        double at[PE_RE_GROWN_PARTS][3], m[PE_RE_GROWN_PARTS][3][3];
        const int n = pe_re_stage_grown_pose(o, at, m);
        for (int b = 0; b < n && b < PE_RE2_TENTACLE_PARTS; b++) {
            const int32_t from[3] = {(int32_t)lround(at[b][0]), (int32_t)lround(at[b][1]), (int32_t)lround(at[b][2])};
            for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) m[b][r][c] /= size;
            if (t->apart == PE_RE2_TENTACLE_FLIES) pe_re2_loose_tentacle(&g->off[i][b], b, heading, (const double (*)[3])m[b], from);
            else pe_re2_loose_melted(&g->off[i][b], b, heading, (const double (*)[3])m[b], from);
            o->loose |= (uint8_t)(1u << b);
        }
    }
    for (int b = 0; b < PE_RE2_TENTACLE_PARTS; b++) {
        PeRe2Loose *l = &g->off[i][b];
        if (!(o->loose >> b & 1) || o->gone >> b & 1) continue;
        if (!pe_re2_loose_fall(l, (int32_t)lround(floor), NULL, NULL)) { o->gone |= (uint8_t)(1u << b); continue; }
        for (int r = 0; r < 3; r++) {
            o->off[b].at[r] = l->at[r];
            for (int c = 0; c < 3; c++) o->off[b].m[r][c] = l->m[r][c] * size;
        }
    }
}
/* A frame of one: `at` its foot, `her` Aya, in the room. 1 while it would hit who is near it */
static int arm_steps(Arms *g, int i, const double at[3], const double *her, int body, double floor, int *sounds) {
    PeRe2Tentacle *t = &g->arm[i];
    const PeImpAnimation *moves = pe_re_stage_enemy_moves(VINE);
    double joint[PE_RE_GROWN_PARTS][3];
    const PeReGrown was = g->grown[i];
    const int to = her ? dir_of(her[0] - at[0], her[2] - at[2]) : body, parts = pe_re_stage_grown_joints(&was, joint);
    const PeRe2TentacleView v = {.body = body, .bearing = off(to - body), .own_bearing = off(to - body - t->dir),
                                 .below = parts > 2 && joint[2][1] >= floor, .dist = her ? hypot(her[0] - at[0], her[2] - at[2]) : 1e9, .fades = g->fades,
                                 .frames = arm_frames, .ctx = (void *)(uintptr_t)moves};
    int lands;
    pe_re2_tentacle_step(t, &v, &lands, sounds, rnd256, NULL);
    stands(&g->grown[i], t, at, body, moves);
    eases(&g->grown[i], &was, pe_re2_tentacle_eases(t));
    arm_parts(g, i, body + t->dir, floor);
    return lands;
}

/* Set_blood, on part `part` of a tentacle */
static void arm_bleeds(const PeReGrown *o, int part, uint32_t what, int dir, double floor) {
    const PeRePlayApi *api = re_api();
    double joint[PE_RE_GROWN_PARTS][3], x, z;
    if (part >= pe_re_stage_grown_joints(o, joint) || !HAS(api, battle_effect) ||
        pe_re_stage_battle_point(0, joint[part][0], joint[part][2], &x, &z)) return;
    api->battle_effect(x, z, floor - joint[part][1], what, dir & 0xFFF);
}

static void arms_fight(Foe *f, Plant *k) {
    if (f->slot < 0 || f->slot >= PE_RE_ENEMIES_MAX || !k->placed) return;
    Arms *g = &s_arms[f->slot];
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    const PeRePlayApi *api = re_api();
    const double ground = f->actor ? f->actor->pos_y / 65536.0 : 0;
    double her[3], foot[3];
    if (pe_re_stage_battle_place((double[3]){v->aya_x, ground, v->aya_z}, her)) return;
    for (int i = 0; i < g->n; i++) {
        const int part = g->arm[i].part;
        int sounds;
        if (part >= f->pack->bones || pe_re_stage_battle_place(k->bone[part].at, foot)) continue;
        const int begins = !g->arm[i].step ? g->arm[i].does : -1;
        const int lands = arm_steps(g, i, foot, her, body_dir(f), her[1], &sounds), heading = body_dir(f) + g->arm[i].dir;
        if (begins == PE_RE2_ARMS_MELT) arm_bleeds(&g->grown[i], 0, ARM_SMOKE, heading, her[1]);
        for (int b = 0; begins == PE_RE2_ARMS_CUT && b < PE_RE2_TENTACLE_PARTS; b++) arm_bleeds(&g->grown[i], b, ARM_BLOOD, heading, her[1]);
        if (begins == PE_RE2_ARMS_MELT || begins == PE_RE2_ARMS_CUT)
            pe_mod_log(PE_ENEMY_MOD_ID, "battle: a tentacle of %s %s", f->pack->name, begins == PE_RE2_ARMS_MELT ? "melts" : "is blown off");
        if (sounds && HAS(api, battle_sound)) api->battle_sound(VINE, 5);
        if (!lands || (k->doomed && g->arm[i].does != PE_RE2_ARMS_LAST) || v->aya_hp <= 0 || f->holding || (pe_enemy_at_partner() ? !pe_enemy_partner_open(pe_enemy_cur_index()) :
                                                                    pe_enemy_player_state() != PE_RE_PLAYER_FREE)) continue;
        double joint[PE_RE_GROWN_PARTS][3];
        const int n = pe_re_stage_grown_joints(&g->grown[i], joint);
        for (int b = 1; b < 3 && b < n; b++) {
            if (hypot(joint[b][0] - her[0], joint[b][2] - her[2]) >= PE_RE2_TENTACLE_REACH) continue;
            f->move = 4;
            if (!pe_enemy_land(f, PE_RE2_TENTACLE_DAMAGE, 1, 1)) break;       /* (Pl_life_down 1: never her last) */
            pe_re2_tentacle_hit(&g->arm[i]);
            if (HAS(api, battle_sound)) api->battle_sound(VINE, 0);
            pe_mod_log(PE_ENEMY_MOD_ID, "battle: a tentacle of %s%s hits", k->doomed ? "the dead " : "", f->pack->name);
            break;
        }
    }
}

/* Its body is being drawn, alive or beaten, by the fight */
void pe_enemy_ivy_drawn(const Foe *f) {
    if (plant_of(f)->on && f->slot >= 0) s_arms[f->slot].shown = (uint32_t)Psyz_VideoVSync(-1);
    if (plant_of(f)->on && f->shape.on) pe_enemy_tint_finds(f);
}
void pe_enemy_ivy_drew(const Foe *f, int slot, const uintptr_t own[2]) { memcpy(plant_of(f)->own[slot & 1], own, sizeof plant_of(f)->own[0]); }
const uintptr_t *pe_enemy_ivy_triangles(const Foe *f, int slot) { return plant_of(f)->on ? plant_of(f)->own[slot & 1] : NULL; }
/* A tentacle's parts cut off it burst apart as they fly (EM2F.C Em2f_dmg_cut's PARTS_BE_BOMB): the room draws their
 * faces apart, not the tentacle. Those it now leaves out */
static PeReScatter s_scatters[PE_RE_SCATTERS_MAX];
static int s_scatter_count;
static uint8_t scatter(const PeReGrown *o, const PeRe2Loose off[PE_RE2_TENTACLE_PARTS]) {
    uint8_t out = 0;
    for (int b = 0; b < PE_RE2_TENTACLE_PARTS && b < PE_RE_GROWN_PARTS && s_scatter_count < PE_RE_SCATTERS_MAX; b++) {
        const PeRe2Loose *l = &off[b];
        if (!(o->loose >> b & 1) || o->gone >> b & 1 || l->state != PE_RE2_LOOSE_BURSTS || !l->frame) continue;
        PeReScatter *sc = &s_scatters[s_scatter_count++];
        sc->kind = o->kind, sc->part = (uint8_t)b, sc->push = pe_re2_loose_push(l);
        for (int c = 0; c < 3; c++) sc->rgb[c] = (uint8_t)(l->rgb >> 8 * c);
        memcpy(sc->at, o->off[b].at, sizeof sc->at), memcpy(sc->m, o->off[b].m, sizeof sc->m);
        out |= (uint8_t)(1u << b);
    }
    return out;
}
/* The stage draws the room, or the fight in it: the tentacles of all the plants there. Those of one that isn't fighting
 * go on by themselves */
static int list_arms(PeReGrown *out, int most) {
    const uint32_t now = (uint32_t)Psyz_VideoVSync(-1);
    int n = 0;
    s_scatter_count = 0;
    for (unsigned slot = 0; slot < PE_RE_ENEMIES_MAX; slot++) {
        Arms *g = &s_arms[slot];
        PeReDrawnBody body;
        const int fighting = g->shown && pe_in_battle() && now - g->shown <= 8;
        if (!fighting) {
            if (!pe_re_stage_drawn_body(slot, &body)) continue;
            if (body.kind != IVY && body.kind != POISON_IVY) { g->n = 0; continue; }
            if (!g->n) grow(slot);
            const int lies = body.move == DIES || body.move == DIES + PE_RE2_IVY_MOVES;
            if (g->dead && !lies && !pe_in_battle()) grow(slot);              /* another one, in another room */
            tell(g, lies || g->dead ? PE_RE2_ARMS_DROOP : body.move == 1 || body.move == 14 ? PE_RE2_ARMS_IDLE : PE_RE2_ARMS_NOTHING, PE_RE2_ARMS_BOTH);
            int steps = (int)(now - g->stepped) / 2;
            if (steps < 0 || steps > STEPS_MOST || !g->stepped) steps = 1;
            if (steps) g->stepped = now;
            for (int i = 0; i < g->n; i++) {
                double r[3][3], at[3];
                if (!pe_re_stage_drawn_part(slot, (unsigned)g->arm[i].part, r, at)) continue;
                int sounds;
                for (int s = 0; s < steps; s++) arm_steps(g, i, at, NULL, body.dir, body.floor, &sounds);
                if (!steps) memcpy(g->grown[i].at, at, sizeof at);
            }
            if (body.unseen) continue;
        }
        for (int i = 0; i < g->n && n < most; i++)
            if (g->grown[i].kind) out[n] = g->grown[i], out[n].plain = (uint8_t)fighting, out[n++].gone |= scatter(&g->grown[i], g->off[i]);
    }
    return n;
}
/* The stage asks for these once it has drawn the tentacles (list_arms): those flying apart as they were listed */
static int list_scatters(PeReScatter *out, int most) {
    const int n = s_scatter_count < most ? s_scatter_count : most;
    memcpy(out, s_scatters, (size_t)n * sizeof *out);
    s_scatter_count = 0;
    return n;
}

/* ---- the plant ---- */

/* What a hit draws on it: what follows a part is the game's to keep there, the rest starts where that part is */
static void draws(Foe *f, const PeRe2IvyMarks *m) {
    const PeRePlayApi *api = re_api();
    const int to_her = pe_enemy_cur_view()->aya_bearing;
    for (int i = 0; i < m->n; i++) {
        if (!m->mark[i].follows) pe_enemy_foe_blood(f, m->mark[i].effect, m->mark[i].part, to_her);
        else if (HAS(api, battle_effect_on))
            api->battle_effect_on((uint8_t)f->slot, m->mark[i].part, m->mark[i].effect, (f->facing - 0x400 + to_her) & 0xFFF);
    }
}
static void scorches(Foe *f, Plant *k) {
    const PeRe2IvyMarks m = pe_re2_ivy_scorches(&k->scorch, rnd256, NULL);
    draws(f, &m);
}

int pe_enemy_ivy_is(const Foe *f) { return plant_of(f)->on; }
int pe_enemy_ivy_dying(const Foe *f) { return plant_of(f)->on && plant_of(f)->doomed; }

/* Its reversed moves, turned round and put where the turn leaves them */
static void turn_reversed(const Foe *f) {
    const size_t words = 3 + 3 * (size_t)f->pack->bones;
    const PeEnemyAnim *to = &f->pack->anim[pe_enemy_find_anim(f->pack, CLIP)];
    const PeImpMove *first = pe_enemy_source_move(f, 1, 0);
    const int about = to->data[4] - first->data[4];
    for (int move = PE_RE2_IVY_MOVES; move < 2 * PE_RE2_IVY_MOVES; move++) {
        const PeImpMove *m = pe_enemy_source_move(f, 1, move);
        const int from = pe_enemy_joined_from(f, CLIP, 1, move);
        for (unsigned i = 0; m && from >= 0 && i < m->frames && from + (int)i < to->frames; i++) {
            const int16_t *a = m->data + i * words;
            int16_t *b = to->data + ((size_t)from + i) * words;
            b[0] = (int16_t)-lround(a[0] * f->pack->source_scale), b[2] = (int16_t)-lround(a[2] * f->pack->source_scale);
            b[3] = (int16_t)(-a[3] & 0xFFF), b[4] = (int16_t)((a[4] + 0x800 + about) & 0xFFF), b[5] = a[5];
        }
    }
}

void pe_enemy_ivy_begin(Foe *f) {
    Plant *k = plant_of(f);
    memset(k, 0, sizeof *k);
    if ((f->kind != IVY && f->kind != POISON_IVY) || f->slot < 0 || f->slot >= PE_RE_ENEMIES_MAX || f->per <= 0 || f->pack->source_scale <= 0 ||
        f->pack->bones < 26) return;
    static const uint8_t k_needs[] = {0, 1, 2, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 19, 20, 21, 22, 24, 25};
    for (unsigned i = 0; i < sizeof k_needs; i++)
        if (!pe_enemy_joined_has(f, CLIP, 1, k_needs[i])) return;
    k->on = 1;
    pe_re2_ivy_begin(&k->p);
    turn_reversed(f);
    pe_re_stage_grows(list_arms), pe_re_stage_scatters(list_scatters);
    if (!s_arms[f->slot].n || s_arms[f->slot].dead) grow((unsigned)f->slot);
}

static void shows(Foe *f, Plant *k, int move, int frame) {
    k->move = move, k->frame = frame;
    pe_enemy_joined_show(f, CLIP, 1, move, frame);
    /* Em_seq_sound: what its sequence marks */
    const int plain = move % PE_RE2_IVY_MOVES;
    if (plain == 1 && (frame == 0 || frame == 75)) pe_enemy_foe_sound(f, 9);
    if (plain == 2 && frame == 54) pe_enemy_foe_sound(f, 6);
    if (plain == DIES && frame == DIES_SOUND) pe_enemy_foe_sound(f, 8);
}

/* Ck_schit_parts: an arm of its in the scenery */
static int walled(const Foe *f, const Plant *k) {
    static const uint8_t k_part[] = {0x11, 0x17};
    const PeRePlayApi *api = re_api();
    const double ground = f->actor ? f->actor->pos_y / 65536.0 : 0;
    for (int i = 0; k->placed && HAS(api, battle_round_inside) && i < 2; i++) {
        const double *at = k->bone[k_part[i]].at;
        if (api->battle_round_inside(at[0], at[2], (ground - at[1]) * f->per, 0x28) == 1) return 1;
    }
    return 0;
}
static int another_strikes(const Foe *f) {
    for (int i = 0; i < PE_ENEMY_FOES; i++) {
        const Foe *o = &pe_enemy_foes()[i];
        if (o != f && o->used && s_plant[i].on && !s_plant[i].doomed && s_plant[i].p.does == PE_RE2_IVY_STRIKES) return 1;
    }
    return 0;
}
static PeRe2IvyView looks(Foe *f, Plant *k, int way, int may) {
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    const int partner = pe_enemy_at_partner(), state = pe_enemy_player_state();
    double flower[2] = {f->x, f->z};
    if (k->placed) flower[0] = k->bone[PE_RE2_IVY_FLOWER].at[0], flower[1] = k->bone[PE_RE2_IVY_FLOWER].at[2];
    const double x = v->aya_x - flower[0], z = v->aya_z - flower[1];
    const int moved = !k->seen || hypot(f->x - k->was[0], f->z - k->was[1]) * f->per > 0.5;
    k->seen = 1, k->was[0] = f->x, k->was[1] = f->z;
    return (PeRe2IvyView){
        .dist = v->aya_dist * f->per, .bearing = v->aya_bearing, .way = way, .alive = v->aya_hp > 0,
        .open = partner ? pe_enemy_partner_open(pe_enemy_cur_index()) : state == PE_RE_PLAYER_FREE,
        .down = !partner && state == PE_RE_PLAYER_STRUCK, .may = may, .others = pe_enemy_grab_busy(f) || another_strikes(f),
        .flower_dist = partner ? 1e9 : hypot(x, z) * f->per, .flower_bearing = off(dir_of(x, z) + 0x400 - f->facing),
        .moved = moved, .walled = k->p.does == PE_RE2_IVY_STRIKES && walled(f, k), .frames = frames_of, .speed = speed_of, .sway = sway_of, .ctx = f};
}

/* Arm_hit_ck */
static int arms_reach(const Foe *f, const Plant *k) {
    static const struct { uint8_t part; short within; } k_arm[] = {{0x15, 1000}, {0x17, 800}, {0xF, 1000}, {0x11, 800}};
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    for (unsigned i = 0; k->placed && i < sizeof k_arm / sizeof *k_arm; i++)
        if (hypot(k->bone[k_arm[i].part].at[0] - v->aya_x, k->bone[k_arm[i].part].at[2] - v->aya_z) * f->per < k_arm[i].within) return 1;
    return 0;
}

static void spits(Foe *f, Plant *k) {
    const PeRePlayApi *api = re_api();
    const double *at = k->bone[PE_RE2_IVY_FLOWER].at, ground = f->actor ? f->actor->pos_y / 65536.0 : 0;
    const int way = f->facing - 0x400 + k->p.neck + sway_of(k->move, k->frame, f);
    if (k->placed && HAS(api, battle_spit))
        api->battle_spit((uint8_t)f->slot, at[0], at[2], (ground - at[1]) * f->per, SPIT | (uint32_t)(k->spit + (f->kind == POISON_IVY ? 8 : 0)) << 16,
                         way & 0xFFF);
    pe_enemy_foe_sound(f, 3);
    pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s spits (%.0f off)", f->pack->name, pe_enemy_cur_view()->aya_dist * f->per);
}
/* The spit reaches her (ESP_R.C Esp_29), whatever the plant does by then */
void pe_enemy_ivy_spat(Foe *f, int may) {
    const PeRePlayApi *api = re_api();
    int life = 0, poison = 0;
    if (!plant_of(f)->on || !HAS(api, battle_spat) || api->battle_spat((uint8_t)f->slot, may, &life, &poison) != 1) return;
    const int at_partner = pe_enemy_at_partner();
    f->move = 0;
    pe_enemy_turns_to(0), pe_enemy_poison(f, life, poison), pe_enemy_turns_to(at_partner);
}

/* It has gone through itself: its front, and what its pose is eased from, are the other way round */
static void faces_about(Plant *k) {
    k->angle[0][0] = -k->angle[0][0], k->angle[0][1] += 0x800;
}
static void goes(Foe *f, Plant *k, const PeRe2IvyStep *s) {
    if (s->turn == 0x800) faces_about(k);
    if (s->turn) pe_enemy_face(f, (f->facing + s->turn) & 0xFFF);
    if (s->go) pe_enemy_step_along(f, s->go / f->per);
    shows(f, k, s->move, s->frame);
    if (s->cries) pe_enemy_foe_sound(f, s->cries);
    tell(&s_arms[f->slot], s->arms, s->side);
}

/* A frame of it. 1 as an attack of its begins */
int pe_enemy_ivy_step(Foe *f, int way, int may) {
    Plant *k = plant_of(f);
    const PeRe2IvyView see = looks(f, k, way, may);
    const int was = k->p.does;
    k->pulls = k->kills = 0;                               /* (she lives, or has been brought back) */
    PeRe2IvyStep s;
    pe_re2_ivy_step(&k->p, &see, &s, rnd256, NULL);
    const int does = k->p.does;
    f->attack = 0, f->blow = NULL, f->move = -1;
    f->state = does == PE_RE2_IVY_REVERSES ? ST_ABOUT : does == PE_RE2_IVY_SPITS && was == PE_RE2_IVY_SPITS ? ST_STILL : ST_WALK;
    goes(f, k, &s), scorches(f, k);
    if (does != was && does == PE_RE2_IVY_REVERSES) pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s turns itself about", f->pack->name);
    if (does != was && does == PE_RE2_IVY_STRIKES) pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s strikes (%.0f off)", f->pack->name, see.dist);
    if (s.catches) {
        if (pe_enemy_grabs(f)) return 1;
        k->p.does = PE_RE2_IVY_WALKS, k->p.begun = 0, k->p.no_catch = 30;
        return 0;
    }
    if (does == PE_RE2_IVY_SPITS && was != does) f->blow_done = 0, k->spit = s.spit_again;
    if (s.spits) {
        if (!f->blow_done) {
            if (pe_enemy_flower_spits(f, s.frame == SPITS_AT)) f->blow_done = 1, spits(f, k);
        } else if (pe_enemy_flower_spat(f, s.frame >= SPAT_AT)) pe_re2_ivy_spat(&k->p, rnd256, NULL), f->state = ST_WALK;
    }
    if (s.hits && see.open && see.alive && arms_reach(f, k)) {
        f->move = 2;
        if (pe_enemy_land(f, 15, 0, 1)) k->p.hit = 1, pe_enemy_foe_sound(f, 1);
    }
    return does != was && (does == PE_RE2_IVY_STRIKES || does == PE_RE2_IVY_SPITS);
}

/* She is in its arms, or was until this frame */
void pe_enemy_ivy_holds(Foe *f) {
    Plant *k = plant_of(f);
    if (!k->on) return;
    if (!f->holding) { pe_re2_ivy_lets_go(&k->p); return; }
    const PeRe2IvyView see = looks(f, k, 0, 0);
    PeRe2IvyStep s;
    pe_re2_ivy_holds(&k->p, &see, &s, f->hold_frame);
    goes(f, k, &s), scorches(f, k);
    pe_enemy_ctl()->hold(pe_enemy_cur_index(), pe_re2_ivy_held_at(f->hold_frame, f->hold_from) / f->per);
    const PeRePlayApi *api = re_api();
    if (!pe_re2_ivy_puffs(f->hold_frame) || !k->placed || !HAS(api, battle_effect)) return;
    const PeEnemyBone3 *b = &k->bone[PE_RE2_IVY_FLOWER];
    const double by[3] = {200 / f->per, -450 / f->per, 0}, ground = f->actor ? f->actor->pos_y / 65536.0 : 0;
    double at[3];
    for (int r = 0; r < 3; r++) at[r] = b->at[r] + b->m[r][0] * by[0] + b->m[r][1] * by[1];
    api->battle_effect(at[0], at[2], (ground - at[1]) * f->per, BITES, (f->facing - 0x400) & 0xFFF);
}

/* Hit, and still alive. (em2e_dmg_tbl: a heavy one makes it reel, any other only its tentacles) */
void pe_enemy_ivy_hurt(Foe *f) {
    Plant *k = plant_of(f);
    if (!k->on || k->doomed) return;
    const int weapon = pe_enemy_weapon_on(f);
    const PeRe2IvyMarks m = pe_re2_ivy_marked(&k->scorch, weapon, 0, rnd256, NULL);
    draws(f, &m);
    if (pe_re2_ivy_heavy(weapon)) {
        if (f->holding) pe_enemy_let_go(f);
        pe_re2_ivy_reels(&k->p, pe_enemy_cur_view()->aya_bearing);
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s reels", f->pack->name);
        return;
    }
    if (weapon != 16) pe_enemy_foe_sound(f, 2);
    Arms *g = &s_arms[f->slot];
    if (weapon == BY_ACID) {                                  /* Em2e_dmg_H2SO4: on one of them */
        const int one = rnd256(NULL) & 3;
        if (one < g->n) pe_re2_tentacle_told(&g->arm[one], PE_RE2_ARMS_MELT, PE_RE2_ARMS_BOTH);
    } else if (!f->holding) tell(g, PE_RE2_ARMS_HURT, PE_RE2_ARMS_BOTH);
}

/* ---- its death, which it plays itself ---- */

int pe_enemy_ivy_lives(Foe *f, int damage, int hp) {
    Plant *k = plant_of(f);
    if (!k->on || k->doomed) return k->on;
    if (damage < hp) return 0;
    const FieldActor *aya = g_PlayerEntity;
    k->doomed = 1, k->weapon = pe_enemy_weapon_on(f);
    k->near = aya && pe_re2_shot_column(hypot(aya->pos_x / 65536.0 - f->x, aya->pos_z / 65536.0 - f->z) * f->per) == 0;
    return 1;
}

/* Poly_rgb of its parts from `first` to `last` */
static void paints(Foe *f, int first, int last, int r, int g, int b) {
    f->shape.on = 1;
    for (int i = first; i <= last && i < f->pack->bones && i < PE_RE_SHAPE_PARTS; i++) {
        f->shape.tinted |= 1u << i;
        f->shape.rgb[i][0] = (uint8_t)r, f->shape.rgb[i][1] = (uint8_t)g, f->shape.rgb[i][2] = (uint8_t)b;
    }
}
/* A broken part, dark green */
static void breaks_off(Foe *f, int first, int last) {
    paints(f, first, last, 0x10, 0x40, 0x10);
    pe_enemy_limbs_breaks(f, first, last);
}
/* Em2e_Die_ftl, Em2e_Die_gnml, func_801042AC: what the hit blows off it. (She aims level: Damage_no % 3 is 0) */
static void breaks(Foe *f, const Plant *k) {
    enum { ARM = 6, ARM_END = 9 };
    const int w = k->weapon, grenade = w == BY_GRENADE || w == BY_ROCKET || w == BY_GATLING;
    if (!grenade && (w < 5 || w > 8)) return;
    if (grenade || k->near || w == 6 || w == 8) breaks_off(f, ARM, ARM_END - 1);
    if (w != BY_ROCKET && w != BY_GATLING) return;
    const int leg = rnd256(NULL) & 1 ? 14 : 20;
    breaks_off(f, leg, leg + 5);
    pe_enemy_foe_blood(f, PE_RE2_IVY_BLEEDS, leg, pe_enemy_cur_view()->aya_bearing);
}
/* Fire_die_ck: fire/flamethrower death check */
static int burns(int weapon) { return weapon == BY_FIRE || weapon == BY_FLAMES; }
/* What that death does to its colours and to its tentacles (Em2e_Die, Em2e_Dead, Em2e_Die_nml00, Em2e_Die_nml10,
 * Em2e_Die_fire, Em2e_Die_H2SO4, Em2e_Die_spark, Em2e_Die_gnml00, Em2e_Pl_die00, Em2e_Pl_to_die, func_801042AC) */
static void dies_of(Foe *f, const Plant *k, Arms *g) {
    const int w = k->weapon, all = PE_RE2_ARMS_BOTH, last = f->pack->bones - 1;
    if (burns(w)) paints(f, 0, last, 0x80, 0x80, 0x80);
    if (w == BY_ACID) paints(f, 0, last, 0x5F, 0x2F, 0x3F), tell(g, PE_RE2_ARMS_MELT, all);
    if (w == BY_SPARK) paints(f, 0, last, 0x3F, 0x3F, 0x3F);
    if (burns(w) || w == BY_SPARK) g->fades = 1, tell(g, PE_RE2_ARMS_DARKEN, all);
    if (w == BY_GRENADE) pe_re2_tentacle_told(&g->arm[rnd256(NULL) % 3], PE_RE2_ARMS_CUT, all);
    if (w == BY_ROCKET || w == BY_GATLING) tell(g, PE_RE2_ARMS_CUT, all);
}
/* It lies there with a tentacle that can still lash: while others fight on, or she stands by it */
static int still_lashes(const Foe *f, const Plant *k, const Arms *g) {
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    for (int i = 0; k->placed && i < g->n; i++) {
        const PeRe2Tentacle *t = &g->arm[i];
        if (!pe_re2_tentacle_threatens(t) || t->part >= f->pack->bones) continue;
        for (int o = 0; o < PE_ENEMY_FOES; o++)
            if (pe_enemy_foes()[o].used && &pe_enemy_foes()[o] != f && !pe_enemy_dying(&pe_enemy_foes()[o])) return 1;
        const double *at = k->bone[t->part].at;
        if (v->aya_hp > 0 && hypot(at[0] - v->aya_x, at[2] - v->aya_z) * f->per < PE_RE2_TENTACLE_LAST_REACH) return 1;
    }
    return 0;
}

int pe_enemy_ivy_dies(Foe *f) {
    Plant *k = plant_of(f);
    if (!k->on || !k->doomed) return 0;
    const PeEnemyControlApi *ctl = pe_enemy_ctl();
    const int me = pe_enemy_cur_index(), move = DIES + (k->p.back ? PE_RE2_IVY_MOVES : 0), n = frames_of(move, f), at = k->dead;
    Arms *g = &s_arms[f->slot];
    if (at >= n) {                                            /* (the pose the game holds is the one shown now) */
        shows(f, k, move, n - 1);
        if (still_lashes(f, k, g)) return 1;
        ctl->set_death_pose(me, FADED), ctl->defeat(me);
        return 1;
    }
    if (!at) {
        if (f->holding) pe_enemy_let_go(f);
        f->state = ST_STAGGER, f->attack = 0, f->blow = NULL, f->move = -1;
        k->p.eased = 0x3F, k->p.eases = 0x40;
        g->dead = 1;
        const PeRe2IvyMarks m = pe_re2_ivy_marked(&k->scorch, k->weapon, 1, rnd256, NULL);
        draws(f, &m), dies_of(f, k, g), breaks(f, k);
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s dies, its tentacles go down", f->pack->name);
    }
    for (int i = 0; at && burns(k->weapon) && i < PE_RE_SHAPE_PARTS; i++)            /* Pcolor_dec */
        for (int c = 0; c < 3; c++) if (f->shape.rgb[i][c]) f->shape.rgb[i][c]--;
    scorches(f, k), k->dead++;
    const int16_t *speed = speed_of(move, f);
    const int by = speed ? speed[3 * at] - (at ? speed[3 * at - 3] : 0) : 0;
    if (by) pe_enemy_step_along(f, (k->p.back ? -by : by) / f->per);
    shows(f, k, move, at);
    if (k->p.neck) k->p.neck += k->p.neck > 12 ? -12 : k->p.neck < -12 ? 12 : -k->p.neck;
    if (at) tell(g, at < DROOPS_AT ? PE_RE2_ARMS_HURT : PE_RE2_ARMS_DROOP, PE_RE2_ARMS_BOTH);
    return 1;
}

/* Set_blood on her neck (Pl part 8) */
static void neck_bleeds(const Foe *f) {
    const PeRePlayApi *api = re_api();
    const PeEnemyFoeView *v = pe_enemy_cur_view();
    double at[3], her[3], x, z;
    if (!HAS(api, battle_effect) || !f->actor || !pe_re_stage_battle_aya_part(8, at) ||
        pe_re_stage_battle_place((double[3]){v->aya_x, f->actor->pos_y / 65536.0, v->aya_z}, her) ||
        pe_re_stage_battle_point(0, at[0], at[2], &x, &z)) return;
    api->battle_effect(x, z, her[1] - at[1], NECK_BLOOD, body_dir(f));
}

int pe_enemy_ivy_bites(const Foe *f) { return plant_of(f)->on && !plant_of(f)->p.back; }

/* Drawn in: she turns to it and comes to where it takes hold of her. 1 once she is there */
static int draws_in(const Foe *f, FieldActor *aya) {
    const double x = aya->pos_x / 65536.0, z = aya->pos_z / 65536.0, dx = f->x - x, dz = f->z - z, d = hypot(dx, dz);
    int turn, comes;
    if (pe_re2_ivy_pulls(off(dir_of(dx, dz) - (aya->rot_y - 0x400)), (int)(d * f->per), &turn, &comes)) return 1;
    aya->rot_y = (short)((aya->rot_y + turn) & 0xFFF);
    if (comes && d > 0) {
        aya->pos_x += (s32)lround(dx / d * comes / f->per * 65536);
        aya->pos_z += (s32)lround(dz / d * comes / f->per * 65536);
    }
    return 0;
}

/* She is where her own clip has her, laid from `base` along its body (Null_pos_set) */
static void her_place(const Foe *f, FieldActor *aya, const double base[2], const double root[2], double out[2]) {
    const double a = f->facing * PE_ENEMY_PI / 2048, sn = sin(a), cs = cos(a);
    out[0] = base[0] + (sn * root[0] - cs * root[1]) / f->per, out[1] = base[1] + (cs * root[0] + sn * root[1]) / f->per;
    aya->rot_y = (short)((f->facing + 0x800) & 0xFFF);
}

/* It takes her head (Em2e_Mv_neck00 to 20), her clip and its own in step. 0 once it is over */
int pe_enemy_ivy_devours(Foe *f) {
    Plant *k = plant_of(f);
    FieldActor *aya = g_PlayerEntity;
    const int state = pe_enemy_player_state();
    if (k->p.back || !aya) return 0;
    if (state != PE_RE_PLAYER_DIED && state != PE_RE_PLAYER_DIED_HELD) return 1;      /* (told next frame) */
    const PeRe2IvyView see = {.frames = frames_of, .ctx = f};
    const double none[2] = {0, 0};
    double root[2], at[2];
    int frame;
    f->state = ST_STAGGER, f->attack = 0, f->blow = NULL, f->move = -1;
    if (!k->kills) {
        k->held = state == PE_RE_PLAYER_DIED_HELD;
        if (!k->held && !draws_in(f, aya)) {
            if (!k->pulls) pe_enemy_foe_sound(f, 12);
            pe_enemy_her_waits();
            shows(f, k, 0, k->pulls++ % frames_of(0, f));
            return 1;
        }
        k->kills = 1, k->since = pe_enemy_her_frames();
        /* laid so that where she is now is her clip's first frame, or its hold's last (Set_base_pos) */
        const int from = k->held ? HOLDS_HER : 0;
        if (pe_enemy_clip_root(f->kind, "sub1", from, k->held ? frames_of(CATCHES + HOLDS_HER, f) - 1 : 0, root)) root[0] = root[1] = 0;
        her_place(f, aya, none, root, at);
        k->base[0] = aya->pos_x / 65536.0 - at[0], k->base[1] = aya->pos_z / 65536.0 - at[1];
        tell(&s_arms[f->slot], PE_RE2_ARMS_FOLD, PE_RE2_ARMS_BOTH);
        k->p.eased = 0x3F, k->p.eases = 0x40;
        pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s bites her head off%s", f->pack->name, k->held ? ", held already" : "");
    }
    const int age = pe_enemy_her_frames() - k->since, move = pe_re2_ivy_devours(&see, k->held, age, &frame);
    if (move < 0) return 0;
    if (!pe_enemy_clip_root(f->kind, "sub1", (unsigned)move - CATCHES, frame, root)) {
        her_place(f, aya, k->base, root, at);
        aya->pos_x = (s32)lround(at[0] * 65536), aya->pos_z = (s32)lround(at[1] * 65536);
    }
    k->p.neck = 0;
    if (move == BITES_HEAD && frame == HEAD_OFF) {
        pe_enemy_foe_sound(f, 7);
        pe_re_aya_head_off(), neck_bleeds(f);
    }
    if (move == BITES_HEAD && frame == NECK_BLEEDS) neck_bleeds(f);
    if (move == BITES_HEAD && frame >= DRIPS) {
        pe_enemy_foe_blood(f, DRIP, rnd256(NULL) % 3 + 11, 0);
        if (!(rnd256(NULL) & 3)) pe_enemy_foe_blood(f, DROP, rnd256(NULL) % 3 + 11, 0);
    }
    shows(f, k, move, frame);
    return 1;
}

/* ---- its pose ---- */

static void rotation(const double a[3], double out[3][3]) {                   /* RotMatrix: x, then y, then z */
    const double k = PE_ENEMY_PI / 2048, cx = cos(a[0] * k), sx = sin(a[0] * k), cy = cos(a[1] * k), sy = sin(a[1] * k),
                 cz = cos(a[2] * k), sz = sin(a[2] * k);
    const double r[3][3] = {{cy * cz, -cy * sz, sy}, {sx * sy * cz + cx * sz, cx * cz - sx * sy * sz, -sx * cy},
                            {sx * sz - cx * sy * cz, cx * sy * sz + sx * cz, cx * cy}};
    memcpy(out, r, sizeof r);
}

/* What is left of its last pose this frame (Hokan_flg): asked for once, before its parts are turned */
void pe_enemy_ivy_poses(Foe *f) {
    Plant *k = plant_of(f);
    const int clip = pe_enemy_find_anim(f->pack, CLIP), at = pe_enemy_joined_from(f, CLIP, 1, k->move) + k->frame;
    const int kept = pe_re2_ivy_eases(&k->p);
    if (clip < 0 || at < 0 || at >= f->pack->anim[clip].frames) return;
    const int16_t *a = f->pack->anim[clip].data + (size_t)at * (3 + 3 * (size_t)f->pack->bones) + 3;
    for (int b = 0; b < f->pack->bones; b++)
        for (int i = 0; i < 3; i++) {
            const double now = a[3 * b + i], was = fmod(k->angle[b][i] - now + 5 * 4096 + 2048, 4096) - 2048;
            k->angle[b][i] = fmod(now + (k->posed ? was * kept / 4096 : 0) + 4096, 4096);
        }
    k->posed = 1;
}
/* part `part` on the one that carries it, eased, its neck turned after her */
void pe_enemy_ivy_turns(const Foe *f, int part, double on[3][3]) {
    const Plant *k = plant_of(f);
    double to[3][3];
    double a[3] = {k->angle[part][0], k->angle[part][1] + (part == PE_RE2_IVY_NECK ? k->p.neck : 0), k->angle[part][2]};
    if (!k->posed) return;
    rotation(a, to);
    if (part) { memcpy(on, to, sizeof to); return; }
    double yaw[3][3], root[3][3];                             /* its body stands turned: what its pack adds is in its angles */
    const double y[3] = {0, (f->facing + f->pack->yaw) & 0xFFF, 0};
    rotation(y, yaw);
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) root[r][c] = yaw[r][0] * to[0][c] + yaw[r][1] * to[1][c] + yaw[r][2] * to[2][c];
    memcpy(on, root, sizeof root);
}
/* Once it stands where it is drawn: its tentacles on it */
void pe_enemy_ivy_place(Foe *f) {
    Plant *k = plant_of(f);
    if (!k->on) return;
    k->placed = 1;
    for (int b = 0; b < f->pack->bones; b++) if (pe_enemy_limbs_turned(f, b, &k->bone[b])) k->placed = 0;
    arms_fight(f, k);
}
