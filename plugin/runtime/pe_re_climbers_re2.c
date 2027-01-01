/* RE2's lickers and giant spiders in the room while they are off its floor, or in a scene: hanging from the ceiling, going
 * round its walls, and what its script has them do. RE-Play's own code; what each does is its own rules'
 * (pe_enemy_climb_re2.h, pe_enemy_spider_re2.h), a frame of them a field tick. Once down, one is an enemy like any other here.
 *
 * Where one is stays in its work as in the game: its place, its facing on its surface, and which surface that is in its
 * Type, so that a fight, a save and the picture all take it up from there. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "pe_enemy_cling_re2.h"
#include "pe_enemy_spider_re2.h"
#include "pe_imp_enemy.h"
#include "pe_re_battle_rules.h"
#include "pe_re_clips.h"
#include "pe_re_game_re2.h"
#include "pe_re_walls.h"
#include "pe_re_zone.h"
#include "re2_events.h"

typedef struct {
    const PeReScdRun *of;
    uint8_t kind;
    int16_t dir;                                           /* its facing as last written */
    double her_x, her_z;
    PeRe2Climber c;
    PeRe2SpiderClimb spider;
    PeRe2Moth moth;
    double foot[3];                                        /* where its foot was, off it */
} Climbing;
static Climbing s_at[16];

typedef struct { const PeReScdHost *host; int slot; } Clips;
static int frames(void *ctx, int move) {
    const Clips *k = ctx;
    const int n = k->host && k->host->clip_frames ? k->host->clip_frames(k->host->ctx, (unsigned)k->slot, PE_RE_CLIP_OWN, (unsigned)move) : 0;
    return n > 0 ? n : 30;
}
static void travel(void *ctx, int move, int frame, int16_t out[3]) {
    const Clips *k = ctx;
    if (!k->host || !k->host->clip_speed ||
        k->host->clip_speed(k->host->ctx, (unsigned)k->slot, PE_RE_CLIP_OWN, (unsigned)move, (unsigned)frame, out) != 1)
        memset(out, 0, 3 * sizeof *out);
}

static int licker(unsigned kind) { return kind == PE_RE2_LICKER || kind == PE_RE2_LICKER2; }

static int spider_aloft(unsigned kind, unsigned type) {
    return kind == PE_RE2_SPIDER && !(type & 0xE000) && (type & 0xF) >= 2 && (type & 0xF) <= 11;
}

int pe_re2_aloft(unsigned kind, unsigned type) {
    if (spider_aloft(kind, type)) return 1;
    if (!licker(kind) || type & 0x8000 || type & 0x2000) return 0;
    PeRe2Climber c;
    return (type & 0xF) < 4 && (type >> 8 & 0xF) < 6 && pe_re2_climb_begin(&c, (int)kind, type, (int[3]){0}, 0, 0);
}

/* whether its script moves it (its Type, Em22_Init's and Em24_Init's routines) */
static int in_scene(unsigned kind, unsigned type) {
    return type & 0x4000 || (type & 0xF) == 3 || (kind == PE_RE2_LICKER2 && (type & 0xF) == 1);
}

static Climbing *climbing(PeReScdRun *run, int slot) {
    Climbing *k = &s_at[slot];
    int16_t *w = run->works[2 + slot];
    const int pos[3] = {w[PE_RE_MEMBER_POS_X], w[PE_RE_MEMBER_POS_Y], w[PE_RE_MEMBER_POS_Z]};
    if (k->of != run || !run->em_climbs[slot] || k->kind != (uint8_t)w[PE_RE_MEMBER_ID] || k->c.does == PE_RE2_ON_FLOOR) {
        *k = (Climbing){.of = run, .kind = (uint8_t)w[PE_RE_MEMBER_ID]};
        run->em_climbs[slot] = 1;
        pe_re2_climb_begin(&k->c, w[PE_RE_MEMBER_ID], (uint16_t)w[PE_RE_MEMBER_TYPE], pos, w[PE_RE_MEMBER_CDIR_Y], w[PE_RE_MEMBER_NFLOOR]);
    } else {                                               /* (a script may have moved it) */
        memcpy(k->c.on.pos, pos, sizeof pos);
        if (w[PE_RE_MEMBER_CDIR_Y] != k->dir) k->c.on.facing = w[PE_RE_MEMBER_CDIR_Y] & 0xFFF;
    }
    return k;
}

/* What its clip marks on the frame it shows: its own sounds */
static void marks(PeReScdRun *run, const char *store, unsigned kind, int move, int frame, int bank) {
    char asset[PE_IMP_ID_MAX], id[PE_IMP_ID_MAX + 4], why[120];
    if (!store || bank < 0 || pe_imp_enemy_kind_asset("re2", (int)kind, asset, sizeof asset)) return;
    snprintf(id, sizeof id, "%s/own", asset);
    const PeImpAnimation *a = pe_re_clips(store, id, why, sizeof why);
    if (!a || move < 0 || (unsigned)move >= a->moves || !a->move[move].event || (unsigned)frame >= a->move[move].frames) return;
    const unsigned at = a->move[move].event[frame];
    if (at >> PE_RE2_EVENT_SOUND_SHIFT) pe_re_scd_enemy_sound(run, bank, (at >> PE_RE2_EVENT_SOUND_SHIFT) - 1);
}

static void steps(PeReScdRun *run, const PeReScdHost *host, int slot, Climbing *k, PeRe2ClimbView *v, const char *store) {
    int16_t *w = run->works[2 + slot];
    Clips clips = {host, slot};
    int free0 = w[PE_RE_MEMBER_SCE_FREE0];
    v->frames = frames, v->travel = travel, v->ctx = &clips, v->free0 = &free0;
    const int knew = k->c.knows, walks = k->c.does == PE_RE2_SCENE && k->c.scene == 2;
    const PeRe2ClimbStep s = pe_re2_climb_step(&k->c, v);
    w[PE_RE_MEMBER_SCE_FREE0] = (int16_t)free0;
    unsigned type = pe_re2_climb_word(&k->c, (uint16_t)w[PE_RE_MEMBER_TYPE]);
    /* (Em22_mv17 marks itself held as it begins to wait) */
    if (k->c.does == PE_RE2_SCENE && k->c.scene > 3 && !k->c.at && w[PE_RE_MEMBER_ID] == PE_RE2_LICKER2) type |= 0x4000;
    if (s.freed) type &= ~0x4000u;
    if (s.landed) type &= 0xF0F0 & ~0x4000u;
    pe_re2_climb_lies(type >> 8 & 0xF, run->em_lies[slot]);
    w[PE_RE_MEMBER_TYPE] = (int16_t)type;
    w[PE_RE_MEMBER_POS_X] = (int16_t)k->c.on.pos[0], w[PE_RE_MEMBER_POS_Y] = (int16_t)k->c.on.pos[1];
    w[PE_RE_MEMBER_POS_Z] = (int16_t)k->c.on.pos[2];
    w[PE_RE_MEMBER_CDIR_Y] = k->dir = (int16_t)k->c.on.facing;
    if ((k->c.knows && !knew) || s.landed) run->em_alerted[slot] = 1;
    if (s.landed) {
        w[PE_RE_MEMBER_POS_Y] = (int16_t)(-1800 * w[PE_RE_MEMBER_NFLOOR]);
        run->em_climbs[slot] = 0;
        pe_re_scd_routine_end(run, slot);
        return;
    }
    run->em_routine[slot].move = (uint8_t)s.move, run->em_routine[slot].move_cnt = (uint8_t)s.frame;
    pe_re_scd_routine_frame(run, host, slot, (unsigned)s.move, 30);
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    unsigned first = 0;
    const int bank = rules && rules->battle_sounds ? rules->battle_sounds((unsigned)w[PE_RE_MEMBER_ID], &first) : -1;
    if (s.sound >= 0 && bank >= 0) pe_re_scd_enemy_sound(run, bank, first + (unsigned)s.sound);
    if (!walks) marks(run, store, (unsigned)w[PE_RE_MEMBER_ID], s.move, s.frame, bank);
}

/* ---- the giant spider ---- */

static int rnd(void) {
    static uint32_t seed = 0x2F6E2B1;
    return (int)((seed = seed * 1103515245u + 12345u) >> 16 & 0xFF);
}

static Climbing *spidering(PeReScdRun *run, int slot, const PeRe2RoomCollision *room) {
    Climbing *k = &s_at[slot];
    int16_t *w = run->works[2 + slot];
    const int pos[3] = {w[PE_RE_MEMBER_POS_X], w[PE_RE_MEMBER_POS_Y], w[PE_RE_MEMBER_POS_Z]};
    const unsigned type = (uint16_t)w[PE_RE_MEMBER_TYPE];
    if (k->of != run || k->kind != PE_RE2_SPIDER || !run->em_climbs[slot] || w[PE_RE_MEMBER_CDIR_Y] != k->dir || memcmp(k->spider.pos, pos, sizeof pos)) {
        *k = (Climbing){.of = run, .kind = PE_RE2_SPIDER};
        if (run->em_climbs[slot]) pe_re2_spider_resume(&k->spider, type, pos, w[PE_RE_MEMBER_CDIR_Y], room);
        else pe_re2_spider_begin(&k->spider, type, pos, w[PE_RE_MEMBER_CDIR_Y]);
        run->em_climbs[slot] = 1;
    }
    return k;
}
/* what it is and how it lies, in its work */
static void spider_stands(PeReScdRun *run, int slot, Climbing *k) {
    int16_t *w = run->works[2 + slot];
    int facing;
    w[PE_RE_MEMBER_TYPE] = (int16_t)pe_re2_spider_word(&k->spider, (uint16_t)w[PE_RE_MEMBER_TYPE], &facing);
    w[PE_RE_MEMBER_CDIR_Y] = k->dir = (int16_t)facing;
    pe_re2_spider_lies(&k->spider, run->em_lies[slot]);
    w[PE_RE_MEMBER_POS_X] = (int16_t)k->spider.pos[0], w[PE_RE_MEMBER_POS_Y] = (int16_t)k->spider.pos[1];
    w[PE_RE_MEMBER_POS_Z] = (int16_t)k->spider.pos[2];
}
static void spider_shows(PeReScdRun *run, const PeReScdHost *host, int slot, int move, int frame) {
    run->em_routine[slot].move = (uint8_t)move, run->em_routine[slot].move_cnt = (uint8_t)frame;
    pe_re_scd_routine_frame(run, host, slot, (unsigned)move, 60);
}

static void spider_steps(PeReSession *s, const PeReScdHost *host, const PeRe2RoomCollision *room, PeReEnemyPlacement *e,
                         const PeReFieldSight *seen) {
    const PeReFieldSight target = pe_re2_field_target(seen), *sight = &target;
    PeReScdRun *run = &s->run;
    const int slot = e->slot, at_partner = target.her.wanted;
    int16_t *w = run->works[2 + slot];
    Climbing *k = spidering(run, slot, room);
    PeRe2SpiderClimb *c = &k->spider;
    Clips clips = {host, slot};
    PeRe2SpiderView v = {.room = room, .dist = (int)sight->dist, .shot = sight->heard, .frames = frames, .ctx = &clips, .rnd = rnd,
                         .her = {(int)sight->x, run->works[at_partner][PE_RE_MEMBER_POS_Y], (int)sight->z}};
    const int may_hers = s->strikes.on && s->strikes.life > 0 && (s->strikes.may >> slot & 1) && !s->strikes.struck;
    const int may_partner = s->strikes.on && seen->her.here && pe_re_session_partner_open(s);
    v.may = at_partner ? may_partner : may_hers;
    if (seen->her.here) {                              /* (Em25_atck_ck: the player first, then her) */
        v.also.may = at_partner ? may_hers : may_partner, v.also.dist = (int)(at_partner ? seen->dist : seen->her.dist);
        v.also.y = run->works[!at_partner][PE_RE_MEMBER_POS_Y], v.also.first = at_partner;
    }
    v.ground = v.her[1];
    v.water = pe_re_zone_water(s->logic, run, c->pos[0], c->pos[2]);
    if (v.water >= v.ground) v.water = 0;
    int16_t m[3][3];
    int32_t t[3];
    if (host->part_matrix && host->part_matrix(host->ctx, 2u + (unsigned)slot, PE_RE2_SPIDER_FOOT, m, t) > 0) {
        double far = 0;
        for (int i = 0; i < 3; i++) {
            const double at = t[i] - c->pos[i];
            if (i != 1) far += (at - k->foot[i]) * (at - k->foot[i]);
            k->foot[i] = at;
        }
        v.stride = far < 1e6 ? (int)lround(sqrt(far)) : 0;
    }
    for (int i = 0; i < 16; i++) {
        const int16_t *o = run->works[2 + i];
        if (i == slot || !o[0] || o[PE_RE_MEMBER_ID] != PE_RE2_SPIDER || run->em_dead[i]) continue;
        const unsigned first = (uint16_t)o[PE_RE_MEMBER_TYPE] & 0xF;
        v.other.is = 1, v.other.x = o[PE_RE_MEMBER_POS_X], v.other.z = o[PE_RE_MEMBER_POS_Z];
        v.other.place = first < 2 ? PE_RE2_SPIDER_FLOOR : first < 4 ? PE_RE2_SPIDER_CEILING : PE_RE2_SPIDER_WALL;
        v.other.crosses = s_at[i].of == run && s_at[i].kind == PE_RE2_SPIDER && run->em_climbs[i] && s_at[i].spider.crosses;
        v.stopped = v.other.place == c->place && hypot(v.other.x - c->pos[0], v.other.z - c->pos[2]) < 1600;
        break;
    }
    const PeRe2SpiderStep step = pe_re2_spider_step(c, &v);
    spider_stands(run, slot, k);
    spider_shows(run, host, slot, step.move, step.frame);
    unsigned first = 0;
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    const int bank = rules && rules->battle_sounds ? rules->battle_sounds(PE_RE2_SPIDER, &first) : -1;
    if (step.sound >= 0 && bank >= 0) pe_re_scd_enemy_sound(run, bank, first + (unsigned)step.sound);
    marks(run, s->store, PE_RE2_SPIDER, step.move, step.frame, bank);
    static const int k_mouth[3] = {1000, 0, -100};
    if (step.spit) pe_re_scd_enemy_spit(run, slot, 0, k_mouth, step.spit, step.spit_dir);
    if (step.hits && at_partner != step.hits_other)
        pe_re_session_partner_struck(s, (unsigned)slot, step.hits, pe_re2_partner_blow(PE_RE2_SPIDER));
    else if (step.hits) pe_re_strikes_land(&s->strikes, (unsigned)slot, &(PeReFieldBlow){.move = 7, .damage = step.hits});
    if (v.dist < 8000) run->em_alerted[slot] = 1;
    e->x = w[PE_RE_MEMBER_POS_X], e->y = w[PE_RE_MEMBER_POS_Y], e->z = w[PE_RE_MEMBER_POS_Z], e->dir = w[PE_RE_MEMBER_CDIR_Y];
    e->behaviour = (uint16_t)w[PE_RE_MEMBER_TYPE];
}

/* ---- the giant moth ---- */

/* EM3A.C Em3a_Move_wallset: placed on its wall it hangs there until its script lets it go, and comes down. A fight takes it
 * up from there (pe_re_enemy_cling_re2.c). */
static void moth_hangs(PeReScdRun *run, const PeReScdHost *host, int slot) {
    enum { MOVES = 1800 };
    Climbing *k = &s_at[slot];
    int16_t *w = run->works[2 + slot];
    const int pos[3] = {w[PE_RE_MEMBER_POS_X], w[PE_RE_MEMBER_POS_Y], w[PE_RE_MEMBER_POS_Z]};
    if (k->of != run || k->kind != PE_RE2_MOTH || !run->em_climbs[slot]) {
        *k = (Climbing){.of = run, .kind = PE_RE2_MOTH};
        pe_re2_moth_hangs(&k->moth, pos, w[PE_RE_MEMBER_CDIR_Y], run->em_climbs[slot]);
        run->em_climbs[slot] = 1;
    }
    Clips clips = {host, slot};
    const PeRe2MothView v = {.floor = (unsigned)w[PE_RE_MEMBER_NFLOOR], .ground = -MOVES * w[PE_RE_MEMBER_NFLOOR],
                             .freed = w[PE_RE_MEMBER_SCE_FREE0] != 0, .frames = frames, .ctx = &clips, .rnd = rnd};
    const PeRe2MothStep s = pe_re2_moth_step(&k->moth, &v);
    pe_re2_moth_lies(&k->moth, run->em_lies[slot]);
    w[PE_RE_MEMBER_POS_X] = (int16_t)k->moth.pos[0], w[PE_RE_MEMBER_POS_Y] = (int16_t)k->moth.pos[1];
    w[PE_RE_MEMBER_POS_Z] = (int16_t)k->moth.pos[2], w[PE_RE_MEMBER_CDIR_Y] = (int16_t)k->moth.dir;
    unsigned first = 0;
    const PeReBattleRules *rules = pe_re_battle_rules("re2");
    const int bank = s.sound >= 0 && rules && rules->battle_sounds ? rules->battle_sounds(PE_RE2_MOTH, &first) : -1;
    if (bank >= 0) pe_re_scd_enemy_sound(run, bank, first + (unsigned)s.sound);
    run->em_routine[slot].move = (uint8_t)s.move, run->em_routine[slot].move_cnt = (uint8_t)s.frame;
    pe_re_scd_routine_frame(run, host, slot, (unsigned)s.move, 30);
    if (!s.down) return;
    w[PE_RE_MEMBER_TYPE] &= ~PE_RE2_MOTH_ON_WALL;
    memset(run->em_lies[slot], 0, sizeof run->em_lies[slot]), run->em_climbs[slot] = 0;
    pe_re_scd_routine_end(run, slot);
}

/* From the room's scripts, each of their frames: one in a scene; and any other is at least shown the way it hangs. 1 when
 * it was one of these. */
int pe_re2_scene_climber(PeReScdRun *run, const PeReScdHost *host, int slot) {
    if (pe_re2_hole_frame(run, host, slot)) return 1;
    int16_t *w = run->works[2 + slot];
    const unsigned kind = (unsigned)w[PE_RE_MEMBER_ID], type = (uint16_t)w[PE_RE_MEMBER_TYPE];
    if (slot < 16 && !run->em_dead[slot] && kind == PE_RE2_MOTH && type & PE_RE2_MOTH_ON_WALL) {
        if (!run->scene[slot].active || run->scene[slot].routine) moth_hangs(run, host, slot);
        return 1;
    }
    if (slot >= 16 || run->em_dead[slot] || !pe_re2_aloft(kind, type)) {
        /* (one its script has just let go still has its landing to do) */
        if (slot >= 16 || run->em_dead[slot] || s_at[slot].of != run || !run->em_climbs[slot] || s_at[slot].kind != kind ||
            s_at[slot].c.does != PE_RE2_SCENE) return 0;
    }
    if (kind == PE_RE2_SPIDER) {
        if (run->scene[slot].active) return 1;
        spider_stands(run, slot, spidering(run, slot, NULL));
        spider_shows(run, host, slot, 0, 0);
        return 1;
    }
    Climbing *k = climbing(run, slot);
    if (k->c.does == PE_RE2_SCENE || in_scene(kind, type)) {
        const int16_t *pl = run->works[0];
        PeRe2ClimbView v = {.alive = 1, .her = {pl[PE_RE_MEMBER_POS_X], pl[PE_RE_MEMBER_POS_Y], pl[PE_RE_MEMBER_POS_Z]}};
        v.dist = (int)hypot(v.her[0] - k->c.on.pos[0], v.her[2] - k->c.on.pos[2]);
        steps(run, host, slot, k, &v, NULL);
    } else if (!run->scene[slot].active) {
        pe_re2_climb_lies(type >> 8 & 0xF, run->em_lies[slot]);
        run->em_routine[slot].move = type & 1 ? 1 : 3, run->em_routine[slot].move_cnt = 0;
        pe_re_scd_routine_frame(run, host, slot, type & 1 ? 1 : 3, 30);
    }
    return 1;
}

/* EM22.C Em22_mv00: one on the floor that hasn't heard her creeps a little way (its move 3), then walks (move 1) until one
 * clip end in four, turning by 12 a frame from the walls ahead of it. Blind, it knows of her only by what it hears.
 * Em22_mv0e: once it hears her it stops and rears, listening (move 4, twice through); from its 11th frame there, any
 * more of her (Em22_search_lv1) and it goes for her. Heard no more, it settles (Em22_mv04, move 5) and creeps again,
 * so she can stand still by one. EM24.C's are the same. */
typedef struct {
    const PeReSession *of;
    unsigned loads;
    uint32_t generation;
    double her_x, her_z;
    int knows_her, walks, away, shows;
    int rears, listened;                                    /* 1 and 2 its two rears, 3 it settles; frames since it heard */
} Creeper;
static Creeper s_creeps[16];
static int creeps(PeReSession *s, const PeReScdHost *host, const PeRe2RoomCollision *room, PeReEnemyPlacement *e, const PeReFieldSight *sight) {
    enum { CREEPS = 3, WALKS = 1, TURNS = 12, ITS_RADIUS = 310, SHE_IS_THIS_WIDE = PE_RE_PLAYER_WIDTH, IT_IS = 0x180,
           REARS = 4, SETTLES = 5, LISTENS_FROM = 11 };
    PeReScdRun *run = &s->run;
    Creeper *k = &s_creeps[e->slot];
    PeReEnemyRoutine *r = &run->em_routine[e->slot];
    if (k->of != s || k->loads != s->room_loads || k->generation != run->em_generation[e->slot])
        *k = (Creeper){.of = s, .loads = s->room_loads, .generation = run->em_generation[e->slot]};
    const double went = k->knows_her ? hypot(sight->x - k->her_x, sight->z - k->her_z) : 0;
    k->her_x = sight->x, k->her_z = sight->z, k->knows_her = 1;
    const PeRe2ClimbView v = {.alive = 1, .dist = (int)sight->dist, .walks = went > 1 && sight->same_floor, .loud = sight->runs || sight->heard,
                              .touched = sight->same_floor && sight->dist < SHE_IS_THIS_WIDE + IT_IS};
    const PeReSceneMotion *shown = &run->scene[e->slot];
    const int mine = shown->active && shown->direct && shown->routine;
    if (!k->rears && pe_re2_licker_hears(&v)) k->rears = 1, k->listened = 0;     /* (Em22_search_lv0: Routine 0xE01) */
    if (k->rears) {
        if (k->rears < 3 && ++k->listened >= LISTENS_FROM && pe_re2_licker_listens(&v)) {
            run->em_alerted[e->slot] = 1;                                       /* (Routine 0xF01) */
            return 0;
        }
        k->shows = 1;
        const int move = k->rears < 3 ? REARS : SETTLES;
        if (!mine || r->move != move) r->move = (uint8_t)move, r->move_cnt = 0;
        if (pe_re_scd_routine_frame(run, host, e->slot, (unsigned)move, 30) && ++k->rears > 3) k->rears = 0, k->walks = 0;
        return 1;
    }
    k->shows = 1;
    const int move = k->walks ? WALKS : CREEPS;
    if (!mine || r->move != move) r->move = (uint8_t)move, r->move_cnt = 0;
    if (k->walks) e->dir = (int16_t)((e->dir + pe_re2_licker_turns_away(room, e->floor, (int[3]){e->x, e->y, e->z}, e->dir, TURNS, &k->away)) & 0xFFF);
    int16_t spd[3];
    pe_re_scd_routine_travel(run, host, e->slot, (unsigned)move, spd);
    const double a = e->dir * (acos(-1.0) / 2048);
    double x = e->x, z = e->z;
    pe_imp_re2_slide_enemy(room, (unsigned)e->floor, &x, &z, cos(a) * spd[0] + sin(a) * spd[2], cos(a) * spd[2] - sin(a) * spd[0], ITS_RADIUS);
    e->x = (int16_t)lround(x), e->z = (int16_t)lround(z);
    int16_t *w = run->works[2 + e->slot];
    w[PE_RE_MEMBER_POS_X] = e->x, w[PE_RE_MEMBER_POS_Z] = e->z, w[PE_RE_MEMBER_CDIR_Y] = e->dir;
    if (pe_re_scd_routine_frame(run, host, e->slot, (unsigned)move, 30)) k->walks = !k->walks || (rnd() & 3);
    return 1;
}
/* It knows of her now, by itself or after a fight: it is the host's */
static void stops_creeping(PeReSession *s, int slot) {
    Creeper *k = &s_creeps[slot];
    if (k->of != s || !k->shows) return;
    if (k->loads == s->room_loads && k->generation == s->run.em_generation[slot] && s->run.scene[slot].routine) pe_re_scd_routine_end(&s->run, slot);
    *k = (Creeper){0};
}
/* (Normal_type_set: its first digit 0, with no surface but the floor in its third) */
static int creeper(unsigned kind, unsigned type) { return licker(kind) && !(type & 0xEF0F); }

int pe_re2_field_climber(PeReSession *s, const PeReScdHost *host, const PeRe2RoomCollision *room, PeReEnemyPlacement *e,
                         const PeReFieldSight *sight) {
    if (e->slot >= 16) return 0;
    PeReScdRun *run = &s->run;
    int16_t *w = run->works[2 + e->slot];
    const unsigned type = (uint16_t)w[PE_RE_MEMBER_TYPE];
    if (creeper(e->kind, type)) {
        if (!run->em_alerted[e->slot] && creeps(s, host, room, e, sight)) return 1;
        stops_creeping(s, e->slot);
        return 0;
    }
    if (!pe_re2_aloft(e->kind, type)) return 0;
    if (e->kind == PE_RE2_SPIDER) { spider_steps(s, host, room, e, sight); return 1; }
    Climbing *k = climbing(run, e->slot);
    if (k->c.does == PE_RE2_SCENE || in_scene(e->kind, type)) return 1;                      /* (above) */
    const double went = k->her_x || k->her_z ? hypot(sight->x - k->her_x, sight->z - k->her_z) : 0;
    k->her_x = sight->x, k->her_z = sight->z;
    enum { SHE_IS_THIS_WIDE = PE_RE_PLAYER_WIDTH, IT_IS = 0x180, SHE_IS_THIS_HIGH = 1800 };
    PeRe2ClimbView v = {.room = room, .alive = 1, .dist = (int)sight->dist, .walks = went > 1, .loud = sight->runs || sight->heard,
                        .her = {(int)sight->x, w[PE_RE_MEMBER_POS_Y], (int)sight->z}};
    v.touched = sight->same_floor && sight->dist < SHE_IS_THIS_WIDE + IT_IS && w[PE_RE_MEMBER_POS_Y] > -SHE_IS_THIS_HIGH;
    steps(run, host, e->slot, k, &v, s->store);
    e->x = w[PE_RE_MEMBER_POS_X], e->y = w[PE_RE_MEMBER_POS_Y], e->z = w[PE_RE_MEMBER_POS_Z], e->dir = w[PE_RE_MEMBER_CDIR_Y];
    e->behaviour = (uint16_t)w[PE_RE_MEMBER_TYPE];
    return 1;
}
