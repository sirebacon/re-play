#include <assert.h>
#include <stdlib.h>
#include "pe_re_session.h"
#include "pe_imp_logic.h"
#include "pe_enemy_mr_x_re2.h"

static int frames(void *ctx, unsigned slot, unsigned bank, unsigned move) {
    (void)ctx;
    assert(slot == 0 && bank == PE_RE_CLIP_SUB0 && move == 11);
    return 3;
}

static void room_handoff(void) {
    const uint8_t rdt[] = {[8 + 17 * 4] = 100, [100] = 2, 0, 1, 0};
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    assert(builder && !pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    static PeReSession s;
    s.game = pe_re_game_named("re2");
    s.logic = pe_imp_logic_finish(builder);
    assert(s.logic);
    const PeReScdHost host = {.clip_frames = frames};
    pe_re_scd_run(s.logic, &s.progress.flags, &host, &s.run);
    int16_t *w = s.run.works[2];
    w[0] = 1;
    w[PE_RE_MEMBER_ID] = 0x2A;
    w[PE_RE_MEMBER_SCE_FREE0] = 1;
    assert(!pe_re_session_beaten(&s, 0, 0xFF));
    assert(s.run.em_dead[0] && !w[PE_RE_MEMBER_SCE_FREE0]);
    PeReSceneActor actor;
    for (int tick = 0; tick < 10; tick++) {
        if (tick == 1 || tick == 4) w[PE_RE_MEMBER_SCE_FREE0] = 1;
        pe_re_scd_tick(s.logic, &s.progress.flags, &host, &s.run);
        assert(pe_re_scd_scene_actors(&s.run, &actor, 1) == 1);
        assert(actor.move == (tick < 2 ? 10 : 11));
        if (tick >= 2) assert(actor.frame == (tick < 5 ? 0 : tick == 5 ? 1 : 2));
        if (tick == 1) assert(!w[PE_RE_MEMBER_SCE_FREE0]);
    }
    free(s.logic);
}

/* EM2A.C Em2a_init: his own moves are sub 0's, except of Type 7; nobody else's are */
static void own_moves(void) {
    static PeReScdRun run;
    run.works[2][PE_RE_MEMBER_ID] = 0x2A;
    assert(pe_re_scd_routine_bank(&run, 0) == PE_RE_CLIP_SUB0);
    run.works[2][PE_RE_MEMBER_TYPE] = 0x307;
    assert(pe_re_scd_routine_bank(&run, 0) == PE_RE_CLIP_OWN);
    run.works[2][PE_RE_MEMBER_TYPE] = 0, run.works[2][PE_RE_MEMBER_ID] = 0x22;
    assert(pe_re_scd_routine_bank(&run, 0) == PE_RE_CLIP_OWN);
    run.works[2][PE_RE_MEMBER_ID] = 0x2A, run.scene[0] = (PeReSceneMotion){0};
    pe_re_scd_routine_clip(&run, NULL, 0, 6);
    assert(run.scene[0].bank == PE_RE_CLIP_SUB0 && run.scene[0].move == 6);
}

int main(void) {
    room_handoff();
    own_moves();
    /* Em2a_Damage, Em2a_damage_ck, Em2a_dm_no, Em2a_dm_f, Em2a_dm_b */
    for (unsigned choice = 0; choice < 4; choice++) {
        PeRe2MrX x = {0};
        for (unsigned i = 0; i < 4; i++)
            assert(pe_re2_mr_x_hit(&x, 0, 1, choice, 0) == (i == choice ? 9 : 0));
        assert(pe_re2_mr_x_hit(&x, 1, 0, 0, 1) == 5);
        assert(pe_re2_mr_x_hit(&x, -1, 1, 0, 0) == 10);
        assert(x.frame == 0);
    }
    PeRe2MrX x = {0};
    assert(pe_re2_mr_x_hit(&x, 1, 0, 0, 0) == 4);

    /* Em2a_dm_down */
    assert(pe_enemy_mr_x_down(PE_X_WAIT, 0, 1) == PE_X_WAIT);
    assert(pe_enemy_mr_x_down(PE_X_WAIT, 1, 0) == PE_X_FIRST);
    assert(pe_enemy_mr_x_down(PE_X_FIRST, 0, 1) == PE_X_FIRST);
    assert(pe_enemy_mr_x_down(PE_X_FIRST, 1, 0) == PE_X_PLAY);
    assert(pe_enemy_mr_x_down(PE_X_PLAY, 0, 0) == PE_X_PLAY);
    assert(pe_enemy_mr_x_down(PE_X_PLAY, 0, 1) == PE_X_DOWN);
    assert(pe_enemy_mr_x_down(PE_X_DOWN, 1, 1) == PE_X_DOWN);
    return 0;
}
