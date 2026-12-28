#include <assert.h>
#include "pe_enemy_young_scene_re2.h"

static int roll(void *ctx) { return *(int *)ctx; }

#include "pe_re_game_re2.h"

static void test_room_scene(void) {
    static PeReScdRun run;
    int16_t *young = run.works[2], *carrier = run.works[4];
    young[0] = carrier[0] = 1;
    young[PE_RE_MEMBER_ID] = 0x27;
    young[PE_RE_MEMBER_TYPE] = 1;
    carrier[PE_RE_MEMBER_POS_X] = 1000;
    assert(pe_re2_enemy_change(NULL, NULL, &run, NULL, 0, NULL));
    assert(run.em_part_hidden[0] == 0x3FF);
    young[PE_RE_MEMBER_SCE_FREE0] = 1;
    pe_re2_young_scene(&run, NULL, 0);
    assert(carrier[PE_RE_MEMBER_ROUTINE0] == 8);
    pe_re2_young_scene(&run, NULL, 0);
    assert(young[PE_RE_MEMBER_POS_X] == 1000);
    assert(young[PE_RE_MEMBER_POS_Y] == -400 && young[PE_RE_MEMBER_POS_Z] == -200);
    young[PE_RE2_MEMBER_ROUTINE2] = 5;
    pe_re2_young_scene(&run, NULL, 0);
    assert(run.scene[0].move == 6 && run.scene[0].elapsed == 0);
    run.em_routine[0].base[2] = 1;
    pe_re2_young_scene(&run, NULL, 0);
    assert(run.scene[0].move == 14 && run.scene[0].elapsed == 0);
    pe_re2_young_scene(&run, NULL, 0);
    assert(run.scene[0].move == 3 && young[PE_RE_MEMBER_POS_Y] == 0);
    pe_re2_young_scene(&run, NULL, 0);
    assert(run.scene[0].move == 0 && run.em_routine[0].spd[0] == 120);
}

int main(void) {
    test_room_scene();
    /* Em27_mv03 */
    uint8_t step = 0, timer = 0;
    int value = 2;
    PeYoungSceneFrame out = pe_re2_young_scene_step(&step, &timer, 0, 0, 0, 0, roll, &value);
    assert(out.move == 4 && out.hidden == 0x3FF && step == 1);
    out = pe_re2_young_scene_step(&step, &timer, 1, 4, 0, 0, roll, &value);
    assert(out.release && step == 2 && out.hidden == 0x1F);
    for (int i = 0; i < 5; i++) {
        out = pe_re2_young_scene_step(&step, &timer, 0, 4, 0, 0, roll, &value);
        assert(out.attached == 1 && !out.effect);
    }
    out = pe_re2_young_scene_step(&step, &timer, 0, 4, 0, 0, roll, &value);
    assert(out.move == 5 && out.effect == 0x107D0 && timer == 10);
    step = 3;
    out = pe_re2_young_scene_step(&step, &timer, 0, 5, 0, 0, roll, &value);
    assert(out.move == 0 && step == 4 && out.hidden == 0x3FF);
    step = 5;
    out = pe_re2_young_scene_step(&step, &timer, 0, 0, 0, 0, roll, &value);
    assert(out.move == 6 && out.effect == 0x20FA0 && !out.hidden);
    out = pe_re2_young_scene_step(&step, &timer, 0, 6, 1, 0, roll, &value);
    assert(out.move == 14 && step == 8);
    out = pe_re2_young_scene_step(&step, &timer, 0, 14, 0, 0, roll, &value);
    assert(out.move == 3 && out.advance == 300 && out.effect == 0x10FA0);
    pe_re2_young_scene_step(&step, &timer, 0, 3, 0, 1, roll, &value);
    out = pe_re2_young_scene_step(&step, &timer, 0, 3, 0, 0, roll, &value);
    assert(out.move == 0 && out.turn == 16);
    return 0;
}
