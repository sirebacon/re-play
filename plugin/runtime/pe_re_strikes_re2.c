/* RE2's enemies striking at the player in the room, before any fight (pe_re_strikes.h): the dog's prowl and leap
 * (EM20.C), the lickers' claw, tongue and leap (EM22.C, EM24.C), the giant spider's charge (EM25.C), the adult G's arm
 * (EM28.C), Mr. X's blows (EM2A.C), the plants' arms and hold (EM2E.C), and what
 * takes hold of her by a touch: G's young (EM27.C). RE-Play's own code; what each does is
 * its own rules' (pe_enemy_room_re2.h, pe_enemy_dog_re2.h, pe_enemy_grip_re2.h), a frame of them a field tick.
 *
 * It strikes only once it has noticed her (em_alerted), walks to her as before between one strike and the next, and a
 * strike that misses is over with nothing begun. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_enemy_flinch_re2.h"
#include "pe_enemy_dog_re2.h"
#include "pe_enemy_grip_re2.h"
#include "pe_enemy_room_re2.h"
#include "pe_imp_enemy.h"
#include "pe_re_battle_rules.h"
#include "pe_re_clips.h"
#include "pe_re_game_re2.h"

enum { DOG = 0x20, CROW = 0x21, LICKER = 0x22, LICKER2 = 0x24, YOUNG = 0x27, SPIDER = 0x25, ADULT_G = 0x28 };
/* a dog that has lost her goes back to what it did: RE-Play's own distance (pe_re2_pursuer's, once it has noticed) */
enum { DOG_LOSES = 5200 + 1200 };

typedef struct {
    const PeReSession *of;
    unsigned loads, epoch;
    uint32_t generation;
    uint8_t kind, begun, busy;       /* busy: it does its own this tick, not the field's walk */
    uint8_t walled, leapt;
    PeRe2Room room;
    PeRe2Dog dog;
    int move, count, loop;           /* the dog's clip and its frame */
    int asked, was_x, was_z;         /* how far it was to go last frame, and from where */
    int way[2], goal[2], area, look;
    int up;                          /* how high it is off its floor */
} Striker;
static Striker s_at[16];             /* by room slot; not saved, and begun again in each room and after each fight */

static PeReSession *s_rnd;
static int rnd(void) { return (int)(pe_re_esp_rnd(&s_rnd->run.esp) & 0xFF); }

static int off(int turn) { return ((turn + 0x800) & 0xFFF) - 0x800; }
static int bearing_to(const PeReEnemyPlacement *e, double x, double z) {
    return off((int)lround(atan2(-(z - e->z), x - e->x) * 2048 / acos(-1.0)) - e->dir);
}

int pe_re2_field_striker(const PeReSession *s, const PeReEnemyPlacement *e) {
    if (e->slot >= 16 || !s->run.works[2 + e->slot][0]) return 0;
    const int16_t *w = s->run.works[2 + e->slot];
    if (w[PE_RE_MEMBER_ID] != e->kind) return 0;
    if (e->kind == CROW) return !(e->behaviour & 0xE000);
    if (e->kind == ADULT_G) return !(e->behaviour & 0xE000);
    if (e->kind == YOUNG) return !(e->behaviour & 0xE000) && ((e->behaviour & 0x3F) == 0 || (e->behaviour & 0x3F) == 3);
    if (e->kind != DOG && !pe_re2_room_kind(e->kind)) return 0;
    PeRePursuer how = {0};
    return pe_re2_pursuer(s, e, w, &how) == PE_RE_ENEMY_SCRIPTED && how.mobile && !(e->behaviour & how.held);
}

/* ---- its body ---- */

static int radius_of(int kind) {
    switch (kind) {                                        /* the chase's (pe_re2_pursuer) */
    case DOG: return 210;
    case LICKER: case LICKER2: return 310;
    case 0x25: return 420;
    case 0x2A: return 350;
    case ADULT_G: return 1300;
    default: return 340;
    }
}

static void goes(Striker *k, const PeRe2RoomCollision *room, PeReEnemyPlacement *e, double dx, double dz) {
    if (!dx && !dz) return;
    double x = e->x, z = e->z;
    pe_imp_re2_slide_enemy(room, (unsigned)e->floor, &x, &z, dx, dz, radius_of(e->kind));
    k->walled = fabs(x - e->x - dx) > 0.5 || fabs(z - e->z - dz) > 0.5;
    if (x < INT16_MIN || x > INT16_MAX || z < INT16_MIN || z > INT16_MAX) return;
    e->x = (int16_t)lround(x), e->z = (int16_t)lround(z);
}
static void goes_along(Striker *k, const PeRe2RoomCollision *room, PeReEnemyPlacement *e, int dir, double units) {
    const double a = dir * (acos(-1.0) / 2048);
    goes(k, room, e, cos(a) * units, -sin(a) * units);
}
static void put(PeReSession *s, const Striker *k, PeReEnemyPlacement *e) {
    int16_t *w = s->run.works[2 + e->slot];
    e->dir = (int16_t)(e->dir & 0xFFF);
    e->y = (int16_t)(-1800 * e->floor - k->up);
    w[PE_RE_MEMBER_POS_X] = e->x, w[PE_RE_MEMBER_POS_Y] = e->y, w[PE_RE_MEMBER_POS_Z] = e->z;
    w[PE_RE_MEMBER_CDIR_Y] = e->dir;
}

/* The field has it back: it stands on its floor and the clip it played is over */
static void frees(PeReSession *s, Striker *k, PeReEnemyPlacement *e) {
    if (!k->busy) return;
    k->busy = 0;
    s->run.em_half[e->slot] = 0;
    k->up = 0, put(s, k, e);
    if (s->run.scene[e->slot].routine) s->run.scene[e->slot] = (PeReSceneMotion){0};
    s->run.em_routine[e->slot].move_cnt = 0;
}

static void sounds(PeReSession *s, unsigned kind, int n) {
    if (n < 0) return;
    unsigned first = 0;
    const PeReBattleRules *rules = pe_re_battle_rules(s->game->game);
    const int bank = rules && rules->battle_sounds ? rules->battle_sounds(kind, &first) : -1;
    if (bank >= 0) pe_re_scd_enemy_sound(&s->run, bank, first + (unsigned)n);
}

/* ---- the dog ---- */

static int frames_of(const PeReScdRun *run, const PeReScdHost *host, unsigned slot, unsigned move) {
    const int n = host->clip_frames ? host->clip_frames(host->ctx, slot, pe_re_scd_routine_bank(run, (int)slot), move) : 0;
    return n > 0 ? n : 60;
}

static int dog(PeReSession *s, Striker *k, const PeReScdHost *host, const PeRe2RoomCollision *room, PeReEnemyPlacement *e,
               const PeReFieldSight *sight, int life, int may, PeReFieldBlow *blow) {
    PeRe2Dog *d = &k->dog;
    if (!k->begun) {
        pe_re2_dog_begin(d, e->behaviour, rnd);
        k->begun = 1, k->move = PE_RE2_DOG_WALK, k->count = 0, k->loop = 1, k->asked = 0;
        k->was_x = e->x, k->was_z = e->z, k->way[0] = (int)lround(sight->x), k->way[1] = (int)lround(sight->z);
    }
    if ((sight->dist > DOG_LOSES || !sight->same_floor) && !d->airborne && !d->rise) {   /* it has lost her */
        s->run.em_alerted[e->slot] = 0, k->begun = 0;
        return 0;
    }
    const int prowls = d->does == PE_RE2_DOG_PROWLS, flees = d->does == PE_RE2_DOG_FLEES && d->at;
    int gx = (int)lround(sight->x), gz = (int)lround(sight->z);
    if (prowls) gx += d->off_x, gz += d->off_z;
    if (flees) gx = k->goal[0], gz = k->goal[1];
    if (prowls || flees || d->does == PE_RE2_DOG_RUNS || d->does == PE_RE2_DOG_WHEELS) {
        int to[2];
        const int by = pe_re_scd_route(s->logic, k->look++ % 7 == 0, e->x, e->z, gx, gz, flees ? k->area : -1, to);
        if (by > 0) k->way[0] = to[0], k->way[1] = to[1];
        else if (by < 0) k->way[0] = gx, k->way[1] = gz;
    }
    const int by = bearing_to(e, k->way[0], k->way[1]);
    const double came = hypot(e->x - k->was_x, e->z - k->was_z);
    PeRe2DogView v = {.dist = (int)sight->dist, .bearing = bearing_to(e, sight->x, sight->z), .prowl_bearing = by, .way_bearing = by,
                      .goal_bearing = by, .head_dist = 1 << 20, .life = life, .her_facing = off(s->run.works[sight->her.wanted][PE_RE_MEMBER_CDIR_Y] - e->dir),
                      .partner = sight->her.wanted,
                      .can_bite = may, .runs = sight->runs, .fires = sight->heard, .still = k->asked > 0 && came < k->asked * 0.1,
                      .walled = k->asked > 0 && came < k->asked * 0.5, .count = k->count,
                      .clip_done = k->count >= frames_of(&s->run, host, e->slot, (unsigned)k->move) - 1};
    int16_t m[3][3];
    int32_t t[3];
    if (host->part_matrix && host->part_matrix(host->ctx, 2u + e->slot, PE_RE2_DOG_HEAD, m, t) > 0)
        v.head_dist = (int)hypot(t[0] - sight->x, t[2] - sight->z);
    for (int i = 0; i < 16; i++)
        if (i != e->slot && s->run.works[2 + i][0] && s->run.works[2 + i][PE_RE_MEMBER_ID] == DOG && !s->run.em_dead[i])
            v.others = 1, v.alarm |= s_at[i].of == s && s_at[i].loads == s->room_loads && s_at[i].leapt;
    k->was_x = e->x, k->was_z = e->z;
    const PeRe2DogStep step = pe_re2_dog_step(d, &v, rnd);
    if (step.flees) {
        k->area = rnd();
        if (pe_re_scd_walk_area(s->logic, (unsigned)k->area, k->goal))
            k->area = -1, k->goal[0] = 2 * e->x - (int)sight->x, k->goal[1] = 2 * e->z - (int)sight->z;
    }
    e->dir = (int16_t)((e->dir + step.turn) & 0xFFF);
    k->asked = step.ahead;
    if (step.ahead) goes_along(k, room, e, e->dir + step.along, step.ahead);
    k->up = d->rise;
    if (step.clip >= 0) k->move = step.clip, k->count = step.from, k->loop = step.loop;
    else if (step.freeze >= 0) k->count = step.freeze;
    else if (++k->count >= frames_of(&s->run, host, e->slot, (unsigned)k->move)) k->count = k->loop ? 0 : k->count - 1;
    sounds(s, DOG, step.sound);
    if (step.leaps) k->leapt = 1;
    PeReEnemyRoutine *r = &s->run.em_routine[e->slot];
    r->move = (uint8_t)k->move, r->move_cnt = (uint8_t)k->count;
    pe_re_scd_routine_clip(&s->run, host, e->slot, (unsigned)k->move);
    r->move_cnt = (uint8_t)k->count;
    k->busy = 1;
    if (step.bites) *blow = (PeReFieldBlow){PE_RE2_DOG_RECOIL, PE_RE2_DOG_DAMAGE, 0, d->rise, d->spd, d->spd_y};
    return 1;
}

/* ---- the others ---- */

typedef struct { const PeReScdHost *host; unsigned work; } PartOf;
static int part_at(void *ctx, int part, double out[2]) {
    const PartOf *p = ctx;
    int16_t m[3][3];
    int32_t t[3];
    if (!p->host->part_matrix || p->host->part_matrix(p->host->ctx, p->work, (unsigned)part, m, t) <= 0) return 0;
    out[0] = t[0], out[1] = t[2];
    return 1;
}

/* whether the frame the clip shows is marked as hitting */
static int marked(const PeReSession *s, const PeReEnemyPlacement *e, unsigned move, unsigned frame) {
    char asset[PE_IMP_ID_MAX], id[PE_IMP_ID_MAX + 4], why[120];
    if (pe_imp_enemy_kind_asset("re2", e->kind, asset, sizeof asset)) return 0;
    snprintf(id, sizeof id, "%s/own", asset);
    const PeImpAnimation *a = pe_re_clips(s->store, id, why, sizeof why);
    return a && move < a->moves && a->move[move].event && frame < a->move[move].frames && a->move[move].event[frame] & PE_IMP_EVENT_HIT;
}

static void licker_tongue(PeReSession *s, const PeReEnemyPlacement *e, int out) {
    PeReShape *shape = &s->run.em_shape[e->slot];
    PeReShapeMotion *m = &s->run.em_shaping[e->slot];
    if (!shape->on) pe_re2_shape_licker(shape, m);
    if (out) pe_re2_shape_licker_tongue(m);
    pe_re2_shape_licker_step(shape, m);
}

static int by_its_rules(PeReSession *s, Striker *k, const PeReScdHost *host, const PeRe2RoomCollision *room, PeReEnemyPlacement *e,
                        const PeReFieldSight *sight, int life, int may, PeReFieldBlow *blow, const PeReFieldSight *other, int may_other,
                        int *on_other) {
    PeReEnemyRoutine *r = &s->run.em_routine[e->slot];
    PeRe2Room *a = &k->room;
    PartOf of = {host, 2u + e->slot};
    if (!k->begun) k->begun = 1, pe_re2_room_begin(a, e->kind);
    PeRe2RoomView v = {.dist = (int)sight->dist, .bearing = bearing_to(e, sight->x, sight->z), .life = life, .may = may, .stopped = k->walled,
                       .walk_frames = frames_of(&s->run, host, e->slot, 1), .x = e->x, .z = e->z, .her_x = sight->x, .her_z = sight->z,
                       .part = part_at, .ctx = &of, .rnd = rnd};
    const int licker = e->kind == LICKER || e->kind == LICKER2;
    for (int i = 0; licker && i < 16; i++)
        if (i != e->slot && s_at[i].of == s && s_at[i].loads == s->room_loads && !s->run.em_dead[i] && pe_re2_room_tongue(&s_at[i].room))
            v.tongue_out = 1;
    const PeRe2RoomStep step = pe_re2_room_step(a, &v);
    int count = 0, ended = 0, shows = 0;
    if (step.clip >= 0) {
        if (!k->busy || k->move != step.clip) k->move = step.clip, r->move = (uint8_t)step.clip, r->move_cnt = 0;
        if (step.hold >= 0) r->move_cnt = (uint8_t)step.hold;
        k->busy = 1, k->walled = 0;
        shows = r->move_cnt;
        e->dir = (int16_t)((e->dir + step.turn) & 0xFFF);
        if (step.travels) {
            int16_t spd[3];
            const double c = e->dir * (acos(-1.0) / 2048);
            pe_re_scd_routine_travel(&s->run, host, e->slot, (unsigned)step.clip, spd);
            goes(k, room, e, cos(c) * spd[0] + sin(c) * spd[2], cos(c) * spd[2] - sin(c) * spd[0]);
        }
        if (step.ahead) goes_along(k, room, e, e->dir, step.ahead);
        k->up = step.rise;
        ended = pe_re_scd_routine_frame(&s->run, host, e->slot, (unsigned)step.clip, 60);
        count = r->move_cnt;
        if (step.back && s->run.scene[e->slot].routine) s->run.scene[e->slot].reverse = 1;
        sounds(s, e->kind, step.sound);
    }
    s->run.em_flower[e->slot] = (int16_t)step.flower;
    if (step.spit) pe_re_scd_enemy_spit(&s->run, e->slot, step.spit_part, step.spit_ofs, step.spit, e->dir);
    if (licker && (step.tongue || s->run.em_shape[e->slot].on)) licker_tongue(s, e, step.tongue);
    PeRe2RoomHit hit;
    v.x = e->x, v.z = e->z;
    v.dist = (int)hypot(sight->x - e->x, sight->z - e->z), v.bearing = bearing_to(e, sight->x, sight->z);
    const int mark = step.clip >= 0 && marked(s, e, (unsigned)step.clip, (unsigned)shows);
    int hits = 0;
    if (other) {                                           /* EM25_S0.C Em25_atck_ck: either of them, the player first */
        PeRe2RoomView o = v;
        o.may = may_other, o.her_x = other->x, o.her_z = other->z;
        o.dist = (int)hypot(other->x - e->x, other->z - e->z), o.bearing = bearing_to(e, other->x, other->z);
        if (sight->her.wanted) *on_other = hits = pe_re2_room_hits(a, &o, count, 0, mark, &hit);
        else if (!(hits = pe_re2_room_hits(a, &v, count, 0, mark, &hit))) *on_other = hits = pe_re2_room_hits(a, &o, count, 0, mark, &hit);
        if (hits) {
            PeRe2RoomHit none;
            v.may = 0, (void)pe_re2_room_hits(a, &v, count, ended, mark, &none);
        }
    }
    if (hits || pe_re2_room_hits(a, &v, count, ended, mark, &hit))
        *blow = (PeReFieldBlow){.move = hit.move, .damage = hit.damage, .floor = hit.floor, .up = k->up};
    if (hit.turn) e->dir = (int16_t)((e->dir + hit.turn) & 0xFFF);
    return step.clip >= 0;
}

/* What has her by a touch: G's young climbs her within 700 of it on any side (Em27_mv00) */
static void touches(PeReEnemyPlacement *e, const PeReFieldSight *sight, int may, PeReFieldBlow *blow) {
    if (!may) return;
    if (e->kind == YOUNG && sight->dist < 700) blow->move = 8;
}

/* What its spit did since the last tick: ESP_R.C's Esp_20, Esp_38 and Esp_4c have it hit her (PL_WEP2.C Pos_pl_at_ck),
 * and what comes of it is the fight's */
void pe_re2_field_spits(PeReSession *s, const PeReEnemyPlacement *e, const PeReFieldSight *sight) {
    if (e->slot >= 16) return;
    PeReScdRun *run = &s->run;
    const uint16_t bit = (uint16_t)(1u << e->slot);
    const int hit = (run->em_spat & bit) != 0, may = s->strikes.on && (sight->same_floor || pe_re2_aloft(e->kind, e->behaviour)) && s->strikes.life > 0 &&
                                                     (s->strikes.may & bit) && !s->strikes.struck;
    run->em_spat &= (uint16_t)~bit, run->em_spit_may &= (uint16_t)~bit;
    if (!may) return;
    if (!hit) { run->em_spit_may |= bit; return; }
    const int life = run->em_spat_life[e->slot];
    const PeReFieldBlow blow = {.move = pe_re2_room_spit_move(e->kind), .damage = life > 0 ? life : -1,
                                .poison = (run->em_spat_poison & bit) != 0};
    pe_re_strikes_land(&s->strikes, e->slot, &blow);
}

/* What it sees when it goes for the partner: her, where the player would be */
PeReFieldSight pe_re2_field_target(const PeReFieldSight *sight) {
    PeReFieldSight to = *sight;
    to.her.wanted = sight->her.here && sight->her.wanted;
    if (to.her.wanted) to.x = sight->her.x, to.z = sight->her.z, to.dist = sight->her.dist, to.same_floor = sight->her.same_floor;
    return to;
}

int pe_re2_field_strikes(PeReSession *s, const PeReScdHost *host, const PeRe2RoomCollision *room, PeReEnemyPlacement *e,
                         const PeReFieldSight *seen) {
    const PeReFieldSight target = pe_re2_field_target(seen), *sight = &target;
    if (e->slot >= 16) return 0;
    Striker *k = &s_at[e->slot];
    const int same = k->of == s && k->loads == s->room_loads && k->generation == s->run.em_generation[e->slot] && k->kind == e->kind;
    if (!same) {
        *k = (Striker){.of = s, .loads = s->room_loads, .epoch = s->strikes.epoch, .generation = s->run.em_generation[e->slot], .kind = (uint8_t)e->kind};
    } else if (k->epoch != s->strikes.epoch || !s->strikes.on) {   /* a fight came between, or it is off again */
        if (!k->begun && !k->busy) k->epoch = s->strikes.epoch;
        else {
            frees(s, k, e);
            *k = (Striker){.of = s, .loads = k->loads, .epoch = s->strikes.epoch, .generation = k->generation, .kind = k->kind};
        }
    }
    if (!s->strikes.on || e->kind == CROW || !pe_re2_field_striker(s, e)) return 0;   /* (a crow: pe_re_crows_re2.c) */
    const int touch = e->kind == YOUNG;
    /* (the adult G, awake, is always after her) */
    if (!k->busy && !touch && !(e->kind == ADULT_G ? s->run.em_routine[e->slot].step > 5 : s->run.em_alerted[e->slot])) {
        k->begun = 0;
        return 0;
    }
    s_rnd = s;
    const int most = s->strikes.most > 0 ? s->strikes.most : 1, hers = (int)(s->strikes.life * 200L / most);
    const int may_hers = seen->same_floor && hers > 0 && (s->strikes.may >> e->slot & 1) && !s->strikes.struck;
    const int may_partner = seen->her.here && seen->her.same_floor && pe_re_session_partner_open(s);
    const int life = sight->her.wanted ? pe_re_scd_partner_life(&s->progress.flags) : hers, may = sight->her.wanted ? may_partner : may_hers;
    PeReFieldBlow blow = {.move = -1};
    int does = 0, on_other = 0;
    PeReFieldSight other = *seen;
    if (!sight->her.wanted) other.x = seen->her.x, other.z = seen->her.z;
    if (touch) touches(e, sight, may, &blow);
    else if (e->kind == DOG) does = dog(s, k, host, room, e, sight, life, may, &blow);
    else if (sight->same_floor || k->busy) does = by_its_rules(s, k, host, room, e, sight, life, may, &blow, e->kind == SPIDER && seen->her.here ? &other : NULL,
                                                                     sight->her.wanted ? may_hers : may_partner, &on_other);
    if (blow.move >= 0 && sight->her.wanted == on_other) pe_re_strikes_land(&s->strikes, e->slot, &blow);
    else if (blow.move >= 0 && blow.damage > 0) pe_re_session_partner_struck(s, e->slot, blow.damage, pe_re2_partner_blow(e->kind));
    if (!does) { frees(s, k, e); return 0; }
    put(s, k, e);
    return 1;
}

/* EM2E.C Set_flower: the plant's petals, as it opens to spit */
void pe_re2_petals(const PeReScdRun *run, int slot, PeReSceneActor *actor) {
    if (!run->em_flower[slot]) return;
    for (int k = 0; k < PE_RE2_PETAL_PARTS && actor->nedits < PE_RE_ACTOR_EDITS; k++) {
        int angle[3];
        PeReActorPartEdit *d = &actor->edit[actor->nedits++];
        *d = (PeReActorPartEdit){.part = (uint8_t)(PE_RE2_PETALS + k)};
        d->rot_set = (uint8_t)pe_re2_flower_petal(run->em_flower[slot], k, angle);
        for (int c = 0; c < 3; c++) d->rot[c] = (int16_t)angle[c];
    }
}
