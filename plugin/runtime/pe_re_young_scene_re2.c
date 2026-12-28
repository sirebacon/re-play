#include <math.h>
#include "pe_re_game_re2.h"
#include "pe_enemy_young_scene_re2.h"

static int roll(void *ctx) {
    PeReScdRun *run = ctx;
    return pe_re_esp_rnd(&run->esp) & 255;
}

/* Em27_mv03: the scene's young is carried on enemy slot 2, part 0. */
static void attach(PeReScdRun *run, const PeReScdHost *host, int slot, int mode) {
    int16_t *w = run->works[2 + slot], *carrier = run->works[4];
    PeReEnemyRoutine *r = &run->em_routine[slot];
    if (!carrier[0]) return;
    const int offset[] = {mode == 1 ? 0 : r->base[0] + 100, mode == 1 ? -400 : r->base[1], mode == 1 ? -200 : -100};
    int16_t matrix[3][3] = {{0}};
    int32_t at[3] = {carrier[PE_RE_MEMBER_POS_X], carrier[PE_RE_MEMBER_POS_Y], carrier[PE_RE_MEMBER_POS_Z]};
    const int known = host && host->part_matrix ? host->part_matrix(host->ctx, 4, 0, matrix, at) : 0;
    if (known != 1) {
        const double a = carrier[PE_RE_MEMBER_CDIR_Y] * acos(-1.0) / 2048;
        matrix[0][0] = matrix[2][2] = (int16_t)lround(4096 * cos(a));
        matrix[0][2] = (int16_t)lround(4096 * sin(a));
        matrix[2][0] = -matrix[0][2];
        matrix[1][1] = 4096;
    }
    for (int i = 0; i < 3; ++i) {
        int delta = 0;
        for (int j = 0; j < 3; ++j) delta += matrix[i][j] * offset[j];
        w[PE_RE_MEMBER_POS_X + i] = (int16_t)(at[i] + (delta >> 12));
    }
    w[PE_RE_MEMBER_CDIR_Y] = carrier[PE_RE_MEMBER_CDIR_Y];
}

void pe_re2_young_scene(PeReScdRun *run, const PeReScdHost *host, int slot) {
    int16_t *w = run->works[2 + slot];
    PeReEnemyRoutine *r = &run->em_routine[slot];
    const int step = w[PE_RE2_MEMBER_ROUTINE2];
    if (step < 0 || step > 11) return;
    r->step = (uint8_t)step;
    const int ground = -1800 * w[PE_RE_MEMBER_NFLOOR];
    const int ended = step == 6 && r->base[2];
    const int landing = step == 9 && w[PE_RE_MEMBER_POS_Y] + r->spd[1] > ground;
    const PeYoungSceneFrame frame = pe_re2_young_scene_step(&r->step, &r->timer, w[PE_RE_MEMBER_SCE_FREE0],
                                                            r->move, ended, landing, roll, run);
    if (r->move != frame.move) r->move_cnt = 0;
    w[PE_RE2_MEMBER_ROUTINE2] = r->step;
    run->em_part_hidden[slot] = frame.hidden;
    if (frame.release && run->works[4][0]) {
        run->works[4][PE_RE_MEMBER_ROUTINE0] = 8;
        run->works[4][PE_RE_MEMBER_ROUTINE1] = run->works[4][PE_RE2_MEMBER_ROUTINE2] = 0;
    }
    if (frame.effect) pe_re_scd_enemy_blood(run, slot, frame.effect == 0x107D0 ? 4 : 0, frame.effect, w[PE_RE_MEMBER_CDIR_Y]);
    if (step == 8) {
        r->spd[1] = 100;
        pe_re_scd_enemy_blood(run, slot, 0, 0x1388, w[PE_RE_MEMBER_CDIR_Y]);
    }
    if (step == 5) {
        r->base[0] = r->base[1] = 0;
    }
    if (frame.attached == 2 && step != 7) {
        int16_t travel[3];
        pe_re_scd_routine_travel(run, host, slot, 6, travel);
        r->base[0] += travel[0];
        r->base[1] += travel[1];
    }
    if (frame.attached) attach(run, host, slot, frame.attached);
    if (frame.advance) {
        const int16_t speed[] = {300, 0, 0};
        pe_re_scd_routine_goes(run, slot, speed);
        w[PE_RE_MEMBER_POS_Y] += r->spd[1];
        r->spd[1] += r->timer++ * 15;
        if (w[PE_RE_MEMBER_POS_Y] > ground) {
            w[PE_RE_MEMBER_POS_Y] = (int16_t)ground;
            r->step = w[PE_RE2_MEMBER_ROUTINE2] = 10;
        }
    }
    if (frame.turn) {
        if (step == 10) {
            r->spd[0] = 80;
            r->timer = 0;
            r->base[0] = (roll(run) & 31) + 20;
        }
        pe_re_scd_routine_turns(run, slot, w[PE_RE_MEMBER_SCE_FREE0], w[PE_RE_MEMBER_SCE_FREE1], frame.turn);
        if (r->spd[0] < 60) r->spd[0] = 60;
        if (r->spd[0] > 150) r->spd[0] -= 30;
        if (!r->timer--) r->timer = 10;
        r->spd[0] += r->timer > 5 ? r->timer * 4 : -40;
        const int16_t speed[] = {r->spd[0], 0, 0};
        pe_re_scd_routine_goes(run, slot, speed);
    }
    r->base[2] = pe_re_scd_routine_frame(run, host, slot, frame.move, frame.move == 6 ? 60 : frame.move == 4 || frame.move == 5 ? 20 : 10);
}
