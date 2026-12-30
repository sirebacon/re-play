/* The blows a boss ends her with, and G's bite, on PE's battles (enemy/pe_enemy_pair.h, PePairKill): both bodies go by
 * their own clips from the one point RE2's Set_base_pos gives them, on the frame her clip is on. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pe_imp_enemy.h"
#include "pe_mod_api.h"
#include "pe_re_clips.h"
#include "pe_re_enemy_internal.h"
#include "pe_re_stage.h"

#define NONE {PE_PAIR_NONE, 0, 0}
enum { ALLIGATOR = 0x23, TYRANT = 0x2B, G2 = 0x31, G3 = 0x33, G4 = 0x34, G5 = 0x36, ANY = -1 };
/* EM23.C Em23_Chit: the camera cuts to the end of its tunnel, both are put there, and it comes down it (along +x, which
 * is 0x400 here). RE2 plays it once she is trapped there; a battle here has no such end, so it follows a killing bite. */
enum { LAIR_FACING = 0x400, LAIR_X = -0x5A26, LAIR_Z = -0x388, LAIR_HER_X = -0x5A26 + 0x2993, LAIR_HER_Z = -0x393 };

typedef struct { int kind, blow, bites; const char *clip[PE_PAIR_PARTS_MOST]; PePairKill does; } BossKill;
/* Em2a_att_t2: what is left of its swing (move 9), and the spear (3) from its frame 11, on a point set there */
#define SPEARS {{{9, 6, 36}, {3, 11, 0}, NONE}, {{0, 0, 0}, NONE, NONE}, .again = 1, .waits = 36, .pull = 200, .pull_to = {900, -180}
static const BossKill k_kills[] = {
    /* Em23_Chit: move 4 to its frame 0xD, 5, and 11 round and round */
    {ALLIGATOR, 4, 0, {"attack", "finish", "chews"},
     {{{4, 0, 14}, {5, 0, 0}, {11, 0, 0}}, {{1, 0, 0}, NONE, NONE}, .same_way = 1, .loops = 1, .waits = 14}},
    {TYRANT, 9, 0, {NULL, "spear"}, SPEARS, .runs_on = 1}},
    {TYRANT, 4, 0, {NULL, "spear"}, SPEARS}},
    /* Em31_mv04 case 2 */
    {G2, 5, 0, {"lunge_rears", "threat"},
     {{{9, 0, 0}, {23, 0, 0}, NONE}, {{0, 0, 0}, NONE, NONE}, .faces = 1, .stays = 1}},
    /* Em33_Mv_critical10; hers starts on its Move_cnt - 1 */
    {G3, 11, 0, {"finish"}, {{{11, 0, 0}, NONE, NONE}, {{6, 0, 0}, NONE, NONE}, .lead = 1, .runs_on = 1}},
    /* Em34_mv0f, with Em34_pldm00 or Em34_pldie01 */
    {G4, 27, 1, {"bite"},
     {{{27, 0, 0}, NONE, NONE}, {{1, 0, 0}, NONE, NONE}, .faces = 1, .draws = 8, .thrown = 2, .half_more = {1, 0},
      .thrown_frames = {0, 35}, .thrown_turn = {300, 100}}},
    /* Em36_mv04 with Em36_pldie00; its own moves are its scene's (pe_g5_swallow) */
    {G5, ANY, 0, {"finish"}, {{{9, 0, 0}, NONE, NONE}, {{0, 0, 0}, NONE, NONE}, .draws = 8}},
};

static struct {
    const BossKill *k;                         /* NULL: none is on */
    int foe, slot, dies, facing, turn, step;
    double base[2], per, pull[2], from[2], since[2];
    PePairPath path[2];                        /* its, and hers */
    int16_t thrown[3 * 128];
    int thrown_frames;
} s_kill;

static const BossKill *kill_of(const Foe *f, int move) {
    for (unsigned i = 0; i < sizeof k_kills / sizeof *k_kills; i++)
        if (k_kills[i].kind == f->kind && (move == ANY || k_kills[i].blow == ANY || k_kills[i].blow == move)) return &k_kills[i];
    return NULL;
}
/* A move of it in its pack: by its clip's name, or among its attacks */
static int clip_of(const Foe *f, const BossKill *k, int part) {
    if (k->clip[part]) return pe_enemy_find_anim(f->pack, k->clip[part]);
    for (int i = 0; i < f->pack->attacks; i++)
        if (f->pack->attack[i].move == k->does.own[part].move) return f->pack->attack[i].anim;
    return -1;
}
int pe_enemy_boss_kills(const Foe *f, int move) {
    const BossKill *k = kill_of(f, move);
    for (int i = 0; k && i < PE_PAIR_PARTS_MOST && k->does.own[i].move != PE_PAIR_NONE; i++)
        if (clip_of(f, k, i) < 0) return 0;
    return k != NULL;
}
int pe_enemy_boss_has(const Foe *f) {
    return s_kill.k && s_kill.foe == (int)(f - pe_enemy_foes()) && s_kill.slot == f->slot;
}
int pe_enemy_boss_bites(const Foe *f) { return pe_enemy_boss_has(f) && !s_kill.dies; }
void pe_enemy_boss_ends(void) { s_kill.k = NULL; }

static const PeImpAnimation *moves_of(const Foe *f, const char *set) {
    char asset[PE_IMP_ID_MAX], id[PE_IMP_ID_MAX], why[120];
    if (pe_imp_enemy_kind_asset("re2", (unsigned)f->kind, asset, sizeof asset) ||
        snprintf(id, sizeof id, "%s/%s", asset, set) >= (int)sizeof id) return NULL;
    return pe_re_clips(pe_enemy_import_store(), id, why, sizeof why);
}
static int read_path(PePairPath *p, const PeImpAnimation *a, const PePairPart *part) {
    pe_pair_clear(p);
    for (int i = 0; i < PE_PAIR_PARTS_MOST && part[i].move != PE_PAIR_NONE; i++) {
        if (!a || part[i].move >= a->moves || !a->move[part[i].move].speed) return -1;
        const int all = (int)a->move[part[i].move].frames - part[i].from, n = part[i].frames ? part[i].frames : all;
        if (n > all || pe_pair_add(p, i, a->move[part[i].move].speed + 3 * part[i].from, n)) return -1;
    }
    return 0;
}
static void laid(const double at[2], double out[2]) {
    pe_pair_lay(at, s_kill.facing, s_kill.per, out);
    out[0] += s_kill.base[0], out[1] += s_kill.base[1];
}
/* the shared point, with it standing at `at` on that frame of its path */
static void set_base(const double at[2], int step, int frame) {
    double off[2] = {0, 0};
    pe_pair_at(&s_kill.path[0], step, frame, off);
    pe_pair_lay(off, s_kill.facing, s_kill.per, off);
    s_kill.base[0] = at[0] - off[0], s_kill.base[1] = at[1] - off[1];
}

int pe_enemy_boss_begin(Foe *f, int move, int count, int dies, double her[2]) {
    const BossKill *k = kill_of(f, move);
    s_kill.k = NULL;
    if (!k || (!dies && !k->bites) || f->per <= 0 || !f->actor || !pe_enemy_boss_kills(f, move)) return -1;
    const PePairKill *d = &k->does;
    const PeImpAnimation *own = moves_of(f, "own"), *hers = moves_of(f, "sub1");
    if (read_path(&s_kill.path[0], own, d->own) || read_path(&s_kill.path[1], hers, d->her)) return -1;
    s_kill.thrown_frames = 0;
    if (d->thrown && hers && d->thrown < hers->moves && hers->move[d->thrown].speed) {
        int n = (int)hers->move[d->thrown].frames, most = d->thrown_frames[dies];
        if (most && n > most) n = most;
        if (n > (int)(sizeof s_kill.thrown / sizeof *s_kill.thrown / 3)) n = (int)(sizeof s_kill.thrown / sizeof *s_kill.thrown / 3);
        memcpy(s_kill.thrown, hers->move[d->thrown].speed, (size_t)n * 3 * sizeof *s_kill.thrown), s_kill.thrown_frames = n;
    }
    double at[2] = {f->actor->pos_x / 65536.0, f->actor->pos_z / 65536.0};
    const int foe = (int)(f - pe_enemy_foes());
    if (d->faces && hypot(her[0] - at[0], her[1] - at[1]) > 1e-3) {
        f->facing = (int)lrint(atan2(her[0] - at[0], her[1] - at[1]) * 2048 / PE_ENEMY_PI) & 0xFFF;
        pe_enemy_ctl()->face(foe, f->facing);
    }
    if (f->kind == ALLIGATOR) {
        int32_t room[3] = {LAIR_X, 0, LAIR_Z};
        double out[3];
        f->facing = LAIR_FACING, pe_enemy_ctl()->face(foe, f->facing);
        pe_enemy_g5_from_room(f, room, out), at[0] = out[0], at[1] = out[2];
        room[0] = LAIR_HER_X, room[2] = LAIR_HER_Z, pe_enemy_g5_from_room(f, room, out), her[0] = out[0], her[1] = out[2];
        FieldActor *a = (FieldActor *)f->actor;               /* neither steps there: no wall between counts */
        a->pos_x = a->base_x = (s32)lround(at[0] * 65536), a->pos_z = a->base_z = (s32)lround(at[1] * 65536);
        a->flags |= 0x80;
        pe_re_stage_battle_put();
    }
    const int age = d->runs_on && count - d->own[0].from > d->lead ? count - d->own[0].from - d->lead : 0;
    int step, frame;
    s_kill.facing = f->facing, s_kill.per = f->per, s_kill.dies = dies, s_kill.foe = foe, s_kill.slot = f->slot;
    pe_pair_by_age(&s_kill.path[0], age + d->lead, &step, &frame);
    set_base(at, step, frame);
    const double to[2] = {d->pull_to[0], d->pull_to[1]};
    pe_pair_lay(to, f->facing, f->per, s_kill.pull);
    s_kill.pull[0] += at[0], s_kill.pull[1] += at[1];
    s_kill.step = step, s_kill.turn = 0;
    s_kill.k = k;
    pe_mod_log(PE_ENEMY_MOD_ID, "battle: %s %s Aya (move %d, from frame %d)", f->pack->name, dies ? "finishes" : "bites", move, age);
    return age;
}

/* Where she is on that frame of hers, from where she was */
int pe_enemy_boss_her(const Foe *f, int age, double her[2], int *facing) {
    if (!pe_enemy_boss_has(f)) return 0;
    const PePairKill *d = &s_kill.k->does;
    const int to = (s_kill.facing + (d->same_way ? 0 : 0x800)) & 0xFFF;
    double at[2];
    int step, frame;
    if (age < d->waits) {
        if (d->pull) pe_pair_nearer(her, s_kill.pull, d->pull / s_kill.per);
        *facing = to;
        return 1;
    }
    age -= d->waits;
    if (age < d->draws) {
        const int off = ((to - *facing + 0x800) & 0xFFF) - 0x800;
        pe_pair_nearer(her, s_kill.base, 0);
        *facing = (*facing + (off > 0x100 ? 0x100 : off < -0x100 ? -0x100 : off)) & 0xFFF;
        return 1;
    }
    const int on = pe_pair_by_age(&s_kill.path[1], age, &step, &frame), away = age - s_kill.path[1].used;
    *facing = to;
    if (on || !s_kill.thrown_frames) {
        if (pe_pair_at(&s_kill.path[1], step, frame, at)) laid(at, her);
        return 1;
    }
    const int turn = d->thrown_turn[s_kill.dies];
    *facing = (to + turn) & 0xFFF;
    if (pe_pair_thrown(s_kill.thrown, s_kill.thrown_frames, d->half_more[s_kill.dies], away, at)) {
        pe_pair_lay(at, s_kill.facing + turn, s_kill.per, at);
        her[0] += at[0], her[1] += at[1];
        return 2;                                             /* (the walls stop her) */
    }
    return 3;                                                 /* she lies where that left her */
}

static int roll(void) { return (int)(pe_enemy_rnd() * 256) & 0xFF; }
/* What it does on that frame of its first move */
static void marks(Foe *f, int frame) {
    if (f->kind == G2) {
        if (frame == 6) pe_enemy_foe_sound(f, 5);
        if (frame >= 7 && !(frame & 3)) pe_enemy_blood_off(f, (uint32_t)(roll() * 4 + 0x1000), 6, 0x100 - roll() * 2, 0x148 - roll(), 0x100 - roll() * 2);
    }
    if (f->kind != G4) return;
    if (frame == 8) pe_enemy_blood_off(f, 0x1BB8, 10, 1900, 256, 0), pe_enemy_blood_off(f, 0x11FA0, 10, 2000, 0, 0);
    if (s_kill.dies && frame == 30)
        pe_enemy_blood_off(f, (uint32_t)(roll() * 2 + 0x1FA0), 10, 2156 - roll() * 2, 256 - roll() * 2, 256 - roll() * 2);
    if (frame >= 9) {
        const int y = 256 - roll() * 2, z = 256 - roll() * 2;
        pe_enemy_blood_off(f, (uint32_t)(roll() * 2 + 0x830), 10, 2156 - roll() * 2, y, z);
        pe_enemy_blood_off(f, (uint32_t)(roll() * 2 + 0x830) | 0x10000, 10, 2256 - roll() * 2, y, z);
    }
}

/* It goes where that has it; 1 until its moves are over */
int pe_enemy_boss_goes(Foe *f, int age, int shows) {
    if (!pe_enemy_boss_has(f)) return 0;
    const PePairKill *d = &s_kill.k->does;
    double at[2];
    int step, frame;
    const int last_at = age + d->lead, on = pe_pair_by_age(&s_kill.path[0], last_at, &step, &frame);
    if (step < 0) return 0;
    if (!on && (d->loops || d->stays)) frame = (last_at - s_kill.path[0].from[step]) % s_kill.path[0].frames[step];
    if (step != s_kill.step) {
        const double here[2] = {f->x, f->z};
        if (step == d->again) set_base(here, step, frame);
        s_kill.step = step;
    }
    if (!(step && d->stays) && pe_pair_at(&s_kill.path[0], step, frame, at)) {
        laid(at, at);
        pe_enemy_go(at[0] - f->x, at[1] - f->z);
    }
    if (!shows) return on;
    const int clip = clip_of(f, s_kill.k, step);
    if (f->anim != clip) pe_enemy_play(f, clip, 0);
    pe_enemy_set_frame((d->own[step].from + frame) * f->pack->fps / 30.0);
    if (!step) marks(f, frame);
    return on;
}
