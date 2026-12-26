/* Unit tests for game-neutral death demo state machine (pe_re_diedemo.c) and RE2 tables (pe_re_diedemo_re2.c). */
#include <assert.h>
#include <stdio.h>

#include "pe_re_diedemo.h"
#include "pe_re_diedemo_re2.h"

int main(void) {
    PeReDieCut cut;
    /* Zombies (0x10..0x1F) map to index 1 (95-frame delay, 91-frame hold) */
    assert(pe_re2_diedemo_cut(0x13, 0, &cut) == 1 && cut.delay_frames == 95 && cut.hold_frames == 91);
    /* Evolved Licker (0x24) -> index 14 (10-frame delay) */
    assert(pe_re2_diedemo_cut(0x24, 0, &cut) == 14 && cut.delay_frames == 10 && cut.hold_frames == 96);
    /* Poison Ivy (0x39) remaps to Ivy (0x2E) -> index 6 (0-frame delay) */
    assert(pe_re2_diedemo_cut(0x39, 0, &cut) == 6 && cut.delay_frames == 0);
    /* G4 upright (0x34, type even) -> index 15 (0 delay); transformed (type odd) -> index 12 (95 delay) */
    assert(pe_re2_diedemo_cut(0x34, 0, &cut) == 15 && cut.delay_frames == 0);
    assert(pe_re2_diedemo_cut(0x34, 1, &cut) == 12 && cut.delay_frames == 95);
    /* G5 (0x36) -> index 13 (100-frame delay, 8600 radius) */
    assert(pe_re2_diedemo_cut(0x36, 0, &cut) == 13 && cut.delay_frames == 100 && cut.radius == 8600);

    /* Full sequence: delay -> blood fade ramp -> clear_esp once -> hold -> done */
    PeReDieDemo d;
    PeReDieStep s;
    pe_re_diedemo_init(&d);
    assert(d.state == PE_DIEDEMO_IDLE);
    pe_re2_diedemo_cut(0x24, 0, &cut);
    pe_re_diedemo_start(&d, &cut, 1, 1);
    assert(d.state == PE_DIEDEMO_DELAY);
    int cleared = 0, frames = 0;
    while (d.state != PE_DIEDEMO_DONE && frames < 500) {
        pe_re_diedemo_tick(&d, &s);
        cleared += s.clear_esp;
        frames++;
    }
    assert(d.state == PE_DIEDEMO_DONE && s.done == 1 && s.fade_alpha == 255 && cleared == 1);
    assert(frames > 100 && frames < 200);

    /* Timer-expired (non-blood) ramp accelerates slower (+2 vs +24) */
    PeReDieCut plain = {.delay_frames = 0, .hold_frames = 0};
    pe_re_diedemo_start(&d, &plain, 0, 0);
    assert(d.state == PE_DIEDEMO_FADE);
    int plain_frames = 0;
    while (d.state != PE_DIEDEMO_DONE && plain_frames < 500) {
        pe_re_diedemo_tick(&d, &s);
        plain_frames++;
    }
    assert(d.state == PE_DIEDEMO_DONE && plain_frames > 30 && plain_frames < 80);

    /* DIEDEMO.C Spiral_move: camera orbits target, shrinks radius, eases look_y toward target.y - 300 */
    pe_re2_diedemo_cut(0x36, 0, &cut);
    PeReDieCamera cam;
    const int32_t tgt[3] = {1000, -1800, 2000};
    pe_re_diedemo_spiral_init(&cam, &cut, tgt, 0);
    const int32_t r0 = cam.radius, t0 = cam.theta;
    for (int i = 0; i < 10; i++) pe_re_diedemo_spiral_step(&cam, tgt);
    assert(cam.radius == r0 - 10 * cut.p_radius);
    assert(cam.theta == ((t0 - 10 * cut.p_rad) & 0xFFF));
    assert(cam.look[1] < tgt[1]);

    puts("re diedemo passed");
    return 0;
}
