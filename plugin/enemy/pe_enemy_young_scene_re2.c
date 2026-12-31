#include "pe_enemy_young_scene_re2.h"

/* EM27.C Em27_Init and Em27_mv03. The room script writes step 3; the person it rides in writes 5 at its room move's
 * frame 70, and Irons moves it on twice more (SPL_SP.C Spl_sp40_00, Spl_sp44_00; pe_re_carrier_re2.c). */
PeYoungSceneFrame pe_re2_young_scene_step(uint8_t *step, uint8_t *timer, int signal, int current,
                                         int ended, int grounded, int (*rnd)(void *), void *ctx) {
    static const int motions[] = {4, 4, 5, 4, 5, 5, 4, 5};
    PeYoungSceneFrame out = {.move = current};
    switch (*step) {
    case 0:
        *timer = 5;
        *step = 1;
        /* fall through */
    case 1:
        out.move = 4;
        out.hidden = 0x3FF;
        if (signal & 1) {
            *step = 2;
            out.hidden = 0x1F;
            out.release = 1;
        }
        break;
    case 2:
        out.hidden = 0x1F;
        out.attached = 1;
        if (!(*timer)--) {
            out.move = motions[rnd(ctx) & 7];
            *timer = (rnd(ctx) & 7) + 8;
            out.effect = 0x107D0;
        }
        break;
    case 3:
        *step = 4;
        out.move = 0;
        out.hidden = 0x3FF;
        break;
    case 4:
        out.hidden = 0x3FF;
        break;
    case 5:
        *step = 6;
        out.move = 6;
        out.effect = 0x20FA0;
        out.attached = 2;
        break;
    case 6:
        out.attached = 2;
        if (ended) {
            *step = 8;
            out.move = 14;
        }
        break;
    case 7:
        out.attached = 2;
        break;
    case 8:
        *step = 9;
        *timer = 0;
        out.move = 3;
        out.effect = 0x10FA0;
        /* fall through */
    case 9:
        out.advance = 300;
        if (grounded) *step = 10;
        break;
    case 10:
        *step = 11;
        *timer = 0;
        out.move = 0;
        /* fall through */
    case 11:
        out.turn = 16;
        break;
    }
    return out;
}
