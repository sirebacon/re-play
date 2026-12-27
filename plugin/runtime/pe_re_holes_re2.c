/* RE2's tentacles that come through a hole in the wall (6-0A's five, and those that hang in 6-0E). They are the room's, not
 * a fight's: they lash at the player where she walks, and burn when the room's script or a gun sets fire to them. RE-Play's
 * own code, written to the behaviour of EM2F.C's Em2f_move_hole, Em2f_Die_fire and Em2f_Die_nml (a reference only); the
 * rules are enemy/pe_enemy_ivy_re2.c's and pe_re_shot_re2.c's. */
#include <math.h>
#include <string.h>

#include "pe_enemy_ivy_re2.h"
#include "pe_re_battle_rules.h"
#include "pe_re_game_re2.h"
#include "pe_re_shot_re2.h"
#include "pe_re_walls.h"

enum { TENTACLE = 0x2F, HOLES = 0x20, OUT_OF_THE_WALL = 0x400, SMOKE_BIG = 0x5061000, SMOKE_SMALL = 0x5060800 };

typedef struct {
    const PeReScdRun *of;
    uint32_t generation;
    PeRe2Hole hole;
    uint8_t lit;                                           /* by a gun */
    uint8_t struck, over;                                  /* for the session's next frame */
} Hole;
static Hole s_at[16];                                      /* by room slot; not saved, and begun again in each room */

static int rnd(void *ctx) { return (int)(pe_re_esp_rnd(&((PeReScdRun *)ctx)->esp) & 0xFF); }

typedef struct { const PeReScdHost *host; int slot; } Clips;
static int frames(int move, void *ctx) {
    const Clips *k = ctx;
    const int n = k->host && k->host->clip_frames ? k->host->clip_frames(k->host->ctx, (unsigned)k->slot, PE_RE_CLIP_OWN, (unsigned)move) : 0;
    return n > 0 ? n : 30;
}

int pe_re2_in_a_hole(unsigned kind, unsigned type) { return kind == TENTACLE && (type & 0xFF) >= HOLES; }

static Hole *hole_at(PeReScdRun *run, int slot) {
    Hole *k = &s_at[slot];
    if (k->of != run || k->generation != run->em_generation[slot]) *k = (Hole){.of = run, .generation = run->em_generation[slot]};
    return k;
}

/* hit_ck_main: her within 700 of its second or third part, on its floor */
static int reaches(const PeReScdRun *run, const PeReScdHost *host, int slot) {
    const int16_t *w = run->works[2 + slot], *her = run->works[0];
    for (unsigned part = 1; host && host->part_matrix && w[PE_RE_MEMBER_NFLOOR] == her[PE_RE_MEMBER_NFLOOR] && part < PE_RE2_TENTACLE_PARTS; part++) {
        int16_t m[3][3];
        int32_t t[3];
        if (host->part_matrix(host->ctx, 2u + (unsigned)slot, part, m, t) > 0 &&
            hypot(t[0] - her[PE_RE_MEMBER_POS_X], t[2] - her[PE_RE_MEMBER_POS_Z]) < PE_RE2_TENTACLE_REACH) return 1;
    }
    return 0;
}

/* A frame of the room's, a scene's too (PeReGamePack.scene_enemy): 1 when it was one of these */
int pe_re2_hole_frame(PeReScdRun *run, const PeReScdHost *host, int slot) {
    int16_t *w = run->works[2 + slot];
    if (slot < 0 || slot >= 16 || !pe_re2_in_a_hole((unsigned)w[PE_RE_MEMBER_ID], (uint16_t)w[PE_RE_MEMBER_TYPE])) return 0;
    if (run->em_dead[slot]) return 1;
    Hole *k = hole_at(run, slot);
    int lit = w[PE_RE_MEMBER_SCE_FREE0] == 1;
    for (int i = 0; i < 16; i++) lit |= s_at[i].of == run && s_at[i].generation == run->em_generation[i] && (s_at[i].hole.burns || s_at[i].lit);
    Clips clips = {host, slot};
    const PeRe2HoleView v = {.type = (uint16_t)w[PE_RE_MEMBER_TYPE], .lit = lit, .frames = frames, .ctx = &clips,
                             .dist = hypot(run->works[0][PE_RE_MEMBER_POS_X] - w[PE_RE_MEMBER_POS_X],
                                           run->works[0][PE_RE_MEMBER_POS_Z] - w[PE_RE_MEMBER_POS_Z])};
    int first_lit = 1;
    for (int i = 0; i < 16; i++) if (s_at[i].of == run && s_at[i].hole.burns) first_lit = 0;
    const PeRe2HoleStep did = pe_re2_hole_step(&k->hole, &v, rnd, run);
    unsigned first = 0;
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    const int bank = rules && rules->battle_sounds ? rules->battle_sounds(TENTACLE, &first) : -1;
    if (did.sounds && bank >= 0) pe_re_scd_enemy_sound(run, bank, first + 5);
    if (did.burns && first_lit && bank >= 0) pe_re_scd_enemy_sound(run, bank, first + 8);
    if (did.lands && reaches(run, host, slot)) {
        k->hole.hit = k->struck = 1;
        if (bank >= 0) pe_re_scd_enemy_sound(run, bank, first);
    }
    for (int part = 0; did.smokes && part < PE_RE2_TENTACLE_PARTS; part++)
        pe_re_scd_enemy_blood(run, slot, part, did.smokes == 1 ? SMOKE_BIG : SMOKE_SMALL, k->hole.dir);
    if (did.over) k->over = 1, run->em_hidden = (uint16_t)(run->em_hidden | 1u << slot);
    PeReShape *shape = &run->em_shape[slot];
    if (k->hole.burns) {
        shape->on = 1, shape->whole = (int16_t)(k->hole.size ? k->hole.size : 1);
        for (int part = 0; part < PE_RE2_TENTACLE_PARTS; part++)
            shape->tinted |= 1u << part, memset(shape->rgb[part], k->hole.rgb, sizeof shape->rgb[part]);
    }
    run->em_lies[slot][0] = OUT_OF_THE_WALL;
    w[PE_RE_MEMBER_CDIR_Y] = (int16_t)k->hole.dir;
    run->em_routine[slot].move = (uint8_t)k->hole.move, run->em_routine[slot].move_cnt = (uint8_t)k->hole.frame;
    pe_re_scd_routine_frame(run, host, slot, (unsigned)k->hole.move, 30);
    return 1;
}

/* ---- a gun fired at them ----
 * With no fight on, R1 has her shoot at the nearest she has a clear line to. */
static struct {
    PeReSession *s;
    PeRe2Shot shot;
    unsigned room;                                         /* PeReSession.room_loads, whose tentacles these are */
    int hits, flies;                                       /* Em2f_die_nml_cnt, and how long what it fired may still strike */
    int16_t type, routine[2];                              /* what of her work is put back */
} s_gun;

static int alive(const PeReSession *s, int slot) {
    const int16_t *w = s->run.works[2 + slot];
    return w[0] && pe_re2_in_a_hole((unsigned)w[PE_RE_MEMBER_ID], (uint16_t)w[PE_RE_MEMBER_TYPE]) && !s->run.em_dead[slot] &&
           s_at[slot].of == &s->run && s_at[slot].generation == s->run.em_generation[slot] && !s_at[slot].hole.burns && !s_at[slot].lit;
}
/* What hit it: fire has them all burn; anything else only counts, and the fifth has the room say so (Em2f_Die_nml) */
static void gun_hits(int slot, int weapon) {
    enum { ENOUGH = 4, ROOM_FLAGS = 5, SAYS_SO = 0x14 };
    if (weapon == PE_RE2_GUN_FIRE_ROUND || weapon == PE_RE2_GUN_FLAMES) s_at[slot].lit = 1;
    else if (s_gun.hits < ENOUGH) s_gun.hits++;
    else pe_re_flag_set(&s_gun.s->progress.flags, ROOM_FLAGS, SAYS_SO, 1);
}
static int strikes(const int32_t pos[3], int dir, int behind, int ahead, int side, int weapon) {
    int wider = 0;
    if (!s_gun.s || !s_gun.flies || s_gun.room != s_gun.s->room_loads) return 0;
    for (int slot = 0; slot < 16; slot++) {
        const int16_t *w = s_gun.s->run.works[2 + slot];
        if (!alive(s_gun.s, slot)) continue;
        if (pe_re2_shot_meets(pos, dir, behind, ahead, side, wider++, w[PE_RE_MEMBER_POS_X], w[PE_RE_MEMBER_POS_Y], w[PE_RE_MEMBER_POS_Z]))
            return gun_hits(slot, weapon), 1;
    }
    return 0;
}

/* The nearest whose end she has a clear line to, and where that is */
static int aimed_at(const PeReSession *s, double *x, double *z) {
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    const PeRe2RoomCollision *walls = s->collision ? s->collision() : NULL;
    const int16_t *her = s->run.works[0];
    int best = -1;
    double least = 0;
    for (int slot = 0; slot < 16; slot++) {
        double r[3][3], t[3];
        const int16_t *w = s->run.works[2 + slot];
        if (!alive(s, slot) || w[PE_RE_MEMBER_NFLOOR] != her[PE_RE_MEMBER_NFLOOR] || !s->part_matrix ||
            s->part_matrix(2u + (unsigned)slot, PE_RE2_TENTACLE_PARTS - 1, r, t) <= 0) continue;
        const int up = her[PE_RE_MEMBER_POS_Y] - 1000;
        const int from[3] = {(int)lround(s->x), up, (int)lround(s->z)}, to[3] = {(int)lround(t[0]), up, (int)lround(t[2])};
        const double d = hypot(t[0] - s->x, t[2] - s->z);
        if ((best >= 0 && d >= least) || (walls && rules && pe_re_walls_between(walls, from, to, rules->shot_walls, 1))) continue;
        best = slot, least = d, *x = t[0], *z = t[2];
    }
    return best;
}

static uint8_t moves_of(int weapon) { return (uint8_t)(weapon == PE_RE2_GUN_FIRE_ROUND || weapon == PE_RE2_GUN_ACID_ROUND ? PE_RE2_GUN_GRENADE : weapon); }
static int gun_frames(int move, void *ctx) {
    const PeImpMove *m = pe_re_session_weapon_move(ctx, moves_of(s_gun.shot.weapon), (unsigned)move);
    return m ? (int)m->frames : 0;
}
static int gun_spends(void *ctx) { const PeReSession *s = ctx; return s->fire_round && s->fire_round(); }

/* The gun in hand, as the game numbers it: its launcher by the rounds in it; the host's own guns count as its handgun */
static int gun_in_hand(const PeReSession *s) {
    enum { FLAME_ROUNDS = 0x19, ACID_ROUNDS = 0x1A };
    const int item = s->progress.equipped_weapon;
    if (!item) return PE_RE2_GUN_HANDGUN;
    for (unsigned i = 0; item == PE_RE2_GUN_GRENADE && i < PE_RE_OWNED_WEAPONS; i++)
        if (s->progress.weapons[i].item == item)
            return s->progress.weapons[i].ammo_item == FLAME_ROUNDS ? PE_RE2_GUN_FIRE_ROUND
                 : s->progress.weapons[i].ammo_item == ACID_ROUNDS ? PE_RE2_GUN_ACID_ROUND : item;
    return item;
}

int pe_re2_holes_fired(PeReSession *s) {
    double x, z;
    if (!s->fire_round || pe_re_session_controls_locked(s) || aimed_at(s, &x, &z) < 0) return 0;
    if (s_gun.s != s || s_gun.room != s->room_loads) memset(&s_gun, 0, sizeof s_gun);
    s_gun.s = s, s_gun.room = s->room_loads, s_gun.shot = (PeRe2Shot){0};
    if (!pe_re2_shot_begin(&s_gun.shot, gun_in_hand(s))) return 0;
    const int16_t *her = s->run.works[0];
    s_gun.type = her[PE_RE_MEMBER_TYPE], s_gun.routine[0] = her[PE_RE_MEMBER_ROUTINE1], s_gun.routine[1] = her[PE_RE_MEMBER_ROUTINE2];
    s->run.shooting = moves_of(s_gun.shot.weapon);
    pe_re_esp_on_strikes(strikes);
    return 1;
}

static void gun_down(PeReSession *s, int plays) {
    int16_t *her = s->run.works[0];
    her[PE_RE_MEMBER_TYPE] = s_gun.type, her[PE_RE_MEMBER_ROUTINE1] = s_gun.routine[0], her[PE_RE_MEMBER_ROUTINE2] = s_gun.routine[1];
    s->run.shooting = 0, s_gun.shot = (PeRe2Shot){0};
    if (plays) s->run.pl_motion[0] = (PeReSceneMotion){0};
}

static void gun_frame(PeReSession *s) {
    enum { FLIGHT = 90, FIRING = 5, SHOOTS = 2, AIMS_DOWN = 0x20, BANG = 0x1000001, HISS = 0x10B0001, HISSES = 11, CLICK = 0x1010001 };
    if (s_gun.s != s || s_gun.room != s->room_loads) return;
    PeReScdRun *run = &s->run;
    int16_t *her = run->works[0];
    PeReSceneMotion *plays = &run->pl_motion[0];
    /* everything stands still while the room says something: she too, as she is */
    if (pe_re_flag(&s->progress.flags, PE_RE_FG_STOP, PE_RE_STOP_PLAYER) && (!s_gun.shot.step || plays->bank == PE_RE_CLIP_WEAPON)) return;
    if (s_gun.flies && !--s_gun.flies) pe_re_esp_on_strikes(NULL);
    if (!s_gun.shot.step) return;
    /* the room's script has her now (the fire it sets by itself), or she is hurt */
    if (pe_re_flag(&s->progress.flags, PE_RE_FG_STOP, PE_RE_STOP_PAD_LOCK) || run->player_dest.moving || run->held_by || s->hurt_left > 0) {
        gun_down(s, plays->bank == PE_RE_CLIP_WEAPON);
        return;
    }
    double x = 0, z = 0;
    const int at = aimed_at(s, &x, &z), weapon = s_gun.shot.weapon;
    const PeRe2ShotView v = {.dir = s->cdir_y, .frames = gun_frames, .spend = gun_spends, .ctx = s,
        .want = at < 0 ? s->cdir_y : pe_re_scd_direction((int32_t)lround(s->x), (int32_t)lround(s->z), (int32_t)lround(x), (int32_t)lround(z))};
    const PeRe2ShotStep did = pe_re2_shot_step(&s_gun.shot, &v);
    const int16_t here[3] = {(int16_t)lround(s->x), her[PE_RE_MEMBER_POS_Y], (int16_t)lround(s->z)};
    if (did.move < 0) { gun_down(s, 1); return; }
    if (did.turn) s->cdir_y = (int16_t)((s->cdir_y + did.turn) & 0xFFF), s->facing = pe_re_facing_of(s->cdir_y), s->moved = 1;
    *plays = (PeReSceneMotion){.active = 1, .direct = 1, .routine = 1, .move = (uint8_t)did.move, .speed = 1, .mode = PE_RE_CLIP_WEAPON,
                               .bank = PE_RE_CLIP_WEAPON, .elapsed = did.frame};
    if (did.clicks) pe_re_session_room_sound(s, CLICK, here);
    /* what a room's script reads of her while she fires (6-0A burns them itself when the Flamethrower is held to them) */
    her[PE_RE_MEMBER_TYPE] = (int16_t)((s_gun.type & ~0xFFF) | weapon);
    her[PE_RE_MEMBER_ROUTINE1] = did.fires ? FIRING : s_gun.routine[0], her[PE_RE_MEMBER_ROUTINE2] = did.fires ? SHOOTS : s_gun.routine[1];
    if (!did.fires) return;
    if (weapon == PE_RE2_GUN_FLAMES) s->key |= AIMS_DOWN;
    s_gun.flies = FLIGHT;
    PeReGunEffect mark[PE_RE2_SHOT_MARKS];
    const int marks = pe_re2_shot_marks(weapon, did.fires, mark);
    if (marks) {
        enum { HAND = 11, ELSE = 1400 };                   /* no hand drawn: about where it is */
        PeReEspMatrix hand;
        double r[3][3], t[3] = {here[0], here[1] - ELSE, here[2]};
        if (!s->part_matrix || s->part_matrix(0, HAND, r, t) <= 0) t[0] = here[0], t[1] = here[1] - ELSE, t[2] = here[2];
        pe_re2_shot_hand(pe_re_session_weapon_move(s, moves_of(weapon), (unsigned)did.move), did.frame, s->cdir_y, hand.m);
        for (int i = 0; i < 3; i++) hand.t[i] = (int32_t)lround(t[i]);
        for (int i = 0; i < marks; i++) pe_re_session_gun_effect(s, &mark[i], &hand);
    }
    if (did.spent && (weapon != PE_RE2_GUN_FLAMES || did.fires == 1)) pe_re_session_room_sound(s, BANG, here);
    if (weapon == PE_RE2_GUN_FLAMES && did.fires == HISSES) pe_re_session_room_sound(s, HISS, here);
    if (did.spent && at >= 0 && pe_re2_shot_rises(weapon, run->works[2 + at][PE_RE_MEMBER_POS_Y] - her[PE_RE_MEMBER_POS_Y])) gun_hits(at, weapon);
}

/* The session's frame: those that struck her, and those that are burnt */
void pe_re2_holes_after(PeReSession *s) {
    PeReEnemyPlacement list[PE_RE_ENEMIES_MAX];
    int n = -1;
    gun_frame(s);
    for (int slot = 0; slot < 16; slot++) {
        Hole *k = &s_at[slot];
        if (k->of != &s->run || k->generation != s->run.em_generation[slot]) continue;
        if (k->struck) {
            const int16_t *w = s->run.works[2 + slot];
            k->struck = 0;
            pe_re_session_struck(s, PE_RE2_HOLE_DAMAGE, w[PE_RE_MEMBER_POS_X], w[PE_RE_MEMBER_POS_Z]);
        }
        if (!k->over) continue;
        k->over = 0;
        if (n < 0) n = pe_re_session_enemies(s, list, PE_RE_ENEMIES_MAX);
        for (int i = 0; i < n; i++) if (list[i].slot == slot) pe_re_session_beaten(s, (uint8_t)slot, list[i].killed_flag);
        s->run.em_dead[slot] = 1;
    }
}
