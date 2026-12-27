/* A shot of RE2's guns in a room, on made-up clips and rooms: the raise, the turn, the rounds each gun spends, what it draws,
 * the way its barrel points, what it strikes (pe_re_shot_re2.h), and the tentacles in a hole it is fired at (pe_re_holes_re2.c). */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pe_re_game_re2.h"
#include "pe_re_game_pack.h"
#include "pe_re_session.h"
#include "pe_re_shot_re2.h"

enum { RAISE = 6, FIRE = 25 };
static int frames(int move, void *ctx) { (void)ctx; return move == 9 ? RAISE : FIRE; }
static int s_rounds;
static int spend(void *ctx) { (void)ctx; return s_rounds > 0 && s_rounds--; }

/* One shot to its end: the frames it fired for, the rounds it spent, the clip it fired with */
static int shot(int weapon, int rounds, int dir, int want, int *spent, int *move, int *empty) {
    PeRe2Shot k = {0};
    PeRe2ShotView v = {.dir = dir, .want = want, .frames = frames, .spend = spend};
    int fired = 0, steps = 0;
    s_rounds = rounds, *spent = *empty = 0, *move = -1;
    assert(pe_re2_shot_begin(&k, weapon) && !pe_re2_shot_begin(&k, weapon));
    for (;; steps++) {
        const PeRe2ShotStep did = pe_re2_shot_step(&k, &v);
        assert(steps < 200 && abs(did.turn) <= PE_RE2_SHOT_TURNS);
        v.dir = (v.dir + did.turn) & 0xFFF;
        if (did.fires) assert(v.dir == want && did.frame == fired && did.fires == ++fired), *move = did.move;
        else assert(did.move == 9 || did.move == -1);
        *spent += did.spent, *empty += did.clicks;
        if (did.move < 0) break;
    }
    assert(!k.step);
    return fired;
}

static void steps(void) {
    int spent, move, empty;
    PeRe2Shot k = {0};
    assert(!pe_re2_shot_begin(&k, 1) && !pe_re2_shot_begin(&k, 20));
    assert(shot(2, 10, 0, 0, &spent, &move, &empty) == FIRE && spent == 1 && move == 12 && !empty);
    assert(shot(2, 0, 0, 0, &spent, &move, &empty) == 0 && !spent && empty == 1);
    assert(shot(4, 10, 0, 0, &spent, &move, &empty) == FIRE && spent == 3);
    assert(shot(15, 90, 100, 4000, &spent, &move, &empty) == FIRE && spent == 9 && move == 13);  /* the short way round */
    assert(shot(16, 90, 0, 2048, &spent, &move, &empty) == FIRE && spent == 4 && move == 13);
    assert(shot(16, 2, 0, 0, &spent, &move, &empty) == 16 && spent == 2 && !empty);              /* it runs dry */
    assert(shot(14, 90, 0, 0, &spent, &move, &empty) == FIRE && move == 10);
}

static void marks(void) {
    PeReGunEffect e[PE_RE2_SHOT_MARKS];
    assert(pe_re2_shot_marks(2, 1, e) == 2 && e[0].bit == 0x30A0E00 && pe_re2_shot_marks(2, 2, e) == 0 && pe_re2_shot_marks(2, 3, e) == 3);
    assert(pe_re2_shot_marks(9, 1, e) == 6 && e[1].flies && e[1].speed[1] == 600);
    assert(pe_re2_shot_marks(10, 1, e) == 3 && e[1].faces && !e[1].flies);
    for (int n = 1; n < 12; n++) assert(pe_re2_shot_marks(16, n, e) == (n % 3 == 1));
}

static void hand(void) {
    int16_t m[3][3], data[2 * 48] = {0};
    pe_re2_shot_hand(NULL, 0, 0, m);                       /* level, the way she faces */
    assert(m[0][1] == 4096 && !m[1][1] && !m[2][1] && m[1][0] == -4096);
    pe_re2_shot_hand(NULL, 0, 1024, m);
    assert(!m[0][1] && m[2][1] == -4096);
    PeImpMove up = {.frames = 2, .data = data};
    data[48 + 3 + 9 * 3 + 2] = -1024, data[48 + 3 + 11 * 3 + 2] = -512;      /* the arm out, the hand up from it */
    pe_re2_shot_hand(&up, 0, 0, m);
    assert(m[1][1] == 4096);                               /* hanging */
    pe_re2_shot_hand(&up, 9, 0, m);                        /* its last frame stays */
    assert(m[0][1] == 2896 && m[1][1] == -2896);
}

static void strikes(void) {
    static const int32_t at[3] = {0, -3000, 0};
    assert(pe_re2_shot_rises(2, -3000) && !pe_re2_shot_rises(2, -1000) && pe_re2_shot_rises(7, 0) && !pe_re2_shot_rises(7, -3500));
    for (int w = 9; w <= 18; w++) if (w != 12 && w != 13 && w != 15) assert(!pe_re2_shot_rises(w, -2500));
    assert(pe_re2_shot_meets(at, 0, 100, 300, 100, 0, 1400, -3000, 0) && !pe_re2_shot_meets(at, 0, 100, 300, 100, 0, 1600, -3000, 0));
    assert(pe_re2_shot_meets(at, 0, 100, 300, 100, 1, 1600, -3000, 0));      /* each one tried widens it */
    assert(!pe_re2_shot_meets(at, 2048, 100, 300, 100, 0, 1400, -3000, 0) && !pe_re2_shot_meets(at, 0, 100, 300, 100, 0, 200, -1000, 0));
    assert(pe_re2_shot_meets(at, 1024, 100, 300, 100, 0, 0, -3000, -1400));
}

/* ---- the tentacles ---- */
static PeReSession *s_room;
static int part_at(unsigned work, unsigned part, double r[3][3], double t[3]) {
    (void)part;
    memset(r, 0, 9 * sizeof(double));
    if (!work) return 0;
    const int16_t *w = s_room->run.works[work];
    for (int i = 0; i < 3; i++) r[i][i] = 1, t[i] = w[PE_RE_MEMBER_POS_X + i];
    return 1;
}
static int round_of(void) { return spend(NULL); }

static void open_room(PeReSession *s, int item) {
    s_room = s, s_rounds = 50;
    s->room_loads++, s->part_matrix = part_at, s->fire_round = round_of, s->run.ran = 1;
    s->progress.equipped_weapon = (uint8_t)item;
    pe_re_flag_set(&s->progress.flags, 5, 0x14, 0);
    for (int slot = 0; slot < 2; slot++) {
        int16_t *w = s->run.works[2 + slot];
        w[0] = 1, w[PE_RE_MEMBER_ID] = 0x2F, w[PE_RE_MEMBER_TYPE] = (int16_t)(0x20 + slot);
        w[PE_RE_MEMBER_POS_X] = (int16_t)(-2000 - 100 * slot), w[PE_RE_MEMBER_POS_Y] = -3000;
        s->run.em_generation[slot]++;
        assert(pe_re2_hole_frame(&s->run, NULL, slot));
    }
}
/* R1, and frames of the room until she is free again */
static void fires(PeReSession *s) {
    int n = 0;
    assert(pe_re2_holes_fired(s) && pe_re_session_controls_locked(s) && !pe_re2_holes_fired(s));
    for (; s->run.shooting; n++) assert(n < 200), pe_re2_holes_after(s);
    assert(!pe_re_session_controls_locked(s) && s->cdir_y == 2048);
}

static void tentacles(void) {
    PeReSession *s = calloc(1, sizeof *s);
    assert(s);
    s_room = s, s->part_matrix = part_at, s->fire_round = round_of;
    assert(!pe_re2_holes_fired(s));                        /* nothing to shoot at */
    open_room(s, 0);
    for (int n = 1; n <= 5; n++) fires(s), assert(pe_re_flag(&s->progress.flags, 5, 0x14) == (n == 5));
    assert(s_rounds == 45 && !s->run.em_shape[0].on);

    open_room(s, 0);                                       /* she keeps her aim while the room says something */
    assert(pe_re2_holes_fired(s));
    pe_re2_holes_after(s);
    pe_re_flag_set(&s->progress.flags, PE_RE_FG_STOP, PE_RE_STOP_PLAYER, 1);
    const PeReSceneMotion was = s->run.pl_motion[0];
    for (int n = 0; n < 60; n++) pe_re2_holes_after(s);
    assert(s->run.shooting && s->run.pl_motion[0].elapsed == was.elapsed);
    pe_re_flag_set(&s->progress.flags, PE_RE_FG_STOP, PE_RE_STOP_PLAYER, 0);
    s->hurt_left = 5;                                      /* and lets go of it when she is hurt */
    pe_re2_holes_after(s);
    assert(!s->run.shooting && s_rounds == 50);
    s->hurt_left = 0;
    s->run.held_by = 1;
    assert(!pe_re2_holes_fired(s));
    free(s);
}

int main(void) {
    steps(), marks(), hand(), strikes(), tentacles();
    char id[64];                                           /* a gun only the other of the two has is held as the other holds it */
    const PeReGamePack *pack = pe_re_game_pack("re2");
    assert(!pack->weapon_moves(0, 9, id, sizeof id) && !strcmp(id, "re2:weapon/pl01w09/moves"));
    assert(!pack->weapon_moves(1, 16, id, sizeof id) && !strcmp(id, "re2:weapon/pl00w10/moves"));
    assert(!pack->weapon_moves(1, 15, id, sizeof id) && !strcmp(id, "re2:weapon/pl01w0f/moves"));
    assert(pack->weapon_moves(0, 19, id, sizeof id));
    printf("ok: a shot at what hangs in a room\n");
    return 0;
}
