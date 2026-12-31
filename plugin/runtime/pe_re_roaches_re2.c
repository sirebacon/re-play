/* RE2's cockroaches (EM29.C) in their sewer pipe, 4-0B and 4-0F: where they run, their flight at her, how they sit on her
 * and shake off, and her death of them. She is held for as long as one is on her (PeReSession.held); they start no fight.
 * RE-Play's own code; what each does is its own rules' (pe_enemy_roach_re2.h), a frame of them a field tick. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "pe_enemy_roach_re2.h"
#include "pe_re_battle_rules.h"
#include "pe_re_game_re2.h"
#include "pe_re_walls.h"
#include "re_host.h"

enum { SHERRY = 15, HER_ROOM_MOVE = 15, HER_CRY = 0, CRUSHED = 0x100C00, ITS_GROUND = 0x400, NOTHING_TOUCHES = 2 };

static struct {
    const PeReSession *of;
    unsigned loads;
    PeRe2Roaches all;
    struct { PeRe2Roach r; uint32_t generation; uint8_t begun; } at[PE_RE_BODIES_MAX];
    int held;                        /* frames she has been held */
} s_pipe;                            /* not saved, and begun again in each room */

static PeReSession *s_now;
static int rnd(void) { return (int)(pe_re_esp_rnd(&s_now->run.esp) & 0xFF); }

typedef struct { PeReSession *s; const PeReScdHost *host; const PeRe2RoomCollision *room; const PeReFieldSight *sight; int slot; } From;

static int frames(void *ctx, int move) {
    const From *f = ctx;
    const int n = f->host->clip_frames ? f->host->clip_frames(f->host->ctx, (unsigned)f->slot, PE_RE_CLIP_OWN, (unsigned)move) : 0;
    return n > 0 ? n : 30;
}
static int ground(void *ctx, const int pos[3]) { return pe_re_walls_ground(((const From *)ctx)->room, pos, 1, ITS_GROUND, NULL); }

/* Her part as she was last drawn: where it is, and its turn when `turn` is asked for */
static int limb(int grip, double r[3][3], double at[3]) {
    const ReHost *h = re_host();
    return h && RE_HOST_HAS(h, player_limb) && h->player_limb(pe_re2_roach_grip[grip].part, r, at);
}
static int spot(void *ctx, int grip, int out[3]) {
    const From *f = ctx;
    double r[3][3], at[3];
    if (!limb(grip, r, at)) {                              /* she isn't drawn: her middle */
        out[0] = (int)f->sight->x, out[1] = f->s->floor * -1800 - 1200, out[2] = (int)f->sight->z;
        return 1;
    }
    const int16_t *off = pe_re2_roach_grip[grip].at;
    for (int i = 0; i < 3; i++) out[i] = (int)lround(at[i] + r[i][0] * off[0] + r[i][1] * off[1] + r[i][2] * off[2]);
    return 1;
}

static void sounds(PeReSession *s, int n) {
    unsigned first = 0;
    const PeReBattleRules *rules = pe_re_battle_rules(s->game->game);
    const int bank = n >= 0 && rules && rules->battle_sounds ? rules->battle_sounds(PE_RE2_ROACH, &first) : -1;
    if (bank >= 0) pe_re_scd_enemy_sound(&s->run, bank, first + (unsigned)n);
}

/* How she takes it (Em29_Pl00, Em29_Pl0f): the clips they bring for her, the first once and then the other over and over;
 * Sherry has the room's own. It begins again, with her cry, as each one lands (Em29_fly). */
static void holds_her(PeReSession *s, const PeReScdHost *host, int slot) {
    PeReHeldPlayer *h = &s->held;
    if (!s_pipe.all.on_her) { h->on = 0, s_pipe.held = 0; return; }
    const int n = s_pipe.held++, first = host->clip_frames ? host->clip_frames(host->ctx, (unsigned)slot, PE_RE_CLIP_SUB1, 0) : 0;
    *h = (PeReHeldPlayer){.on = 1, .loads = s->room_loads, .kind = PE_RE2_ROACH, .died = h->died};
    if (s->player_id == SHERRY) h->room_clip = h->loop = 1, h->move = HER_ROOM_MOVE, h->frame = (unsigned)n;
    else if (n < first) h->move = 0, h->frame = (unsigned)n;
    else h->move = 1, h->loop = 1, h->frame = (unsigned)(n - first);
}

/* As it is drawn: what it sits on (the wall, or a part of her), and its own turn there */
typedef struct { int16_t lies[3]; int turn[3]; } Seat;
static Seat seat_of(const PeRe2Roach *r) {
    Seat on = {{0}, {0, r->dir & 0xFFF, 0}};
    double part[3][3], at[3];
    if (r->does == PE_RE2_ROACH_CLINGS && limb(r->grip, part, at)) {
        pe_re_scd_turn_of(part, on.lies);
        for (int i = 0; i < 3; i++) on.turn[i] = pe_re2_roach_grip[r->grip].turn[i];
    } else {
        for (int i = 0; i < 3; i++) on.lies[i] = (int16_t)(r->lies[i] & 0xFFF);
    }
    return on;
}

/* A frame of roach `n`; `from.slot` is a work of theirs, for the clips' lengths */
static PeRe2Roach *goes(From *from, int n) {
    PeReSession *s = from->s;
    PeRe2Roach *r = &s_pipe.at[n].r;
    double her_y;
    if (!pe_imp_re2_ground(from->room, from->sight->x, from->sight->z, &her_y)) her_y = -1800.0 * s->floor;
    const PeRe2RoachView v = {.her = {(int)from->sight->x, (int)her_y, (int)from->sight->z},
                              .dist = (int)hypot(from->sight->x - r->pos[0], from->sight->z - r->pos[2]),
                              .walks = s->walk != PE_RE_TANK_STAND && !pe_re_session_held(s), .alive = !s->run.player_hidden,
                              .press = s->pressed, .spot = spot, .frames = frames, .ground = ground, .ctx = from, .rnd = rnd};
    const PeRe2RoachStep step = pe_re2_roach_step(r, &s_pipe.all, &v);
    sounds(s, step.sound);
    if (step.crushed) {
        const int16_t at[3] = {(int16_t)r->pos[0], (int16_t)r->pos[1], (int16_t)r->pos[2]};
        pe_re_session_effect(s, CRUSHED, 0, at);
        pe_re_scd_vibrate(&s->run, 0, 2, 1);
    }
    if (step.took && !s_pipe.all.fatal) {      /* not the one that is her death, nor any after it */
        const int32_t at[3] = {v.her[0], v.her[1], v.her[2]};
        pe_re_session_cry(s, HER_CRY, at);
        s_pipe.held = 0;
    }
    if (step.took) pe_re_scd_vibrate(&s->run, 0, 4, 1), pe_re_scd_vibrate_fade(&s->run, 12, 140, 50, 1);
    return r;
}

/* Once a tick, by the first of them there is: those past the room's last enemy, and how she takes them all */
static void swarm_goes(From *from) {
    PeReSession *s = from->s;
    for (int i = 0; i < PE_RE_SWARM_MAX; i++) {
        const int n = PE_RE_ENEMIES_MAX + i;
        if (s->run.em_swarm[i].kind != PE_RE2_ROACH) continue;
        if (!s_pipe.at[n].begun)
            pe_re2_roach_begin(&s_pipe.at[n].r, (int[3]){s->run.em_swarm[i].x, s->run.em_swarm[i].y, s->run.em_swarm[i].z}, rnd);
        s_pipe.at[n].begun = 1;
        goes(from, n);
    }
    holds_her(s, from->host, from->slot);
    static const uint8_t k_power[] = {0, 60, 90, 120, 150, 170, 190};      /* Em29_vib_pow */
    const int n = s_pipe.all.on_her;
    if (n) pe_re_scd_vibrate(&s->run, 1, 1, k_power[n < 6 ? n : 6]);
    if (s_pipe.all.fatal) s->held.died = 1;
}

int pe_re2_field_roach(PeReSession *s, const PeReScdHost *host, const PeRe2RoomCollision *room, PeReEnemyPlacement *e,
                       const PeReFieldSight *sight) {
    if (e->kind != PE_RE2_ROACH || e->slot >= PE_RE_ENEMIES_MAX) return 0;
    PeReScdRun *run = &s->run;
    int16_t *w = run->works[2 + e->slot];
    s_now = s;
    if (s_pipe.of != s || s_pipe.loads != s->room_loads) memset(&s_pipe, 0, sizeof s_pipe), s_pipe.of = s, s_pipe.loads = s->room_loads;
    if (!s_pipe.at[e->slot].begun || s_pipe.at[e->slot].generation != run->em_generation[e->slot]) {
        w[0] |= NOTHING_TOUCHES;                           /* Em29_Init: she isn't pushed about by them */
        pe_re2_roach_begin(&s_pipe.at[e->slot].r, (int[3]){e->x, e->y, e->z}, rnd);
        s_pipe.at[e->slot].begun = 1, s_pipe.at[e->slot].generation = run->em_generation[e->slot];
    }
    From from = {s, host, room, sight, e->slot};
    const PeRe2Roach *r = goes(&from, e->slot);
    int first = 0;
    while (first < e->slot && !(run->works[2 + first][0] && run->works[2 + first][PE_RE_MEMBER_ID] == PE_RE2_ROACH)) first++;
    if (first == e->slot) swarm_goes(&from);

    const Seat on = seat_of(r);
    memcpy(run->em_lies[e->slot], on.lies, sizeof on.lies);
    w[14] = (int16_t)on.turn[0], w[16] = (int16_t)on.turn[2], e->dir = (int16_t)on.turn[1];
    e->x = w[PE_RE_MEMBER_POS_X] = (int16_t)r->pos[0], e->y = w[PE_RE_MEMBER_POS_Y] = (int16_t)r->pos[1];
    e->z = w[PE_RE_MEMBER_POS_Z] = (int16_t)r->pos[2], w[PE_RE_MEMBER_CDIR_Y] = e->dir;
    run->em_part_hidden[e->slot] = r->wings ? 0 : PE_RE2_ROACH_WINGS;
    run->em_routine[e->slot].move = (uint8_t)r->move, run->em_routine[e->slot].move_cnt = (uint8_t)r->frame;
    pe_re_scd_routine_frame(run, host, e->slot, (unsigned)r->move, 30);
    return 1;
}

int pe_re2_roach_swarm(const PeReSession *s, const PeReSceneActor *like, int n, PeReEnemyPlacement *placed, PeReSceneActor *out, int max) {
    int k = 0;
    if (s_pipe.of != s || s_pipe.loads != s->room_loads) return 0;
    while (k < n && !(like[k].kind == PE_RE2_ROACH && like[k].direct)) k++;
    if (k == n) return 0;                                  /* none of the room's own is drawn by its routine yet */
    like += k, n = 0;
    for (int i = 0; i < PE_RE_SWARM_MAX && n < max; i++) {
        const PeRe2Roach *r = &s_pipe.at[PE_RE_ENEMIES_MAX + i].r;
        if (!s_pipe.at[PE_RE_ENEMIES_MAX + i].begun) continue;
        const Seat on = seat_of(r);
        int16_t turn[3];
        pe_re_scd_turn_on(on.lies, on.turn, turn);
        PeReSceneActor a = *like;
        a.slot = (uint8_t)(PE_RE_ENEMIES_MAX + i), a.move = (uint8_t)r->move, a.start_frame = (uint16_t)r->frame, a.frame = 0;
        a.x = (int16_t)r->pos[0], a.y = (int16_t)r->pos[1], a.z = (int16_t)r->pos[2];
        a.dir_x = turn[0], a.dir = turn[1], a.dir_z = turn[2];
        a.part_hidden = r->wings ? 0 : PE_RE2_ROACH_WINGS;
        out[n] = a;
        placed[n++] = (PeReEnemyPlacement){.slot = a.slot, .kind = PE_RE2_ROACH, .floor = 15, .killed_flag = 0xFF,
                                           .x = a.x, .y = a.y, .z = a.z, .dir = a.dir};
    }
    return n;
}
