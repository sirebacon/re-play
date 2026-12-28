#include "pe_enemy_young_walk_re2.h"
#include <string.h>

static int turn_to(int bearing, int speed) {
    const int error = (bearing + speed) & 0xFFF;
    if (error < 2 * speed) return 0;
    return error > 0x800 ? -speed : speed;
}

void pe_re2_young_walk_begin(PeYoungWalk *walk) {
    *walk = (PeYoungWalk){.routine = 1, .speed = 80};
}

/* EM27.C Em27_mv01_br, Em27_mv01: pulse the speed and move along the delayed heading from EM_MAIN. */
static void walk_step(PeYoungWalk *w, PeYoungStep *s, int route, int bearing, int (*rnd)(void)) {
    if (!w->phase) {
        w->timer = (rnd() & 31) + 20;
        w->turn = w->beat = 0;
        w->phase = 1;
    }
    w->speed -= 10;
    if (w->speed < 30) w->speed = 30;
    if (w->speed > 120) w->speed -= 30;
    if (!w->beat--) {
        w->beat = (rnd() & 15) + 10;
        w->half = w->beat >> 1;
    }
    w->speed += w->beat > w->half ? w->beat * 3 : -20;
    const int turn = turn_to(route, 16);
    if (!(rnd() & 3) && (rnd() & 1)) s->turn = turn_to(bearing, -32);
    if (turn > 0) {
        w->turn += 4;
        if (w->turn < -64) w->turn += 8;
        if (w->turn < -128) w->turn += 16;
        if (w->turn < -256) w->turn += 16;
    } else if (turn < 0) {
        w->turn -= 4;
        if (w->turn > -64) w->turn -= 8;
        if (w->turn > 128) w->turn -= 16;
        if (w->turn > 256) w->turn -= 16;
    }
    s->turn += w->turn;
    s->speed = w->speed;
    s->direction = w->headings[0];
    if (!--w->timer) {
        if (rnd() & 1) {
            w->routine = rnd() & 1 ? 7 : 5;
            w->phase = 0;
        }
        w->timer = (rnd() & 31) + 20;
    }
}

/* Em27_mv02: launch, turn in flight, then use the existing Em27_mv04 grip at close range. */
static void jump_step(PeYoungWalk *w, PeYoungStep *s, int distance, int bearing, int may, int (*rnd)(void)) {
    if (!w->phase) {
        w->vertical = -180;
        w->speed += 200;
        if (w->speed > 300) w->speed = 300;
        w->timer = 0;
        w->phase = 1;
    }
    s->move = w->phase == 1 ? 2 : 3;
    s->turn = turn_to(bearing, 0x28);
    s->speed = w->speed;
    w->height -= w->vertical;
    w->vertical += w->timer++ * 15;
    if (w->vertical > 0) w->phase = 2;
    if (w->height < 0) {
        w->height = 0;
        w->speed -= 150;
        w->routine = rnd() & 1 ? 7 : 1;
        w->phase = 0;
    }
    s->grip = distance < 700 && may;
}

/* Em27_mv05 and Em27_mv07: slow to a stop, wait, then restart or rush with move 13. */
static void pause_step(PeYoungWalk *w, PeYoungStep *s, int distance, int bearing, int ended, int (*rnd)(void)) {
    const int rush = w->routine == 7;
    if (!w->phase) w->phase = 1, w->timer = 0;
    if (w->phase == 1) {
        s->move = rush ? 0 : 1;
        s->turn = turn_to(bearing, rush ? 0x40 : 0x100);
        s->speed = w->speed;
        w->speed -= w->timer++ * (rush ? 5 : 2);
        if (w->speed < 0) {
            w->phase = 2;
            w->timer = (rnd() & 31) + (rush ? 60 : 30);
        }
    } else if (w->phase == 2) {
        s->move = rush ? 0 : 1;
        if (rush && distance < 2500) {
            s->move = 13;
            s->turn = turn_to(bearing, 0x100);
            w->phase = 3;
        } else {
            if (!rush && turn_to(bearing, 0x200)) s->turn = turn_to(bearing, 0x80);
            if (!w->timer--) {
                if (rush || (rnd() & 1)) {
                    w->routine = 1;
                    w->phase = 0;
                    if (rush) w->speed = 80;
                } else w->phase = 3;
            }
        }
    } else if (rush) {
        s->move = 13;
        if (ended) w->routine = 1, w->phase = 0, w->speed = 100;
    } else {
        s->speed = w->speed;
        s->turn = turn_to(bearing, -8);
        w->speed += 10;
        if (w->speed > 100) w->routine = 1, w->phase = 0, w->speed = 100;
    }
}

/* EM27.C Em27_Move, Em27_Move_type00: check the branch before dispatching the current move. */
PeYoungStep pe_re2_young_walk_step(PeYoungWalk *w, int distance, int bearing, int route, int facing,
                                   int may, int ended, int (*rnd)(void)) {
    PeYoungStep s = {.direction = facing};
    if (w->routine == 1 && distance < 3000 && !turn_to(bearing, 0x80)) w->routine = 2, w->phase = 0;
    if (w->routine == 1) walk_step(w, &s, route, bearing, rnd);
    else if (w->routine == 2) jump_step(w, &s, distance, bearing, may, rnd);
    else if (w->routine == 5 || w->routine == 7) pause_step(w, &s, distance, bearing, ended, rnd);
    else return s;   /* move 0 is idle. Scene, grip and birth have their own controllers. */
    memmove(w->headings, w->headings + 1, 5 * sizeof(int));
    w->headings[5] = (facing + s.turn) & 0xFFF;
    return s;
}
