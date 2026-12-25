/* Standalone session actor, cutscene, movement, camera, and script-condition unit tests.
 * Split from pe_mod_re_session_test.c so CTest runs them in parallel. */
#include "pe_mod_re_session_test_helpers.h"

static void test_cutscene_turn(void) {
    PeReActorDestination turn = {.mode = PE_RE_DEST_TURN, .x = 440, .z = 64};
    double x = -16233, z = -12483;
    int facing = 4032;
    CHECK(!pe_re_actor_destination_step(&turn, &x, &z, &facing));
    CHECK(facing == 4096 && x == -16233 && z == -12483);
    for (int i = 0; i < 5; i++)
        CHECK(!pe_re_actor_destination_step(&turn, &x, &z, &facing));
    CHECK(pe_re_actor_destination_step(&turn, &x, &z, &facing));
    CHECK(facing == 4416 && x == -16233 && z == -12483);

    /* Kendo's walk (mode 4, SPL_TBL.H row 8: 0x3C a tick, turn 0x30): turn in place until within 0x15E of
     * the point, then step 60 a tick while steering, stopping within 100 of it. */
    PeReActorDestination walk = {.moving = 1, .mode = 4, .x = 0, .z = 0, .retail = 1, .speed = 0x3C, .turn = 0x30};
    x = -3000, z = 0, facing = 2048 + 1024;                   /* 90 degrees off the point */
    int ticks = 0, turned = 0;
    while (!pe_re_actor_destination_step(&walk, &x, &z, &facing) && ++ticks < 200) {
        if (!walk.phase) CHECK(x == -3000 && z == 0);
        else if (!turned) turned = ticks;
    }
    CHECK(turned > 1 && ticks < 200 && hypot(x, z) < 100 && hypot(x, z) > 0);
    CHECK(ticks - turned >= (3000 - 100) / 0x3C - 1);
    /* mode 9 (Subpl_dir) turns toward the point and arrives without moving */
    PeReActorDestination look = {.moving = 1, .mode = 9, .x = 0, .z = 3000, .retail = 1, .turn = 0x58};
    x = 0, z = 0, facing = 0;
    for (ticks = 0; ticks < 100 && !pe_re_actor_destination_step(&look, &x, &z, &facing); ticks++) {}
    CHECK(ticks < 100 && x == 0 && z == 0 && ((facing - 3072) & 4095) <= 0x15E);
}

/* Plc_dest's clips for a person (Kendo, Id 0x48), as Spl_sce04-09 play them (SPL_SCE.C): the walk is
 * move 0 of sub bank 0, the back steps (modes 7 and 8) moves 0 and 1 of the actor's own bank (the bank
 * Spl_Scenario is handed, SPL.C), played forward, and the idle after arriving move 2 of sub bank 0.
 * Playing sub bank 0's walk (reversed or not) for a back step, or naming the wrong bank, had people walk
 * one way while their legs walked the other. */
static void person_walk_run(uint8_t mode, uint8_t model_type, PeReScdRun *run, PeImpRoomLogic **out) {
    const uint8_t code[] = {
        0x44, 0, 0, 0x48, 0, 0, 0, 0, model_type, 0xff, 0, 0, 0, 0, 0, 0, 0, 0x08, 0, 0, 0, 0,   /* Kendo, slot 0, back to x+ */
        0x2e, 3, 0,                                                    /* work: enemy 0 */
        0x40, 0, mode, 0x10, 0xe8, 0x03, 0, 0                          /* plc_dest: to x 1000 */
    };
    *out = script_room(code, sizeof code);
    CHECK(*out);
    if (!*out) return;
    PeReFlags flags = {0};
    memset(run, 0, sizeof *run);
    pe_re_scd_run(*out, &flags, NULL, run);
}

static const PeReSceneActor *find_actor(PeReSceneActor *actors, int n, unsigned slot) {
    for (int i = 0; i < n; i++)
        if (actors[i].slot == slot) return &actors[i];
    return NULL;
}

static void test_person_walk_clips(void) {
    static const struct { uint8_t mode, bank, move; } k[] = {
        {4, PE_RE_CLIP_SUB0, 0}, {5, PE_RE_CLIP_SUB0, 0}, {7, PE_RE_CLIP_OWN, 0}, {8, PE_RE_CLIP_OWN, 1},
    };
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) {
        static PeReScdRun run;
        PeImpRoomLogic *room = NULL;
        person_walk_run(k[i].mode, i == 2 ? 0x40 : 0, &run, &room);
        if (!room) continue;
        CHECK(run.enemy_dest[0].moving && run.enemy_dest[0].retail && run.enemy_dest[0].mode == k[i].mode);
        PeReSceneActor actors[16];
        int n = pe_re_scd_scene_actors(&run, actors, 16);
        const PeReSceneActor *a = find_actor(actors, n, 0);
        CHECK(a && a->direct && a->clip_bank == k[i].bank && a->move == k[i].move && !a->reverse && a->loop);
        CHECK(a && a->own_from_player == (i == 2));
        /* walk to the point: back steps face away from it the whole way (Spl_sce_mv02's negated turn) */
        PeReFlags flags = {0};
        int ticks = 0, wrong_way = 0, ran = 0;
        for (; ticks < 400 && run.enemy_dest[0].moving; ticks++) {
            pe_re_scd_tick(room, &flags, NULL, &run);
            const int facing = run.works[2][PE_RE_MEMBER_CDIR_Y] & 4095;
            if (k[i].mode >= 7 && run.enemy_dest[0].moving && ((facing - 2048) & 4095) > 0x200 &&
                ((2048 - facing) & 4095) > 0x200) wrong_way = 1;
            if (k[i].mode == 5 && run.enemy_dest[0].phase) {     /* Spl_sce05 runs (sub bank 0, move 1) once facing it */
                CHECK(run.scene[0].bank == PE_RE_CLIP_SUB0 && run.scene[0].move == 1);
                ran = 1;
                break;
            }
        }
        if (k[i].mode == 5) {
            CHECK(ran);
            free(room);
            continue;
        }
        CHECK(ticks < 400 && !wrong_way && abs(run.works[2][PE_RE_MEMBER_POS_X] - 1000) < 100);
        n = pe_re_scd_scene_actors(&run, actors, 16);
        a = find_actor(actors, n, 0);
        CHECK(a && a->clip_bank == PE_RE_CLIP_SUB0 && a->move == 2 && !a->reverse);   /* Spl_sce06's idle */
        free(room);
    }
}

/* A scripted zombie grab (EM10_S0.C Em10_sce02, SPL_SCE.C Spl_sce20), with clips 30 frames long whose
 * travel is 10 a frame along x (model frame): the zombie plays its sub bank 0's move 10 toward Kendo,
 * cut at frame 17, then move 24; Kendo is handed the zombie's sub bank 1 and plays its move 13 from the
 * base the two share, turned half a turn, holding the last frame; the zombie then feeds (18-20). */
static int grab_clip_frames(void *ctx, unsigned slot, unsigned bank, unsigned move) {
    (void)ctx, (void)slot, (void)bank, (void)move;
    return 30;
}
static int grab_clip_speed(void *ctx, unsigned slot, unsigned bank, unsigned move, unsigned frame, int16_t out[3]) {
    (void)ctx, (void)slot, (void)bank, (void)move;
    out[0] = (int16_t)(10 * (int)frame), out[1] = 0, out[2] = 0;
    return 1;
}
static void test_zombie_grab(void) {
    const uint8_t code[] = {
        0x44, 0, 0, 0x48, 0, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,            /* Kendo, slot 0, at 0 */
        0x44, 0, 1, 0x1f, 0, 0, 0, 0, 0, 0xff, 0xdc, 0x05, 0, 0, 0, 0, 0, 0x08, 0, 0, 0, 0,   /* zombie, x 1500, facing x- */
        0x2e, 3, 1,                                                    /* work: enemy 1 */
        0x34, 26, 2, 0,                                                /* Sce_free3: Kendo's work */
        0x34, 3, 2, 0,                                                 /* Routine_1 2: grab */
        0x34, 2, 8, 0                                                  /* Routine_0 8: the scenario routine */
    };
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    PeReFlags flags = {0};
    const PeReScdHost host = {.clip_frames = grab_clip_frames, .clip_speed = grab_clip_speed};
    pe_re_scd_run(room, &flags, &host, &run);
    CHECK(run.works[3][PE_RE_MEMBER_ROUTINE0] == 8 && run.works[3][PE_RE_MEMBER_ROUTINE1] == 2);
    int saw10 = 0, saw24 = 0, fed = 0, taken = 0, held = 0, closer = 0, kendo_moved = 0;
    int16_t kendo_x = 0;
    for (int tick = 0; tick < 150; tick++) {
        pe_re_scd_tick(room, &flags, &host, &run);
        const PeReSceneMotion *z = &run.scene[1];
        if (z->active && z->direct && z->bank == PE_RE_CLIP_SUB0 && z->move == 10) {
            saw10 = 1;
            CHECK(!saw24 && run.works[2][PE_RE_MEMBER_ROUTINE0] != 4);
            if (run.works[3][PE_RE_MEMBER_POS_X] < 1500) closer = 1;
        }
        if (z->active && z->direct && z->bank == PE_RE_CLIP_SUB0 && z->move == 24) {
            CHECK(saw10);
            saw24 = 1;
        }
        if (run.works[3][PE_RE_MEMBER_ROUTINE1] == 3 && z->active && z->move >= 18 && z->move <= 21) fed = 1;
        if (run.works[2][PE_RE_MEMBER_ROUTINE0] == 4 && run.works[2][PE_RE_MEMBER_ROUTINE1] == 0x20) {
            if (!run.scene[0].routine) continue;                  /* its routine starts on its next frame */
            if (!taken) kendo_x = run.works[2][PE_RE_MEMBER_POS_X];
            else if (run.works[2][PE_RE_MEMBER_POS_X] != kendo_x) kendo_moved = 1;
            taken = 1;
            PeReSceneActor actors[16];
            const int n = pe_re_scd_scene_actors(&run, actors, 16);
            const PeReSceneActor *a = find_actor(actors, n, 0);
            CHECK(a && a->direct && a->clip_bank == PE_RE_CLIP_SUB1 && a->move == 13 && a->clip_kind == 0x1f && !a->loop);
            CHECK(pe_re_scd_clip_model(&run, 0, PE_RE_CLIP_SUB1) == 0x1f && pe_re_scd_clip_model(&run, 0, PE_RE_CLIP_SUB0) == 0x48);
            if (run.works[2][PE_RE2_MEMBER_ROUTINE2] == 2) held = 1;
        }
    }
    CHECK(saw10 && closer && saw24 && taken && kendo_moved && held && fed);
    free(room);
}

/* The wall arms (RE2's 0x2D, EM2D's behaviour): hidden in the wall as placed, the other side's arm
 * parts hidden; within 3000 and nearly in front it breaks out, pushing 50 a frame for 11 frames; nearer
 * it comes out at its place (the out sound from its second time out) and reaches; the hand (taken as 800
 * in front, no host part places) near her swings, then holds her: pinned to the hand, controls locked,
 * 150 frames less 3 for each frame a key is pressed; then it pulls back and is gone. */
static void test_wall_arm(void) {
    const uint8_t code[] = {
        0x44, 0, 0, 0x2d, 0x10, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,   /* arm, at 0 facing x+ */
    };
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    PeReFlags flags = {0};
    PeReScdHost host = {0};
    pe_re_scd_run(room, &flags, &host, &run);
    const PeReWallArmRule *a = pe_re_wall_arm(pe_re_reach_rules("re2"), 0x2d);
    CHECK(a && !pe_re_wall_arm(pe_re_reach_rules(NULL), 0x2d) && !pe_re_wall_arm(pe_re_reach_rules("re2"), 0x2c));
    if (!a) { free(room); return; }
    int16_t *w = run.works[2], *me = run.works[0];
    me[PE_RE_MEMBER_POS_X] = 5000;
    for (int t = 0; t < 30; t++) pe_re_scd_tick(room, &flags, &host, &run);
    CHECK((run.em_hidden & 1) && run.em_routine[0].routine == 1 && run.em_routine[0].step == 2);
    CHECK(w[PE_RE_MEMBER_POS_X] == -a->inset);                    /* pushed back into the wall */
    PeReSceneActor actors[16];
    int n = pe_re_scd_scene_actors(&run, actors, 16);
    const PeReSceneActor *arm = find_actor(actors, n, 0);
    CHECK(arm && arm->part_hidden == 0x7F00u);                    /* side 0: parts 8 to 14 hidden */
    /* 2700 from it (2300 from its place): it breaks through, 50 a frame; once within 2500 it comes out at
     * its place, with the out sound this second time */
    me[PE_RE_MEMBER_POS_X] = 2300;
    int pushed = 0, out_sounds = 0, burst = 0, swung = 0;
    int16_t last = w[PE_RE_MEMBER_POS_X];
    for (int t = 0; t < 40 && run.em_routine[0].routine == 1; t++) {
        pe_re_scd_tick(room, &flags, &host, &run);
        if (run.em_routine[0].routine == 1 && run.em_routine[0].step == 3) {
            burst = 1;
            CHECK(!(run.em_hidden & 1) && !out_sounds);       /* its first time out is silent */
        }
        if (w[PE_RE_MEMBER_POS_X] - last == a->burst_step) pushed++;
        last = w[PE_RE_MEMBER_POS_X];
        for (int k = 0; k < run.em_se_count; k++)
            if (run.em_se[k].se == a->se_out && run.em_se[k].bank == a->sound_bank) out_sounds++;
        run.em_se_count = 0;
    }
    CHECK(burst && pushed >= 4 && pushed < a->burst_steps && out_sounds == 1);
    CHECK(run.em_routine[0].routine == 2 && w[PE_RE_MEMBER_POS_X] == 0 && !(run.em_hidden & 1));
    /* nearer: out at its place, reaching, then swinging and holding her */
    me[PE_RE_MEMBER_POS_X] = 1300;
    int t = 0;
    for (; t < 200 && !run.held_by; t++) {
        pe_re_scd_tick(room, &flags, &host, &run);
        if (run.em_routine[0].routine == 3) swung = 1;
        run.em_se_count = 0;
        if (!run.held_by) me[PE_RE_MEMBER_POS_X] = 1300, me[PE_RE_MEMBER_POS_Z] = 0;
    }
    CHECK(swung && run.held_by == 1 && w[PE_RE_MEMBER_POS_X] == 0);
    pe_re_scd_tick(room, &flags, &host, &run);                    /* the hold's first frame takes her */
    CHECK(run.player_set && me[PE_RE_MEMBER_POS_X] == a->hand_ahead && me[PE_RE_MEMBER_POS_Z] == 0);
    CHECK(run.hold_left == a->hold_time - 1 || run.hold_left == a->hold_time);
    static PeReSession s;
    memset(&s, 0, sizeof s);
    s.run.held_by = run.held_by;
    CHECK(pe_re_session_controls_locked(&s));
    /* pressing every frame frees her in about a third of the time */
    host.key_trg = 0x40;
    int held = 0, hold_sound = 0;
    for (t = 0; t < 200 && run.held_by; t++, held++) {
        pe_re_scd_tick(room, &flags, &host, &run);
        for (int k = 0; k < run.em_se_count; k++)
            if (run.em_se[k].se == a->se_hold[0] || run.em_se[k].se == a->se_hold[1]) hold_sound = 1;
        run.em_se_count = 0;
    }
    CHECK(!run.held_by && hold_sound && held >= a->hold_time / 3 - 2 && held <= a->hold_time / 3 + 2);
    host.key_trg = 0;
    int pull_sound = 0, pulled = 0;
    for (t = 0; t < 200 && run.em_routine[0].routine != 7; t++) {
        pe_re_scd_tick(room, &flags, &host, &run);
        if (run.em_routine[0].routine == 5) pulled = 1;
        for (int k = 0; k < run.em_se_count; k++) if (run.em_se[k].se == a->se_pull) pull_sound = 1;
        run.em_se_count = 0;
    }
    CHECK(pulled && pull_sound && run.em_routine[0].routine == 7 && (run.em_hidden & 1));
    CHECK(run.hold_cooldown > 0 && run.hold_cooldown < a->cooldown);   /* counting down, on the 0x10 arm */
    CHECK(w[PE_RE_MEMBER_POS_X] < 0);                              /* back into the wall */
    for (t = 0; t < 60; t++) pe_re_scd_tick(room, &flags, &host, &run);
    CHECK(run.em_routine[0].routine == 7 && (run.em_hidden & 1) && !run.held_by);   /* gone for good */
    free(room);
}

/* Another arm has her: a second arm's swing near her waits on its hold move, then reaches again. */
static void test_wall_arm_waits(void) {
    const uint8_t code[] = {
        0x44, 0, 0, 0x2d, 0x10, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x44, 0, 1, 0x2d, 0x01, 0, 0, 0, 0, 0xff, 0, 0, 0xc8, 0, 0, 0, 0, 0, 0, 0, 0, 0,   /* side 1, z 200 */
    };
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    PeReFlags flags = {0};
    const PeReScdHost host = {0};
    pe_re_scd_run(room, &flags, &host, &run);
    run.works[0][PE_RE_MEMBER_POS_X] = 1300;
    int waited = 0, reached_after = 0;
    for (int t = 0; t < 400; t++) {
        if (!run.held_by) run.works[0][PE_RE_MEMBER_POS_X] = 1300, run.works[0][PE_RE_MEMBER_POS_Z] = 100;
        pe_re_scd_tick(room, &flags, &host, &run);
        run.em_se_count = 0;
        const int other = run.held_by == 1 ? 1 : run.held_by == 2 ? 0 : -1;
        if (other >= 0 && run.em_routine[other].routine == 6) waited = 1;
        if (waited && !run.held_by && (run.em_routine[0].routine == 2 || run.em_routine[1].routine == 2))
            reached_after = 1;
    }
    PeReSceneActor actors[16];
    const int n = pe_re_scd_scene_actors(&run, actors, 16);
    const PeReSceneActor *side1 = find_actor(actors, n, 1);
    CHECK(waited && reached_after);
    CHECK(!side1 || side1->part_hidden == 0x7Fu << 1);           /* side 1: parts 1 to 7 hidden */
    free(room);
}

/* G's rooted arm in 7-04's opening (kind 0x37, Type 1): whole on its move 13's first frame until Sce_free0 bit 0,
 * then the move once through, and unseen after it. An arm of Type 0 isn't in the scene. */
static int rooted_frames(void *ctx, unsigned slot, unsigned bank, unsigned move) {
    (void)ctx, (void)slot;
    return bank == PE_RE_CLIP_OWN && move == 13 ? 120 : -1;
}
static void test_rooted_arm(void) {
    const uint8_t code[] = {
        0x44, 0, 0, 0x37, 0x01, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x44, 0, 1, 0x37, 0x00, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    };
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    PeReFlags flags = {0};
    const PeReScdHost host = {.clip_frames = rooted_frames};
    pe_re_scd_run(room, &flags, &host, &run);
    for (int t = 0; t < 20; t++) {
        pe_re_scd_tick(room, &flags, &host, &run);
        CHECK(run.scene[0].active && run.scene[0].bank == PE_RE_CLIP_OWN && run.scene[0].move == 13 &&
              run.scene[0].elapsed == 0 && !(run.em_hidden & 1));
    }
    run.works[2][PE_RE_MEMBER_SCE_FREE0] |= 1;
    int t = 0;
    for (; t < 200 && !(run.em_hidden & 1); t++) pe_re_scd_tick(room, &flags, &host, &run);
    CHECK(t >= 120 && t <= 123 && run.em_routine[0].routine == 0xFF);
    CHECK(!run.em_routine[1].routine);
    free(room);
}

/* A zombie climbing in (type 0x0A): held on the room's move 0 at its first frame until Sce_free0 bit 0,
 * then the move with its travel; at its end its type is 6 (0x4000 cleared) and it chases. */
static void test_zombie_break_in(void) {
    const uint8_t code[] = {
        0x44, 0, 0, 0x10, 0x0a, 0x40, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    };
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    PeReFlags flags = {0};
    const PeReScdHost host = {.clip_frames = grab_clip_frames, .clip_speed = grab_clip_speed};
    pe_re_scd_run(room, &flags, &host, &run);
    int16_t *w = run.works[2];
    run.works[0][PE_RE_MEMBER_POS_X] = 5000;
    for (int t = 0; t < 20; t++) {
        pe_re_scd_tick(room, &flags, &host, &run);
        CHECK(run.scene[0].active && run.scene[0].bank == PE_RE_CLIP_ROOM && run.scene[0].move == 0 &&
              run.scene[0].elapsed == 0);
    }
    CHECK(w[PE_RE_MEMBER_POS_X] == 0 && run.em_routine[0].routine == 1);
    w[PE_RE_MEMBER_SCE_FREE0] |= 1;
    int t = 0;
    for (; t < 100 && run.em_routine[0].routine != 0xFF; t++) pe_re_scd_tick(room, &flags, &host, &run);
    CHECK(t >= 29 && t <= 32 && w[PE_RE_MEMBER_POS_X] > 200);
    CHECK((uint16_t)w[PE_RE_MEMBER_TYPE] == 6);
    free(room);
}

/* Crows the room's script sends in (pe_re_reach.c, RE2's EM21 scene forms): perched until Sce_free0 bit
 * 0, then awake; rushing on bit 1: its own move 4, its wing sound, 300 forward and 20 up a frame for
 * 4 + 61 frames, then free; crashing in: out of sight until bit 2, then 300 forward less 10 a frame
 * for 7 frames (1890 in all), then free. */
static void crow_scene(uint8_t form, uint16_t release, PeReScdRun *run, PeImpRoomLogic **out) {
    const uint8_t code[] = {
        0x44, 0, 0, 0x21, form, 0x40, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    };
    PeImpRoomLogic *room = script_room(code, sizeof code);
    *out = room;
    CHECK(room);
    if (!room) return;
    memset(run, 0, sizeof *run);
    PeReFlags flags = {0};
    pe_re_scd_run(room, &flags, NULL, run);
    run->works[0][PE_RE_MEMBER_POS_X] = 1000;          /* near enough to wake an ordinary crow */
    for (int t = 0; t < 20; t++) pe_re_scd_tick(room, &flags, NULL, run);
    CHECK(run->em_routine[0].routine == 1 + form && !run->em_alerted[0]);
    CHECK(run->works[2][PE_RE_MEMBER_POS_X] == 0 && run->works[2][PE_RE_MEMBER_POS_Z] == 0);
    run->works[2][PE_RE_MEMBER_SCE_FREE0] = (int16_t)release;
}
static void test_crow_fly_in(void) {
    static PeReScdRun run;
    PeReFlags flags = {0};
    PeImpRoomLogic *room = NULL;
    int16_t *w = run.works[2];

    crow_scene(0, 1, &run, &room);
    if (room) {
        CHECK(run.scene[0].active && run.scene[0].bank == PE_RE_CLIP_OWN && run.scene[0].move == 0);
        pe_re_scd_tick(room, &flags, NULL, &run);
        CHECK(run.em_routine[0].routine == 0xFF && run.em_alerted[0] && !w[PE_RE_MEMBER_SCE_FREE0] &&
              (uint16_t)w[PE_RE_MEMBER_TYPE] == 0);
        free(room);
    }

    crow_scene(1, 2, &run, &room);
    if (room) {
        pe_re_scd_tick(room, &flags, NULL, &run);
        CHECK(run.scene[0].bank == PE_RE_CLIP_OWN && run.scene[0].move == 4 && !w[PE_RE_MEMBER_SCE_FREE0]);
        CHECK(run.em_se_count >= 1 && run.em_se[0].bank == 7 && run.em_se[0].se == 1);
        int t = 1;
        for (; t < 100 && run.em_routine[0].routine != 0xFF; t++) pe_re_scd_tick(room, &flags, NULL, &run);
        CHECK(t == 65 && run.em_alerted[0] && (uint16_t)w[PE_RE_MEMBER_TYPE] == 1);
        CHECK(w[PE_RE_MEMBER_POS_Y] <= -20 * 65 && w[PE_RE_MEMBER_POS_Z] < -10000);   /* toward its two points */
        free(room);
    }

    crow_scene(2, 4, &run, &room);
    if (room) {
        CHECK(run.em_hidden & 1);
        pe_re_scd_tick(room, &flags, NULL, &run);
        CHECK(!(run.em_hidden & 1) && run.scene[0].move == 4);
        int t = 1;
        for (; t < 100 && run.em_routine[0].routine != 0xFF; t++) pe_re_scd_tick(room, &flags, NULL, &run);
        const double gone = hypot(w[PE_RE_MEMBER_POS_X], w[PE_RE_MEMBER_POS_Z]);
        CHECK(t == 7 && gone > 1880 && gone < 1900 && w[PE_RE_MEMBER_POS_Y] > -100 && run.em_alerted[0]);
        free(room);
    }
    const PeReFlyInRule *a = pe_re_fly_in(pe_re_reach_rules("re2"), 0x21);
    CHECK(a && a->wake_range == 1800 && !pe_re_fly_in(pe_re_reach_rules("re2"), 0x22) &&
          !pe_re_fly_in(pe_re_reach_rules(NULL), 0x21));
}

/* A zombie reaching through a window (Sce_free0 0xC000, facing 0x400): Sce_free1 0x4000 while it
 * reaches, turned toward 0x400 at 0x20 a frame, then the room's moves 2 to 5 for 60 to 187 frames,
 * then it chases. */
static void test_zombie_window_reach(void) {
    const uint8_t code[] = {
        0x44, 0, 0, 0x10, 0, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    };
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    PeReFlags flags = {0};
    const PeReScdHost host = {.clip_frames = grab_clip_frames};
    pe_re_scd_run(room, &flags, &host, &run);
    int16_t *w = run.works[2];
    run.works[0][PE_RE_MEMBER_POS_X] = 5000;
    w[PE_RE_MEMBER_SCE_FREE0] = (int16_t)0xC400;
    run.em_reach[0] = 1;
    int t = 0, turned = 0, room_moves = 0, other = 0;
    for (; t < 400 && run.em_reach[0]; t++) {
        pe_re_scd_tick(room, &flags, &host, &run);
        if (!run.em_reach[0]) break;
        CHECK((uint16_t)w[PE_RE_MEMBER_SCE_FREE1] & 0x4000);
        if (!turned && run.em_routine[0].step >= 2) turned = t;
        if (run.scene[0].bank == PE_RE_CLIP_ROOM) {
            if (run.scene[0].move >= 2 && run.scene[0].move <= 5) room_moves++;
            else other = 1;
        }
    }
    CHECK(!run.em_reach[0] && run.em_routine[0].routine == 0xFF);
    CHECK(turned >= 0x400 / 0x20 - 2 && turned <= 0x400 / 0x20 + 1);
    CHECK(((w[PE_RE_MEMBER_CDIR_Y] - 0x400) & 0xFFF) <= 0x40 || ((0x400 - w[PE_RE_MEMBER_CDIR_Y]) & 0xFFF) <= 0x40);
    CHECK(room_moves >= 59 && room_moves <= 188 && !other);
    free(room);
}

/* Tank controls (pe_re_tank.c): RE2's turns by move and life class, its stick steps, up before down, and
 * nothing in it reads a camera, so a held pad takes her the same way through any cut. */
static PeReTankStep tank(const PeReTankRule *r, int up, int down, int left, int right, int sx, int sy,
                         int running, int life, int life_max, int poisoned) {
    const PeReTankInput in = {up, down, left, right, sx, sy, running, life, life_max, poisoned};
    return pe_re_tank_step(r, &in);
}

static void test_tank_rule(void) {
    const PeReTankRule *r = pe_re_tank_rule("re2");
    CHECK(r != NULL);
    CHECK(pe_re_tank_rule("nope") == NULL && pe_re_tank_rule(NULL) == NULL);
    if (!r) return;
    PeReTankStep t = tank(r, 0, 0, 0, 1, 0, 0, 0, 200, 200, 0);         /* standing, right, fine */
    CHECK(t.move == PE_RE_TANK_STAND && t.turn == 80 && t.life_class == PE_RE_TANK_FINE);
    t = tank(r, 0, 0, 1, 0, 0, 0, 0, 100, 200, 0);                      /* caution below 101 of 200 */
    CHECK(t.turn == -48 && t.life_class == PE_RE_TANK_CAUTION);
    t = tank(r, 0, 0, 0, 1, 0, 0, 0, 20, 200, 0);                       /* danger below 21 */
    CHECK(t.turn == 32 && t.life_class == PE_RE_TANK_DANGER);
    t = tank(r, 0, 0, 0, 1, 0, 0, 0, 200, 200, 1);                      /* poison is caution */
    CHECK(t.turn == 48);
    t = tank(r, 0, 0, 0, 1, 0, 0, 0, 50, 100, 0);                       /* another scale: the same share */
    CHECK(t.life_class == PE_RE_TANK_CAUTION);
    t = tank(r, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0);                          /* life unknown: fine */
    CHECK(t.life_class == PE_RE_TANK_FINE);
    t = tank(r, 1, 0, 1, 0, 0, 0, 0, 200, 200, 0);                      /* walking, left */
    CHECK(t.move == PE_RE_TANK_WALK && t.turn == -40);
    t = tank(r, 1, 0, 1, 0, 0, 0, 1, 200, 200, 0);                      /* running, left */
    CHECK(t.move == PE_RE_TANK_RUN && t.turn == -56);
    t = tank(r, 0, 1, 0, 1, 0, 0, 1, 200, 200, 0);                      /* back never runs */
    CHECK(t.move == PE_RE_TANK_BACK && t.turn == 40);
    t = tank(r, 1, 1, 0, 0, 0, 0, 0, 200, 200, 0);                      /* up before down */
    CHECK(t.move == PE_RE_TANK_WALK && t.turn == 0);
    t = tank(r, 0, 0, 0, 0, 0, -81, 0, 200, 200, 0);                    /* stick past 80 walks */
    CHECK(t.move == PE_RE_TANK_WALK);
    t = tank(r, 0, 0, 0, 0, 0, -80, 0, 200, 200, 0);
    CHECK(t.move == PE_RE_TANK_STAND);
    t = tank(r, 0, 0, 0, 0, 48, 0, 0, 200, 200, 0);                     /* stick at 48: no turn */
    CHECK(t.turn == 0);
    t = tank(r, 0, 0, 0, 0, -60, 0, 0, 200, 200, 0);                    /* step 1: 80 x 16 / 100 */
    CHECK(t.turn == -12);
    t = tank(r, 0, 0, 0, 0, 127, 0, 0, 200, 200, 0);                    /* all the way: 80 x 105 / 100 */
    CHECK(t.turn == 84);
    t = tank(r, 0, 0, 0, 1, -127, 0, 0, 200, 200, 0);                   /* a button first */
    CHECK(t.turn == 80);
    int frames = 0, yaw = 0;                                            /* a full turn standing */
    while (yaw < 4096 && frames < 1000) yaw += tank(r, 0, 0, 0, 1, 0, 0, 0, 200, 200, 0).turn, frames++;
    CHECK(frames == 52);
    CHECK(pe_re_tank_step(NULL, NULL).move == PE_RE_TANK_STAND);
    for (int i = 0; i < PE_RE_TANK_MOVES; i++)                          /* every row filled */
        for (int j = 0; j < PE_RE_TANK_CLASSES; j++) CHECK(r->turn[i][j] > 0);
    CHECK(r->back_share > 0 && r->back_share <= 1);
}

/* The stick through a camera cut (pe_re_walk_axes.h): a held stick keeps the old camera's axes, also
 * when steered a little or rolled to a diagonal, and through a short pass over the middle; steered well
 * away it turns to the new camera's a little a frame, never in one jump; let go, the camera on screen
 * applies. Walking back through the cut finds the axes it held. */
static double axes_angle(const PeReWalkAxes *a, double rx, double rz) {
    return fabs(atan2(a->right_x * rz - a->right_z * rx, a->right_x * rx + a->right_z * rz));
}
static void test_walk_axes_through_cut(void) {
    const PeReWalkAxesRule *r = pe_re_walk_axes_rule();
    CHECK(r && r->release_frames > 1 && r->steer_cos > 0 && r->steer_cos < 0.9 && r->turn > 0 && r->turn < 0.3);
    PeReWalkAxes a = {0};
    const double ax = 1, az = 0, bx = 0, bz = 1;           /* camera A, then camera B a quarter turn round */
    pe_re_walk_axes_step(&a, r, 0, -1, ax, az);            /* up, under A */
    CHECK(a.held && axes_angle(&a, ax, az) < 1e-9);
    for (int t = 0; t < 30; t++) pe_re_walk_axes_step(&a, r, 0, -1, bx, bz);   /* the cut: still A */
    CHECK(a.cut && axes_angle(&a, ax, az) < 1e-9);
    pe_re_walk_axes_step(&a, r, 1, -1, bx, bz);            /* rolled to up and right: still A */
    pe_re_walk_axes_step(&a, r, sin(0.7), -cos(0.7), bx, bz);   /* steered 40 degrees: still A */
    CHECK(axes_angle(&a, ax, az) < 1e-9);
    for (int t = 0; t < r->release_frames - 1; t++) pe_re_walk_axes_step(&a, r, 0, 0, bx, bz);
    CHECK(a.held && axes_angle(&a, ax, az) < 1e-9);        /* a pass over the middle isn't a let go */
    pe_re_walk_axes_step(&a, r, 0, -1, bx, bz);
    CHECK(axes_angle(&a, ax, az) < 1e-9);
    /* steered a quarter turn: the axes turn to B, at most `turn` a frame */
    double last = 0;
    int t = 0, jump = 0;
    for (; t < 100 && axes_angle(&a, bx, bz) > 1e-9; t++) {
        pe_re_walk_axes_step(&a, r, 1, 0, bx, bz);
        const double moved = axes_angle(&a, ax, az);
        if (moved - last > r->turn + 1e-9) jump = 1;
        last = moved;
    }
    CHECK(!jump && t > 3 && t < 100 && !a.cut);
    CHECK(fabs(hypot(a.right_x, a.right_z) - 1) < 1e-6);
    /* a new cut, then back through it before steering: the held axes are the camera's again */
    pe_re_walk_axes_step(&a, r, 1, 0, ax, az);
    CHECK(a.cut && axes_angle(&a, bx, bz) < 1e-9);
    pe_re_walk_axes_step(&a, r, 1, 0, bx, bz);
    CHECK(!a.cut && axes_angle(&a, bx, bz) < 1e-9);
    /* let go under A: A applies */
    pe_re_walk_axes_step(&a, r, 1, 0, ax, az);
    for (int k = 0; k < r->release_frames; k++) pe_re_walk_axes_step(&a, r, 0, 0, ax, az);
    CHECK(!a.held && !a.cut && axes_angle(&a, ax, az) < 1e-9);
    /* forgotten (a scene took her): the next walk takes the camera on screen at once */
    pe_re_walk_axes_step(&a, r, 0, -1, ax, az);
    pe_re_walk_axes_reset(&a);
    pe_re_walk_axes_step(&a, r, 0, -1, bx, bz);
    CHECK(a.held && !a.cut && axes_angle(&a, bx, bz) < 1e-9);
    /* no rule given: the shared one */
    PeReWalkAxes b = {0};
    pe_re_walk_axes_step(&b, NULL, 0, -1, ax, az);
    CHECK(b.held && axes_angle(&b, ax, az) < 1e-9);
}

/* Every game's rows name parts that fit a model and moves the field can play. */
static void test_reach_rules(void) {
    static const char *games[] = {"re2"};
    for (size_t g = 0; g < sizeof games / sizeof *games; g++) {
        const PeReReachRules *r = pe_re_reach_rules(games[g]);
        CHECK(r && r->arms);
        if (!r) continue;
        for (int i = 0; i < r->arms; i++) {
            const PeReWallArmRule *a = &r->arm[i];
            CHECK(a->arm_parts > 0 && a->hand < a->arm_parts && a->side_bit);
            CHECK(a->arm_part[0] + a->arm_parts <= 32 && a->arm_part[1] + a->arm_parts <= 32);
            CHECK(a->grab_range < a->swing_range && a->out_range < a->burst_range && a->hold_time > 0);
            CHECK(pe_re_wall_arm(r, a->kind) == a);
        }
        for (int i = 0; i < r->break_ins; i++) {
            const PeReBreakInRule *b = &r->break_in[i];
            CHECK(b->kind_lo <= b->kind_hi && b->release && (b->type & ~b->type_mask) == 0);
            CHECK(pe_re_break_in(r, b->kind_lo, b->type) == b && !pe_re_break_in(r, b->kind_lo, b->type ^ 1));
        }
        for (int i = 0; i < r->windows; i++) {
            const PeReWindowReachRule *q = &r->window[i];
            CHECK(q->kind_lo <= q->kind_hi && q->when && q->turn > 0 && q->min > 0);
            CHECK(pe_re_window_reach(r, q->kind_hi) == q);
        }
    }
    CHECK(!pe_re_reach_rules("pe1") || !pe_re_reach_rules("pe1")->arms);
}

/* SCE2.C Sce_em_set: a new model with Model_type 0x80 of the kind loaded before it plays that one's sub
 * banks; the same model again shares them; another kind clears the bit (Em_kind_search: Id 0x10 kind
 * 0x10, the rest 0x80). */
static void test_borrowed_moves(void) {
    const uint8_t code[] = {
        0x44, 0, 0, 0x10, 0, 0, 0, 0, 0x00, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x44, 0, 1, 0x11, 0, 0, 0, 0, 0x80, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,   /* kind differs: own */
        0x44, 0, 2, 0x12, 0, 0, 0, 0, 0x80, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,   /* borrows 0x11's */
        0x44, 0, 3, 0x12, 0, 0, 0, 0, 0x00, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,   /* same model: shares */
        0x44, 0, 4, 0x13, 0, 0, 0, 0, 0x80, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,   /* chains on: 0x11's */
        0x44, 0, 5, 0x14, 0, 0, 0, 0, 0x00, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,   /* own */
    };
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    PeReFlags flags = {0};
    pe_re_scd_run(room, &flags, NULL, &run);
    static const uint8_t want[6] = {0x10, 0x11, 0x11, 0x11, 0x11, 0x14};
    for (unsigned slot = 0; slot < 6; slot++) {
        CHECK(pe_re_scd_clip_model(&run, slot, PE_RE_CLIP_SUB0) == want[slot]);
        CHECK(pe_re_scd_clip_model(&run, slot, PE_RE_CLIP_SUB1) == want[slot]);
        CHECK(pe_re_scd_clip_model(&run, slot, PE_RE_CLIP_OWN) == run.works[2 + slot][PE_RE_MEMBER_ID]);
    }
    CHECK(!(run.em_model_type[1] & 0x80) && (run.em_model_type[2] & 0x80));
    free(room);
}

/* The partner (work 1, Em_no 0xFF) walks on Plc_dest as a person does (SCE2.C Plc_dest, Spl_sce04-06),
 * drawn as its placement's slot 0xFF; Plc_motion's clip then replaces the walk. */
static void test_partner_walk(void) {
    const uint8_t code[] = {
        0x44, 0, 0xff, 0x48, 0, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0x08, 0, 0, 0, 0,   /* partner Kendo, back to x+ */
        0x2e, 2, 0,                                                    /* work: the partner */
        0x40, 0, 4, 0x10, 0xe8, 0x03, 0, 0                             /* plc_dest: walk to x 1000 */
    };
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    PeReFlags flags = {0};
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    pe_re_scd_run(room, &flags, NULL, &run);
    CHECK(run.partner_dest.moving && run.partner_dest.retail && run.partner_dest.mode == 4);
    PeReSceneActor actors[17];
    int n = pe_re_scd_scene_actors(&run, actors, 17);
    const PeReSceneActor *a = find_actor(actors, n, 0xFF);
    CHECK(a && a->kind == 0x48 && a->direct && a->clip_bank == PE_RE_CLIP_SUB0 && a->move == 0 && a->loop);
    int ticks = 0;
    for (; ticks < 400 && run.partner_dest.moving; ticks++) pe_re_scd_tick(room, &flags, NULL, &run);
    CHECK(ticks < 400 && abs(run.works[1][PE_RE_MEMBER_POS_X] - 1000) < 100 && pe_re_flag(&flags, 5, 0x10));
    pe_re_flag_set(&flags, 5, 0x10, 0);                       /* a script clears it: it stays off (Spl_sce04 sets it once) */
    pe_re_scd_tick(room, &flags, NULL, &run);
    CHECK(!pe_re_flag(&flags, 5, 0x10));
    n = pe_re_scd_scene_actors(&run, actors, 17);
    a = find_actor(actors, n, 0xFF);
    CHECK(a && a->clip_bank == PE_RE_CLIP_SUB0 && a->move == 2);   /* Spl_sce06's idle */
    CHECK(!find_actor(actors, n, 0));                             /* no enemy 0 here */
    free(room);

    /* A later visit to Claire 2-1B can run the partner's walk with no
     * visible actor. The next script waits for free flag 0x21. */
    const uint8_t hidden[] = {
        0x2e, 2, 0, 0x40, 0, 5, 0x21, 0xe8, 0x03, 0, 0,
        0x0f, 4, 8, 0, 0x21, 5, 0x21, 0, 0x02, 0, 0x10, 0,         /* wait for it */
        0x22, 4, 0x34, 1
    };
    room = script_room(hidden, sizeof hidden);
    CHECK(room);
    if (!room) return;
    memset(&run, 0, sizeof run);
    pe_re_scd_run(room, &flags, NULL, &run);
    CHECK(run.partner_dest.moving && !run.works[1][0]);
    for (ticks = 0; ticks < 400 && run.partner_dest.moving; ticks++) pe_re_scd_tick(room, &flags, NULL, &run);
    CHECK(ticks < 400 && pe_re_flag(&flags, 4, 0x34) && !run.works[1][0]);
    free(room);
    printf("ok: the partner walks on plc_dest\n");
}

/* SCE1.C Cut_chg: bit 7 clears Bg_chg_flg after Cut_chg_main, so Cut_no moves on (the zones and the
 * scripts go by it) while Swap_Cbuff draws no new background and sets no new view. */
/* SCE2.C Plc_rot ignores a kind other than 0 and 1, and Plc_stop toggles the partner too. */
static void test_plc_rot_stop(void) {
    static const uint8_t code[] = {
        0x58, 2, 0x34, 0x12,                                        /* Plc_rot kind 2: nothing */
        0x58, 1, 0x34, 0x12,                                        /* Sce_free1 = 0x1234 */
        0x2E, 2, 0,                                                 /* Work_set: the partner */
        0x66,                                                       /* Plc_stop */
        0x22, 4, 0x30, 1,                                           /* then on */
    };
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    PeReFlags flags = {0};
    static PeReScdRun run;
    pe_re_scd_run(room, &flags, NULL, &run);
    CHECK(run.works[0][PE_RE_MEMBER_SCE_FREE0 + 1] == 0x1234);
    CHECK(run.actor_stopped[1] && pe_re_flag(&flags, 4, 0x30));
    free(room);
    printf("ok: Plc_rot and Plc_stop as SCE2.C\n");
}

/* What tools/re2_trace_diff.py found: SCE1.C Cut_chg_main stores Cut_no at once, so a test of it in the same
 * frame sees the new camera, and SCE0.C Sce_work_clr_set puts Def_em_set and Def_aot_set at -1. */
static void test_cut_no_at_once(void) {
    static const uint8_t code[] = {
        0x29, 5,                                                    /* Cut_chg 5 */
        0x06, 0, 12, 0,                                             /* if */
        0x23, 0, PE_RE_WORK_CUT, 0, 5, 0,                           /* Cut_no is 5 */
        0x22, 4, 0x31, 1,                                           /* then on */
        0x08, 0,
        0x2A,                                                       /* Cut_old */
        0x06, 0, 12, 0, 0x23, 0, PE_RE_WORK_CUT, 0, 2, 0, 0x22, 4, 0x32, 1, 0x08, 0,   /* back on 2 */
    };
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    PeReFlags flags = {0};
    flags.work[PE_RE_WORK_CUT] = 2;
    static PeReScdRun run;
    pe_re_scd_run(room, &flags, NULL, &run);
    CHECK(pe_re_flag(&flags, 4, 0x31) && pe_re_flag(&flags, 4, 0x32) && run.camera == 2);
    CHECK(flags.work[PE_RE_WORK_DEF_EM_SET] == -1 && flags.work[PE_RE_WORK_DEF_AOT_SET] == -1);
    free(room);
    printf("ok: a script sees its own camera change at once\n");
}

/* The scene's Sherry takes STAT_SUB_PLAYER off in her own first move, after the scripts (SPL.C Spl_Init), so
 * Claire's 4-0A still finds a partner to place when it asks in the same frame. */
static void test_partner_flag_after_scripts(void) {
    static const uint8_t code[] = {
        0x22, 1, 3, 1,                                              /* she has a partner */
        0x44, 0, 0xff, 0x45, 0, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0x0c, 0, 0, 0, 0,   /* the scene's Sherry */
        0x06, 0, 28, 0, 0x21, 1, 3, 1,                              /* if she has one still */
        0x44, 0, 0xff, 0x45, 0, 4, 1, 0, 0, 0xff, 0xe8, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,   /* the Sherry who follows */
        0x08, 0,
    };
    for (int follower = 0; follower < 2; follower++) {
        PeImpRoomLogic *room = script_room(code, follower ? sizeof code : 26);
        CHECK(room);
        if (!room) return;
        PeReFlags flags = {0};
        static PeReScdRun run;
        pe_re_scd_run(room, &flags, NULL, &run);
        CHECK(pe_re_flag(&flags, PE_RE_FG_STATUS, 3) == follower);
        CHECK(run.works[1][PE_RE_MEMBER_ROUTINE0] == (follower ? 1 : 4) && run.works[1][PE_RE_MEMBER_POS_X] == (follower ? 1000 : 0));
        free(room);
    }
    printf("ok: a placed partner's flag changes after the scripts\n");
}

/* Work_set's enemy number is signed and counts from G.pEnemy[2], so enemy -1 is the partner: how 5-01 moves
 * whoever it has just placed. */
static void test_partner_as_enemy(void) {
    static const uint8_t code[] = {
        0x44, 0, 0xff, 0x41, 0, 4, 0, 0, 0, 0xff, 0xe8, 3, 0, 0, 0xd0, 7, 0, 0, 0, 0, 0, 0,   /* placed at 1000, 2000 */
        0x2e, 3, 0xff,                                              /* Work_set enemy -1 */
        0x32, 0, 0x54, 0x33, 0, 0, 0xaa, 0xb0,                      /* Pos_set 13140, 0, -20310 */
    };
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    PeReFlags flags = {0};
    static PeReScdRun run;
    pe_re_scd_run(room, &flags, NULL, &run);
    CHECK(run.works[1][PE_RE_MEMBER_POS_X] == 13140 && run.works[1][PE_RE_MEMBER_POS_Z] == -20310);
    free(room);
    printf("ok: enemy -1 is the partner\n");
}

/* MOVIE.C: which presses skip a movie, the chained skip, and the picture after it. */
static void test_movie_rules(void) {
    PeReMovieState m = {0};
    CHECK(!pe_re_movie_begin(&m, 0x41, 0x09F0));               /* the opening's first clip */
    for (unsigned f = 1; f < PE_RE_MOVIE_SKIP_FRAMES; f++) CHECK(!pe_re_movie_frame(&m, 1));
    CHECK(pe_re_movie_frame(&m, 1) && m.eom == 2);             /* frame 61: the press counts */
    CHECK(!pe_re_movie_frame(&m, 1));
    CHECK(pe_re_movie_leaves_black(&m));
    CHECK(pe_re_movie_begin(&m, 0x43, 0x09F0) && m.eom == 1);  /* the second clip goes with it */
    CHECK(pe_re_movie_leaves_black(&m));
    CHECK(!pe_re_movie_begin(&m, 0x43, 0x09F0));               /* after one that ended, it plays */
    CHECK(pe_re_movie_frame(&m, 1));                           /* a chain clip skips at once */
    CHECK(!pe_re_movie_begin(&m, 0x41, 0));                    /* Cancel 0: an ending */
    for (unsigned f = 0; f < 200; f++) CHECK(!pe_re_movie_frame(&m, 1));
    pe_re_movie_ended(&m);
    CHECK(m.eom == 1 && pe_re_movie_leaves_black(&m));         /* 0x41 ends black even when played out */
    CHECK(!pe_re_movie_begin(&m, 0x08, 0x09F0));
    for (unsigned f = 1; f < PE_RE_MOVIE_SKIP_FRAMES; f++) CHECK(!pe_re_movie_frame(&m, 0));
    CHECK(pe_re_movie_frame(&m, 1));
    CHECK(!pe_re_movie_leaves_black(&m) && pe_re_movie_restores_picture(&m));   /* 0x08 puts it back */
    CHECK(!pe_re_movie_begin(&m, 0x80, 0x09F0) && (pe_re_movie_frame(&m, 0), 1));
    for (unsigned f = 1; f < PE_RE_MOVIE_SKIP_FRAMES; f++) pe_re_movie_frame(&m, 0);
    CHECK(pe_re_movie_frame(&m, 1) && !(m.attr & 0x80) && pe_re_movie_leaves_black(&m));  /* a skip drops white */
    printf("ok: movie skip and end rules\n");
}

static void test_cut_chg_keeps_picture(void) {
    static const uint8_t kept[] = {
        0x09, 0x0A, 1, 0, 0x29, 0x83,                               /* a frame on: Cut_chg 3 | 0x80 */
        0x09, 0x0A, 1, 0, 0x29, 0x03,                               /* a frame on: a plain Cut_chg 3 */
    };
    PeImpRoomLogic *room = script_room(kept, sizeof kept);
    CHECK(room);
    if (!room) return;
    static PeReSession s;
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2");
    s.logic = room;
    pe_re_scd_run(room, &s.progress.flags, NULL, &s.run);
    CHECK(s.camera == 0 && s.run.camera == 0);
    CHECK(pe_re_session_tick(&s) != PE_RE_CAMERA);                 /* Cut_chg 0x83: no new picture */
    CHECK(s.run.camera == 3 && s.run.camera_lock && s.run.picture_kept);
    CHECK(pe_re_flag(&s.progress.flags, PE_RE_FG_STATUS, PE_RE_STAT_BG_JUST_DRAWN));   /* still set */
    CHECK(s.camera == 3 && pe_re_session_picture_camera(&s) == 0);   /* the number moved, camera 0's picture */
    /* the next plain cut puts its picture up, even to the number already there */
    CHECK(pe_re_session_tick(&s) == PE_RE_CAMERA && s.camera == 3 && pe_re_session_picture_camera(&s) == 3);
    free(room);

    static const uint8_t plain[] = {0x29, 0x83, 0x29, 0x02};        /* kept, then a plain Cut_chg 2 */
    room = script_room(plain, sizeof plain);
    CHECK(room);
    if (!room) return;
    PeReFlags flags = {0};
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    pe_re_scd_run(room, &flags, NULL, &run);
    CHECK(run.camera == 2 && run.camera_old == 3 && !run.picture_kept);
    free(room);

    static const uint8_t back[] = {0x29, 0x83, 0x2A};              /* kept, then Cut_old */
    room = script_room(back, sizeof back);
    CHECK(room);
    if (!room) return;
    memset(&flags, 0, sizeof flags);
    memset(&run, 0, sizeof run);
    pe_re_scd_run(room, &flags, NULL, &run);
    CHECK(run.camera == 0 && !run.picture_kept && !run.camera_lock);
    free(room);
    printf("ok: Cut_chg with 0x80 keeps the picture\n");
}

/* A script room whose RDT also has a scroll picture (section 15, pScrl): row r filled with r + 1. */
static PeImpRoomLogic *scroll_room(const uint8_t *code, size_t n) {
    enum { SCRIPT_AT = 100, PICTURE_AT = 1024 };
    const size_t size = PICTURE_AT + PE_RE_SCROLL_PICTURE_BYTES;
    uint8_t *rdt = calloc(1, size);
    if (!rdt) return NULL;
    rdt[8 + 17 * 4] = SCRIPT_AT;
    rdt[8 + 15 * 4] = PICTURE_AT & 0xFF, rdt[8 + 15 * 4 + 1] = PICTURE_AT >> 8;
    const size_t end = 4 + n + 2;
    const uint8_t head[] = { 4, 0, (uint8_t)end, 0 };
    memcpy(rdt + SCRIPT_AT, head, 4);
    memcpy(rdt + SCRIPT_AT + 4, code, n);
    rdt[SCRIPT_AT + 4 + n] = 0x01;
    rdt[SCRIPT_AT + end] = 0x01;
    for (unsigned r = 0; r < 240; r++)
        for (unsigned x = 0; x < 320; x++) rdt[PICTURE_AT + 2 * (r * 320 + x)] = (uint8_t)(r + 1);
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    PeImpRoomLogic *logic = NULL;
    if (builder && !pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, (uint32_t)size)) logic = pe_imp_logic_finish(builder);
    free(rdt);
    return logic;
}

/* SCE2.C Sce_scr_move as MAIN.C Swap_Cbuff draws it: the picture down Scrl_y lines, the scroll picture's
 * bottom rows above it; not the picture wrapped round on itself. */
static void test_background_scroll(void) {
    static const struct { int16_t y; int rows; } k[] = {{80, 80}, {0, 0}, {-5, 0}, {300, 240}};
    for (size_t i = 0; i < sizeof k / sizeof *k; i++) {
        const uint8_t code[] = {0x6D, 0, (uint8_t)(k[i].y & 0xFF), (uint8_t)((uint16_t)k[i].y >> 8)};
        PeImpRoomLogic *room = script_room(code, sizeof code);
        CHECK(room);
        if (!room) continue;
        PeReFlags flags = {0};
        static PeReScdRun run;
        memset(&run, 0, sizeof run);
        pe_re_scd_run(room, &flags, NULL, &run);
        const uint8_t *above = (const uint8_t *)1;
        CHECK(pe_re_scd_scroll(room, &run, &above) == k[i].rows && !above);   /* this room has no pScrl */
        for (unsigned line = 0; line < PE_RE_LINES; line++) CHECK(!pe_re_scd_screen_line(&run, line, NULL, NULL));
        free(room);
    }
    static const uint8_t code[] = {0x6D, 0, 0x50, 0};               /* Scrl_y 80 */
    PeImpRoomLogic *room = scroll_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    PeReFlags flags = {0};
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    pe_re_scd_run(room, &flags, NULL, &run);
    const uint8_t *above = NULL;
    CHECK(pe_re_scd_scroll(room, &run, &above) == 80 && above);
    if (above) CHECK(above[0] == 1 && above[2 * 320 * 239] == 240);   /* rows 0 and 239 of the picture */
    CHECK(pe_re_scd_scroll(room, NULL, &above) == 0 && !above);
    free(room);
    printf("ok: the background scroll as Swap_Cbuff draws it\n");
}

static int g_boss_slot(void) { return 0; }

/* T0-8: RE2's G arms ride on G's last form (EM37.C, runtime/pe_re_mount.h): the scripted fight's
 * trip takes the four arms with G though the room keeps them out of fights on their own, the one rooted
 * in the room's scene (Type 1, 7-04's first) with them, and neither a fifth arm nor arms with no G. */
static void test_g_arm_trip(void) {
    pe_re2_enemies_register();
    char asset[96];
    CHECK(!pe_imp_enemy_kind_asset("re2", 0x37, asset, sizeof asset));
    CHECK(pe_re_mount_of("re2", 0x37) != NULL && !pe_re_mount_of("re2", 0x36));
    const PeReMount m = *pe_re_mount_of("re2", 0x37);
    CHECK(m.parent == 0x36 && m.part == 2 && m.seats == 4 && m.unhurt && m.type_mask == 0xFFE && m.type == 0);
    CHECK(m.seat[0][0] == 965 && m.seat[0][1] == -2243 && m.seat[0][2] == -1933);
    CHECK(m.seat[3][0] == 957 && m.seat[3][1] == -2426 && m.seat[3][2] == 1958);
    PeReEnemyPlacement enemies[7] = {{.slot = 0, .kind = 0x36, .killed_flag = 0x20}};
    for (int i = 1; i < 7; i++)
        enemies[i] = (PeReEnemyPlacement){.slot = (uint8_t)i, .kind = 0x37, .killed_flag = 0xff,
                                          .behaviour = (uint16_t)(i == 1), .x = -32000, .floor = 3};
    PeReRoomEvent room = {sizeof room, "re2", 6, 4, 0, 7, enemies};
    for (int i = 1; i < 7; i++) CHECK(pe_re2_scene_only_enemy(&enemies[i]));
    PeTripResult trip;
    CHECK(pe_trip_arm(&trip, &room, NULL, NULL) == 5);
    for (int i = 0; i < 5; i++) CHECK(trip.slot[i] == i);
    PeReRoomEvent arms = room;
    arms.enemies = enemies + 1, arms.count = 6;
    CHECK(!pe_trip_arm(&trip, &arms, NULL, NULL));
    PeRePlayApi api = {.struct_size = sizeof api, .encounter_boss = g_boss_slot};
    PeReEnemyPlacement out[PE_TRIP_FOES_MAX];
    CHECK(pe_trip_select_boss(&api, &room, out) == 5 && out[0].kind == 0x36);
    for (int i = 1; i < 5; i++) CHECK(out[i].kind == 0x37 && out[i].slot == i);
}

static void test_ground_enemy_variants(void) {
    static PeReSession s;
    s.game = pe_re_game_named("re2");
    s.room = 1;
    const PeRe2RoomCollision room = {0};
    int16_t *work = s.run.works[2];
    work[0] = 1;
    static const unsigned kinds[] = {0x24, 0x2e, 0x39, 0x25};
    for (unsigned i = 0; i < sizeof kinds / sizeof *kinds; i++) {
        const unsigned kind = kinds[i];
        PeReEnemyPlacement enemy = {.kind = kind};
        work[PE_RE_MEMBER_ID] = kind;
        s.run.em_alerted[0] = 0;
        CHECK(!pe_re_session_chase(&s, &room, &enemy, 1, -2400, 0, 0));
        CHECK(!pe_re_session_chase(&s, &room, &enemy, 1, 2400, 0, 1));
        enemy.behaviour = 0x4000;
        CHECK(!pe_re_session_chase(&s, &room, &enemy, 1, 2400, 0, 0));
        enemy.behaviour = 0;
        work[PE_RE_MEMBER_ROUTINE0] = 8;
        CHECK(!pe_re_session_chase(&s, &room, &enemy, 1, 2400, 0, 0));
        work[PE_RE_MEMBER_ROUTINE0] = 1;
        for (int tick = 0; tick < 6; tick++)
            CHECK(pe_re_session_chase(&s, &room, &enemy, 1, 2400, 0, 0) == 1);
        CHECK(enemy.x > 0 && enemy.z == 0 && enemy.dir == 0);
        if (kind == 0x24 || kind == 0x25) {
            enemy.behaviour = kind == 0x25 ? 3 : 2;   /* mounted variants need their own routines */
            CHECK(!pe_re_session_chase(&s, &room, &enemy, 1, 2400, 0, 0));
        }
    }
}

static void test_movie_script(void) {
    /* Main proc 1 requests two movies, then sets a flag. As SCE2.C Movie_on (Init_movie_work), the
     * script goes on in the same frame; the movie plays once the frame is drawn, and a second request
     * in that frame takes the first one's place. */
    const uint8_t rdt[] = {
        [8 + 17 * 4] = 100,
        [100] = 4, 0, 6, 0,
        0x01, 0,
        0x6f, 8,
        0x6f, 11,
        0x22, 4, 0x30, 1,
        0x01, 0
    };
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, NULL, &run);
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.movie_request == 12 && pe_re_flag(&flags, 4, 0x30));
    pe_re_flag_set(&flags, 4, 0x30, 0);
    pe_re_scd_tick(logic, &flags, NULL, &run);             /* the next frame: the handler again */
    CHECK(run.movie_request == 12 && pe_re_flag(&flags, 4, 0x30));
    free(logic);
}

/* System and status bits the US game owns (bio2-ds def/FLAG.H; script bit n is 1 << (31 - n)).
 * Main proc 0 (task 1, runs on across frames): if SYS_ALT_DATA_SET (system bit 25, set at boot) ->
 * Common bit 0x31; then wsleep / wsleeping -> 0x32, which waits for the voice as well as the message
 * (SCE1.C Wsleeping; it ends the frame's run either way, so 0x32 comes a frame after the wait).
 * Main proc 1 (every frame): if STAT_XA_VOICE (status 26) -> 0x33; if STAT_EASY_MODE (status 5) -> 0x34. */
static void test_system_and_voice_bits(void) {
    const uint8_t rdt[] = {
        [8 + 17 * 4] = 100,
        [100] = 4, 0, 30, 0,
        0x22, 1, 26, 1,                                    /* STAT_XA_VOICE on (entering the room cleared it) */
        0x06, 0, 10, 0, 0x21, 0, 25, 1, 0x22, 4, 0x31, 1, 0x08, 0,
        0x0b, 0x0c,
        0x22, 4, 0x32, 1,
        0x01, 0,
        0x06, 0, 10, 0, 0x21, 1, 26, 1, 0x22, 4, 0x33, 1, 0x08, 0,
        0x06, 0, 10, 0, 0x21, 1, 5, 1, 0x22, 4, 0x34, 1, 0x08, 0,
        0x01, 0
    };
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_flag_set(&flags, PE_RE_FG_STATUS, PE_RE_STAT_XA_VOICE, 1);   /* no audio host: the flag itself */
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(pe_re_flag(&flags, PE_RE_FG_SYSTEM, PE_RE_SYS_ALT_DATA_SET) && pe_re_flag(&flags, 4, 0x31));
    CHECK(!pe_re_flag(&flags, 4, 0x32));                   /* wsleeping waits on STAT_XA_VOICE */

    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(pe_re_flag(&flags, 4, 0x33) && !pe_re_flag(&flags, 4, 0x34) && !pe_re_flag(&flags, 4, 0x32));

    pe_re_flag_set(&flags, PE_RE_FG_STATUS, PE_RE_STAT_XA_VOICE, 0);
    pe_re_flag_set(&flags, 4, 0x33, 0);
    run.voice_managed = 1, run.voice_busy = 1;            /* the host's audio: a voice line playing */
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(pe_re_flag(&flags, 4, 0x33));                    /* STAT_XA_VOICE reads the voice */
    CHECK(!pe_re_flag(&flags, 4, 0x34));                   /* STAT_EASY_MODE doesn't */
    CHECK(!pe_re_flag(&flags, 4, 0x32));                   /* still waiting */

    pe_re_flag_set(&flags, 4, 0x33, 0);
    run.voice_busy = 0;                                    /* the line ends */
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(!pe_re_flag(&flags, 4, 0x33) && !pe_re_flag(&flags, 4, 0x32));
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(pe_re_flag(&flags, 4, 0x32));
    free(logic);
}

/* The condition checks the audit found missing: cmp AND, Dir_ck, Sce_Item_cmp, Sce_em_pos_ck, Poison_ck. */
typedef struct { int count; const PeRe2RoomCollision *walls; } CheckHost;
static int check_count(void *ctx) { return ((const CheckHost *)ctx)->count; }
static const PeRe2RoomCollision *check_walls(void *ctx) { return ((const CheckHost *)ctx)->walls; }


static PeImpRoomLogic *condition_room(void) {
    static uint8_t rdt[400];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    int at = 104;
    const uint8_t setup[] = {
        0x2e, 1, 0, 0x32, 0, 0, 0, 0, 0, 0, 0, 0x33, 0, 0, 0, 0, 0, 0, 0,   /* the player at 0, 0 facing 0 */
        0x2e, 3, 0, 0x32, 0, 0xd0, 0x07, 0x7c, 0xfc, 0, 0,                   /* enemy 0 at x 2000, y -900 */
        0x2e, 1, 0, 0x24, 8, 6, 0                                            /* work 8 = 6 */
    };
    memcpy(rdt + at, setup, sizeof setup), at += (int)sizeof setup;
    const uint8_t east[] = { 0x39, 0, 0xe8, 0x03, 0, 0, 0, 0x01 };           /* x 1000, z 0: angle 0 */
    const uint8_t south[] = { 0x39, 0, 0, 0, 0xe8, 0x03, 0, 0x01 };          /* x 0, z 1000: angle 0xC00 */
    const uint8_t diag_in[] = { 0x39, 0, 0xe8, 0x03, 0x18, 0xfc, 0x01, 0x02 }; /* (1000, -1000): 0x200, within 0x201 */
    const uint8_t diag_out[] = { 0x39, 0, 0xe8, 0x03, 0x18, 0xfc, 0xff, 0x01 }; /* not within 0x1FF */
    const uint8_t and_hit[] = { 0x23, 0, 8, 6, 2, 0 }, and_miss[] = { 0x23, 0, 8, 6, 1, 0 };
    const uint8_t armed[] = { 0x81, 1, 0 }, five[] = { 0x81, 0, 5 };
    const uint8_t sight[] = { 0x85, 0, 2, 0, 0, 0x84 }, poison[] = { 0x86 };
    const uint8_t sight_high[] = { 0x85, 0, 2, 1, 0, 0x84 };                 /* Flg: the walls' height too */
    put_if(rdt, &at, east, 8, 0x40);
    put_if(rdt, &at, south, 8, 0x41);
    put_if(rdt, &at, diag_in, 8, 0x42);
    put_if(rdt, &at, diag_out, 8, 0x43);
    put_if(rdt, &at, and_hit, 6, 0x44);
    put_if(rdt, &at, and_miss, 6, 0x45);
    put_if(rdt, &at, armed, 3, 0x46);
    put_if(rdt, &at, five, 3, 0x47);
    put_if(rdt, &at, sight, 6, 0x48);
    put_if(rdt, &at, poison, 1, 0x49);
    put_if(rdt, &at, sight_high, 6, 0x4A);
    rdt[at++] = 0x01, rdt[at++] = 0;
    rdt[100] = 4, rdt[102] = (uint8_t)(at - 100);                            /* proc 1: just evt_end */
    rdt[at++] = 0x01, rdt[at++] = 0;
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    if (!builder) return NULL;
    if (pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, (uint32_t)at)) return NULL;
    return pe_imp_logic_finish(builder);
}

static unsigned condition_bits(const PeImpRoomLogic *logic, const PeReScdHost *host) {
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, host, &run);
    unsigned bits = 0;
    for (unsigned i = 0; i < 11; i++) bits |= (unsigned)pe_re_flag(&flags, 4, 0x40 + i) << i;
    return bits;
}

static void test_condition_checks(void) {
    PeImpRoomLogic *logic = condition_room();
    CHECK(logic);
    if (!logic) return;
    static PeRe2RoomCollision wall;
    wall.count = 1;
    wall.entries[0] = (PeRe2Collider){ 900, -100, 1100, 100, 0, 0, 1, 0x8000, 1 };   /* between them */

    /* no host: the count isn't known (counts as 1), nothing walls the line */
    unsigned b = condition_bits(logic, NULL);
    CHECK(b == (1u << 0 | 1u << 2 | 1u << 4 | 1u << 6 | 1u << 8 | 1u << 10));

    CheckHost five = { 5, &wall };
    const PeReScdHost h5 = { .ctx = &five, .equipped_count = check_count, .collision = check_walls };
    b = condition_bits(logic, &h5);
    CHECK(b == (1u << 0 | 1u << 2 | 1u << 4 | 1u << 6 | 1u << 7 | 1u << 10));   /* 5 loaded; the wall blocks,
                                                                                 * but has no height for Flg */
    wall.entries[0].type = 1 << 6;                                           /* one level: 0 up to -1800 */
    b = condition_bits(logic, &h5);
    CHECK(b == (1u << 0 | 1u << 2 | 1u << 4 | 1u << 6 | 1u << 7));          /* now it blocks at y -450 too */

    CheckHost empty = { 0, &wall };
    wall.entries[0].id = 0x0200;                                             /* another attribute: not tested */
    const PeReScdHost h0 = { .ctx = &empty, .equipped_count = check_count, .collision = check_walls };
    b = condition_bits(logic, &h0);
    CHECK(b == (1u << 0 | 1u << 2 | 1u << 4 | 1u << 8 | 1u << 10));          /* 0 loaded: neither item check */
    free(logic);
}

/* Weapon_chg asks the host for the weapon by item, then for none (0); it isn't skipped. */
typedef struct { uint16_t item[4]; int count; } EquipLog;
static void log_equip(void *ctx, uint16_t item) {
    EquipLog *l = ctx;
    if (l->count < 4) l->item[l->count++] = item;
}

static void test_weapon_change(void) {
    static uint8_t rdt[200];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    const uint8_t script[] = {
        4, 0, 12, 0,
        0x5a, 0x0f, 0x5a, 0x00, 0x5a, 0x09,                /* the SMG, nothing, the shotgun */
        0x01, 0,
        0x01, 0                                            /* proc 1 */
    };
    memcpy(rdt + 100, script, sizeof script);
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    EquipLog log = {0};
    const PeReScdHost host = {.ctx = &log, .equip = log_equip};
    pe_re_scd_run(logic, &flags, &host, &run);
    CHECK(log.count == 3 && log.item[0] == 0x0f && log.item[1] == 0 && log.item[2] == 9);
    CHECK(run.works[0][PE_RE_MEMBER_TYPE] == 9);           /* G.Player.Type's low bits: the weapon */
    CHECK(run.skipped == 0);
    pe_re_scd_run(logic, &flags, NULL, &run);                /* no host: nothing to ask, still not skipped */
    CHECK(run.skipped == 0);
    free(logic);
}

/* Sleeping counts down as 16 bits and stops only at 0 (SCE1.C): a count of 0x9000 isn't over at
 * once, and a count of 0 waits the whole 65,536 frames. */
static void test_sleep_counts(void) {
    static const uint16_t counts[] = { 3, 0x9000, 0 };
    for (unsigned c = 0; c < sizeof counts / sizeof counts[0]; c++) {
        static uint8_t rdt[200];
        memset(rdt, 0, sizeof rdt);
        rdt[8 + 17 * 4] = 100;                             /* the init script */
        const uint8_t script[] = {
            4, 0, 11, 0,
            0x09, 0x0a, (uint8_t)counts[c], (uint8_t)(counts[c] >> 8),   /* sleep, its sleeping inside */
            0x22, 0, 5, 1,                                 /* set flag 0:5 */
            0x01, 0,
        };
        uint8_t body[sizeof script];
        memcpy(body, script, sizeof script);
        body[2] = 14;
        memcpy(rdt + 100, body, sizeof body);
        rdt[114] = 0x01, rdt[118] = 0;
        PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
        CHECK(builder);
        if (!builder) return;
        CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
        PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
        CHECK(logic);
        if (!logic) return;
        static PeReScdRun run;
        PeReFlags flags = {0};
        const unsigned frames = counts[c] ? counts[c] : 65536u;
        pe_re_scd_run(logic, &flags, NULL, &run);          /* the first frame counts one */
        for (unsigned i = 1; i < frames; i++) pe_re_scd_tick(logic, &flags, NULL, &run);
        CHECK(!pe_re_flag(&flags, 0, 5));                  /* the last frame of the count still sleeps */
        pe_re_scd_tick(logic, &flags, NULL, &run);
        CHECK(pe_re_flag(&flags, 0, 5));
        free(logic);
    }
}

/* Plc_flg (SCE2.C): or, equal and xor into the work's Sce_flg; an operation past xor does nothing
 * and isn't a skip. */
static void test_plc_flg(void) {
    static uint8_t rdt[200];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    const uint8_t script[] = {
        4, 0, 11, 0,
        0x43, 1, 0x10, 0x00,                               /* equal 0x10 */
        0x43, 0, 0x05, 0x00,                               /* or 5: 0x15 */
        0x43, 2, 0x11, 0x00,                               /* xor 0x11: 4 */
        0x43, 3, 0xff, 0x7f,                               /* nothing */
        0x01, 0,
    };
    uint8_t body[sizeof script];
    memcpy(body, script, sizeof script);
    body[2] = 22;
    memcpy(rdt + 100, body, sizeof body);
    rdt[122] = 0x01;
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.works[0][PE_RE_MEMBER_SCE_FLAGS] == 4);
    CHECK(run.skipped == 0);
    free(logic);
}

/* Se_vol toggles: the first scales the room's effects to its percent, the next puts them back. */
static void test_effect_volume(void) {
    static uint8_t rdt[200];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    const uint8_t script[] = {
        4, 0, 11, 0,
        0x80, 50,                                          /* down to half */
        0x09, 0, 2, 0,                                     /* sleep 2 frames */
        0x0a, 0, 0,                                        /* (its sleeping) */
        0x80, 30,                                          /* back to full: the percent is ignored */
        0x01, 0,
    };
    uint8_t body[sizeof script];
    memcpy(body, script, sizeof script);
    body[2] = 17;                                          /* proc 1 after the evt_end */
    memcpy(rdt + 100, body, sizeof body);
    rdt[117] = 0x01, rdt[118] = 0;
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    CHECK(pe_re_scd_effect_gain(NULL) == 1.0f);
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.skipped == 0 && pe_re_scd_effect_gain(&run) == 0.5f);
    for (int i = 0; i < 4; i++) pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.skipped == 0 && pe_re_scd_effect_gain(&run) == 1.0f);
    free(logic);
}

/* Screen fades, as MAIN.C System_trans steps them: fade 0 rises from 0 in red only (subtract), fade 1
 * falls from the top in white (add) and goes off once it passes 0; fade_adjust sets a brightness. */
static void test_screen_fades(void) {
    static uint8_t rdt[200];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    const uint8_t script[] = {
        4, 0, 22, 0,
        0x53, 0, 2, 4, 0x00, 0x10,                         /* fade 0: subtract, red, +0x1000 a frame */
        0x53, 1, 1, 7, 0x00, 0xd0,                         /* fade 1: add, white, -0x3000 a frame */
        0x74, 2, 0x80, 0x3f,                               /* fade 2: brightness 0x3F80 (level 127) */
        0x01, 0,
        0x01, 0                                            /* proc 1 */
    };
    memcpy(rdt + 100, script, sizeof script);
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.skipped == 0);
    int blend = -1;
    uint8_t rgb[3];
    CHECK(!pe_re_scd_fade(&run, 0, &blend, rgb));            /* nothing drawn before the first frame */
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(pe_re_scd_fade(&run, 0, &blend, rgb) && blend == 2 && rgb[0] == 0 && rgb[1] == 0);
    CHECK(pe_re_scd_fade(&run, 1, &blend, rgb) && blend == 1 && rgb[0] == 0xa0 && rgb[2] == 0xa0);   /* from 0x5000 */
    CHECK(pe_re_scd_fade(&run, 2, &blend, rgb) && rgb[0] == 0 && rgb[1] == 0);   /* no mask: black */
    CHECK(!pe_re_scd_fade(&run, 3, NULL, NULL));
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(pe_re_scd_fade(&run, 0, NULL, rgb) && rgb[0] == 0x20 && rgb[2] == 0);
    CHECK(pe_re_scd_fade(&run, 1, NULL, rgb) && rgb[1] == 0x40);
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(!pe_re_scd_fade(&run, 1, NULL, NULL));             /* 0x2000 - 0x3000: below 0, off */
    CHECK(pe_re_scd_fade(&run, 0, NULL, rgb) && rgb[0] == 0x40);
    free(logic);
}

/* Sce_shake_on lasts the frame it's asked for: 3 left and 2 up, then nothing; a slide the other way
 * (negative) does nothing, as line_trans skips it. */
static void test_screen_shake(void) {
    static uint8_t rdt[200];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    const uint8_t script[] = {
        4, 0, 15, 0,
        0x5c, 3, 2,                                        /* this frame: 3 left, 2 up */
        0x09, 0, 1, 0, 0x0a, 0, 0,                         /* the next frame: nothing */
        0x5c, 0xfd, 0,                                     /* then a slide of -3: skipped */
        0x01, 0,
    };
    uint8_t body[sizeof script];
    memcpy(body, script, sizeof script);
    body[2] = (uint8_t)sizeof script;                      /* proc 1 after the evt_end */
    memcpy(rdt + 100, body, sizeof body);
    rdt[100 + sizeof script] = 0x01;
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    int dx = 0, dy = 0;
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.skipped == 0 && pe_re_scd_shake(&run, &dx, &dy) && dx == -3 && dy == -2);
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(!pe_re_scd_shake(&run, &dx, &dy));
    for (int i = 0; i < 3; i++) pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(run.skipped == 0 && !pe_re_scd_shake(&run, NULL, NULL));
    free(logic);
}

/* A room whose main script's procedure 0 is `code` then evt_end; procedure 1 only ends. */

/* MOJIDISP.C Branch_disp: a room message with a choice code asks; the scripts wait (Wsleeping) until
 * the player answers, and read the answer from Mess_flg's low nibble (flag group 11, its bit 31 the
 * nibble's bit 0). A game with no answer lists shows the question as a message, as before. */
/* Computers by the zone's window number (data[0] & 3, as RE2's Sce_Windows): the door lock service takes
 * the Blue Card; the lab's staff registry takes GUEST, then finishes the next time; other numbers and
 * games with no computers say they don't respond. */
static void test_room_computers(void) {
    static PeReSession s;
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2");
    s.zone.sce = PE_RE_ZONE_WINDOWS;
    s.zone.data[0] = 0x10;                                         /* computer 0 on camera 1 */
    CHECK(pe_re_session_computer(&s, 0) == PE_RE_COMPUTER_SAID && strstr(s.said, "locked"));
    CHECK(pe_re_give(&s.progress, 0x35, 1) == 0 || pe_re_has(&s.progress, 0x35));
    CHECK(pe_re_session_computer(&s, 0) == PE_RE_COMPUTER_ASK && strstr(s.said, "Blue Card"));
    CHECK(!pe_re_flag(&s.progress.flags, 4, 0x46));                /* asking changes nothing */
    CHECK(pe_re_session_computer(&s, 1) == PE_RE_COMPUTER_DONE && pe_re_flag(&s.progress.flags, 4, 0x46));
    CHECK(!pe_re_has(&s.progress, 0x35));
    CHECK(pe_re_session_computer(&s, 0) == PE_RE_COMPUTER_SAID && strstr(s.said, "released"));

    s.zone.data[0] = 0x21, s.zone.data[2] = 6;                     /* computer 1, the lab's registry */
    CHECK(pe_re_session_computer(&s, 0) == PE_RE_COMPUTER_TYPE && s.type_max == 8 && strstr(s.said, "user name"));
    CHECK(pe_re_session_computer_typed(&s, "LEON") == PE_RE_COMPUTER_TYPE && strstr(s.said, "database"));
    CHECK(pe_re_session_computer_typed(&s, "guest") == PE_RE_COMPUTER_TYPE);   /* as typed: the game's keys are capitals */
    CHECK(pe_re_session_computer_typed(&s, NULL) == PE_RE_COMPUTER_TYPE);
    CHECK(!pe_re_flag(&s.progress.flags, 4, 0x5B) && !pe_re_flag(&s.progress.flags, 1, 22));
    CHECK(pe_re_session_computer_typed(&s, "GUEST") == PE_RE_COMPUTER_DONE && strstr(s.said, "fingerprint"));
    CHECK(pe_re_flag(&s.progress.flags, 4, 0x5B) && pe_re_flag(&s.progress.flags, 1, 22));   /* STAT_GUEST_REG */
    CHECK(pe_re_session_computer(&s, 0) == PE_RE_COMPUTER_SAID && strstr(s.said, "24 hours"));
    CHECK(!pe_re_flag(&s.progress.flags, 1, 22) && pe_re_flag(&s.progress.flags, 4, 0x5B));
    CHECK(pe_re_session_computer(&s, 0) == PE_RE_COMPUTER_TYPE);  /* registered: it asks for a name again */

    s.zone.data[0] = 0x02;                                         /* no computer 2 in RE2 */
    CHECK(pe_re_session_computer(&s, 0) == PE_RE_COMPUTER_SAID && strstr(s.said, "doesn't respond"));
    static PeReGame other;
    other = *pe_re_game_named("re2"), other.game = "no-computers";
    s.game = &other, s.zone.data[0] = 0;
    CHECK(pe_re_session_computer(&s, 1) == PE_RE_COMPUTER_SAID && strstr(s.said, "doesn't respond"));
    s.game = pe_re_game_named("re2"), s.zone.sce = PE_RE_ZONE_ITEMBOX;     /* not a computer zone */
    CHECK(pe_re_session_computer(&s, 0) == PE_RE_COMPUTER_SAID && strstr(s.said, "doesn't respond"));
}

/* Move and damage zones (RE2 Sce_Move, Sce_Damage): a move zone carries her by its data each frame; a
 * damage zone hurts her once, pushes her away from its middle, and not again until her hit is over
 * and one more frame has passed. Every kind the game has is handled. */
static int s_hurt_amount, s_hurt_kind, s_hurt_heading, s_hurt_calls, s_zone_lost;
static int fake_zone_hurt(int amount, int kind, int heading) {
    s_hurt_amount = amount, s_hurt_kind = kind, s_hurt_heading = heading, s_hurt_calls++;
    return 3;
}
static void fake_lose_life(void) { s_zone_lost++; }
static void test_zone_move_damage(void) {
    for (unsigned k = 0; k < 15; k++) CHECK(pe_re_zone_kind_name(k) && pe_re_zone_kind_handled(k));
    CHECK(!pe_re_zone_kind_name(15) && !pe_re_zone_kind_handled(15) && !strcmp(pe_re_zone_kind_name(11), "damage"));
    PeImpTrigger t[2];
    memset(t, 0, sizeof t);
    t[0].zone.id = 2, t[0].zone.sce = PE_RE_ZONE_MOVE, t[0].zone.sat = 0x41;
    rect(t[0].zone.x, t[0].zone.z, 0, 0, 1000, 1000);
    t[0].data[0] = 10, t[0].data[2] = 7, t[0].data[4] = (uint8_t)(-20 & 0xFF), t[0].data[5] = 0xFF;   /* +10, y 7, -20 */
    t[1].zone.id = 3, t[1].zone.sce = PE_RE_ZONE_DAMAGE, t[1].zone.sat = 0x41;
    rect(t[1].zone.x, t[1].zone.z, 2000, 0, 3000, 1000);
    t[1].data[0] = 1, t[1].data[2] = 5;                           /* hit routine 1, 5 life */
    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(b && !pe_imp_logic_add_trigger(b, t, 2));
    PeImpRoomLogic *room = pe_imp_logic_finish(b);
    CHECK(room != NULL);
    if (!room) return;
    static PeReSession s;
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2"), s.logic = room;
    char why[64];
    CHECK(pe_re_session_step(&s, NULL, 500, 500, 0, why, sizeof why) == PE_RE_STAY);
    CHECK(s.x == 510 && s.z == 480 && s.moved && s.zone_moves == 1);
    s.moved = 0;
    CHECK(pe_re_session_step(&s, NULL, 1500, 500, 0, why, sizeof why) == PE_RE_STAY && s.x == 1500 && !s.moved);

    s.zone_hurt = fake_zone_hurt;
    pe_re_session_step(&s, NULL, 2500, 100, 0, why, sizeof why);     /* below its middle: pushed toward -z */
    CHECK(s_hurt_calls == 1 && s_hurt_amount == 5 && s_hurt_kind == 1 && s_hurt_heading == 0 && s.zone_hurts == 1);
    CHECK(s.run.looks.vib[0][0].on && s.run.looks.vib[1][0].on && s.run.looks.vib[1][0].pow == 0x96 &&
          s.run.looks.vib[1][0].time == 10);                    /* the pad shakes as in RE2 */
    for (int f = 0; f < 3; f++) pe_re_session_step(&s, NULL, 2500, 100, 0, why, sizeof why);
    CHECK(s_hurt_calls == 1);                                     /* hurt for 3 frames, then one frame passes */
    pe_re_session_step(&s, NULL, 2900, 500, 0, why, sizeof why);  /* right of its middle: pushed toward +x */
    CHECK(s_hurt_calls == 2 && s_hurt_heading == 3072);

    s.zone_hurt = NULL, s.lose_life = fake_lose_life, s.hurt_left = 0, s.hurt_skip = 0, s_zone_lost = 0;
    pe_re_session_step(&s, NULL, 2500, 900, 0, why, sizeof why);  /* no host hit: the life, the usual hurt */
    CHECK(s_zone_lost == 5 && s.hurt_left == 30 && s.zone_hurts == 3 && s_hurt_calls == 2);
    s.hurt_left = 0, s.hurt_skip = 0, s_zone_lost = 0, *pe_re_assist_level() = PE_RE_ASSIST_EASIER;
    pe_re_session_step(&s, NULL, 2500, 900, 0, why, sizeof why);  /* Assist: her share of it */
    CHECK(s_zone_lost == pe_re_assist_hurt(5) && s_zone_lost < 5);
    *pe_re_assist_level() = PE_RE_ASSIST_OFF;
    free(room);
}

static int shown_none(void *ctx) { (void)ctx; return 0; }

/* A caller that steps a room's scripts with no host (tests, tools) has nobody to show a message: it is read in
 * the frame it's put up, so a script waiting on it (Wsleeping) goes on, as before rooms asked questions. The
 * story route stopped in 2-0B and the 6-0D boss test held while every message waited for a reader. */
static void test_message_without_reader(void) {
    static const uint8_t code[] = {
        0x2b, 0, 1, 0, 0, 0,                                       /* message 1 */
        0x0b, 0x0c,                                                /* wait while it's up */
        0x22, 4, 0x51, 1,                                          /* then: flag 0x51 */
    };
    static const char text[] = "Plain words.\0Use the\nkey?@00\0";
    for (int run_first = 0; run_first < 2; run_first++) {
        PeImpRoomLogic *room = script_room_text(code, sizeof code, text, 2, sizeof text);
        CHECK(room);
        if (!room) return;
        static PeReFlags flags;
        static PeReScdRun run;
        memset(&flags, 0, sizeof flags), memset(&run, 0, sizeof run);
        if (run_first) pe_re_scd_run(room, &flags, NULL, &run);
        else {
            pe_re_scd_run(room, &flags, &(PeReScdHost){.talking = shown_none}, &run);   /* put up, waiting */
            CHECK(!pe_re_flag(&flags, 4, 0x51) && pe_re_scd_mess_flg(&flags) == 0x80);
        }
        for (int f = 0; f < 3; f++) pe_re_scd_tick(room, &flags, NULL, &run);
        CHECK(pe_re_flag(&flags, 4, 0x51) && pe_re_scd_mess_flg(&flags) == 0);
        free(room);
    }
    printf("ok: with nobody to show a message, a room's script reads it and goes on\n");
}

static void test_room_question(void) {
    static const uint8_t code[] = {
        0x2b, 0, 1, 0, 0, 0,                                       /* message 1, no stop bits */
        0x0b, 0x0c,                                                /* wait while it's up */
        0x06, 0, 12, 0, 0x21, 11, 31, 1, 0x22, 4, 0x50, 1,         /* if answer bit 0 (the second): flag 0x50 */
        0x07, 0, 8, 0, 0x22, 4, 0x51, 1,                           /* else: flag 0x51 */
    };
    static const char text[] = "Plain words.\0Use the\nkey?@00\0";
    PeReQuestion q;
    CHECK(pe_re_question_for("re2", 0x00, &q) && q.count == 2 && !strcmp(q.answer[0], "Yes") && !strcmp(q.answer[1], "No"));
    CHECK(pe_re_question_for("re2", 0x86, &q) && q.count == 2 && !strcmp(q.answer[0], "Machine Gun"));
    CHECK(pe_re_question_for("re2", 0x02, &q) && q.count == 6 && !strcmp(q.answer[5], "6"));
    CHECK(!pe_re_question_for("re2", 0x07, &q) && !q.asks && !pe_re_question_for("re3", 0x00, &q));
    CHECK(!pe_re_question_for("re2", -1, &q) && !pe_re_question_for(NULL, 0, &q));
    for (int answer = 0; answer < 3; answer++) {                   /* 2: a game with no lists */
        PeImpRoomLogic *room = script_room_text(code, sizeof code, text, 2, sizeof text);
        CHECK(room);
        if (!room) return;
        char said[64];
        CHECK(!pe_re_message(room, 1, said, sizeof said) && !strcmp(said, "Use the key?"));
        CHECK(pe_re_message_choice(room, 1) == 0 && pe_re_message_choice(room, 0) == -1);
        static PeReSession s;
        memset(&s, 0, sizeof s);
        static PeReGame no_lists;                                  /* RE2's rooms, a game with no answer lists */
        no_lists = *pe_re_game_named("re2"), no_lists.game = "no-lists";
        s.game = answer < 2 ? pe_re_game_named("re2") : &no_lists;
        s.logic = room;
        const PeReScdHost shows = {.talking = shown_none};     /* as the session runs a room: someone shows it */
        pe_re_scd_run(room, &s.progress.flags, &shows, &s.run);
        CHECK(pe_re_scd_mess_flg(&s.progress.flags) == 0x80);   /* Mess_set: up, answer 0 */
        CHECK(pe_re_session_tick(&s) == PE_RE_SAID && !strcmp(s.said, "Use the key?"));
        if (answer == 2) {
            CHECK(!s.question.asks && !s.run.asking && pe_re_session_answer(&s, 0) < 0);
            for (int f = 0; f < 3; f++) pe_re_session_tick(&s);
            CHECK(pe_re_scd_mess_flg(&s.progress.flags) == 0 && pe_re_flag(&s.progress.flags, 4, 0x51));
            free(room);
            continue;
        }
        CHECK(s.question.asks && s.question.count == 2 && s.run.asking);
        for (int f = 0; f < 5; f++) pe_re_session_tick(&s);
        CHECK(!pe_re_flag(&s.progress.flags, 4, 0x50) && !pe_re_flag(&s.progress.flags, 4, 0x51));   /* it waits */
        CHECK(pe_re_session_answer(&s, 2) < 0 && s.run.asking);   /* not one of its answers */
        CHECK(!pe_re_session_answer(&s, answer) && !s.run.asking && !s.question.asks);
        CHECK(pe_re_scd_mess_flg(&s.progress.flags) == (unsigned)answer);   /* down, the answer kept */
        CHECK(pe_re_session_answer(&s, answer) < 0);
        for (int f = 0; f < 3; f++) pe_re_session_tick(&s);       /* Wsleeping lets it go on the next frame */
        CHECK(pe_re_flag(&s.progress.flags, 4, 0x50) == (answer == 1) && pe_re_flag(&s.progress.flags, 4, 0x51) == (answer == 0));
        free(room);
    }
    printf("ok: a room's question waits for the player's answer, which its script reads\n");
}

static int s_host_poison, s_lost;
static int note_poisoned(void *ctx) { (void)ctx; return s_host_poison; }
static void note_lose_life(void *ctx) { (void)ctx; s_lost++; }

/* PLAYER.C Player_move's poison: a hit (the host's poison) sets RE2's timer, which nothing counts down;
 * once the host lets go a point of life goes every 31 frames, none while the game is stopped, and
 * Plc_heal ends it. */
static void test_poison(void) {
    static const uint8_t code[] = {0x86};                          /* Poison_ck alone: no task waits */
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    PeReFlags flags = {0};
    PeReScdHost host = {0};
    host.poisoned = note_poisoned, host.lose_life = note_lose_life;
    s_host_poison = 1, s_lost = 0;
    pe_re_scd_run(room, &flags, &host, &run);
    pe_re_scd_tick(room, &flags, &host, &run);
    CHECK(flags.work[PE_RE_WORK_POISON] == PE_RE_POISON_HIT && s_lost == 0);
    for (int i = 0; i < 40; i++) pe_re_scd_tick(room, &flags, &host, &run);
    CHECK(s_lost == 0);                                            /* the host's poison drains for itself */
    s_host_poison = 0;                                             /* the fight's over: PE lets go */
    const int down = (uint8_t)flags.work[PE_RE_WORK_POISON_DOWN];
    for (int i = 0; i < down; i++) pe_re_scd_tick(room, &flags, &host, &run);
    CHECK(s_lost == 0);
    pe_re_scd_tick(room, &flags, &host, &run);
    CHECK(s_lost == 1);
    for (int i = 0; i < 31; i++) pe_re_scd_tick(room, &flags, &host, &run);
    CHECK(s_lost == 2 && flags.work[PE_RE_WORK_POISON] == PE_RE_POISON_HIT);
    pe_re_flag_set(&flags, PE_RE_FG_STOP, 0, 1);                   /* Stop_flg's top bit: Player_move waits */
    for (int i = 0; i < 100; i++) pe_re_scd_tick(room, &flags, &host, &run);
    CHECK(s_lost == 2);
    pe_re_flag_set(&flags, PE_RE_FG_STOP, 0, 0);
    free(room);
    static const uint8_t heal[] = {0x83};
    room = script_room(heal, sizeof heal);
    CHECK(room);
    if (!room) return;
    memset(&run, 0, sizeof run);
    pe_re_scd_run(room, &flags, &host, &run);
    CHECK(!flags.work[PE_RE_WORK_POISON] && !flags.work[PE_RE_WORK_POISON_DOWN]);
    for (int i = 0; i < 100; i++) pe_re_scd_tick(room, &flags, &host, &run);
    CHECK(s_lost == 2);
    free(room);
    printf("ok: RE2's poison stays after the host's and drains a point every 31 frames\n");
}

/* SCE1.C Rbj_reset as ROOM.C Replace_rdt does it: each room move now loaded is tested against Rbj_set_flg
 * from its top bit (flag 30:0 the first move), a set bit drops it, and the word moves up one for every
 * move looked at. A second Rbj_reset works on the moves the first one kept. */
static void test_room_moves_reset(void) {
    static uint8_t rdt[700];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    rdt[8 + 22 * 4] = 600 & 0xFF, rdt[8 + 22 * 4 + 1] = 600 >> 8;
    rdt[600] = 8, rdt[604] = 5;                                    /* table at 8, five moves */
    static const uint8_t code[] = {
        0x22, 30, 1, 1, 0x22, 30, 3, 1, 0x6C,                      /* drop moves 1 and 3 */
        0x22, 30, 0, 1, 0x6C,                                      /* then the first move left (0) */
    };
    const size_t n = sizeof code, end = 4 + n + 2;
    const uint8_t head[] = { 4, 0, (uint8_t)end, 0 };
    memcpy(rdt + 100, head, 4);
    memcpy(rdt + 104, code, n);
    rdt[104 + n] = 0x01;
    rdt[100 + end] = 0x01;
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder || pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt)) return;
    PeImpRoomLogic *room = pe_imp_logic_finish(builder);
    CHECK(room);
    if (!room) return;
    PeReFlags flags = {0};
    flags.bits[PE_RE_FG_RBJ][0] = 0xFF;                            /* a room change clears Rbj_set_flg */
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    CHECK(pe_re_scd_room_move_kept(&run, 3));                      /* before any Rbj_reset: all kept */
    pe_re_scd_run(room, &flags, NULL, &run);
    CHECK(run.looks.rbj_resets == 2 && run.looks.rbj_count == 2);
    CHECK(!pe_re_scd_room_move_kept(&run, 0) && !pe_re_scd_room_move_kept(&run, 1));
    CHECK(pe_re_scd_room_move_kept(&run, 2) && !pe_re_scd_room_move_kept(&run, 3) && pe_re_scd_room_move_kept(&run, 4));
    for (unsigned b = 0; b < 32; b++) CHECK(!pe_re_flag(&flags, PE_RE_FG_RBJ, b));   /* shifted out */
    free(room);
    printf("ok: Rbj_reset drops the room moves Rbj_set_flg names\n");
}

/* SCE2.C's actor opcodes: Flr_set, Super_set / reset / on (parenting by yaw), Parts_set, Plc_neck,
 * Kage_set, Col_chg_set, Plc_gun, Plc_gun_eff, Rbj_reset. */

int main(void) {
    test_cutscene_turn();
    test_person_walk_clips();
    test_zombie_grab();
    test_wall_arm();
    test_wall_arm_waits();
    test_rooted_arm();
    test_zombie_break_in();
    test_crow_fly_in();
    test_zombie_window_reach();
    test_tank_rule();
    test_walk_axes_through_cut();
    test_reach_rules();
    test_borrowed_moves();
    test_partner_walk();
    test_plc_rot_stop();
    test_cut_no_at_once();
    test_partner_flag_after_scripts();
    test_partner_as_enemy();
    test_movie_rules();
    test_cut_chg_keeps_picture();
    test_background_scroll();
    test_g_arm_trip();
    test_ground_enemy_variants();
    test_movie_script();
    test_system_and_voice_bits();
    test_condition_checks();
    test_weapon_change();
    test_sleep_counts();
    test_plc_flg();
    test_effect_volume();
    test_screen_fades();
    test_screen_shake();
    test_room_computers();
    test_zone_move_damage();
    test_message_without_reader();
    test_room_question();
    test_poison();
    test_room_moves_reset();
    if (s_fail) return 1;
    puts("re-session-actors: ok");
    return 0;
}
