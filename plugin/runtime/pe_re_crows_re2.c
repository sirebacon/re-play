/* RE2's crows (EM21.C Em21_Init, Em21_Scenario, Em21_r0_set, Em21_r1_set, Em21_sce_crash, Em21_sce_rush,
 * Em21_sce_wait, Em_21_feather_call) in the room: where they sit, what wakes them, their flight about her and off elsewhere, and what
 * they do to her, one of them at a time. RE-Play's own code; what each does is its own rules' (pe_enemy_crow_re2.h, and
 * pe_enemy_grip_re2.h once it goes for her head), a frame of them a field tick. The ones a scene sends in are its script's
 * until it has let them go (pe_re_reach_re2.c). */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pe_enemy_crow_re2.h"
#include "pe_enemy_grip_re2.h"
#include "pe_re_battle_rules.h"
#include "pe_re_game_re2.h"
#include "pe_re_walls.h"

enum { FOOT = 11, FEATHER = 0xC000800, HER_FLOOR = 1800, SHE_IS_THIS_WIDE = PE_RE_PLAYER_WIDTH, SHE_IS_THIS_HIGH = 3060, ITS_FORM = 0xF, ITS_GRIP = 5, INTO_HER = 12 };

typedef struct {
    const PeReSession *of;
    unsigned loads, epoch;
    uint32_t generation;
    PeRe2CrowFlight c;
    PeGripState grip;
    int grips;
    unsigned ticks;
    double foot[2];
    int footed;
} Crow;
static Crow s_at[16];                /* by room slot; not saved, and begun again in each room and after each fight */

static PeReSession *s_now;
static int rnd(void) { return (int)(pe_re_esp_rnd(&s_now->run.esp) & 0xFF); }

static void sounds(PeReSession *s, int n) {
    unsigned first = 0;
    const PeReBattleRules *rules = pe_re_battle_rules(s->game->game);
    const int bank = n >= 0 && rules && rules->battle_sounds ? rules->battle_sounds(PE_RE2_CROW, &first) : -1;
    if (bank >= 0) pe_re_scd_enemy_sound(&s->run, bank, first + (unsigned)n);
}
static int grip_rnd(void *ctx) { (void)ctx; return rnd(); }
static void grip_sound(void *ctx, int n) { sounds(ctx, n); }

typedef struct { PeReSession *s; const PeReScdHost *host; const PeReEnemyPlacement *e; const PeRe2CrowFlight *c; int look; double x, z; } From;
static int frames(void *ctx, int move) {
    const From *f = ctx;
    const int n = f->host->clip_frames ? f->host->clip_frames(f->host->ctx, f->e->slot, PE_RE_CLIP_OWN, (unsigned)move) : 0;
    return n > 0 ? n : 30;
}
static int route(void *ctx, int area, int out[2]) {
    const From *f = ctx;
    if (pe_re_scd_route(f->s->logic, f->look, f->c->pos[0], f->c->pos[2], (int)f->x, (int)f->z, area, out) >= 0) return 1;
    if (area < 0) out[0] = (int)f->x, out[1] = (int)f->z;    /* a room without walking areas */
    return area < 0;
}

static int here(const PeReSession *s, int slot) {
    const Crow *k = &s_at[slot];
    return k->of == s && k->loads == s->room_loads && k->generation == s->run.em_generation[slot] && !s->run.em_dead[slot] &&
           s->run.works[2 + slot][0] && s->run.works[2 + slot][PE_RE_MEMBER_ID] == PE_RE2_CROW;
}
static int another_has_her(const PeReSession *s, int slot) {
    for (int i = 0; i < 16; i++) if (i != slot && here(s, i) && pe_re2_crow_at_her(&s_at[i].c)) return 1;
    return 0;
}

static Crow *crow_of(PeReSession *s, const PeReEnemyPlacement *e) {
    Crow *k = &s_at[e->slot];
    const int known = here(s, e->slot);
    if (known && k->epoch == s->strikes.epoch) {
        if (e->x != k->c.pos[0] || e->z != k->c.pos[2]) k->c.pos[0] = e->x, k->c.pos[2] = e->z;   /* (its script moved it) */
        return k;
    }
    /* one that a scene sent in is on the wing already, and so is any that was in a fight */
    const int up = s->run.em_alerted[e->slot] && (known || (e->behaviour & ITS_FORM));
    *k = (Crow){.of = s, .loads = s->room_loads, .epoch = s->strikes.epoch, .generation = s->run.em_generation[e->slot]};
    pe_re2_crow_begin(&k->c, e->behaviour, (int[3]){e->x, e->y, e->z}, e->dir, up);
    if (!up && s->run.em_alerted[e->slot]) k->c.does = PE_RE2_CROW_WAKES;
    return k;
}

/* At her head: 1 while the grip has it */
static int grips(PeReSession *s, Crow *k, const PeRe2RoomCollision *room, PeReEnemyPlacement *e, const PeReFieldSight *sight,
                 int life, int may, PeReFieldBlow *blow) {
    PeRe2CrowFlight *c = &k->c;
    const PeGripHost h = {.ctx = s, .rnd = grip_rnd, .sound = grip_sound};
    const int bearing = ((int)lround(atan2(-(sight->z - c->pos[2]), sight->x - c->pos[0]) * 2048 / acos(-1.0)) - c->dir) & 0xFFF;
    PeGripIn in = {.life = life, .type = e->behaviour, .dist = sight->dist, .bearing = ((bearing + 0x800) & 0xFFF) - 0x800,
                   .player = s->progress.player, .up = -HER_FLOOR * e->floor - c->pos[1], .taken = !may};
    if (!k->grips) pe_grip_start(&pe_re2_crow_grip, &k->grip, &in, &h), k->grips = 1;
    const int did = pe_grip_step(&pe_re2_crow_grip, &k->grip, &in, &h);
    if (did & PE_GRIP_OVER) {
        k->grips = 0;
        pe_re2_crow_let_go(c, 0, rnd);
        return 0;
    }
    c->radius = sight->dist < 900 ? 100 : c->radius, c->move = 4;
    c->pos[1] = -HER_FLOOR * e->floor - (int)k->grip.up;
    if (k->grip.held) {
        *blow = (PeReFieldBlow){.move = ITS_GRIP, .up = (int)k->grip.up};
        k->grips = 0;
        return 1;
    }
    const int by = in.bearing > k->grip.turn ? k->grip.turn : in.bearing < -k->grip.turn ? -k->grip.turn : in.bearing;
    c->dir = (c->dir + by) & 0xFFF;
    if (k->grip.ahead) {
        const double a = c->dir * acos(-1.0) / 2048;
        double x = c->pos[0], z = c->pos[2];
        pe_imp_re2_slide_enemy(room, (unsigned)e->floor, &x, &z, cos(a) * k->grip.ahead, -sin(a) * k->grip.ahead, c->radius);
        c->pos[0] = (int)lround(x), c->pos[2] = (int)lround(z);
    }
    return 1;
}

int pe_re2_field_crow(PeReSession *s, const PeReScdHost *host, const PeRe2RoomCollision *room, PeReEnemyPlacement *e,
                      const PeReFieldSight *sight) {
    if (e->kind != PE_RE2_CROW || e->slot >= 16) return 0;
    if (e->behaviour & 0xE000) return 0;                   /* its script's still */
    PeReScdRun *run = &s->run;
    int16_t *w = run->works[2 + e->slot];
    s_now = s;
    Crow *k = crow_of(s, e);
    PeRe2CrowFlight *c = &k->c;
    const int most = s->strikes.most > 0 ? s->strikes.most : 1, life = (int)(s->strikes.life * 200L / most);
    const int may = s->strikes.on && sight->same_floor && life > 0 && (s->strikes.may >> e->slot & 1) && !s->strikes.struck;
    PeReFieldBlow blow = {.move = -1};
    From from = {s, host, e, c, !(k->ticks++ % 7), sight->x, sight->z};
    int shows = c->shows;
    if (k->grips && grips(s, k, room, e, sight, life, may, &blow)) {
        const int n = frames(&from, 4);
        shows = c->shows = (c->shows + 1) % n;
    } else {
        PeRe2CrowView v = {.room = room, .floor = (unsigned)e->floor, .her = {(int)sight->x, -HER_FLOOR * e->floor, (int)sight->z},
                           .dist = (int)sight->dist, .runs = sight->runs, .shot = sight->heard, .alive = 1, .may = may,
                           .taken = another_has_her(s, e->slot), .player = s->progress.player, .frames = frames, .route = route,
                           .ctx = &from, .rnd = rnd};
        const int up = v.her[1] - c->pos[1];
        v.touches = sight->same_floor && sight->dist < SHE_IS_THIS_WIDE + c->radius && up < SHE_IS_THIS_HIGH + PE_RE2_CROW_SITS_UP;
        int16_t m[3][3];
        int32_t t[3];
        if (host->part_matrix && host->part_matrix(host->ctx, 2u + e->slot, FOOT, m, t) > 0) {
            const double at[2] = {t[0] - c->pos[0], t[2] - c->pos[2]};
            for (int i = 0; i < 2 && k->footed; i++) v.stride[i] = abs((int)lround(at[i] - k->foot[i])) < 400 ? (int)lround(at[i] - k->foot[i]) : 0;
            k->foot[0] = at[0], k->foot[1] = at[1], k->footed = 1;
        }
        const PeRe2CrowStep step = pe_re2_crow_step(c, &v);
        sounds(s, step.sound);
        for (int i = 0; i < step.feathers; i++) pe_re_scd_enemy_blood(run, e->slot, 0, FEATHER, rnd() << 4);
        if (step.takes) k->grips = 0, grips(s, k, room, e, sight, life, may, &blow);
        if (step.hits && may) blow = (PeReFieldBlow){.move = INTO_HER, .damage = -1};
        shows = step.frame;
        if (!step.takes) c->shows = shows;
    }
    if (c->does != PE_RE2_CROW_WAITS) run->em_alerted[e->slot] = 1;
    if (blow.move >= 0) pe_re_strikes_land(&s->strikes, e->slot, &blow);
    e->x = w[PE_RE_MEMBER_POS_X] = (int16_t)c->pos[0], e->y = w[PE_RE_MEMBER_POS_Y] = (int16_t)c->pos[1];
    e->z = w[PE_RE_MEMBER_POS_Z] = (int16_t)c->pos[2], e->dir = w[PE_RE_MEMBER_CDIR_Y] = (int16_t)c->dir;
    if (!c->glides && e->behaviour & 0x40) e->behaviour &= ~0x40, w[PE_RE_MEMBER_TYPE] = (int16_t)e->behaviour;
    run->em_half[e->slot] = (uint16_t)c->radius;
    run->em_routine[e->slot].move = (uint8_t)c->move, run->em_routine[e->slot].move_cnt = (uint8_t)shows;
    pe_re_scd_routine_frame(run, host, e->slot, (unsigned)c->move, 30);
    return 1;
}
