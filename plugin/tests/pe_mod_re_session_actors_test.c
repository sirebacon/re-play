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
        {PE_RE_DEST_STAIRS, PE_RE_CLIP_SUB0, 0},              /* Spl_sce0e: Spl_sce04's walk (people climb no stairs) */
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
            if ((k[i].mode == 7 || k[i].mode == 8) && run.enemy_dest[0].moving && ((facing - 2048) & 4095) > 0x200 &&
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
/* Plc_dest with one of Spl_sce's empty entries (0x14, Spl_sce_none14): whoever it's given to stays as they are, in the
 * frame their clip had reached. It is no walk to 0, 0, sets no arrival flag, and lasts until the next command. */
static void test_hold_command(void) {
    const uint8_t code[] = {
        0x44, 0, 0, 0x48, 0, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0x08, 0, 0, 0, 0,   /* somebody, slot 0 */
        0x2e, 1, 0, 0x3f, 0, 8, 0x04,                                  /* the player: a clip, looping */
        0x2e, 3, 0, 0x3f, 0, 5, 0x04,                                  /* and theirs */
        0x09, 0x0a, 10, 0,                                                 /* sleep: both play on a while */
        0x2e, 1, 0, 0x40, 0, 0x14, 7, 0, 0, 0, 0,                      /* hold, naming flag 7 */
        0x2e, 3, 0, 0x40, 0, 0x14, 7, 0xe8, 0x03, 0, 0,                /* the same with a point */
        0x09, 0x0a, 20, 0,
        0x2e, 1, 0, 0x3f, 0, 6, 0x00,                                  /* the next clip lets her go on */
        0x09, 0x0a, 20, 0
    };
    static PeReScdRun run;
    PeReFlags flags = {0};
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    memset(&run, 0, sizeof run);
    pe_re_scd_run(room, &flags, NULL, &run);
    const int16_t was[2] = {run.works[2][PE_RE_MEMBER_POS_X], run.works[2][PE_RE_MEMBER_POS_Z]};
    int t = 0, held = 0;
    for (; t < 60 && !run.actor_stopped[0]; t++) pe_re_scd_tick(room, &flags, NULL, &run);
    CHECK(run.actor_stopped[0] && run.actor_stopped[2]);
    const unsigned her = run.pl_motion[0].elapsed, their = run.scene[0].elapsed;
    CHECK(her > 5 && their > 5);
    for (t = 0; t < 60 && run.actor_stopped[0]; t++, held++) {
        CHECK(!run.player_dest.moving && !run.enemy_dest[0].moving);
        CHECK(run.pl_motion[0].active && run.pl_motion[0].move == 8 && run.pl_motion[0].elapsed == her);
        CHECK(run.scene[0].active && run.scene[0].move == 5 && run.scene[0].elapsed == their);
        CHECK(run.works[2][PE_RE_MEMBER_POS_X] == was[0] && run.works[2][PE_RE_MEMBER_POS_Z] == was[1]);
        CHECK(!pe_re_flag(&flags, 5, 7));
        pe_re_scd_tick(room, &flags, NULL, &run);
    }
    CHECK(held >= 15 && held < 30 && run.pl_motion[0].move == 6);
    free(room);
    printf("ok: a hold command keeps the pose and the place\n");
}

/* Plc_dest's walk that climbs stairs (mode 0x12, SPL_SCE.C Spl_sce0e): the player walks at her walk's speed; at
 * the stairs' end (SCA.C Sca_hit_stairs) she is put 0x1C2 out from it, turns to face along them, and the room's
 * moves carry her to the other end (SPL_AUTO.C Aida_mv07: with no moves known, a second a move); there she
 * stands on their top floor with the walk's arrival flag set, short of the point she was sent to. Without
 * stairs on her way the walk is a plain one. */
static PeRe2RoomCollision s_stairs_walls;
static const PeRe2RoomCollision *stairs_walls(void) { return &s_stairs_walls; }
static void test_walk_climbs_stairs(void) {
    const uint8_t code[] = {
        0x09, 0x0a, 1, 0,                                              /* a frame on, as the session runs the room */
        0x2e, 1, 0, 0x40, 0, 0x12, 7, 0x70, 0x17, 0xee, 0x02,         /* the player walks toward (6000, 750) */
        0x09, 0x0a, 250, 0,
    };
    for (int with = 0; with < 2; with++) {
        PeImpRoomLogic *room = script_room(code, sizeof code);
        CHECK(room);
        if (!room) return;
        memset(&s_stairs_walls, 0, sizeof s_stairs_walls);
        if (with) s_stairs_walls.count = 1, s_stairs_walls.entries[0] = (PeRe2Collider){1000, 0, 4000, 1500, 12, (uint16_t)(2u << 6), 1, 0x8000, 1};
        static PeReSession s;
        memset(&s, 0, sizeof s);
        s.game = pe_re_game_named("re2"), s.logic = room, s.collision = stairs_walls;
        s.x = 0, s.z = 750, s.cdir_y = 0, s.facing = pe_re_facing_of(0);
        pe_re_scd_run(room, &s.progress.flags, NULL, &s.run);
        pe_re_session_tick(&s);
        CHECK(s.run.player_dest.moving && s.run.player_dest.mode == PE_RE_DEST_STAIRS);
        CHECK(s.run.player_dest.retail && s.run.player_dest.speed == 0x4B);   /* Subpl_walk's row, as mode 4 */
        int t = 0, met = -1, climbed = 0, highest = 0;
        for (; t < 240 && !s.run.arrived[0]; t++) {
            pe_re_session_tick(&s);
            if (s.stairs.step && met < 0) {
                met = t;
                CHECK(s.x == 550 && s.z == 750 && pe_re_session_controls_locked(&s));
            }
            if (s.stairs.step == 2) climbed++;
            if (pe_re_session_height(&s) < highest) highest = pe_re_session_height(&s);
        }
        CHECK(s.run.arrived[0] == 8 && !s.run.player_dest.moving && !s.stairs.step);
        if (with) {
            CHECK(met > 0 && climbed == 60 && s.x == 4450 && s.z == 750 && s.floor == 2 && highest == -3600);
            CHECK(pe_re_session_height(&s) == -3600 && !pe_re_session_controls_locked(&s));
        } else {
            CHECK(met < 0 && s.floor == 0 && fabs(s.x - 6000) < 100 && highest == 0);
        }
        free(room);
    }
}

/* Plc_dest's stand-still mode (6, SPL_SCE.C Spl_sce06), given with a point far off: the player, the partner and a person
 * walking to x 3000 stop where they are, facing as they were, and play their idle loop (sub bank 0, move 2) on and on.
 * Nobody goes to the point, nor is put at it, and no arrival flag is set. Given again under HOLD_STEP (SCE2.C keeps
 * the routine word) the idle goes on; given again without it, the idle starts over. */
static void test_stand_still(void) {
    const uint8_t code[] = {
        0x44, 0, 0, 0x48, 0, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0x08, 0, 0, 0, 0,      /* a person, slot 0 */
        0x44, 0, 0xff, 0x48, 0, 0, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0x08, 0, 0, 0, 0,   /* the partner */
        0x2e, 1, 0, 0x40, 0, 4, 0x10, 0xb8, 0x0b, 0, 0,                /* each walks toward x 3000 */
        0x2e, 2, 0, 0x40, 0, 4, 0x11, 0xb8, 0x0b, 0, 0,
        0x2e, 3, 0, 0x40, 0, 4, 0x12, 0xb8, 0x0b, 0, 0,
        0x09, 0x0a, 40, 0,
        0x2e, 1, 0, 0x40, 0, 6, 7, 0x70, 0x17, 0, 0,                   /* stand still, naming x 6000 and flag 7 */
        0x2e, 2, 0, 0x40, 0, 6, 7, 0x70, 0x17, 0, 0,
        0x2e, 3, 0, 0x40, 0, 6, 7, 0x70, 0x17, 0, 0,
        0x09, 0x0a, 20, 0,
        0x34, 22, 4, 0, 0x40, 0, 6, 7, 0x70, 0x17, 0, 0,               /* the person again, under HOLD_STEP */
        0x2e, 2, 0, 0x40, 0, 6, 7, 0x70, 0x17, 0, 0,                   /* the partner again, without */
        0x09, 0x0a, 20, 0
    };
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    PeReFlags flags = {0};
    pe_re_scd_run(room, &flags, NULL, &run);
    CHECK(run.player_dest.moving && run.partner_dest.moving && run.enemy_dest[0].moving);
    int t = 0;
    for (; t < 90 && run.enemy_dest[0].moving; t++) pe_re_scd_tick(room, &flags, NULL, &run);
    CHECK(t > 30 && t < 90);
    CHECK(!run.player_dest.moving && !run.partner_dest.moving && !run.partner_dest.owned);
    const int16_t *me = run.works[2], *her = run.works[1];
    CHECK(me[PE_RE_MEMBER_ROUTINE1] == 6 && her[PE_RE_MEMBER_ROUTINE1] == 6 && run.works[0][PE_RE_MEMBER_ROUTINE1] == 6);
    const int16_t was[4] = {me[PE_RE_MEMBER_POS_X], me[PE_RE_MEMBER_CDIR_Y], her[PE_RE_MEMBER_POS_X], her[PE_RE_MEMBER_CDIR_Y]};
    CHECK(was[0] > 0 && was[0] < 3000 && was[2] > 0 && was[2] < 3000);   /* stopped partway */
    unsigned mine = run.scene[0].elapsed, hers = run.pl_motion[1].elapsed, restarts = 0;
    for (t = 0; t < 50; t++) {
        pe_re_scd_tick(room, &flags, NULL, &run);
        const PeReSceneMotion *c[3] = {&run.pl_motion[0], &run.pl_motion[1], &run.scene[0]};
        for (int k = 0; k < 3; k++)
            CHECK(c[k]->active && c[k]->routine && c[k]->loop && c[k]->bank == PE_RE_CLIP_SUB0 && c[k]->move == 2);
        CHECK(!run.player_dest.moving && !run.partner_dest.moving && !run.enemy_dest[0].moving);
        CHECK(!run.actor_stopped[0] && !run.actor_stopped[1] && !run.actor_stopped[2]);
        CHECK(me[PE_RE_MEMBER_POS_X] == was[0] && me[PE_RE_MEMBER_CDIR_Y] == was[1]);
        CHECK(her[PE_RE_MEMBER_POS_X] == was[2] && her[PE_RE_MEMBER_CDIR_Y] == was[3]);
        CHECK(!run.arrived[0] && !run.arrived[1] && !run.arrived[2]);
        for (unsigned bit = 7; bit <= 0x12; bit++) CHECK(!pe_re_flag(&flags, 5, bit));
        CHECK(run.scene[0].elapsed > mine);                       /* the person's idle plays on throughout */
        if (run.pl_motion[1].elapsed < hers) restarts++;
        mine = run.scene[0].elapsed, hers = run.pl_motion[1].elapsed;
    }
    CHECK(restarts == 1);                                         /* the partner's started over once */
    free(room);
    printf("ok: people told to stand still stop where they are\n");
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
    pe_re_scd_tick(room, &flags, &host, &run);                    /* the hold's first frame takes her (Em2d_mv04) */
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
/* Em2f_Init: type 0 (whatever its high bits) stays out of sight, a tentacle in its hole doesn't */
static void test_tentacle_model(void) {
    static PeReScdRun run;
    for (int hole = 0; hole < 2; hole++) {
        const uint8_t code[] = {
            0x44, 0, 0, 0x2F, hole ? 0x20 : 0, 0x20, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        };
        PeImpRoomLogic *room = script_room(code, sizeof code);
        CHECK(room);
        if (!room) return;
        PeReFlags flags = {0};
        memset(&run, 0, sizeof run);
        pe_re_scd_run(room, &flags, NULL, &run);
        CHECK(run.works[2][PE_RE_MEMBER_ID] == 0x2F && (run.em_hidden & 1) == !hole && run.works[2][0] & 2);
        free(room);
    }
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
    CHECK(a && !pe_re_fly_in(pe_re_reach_rules("re2"), 0x22) &&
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
/* The quick turn: back and run held together turn her half round in the rule's frames, once a press. */
static void test_quick_turn(void) {
    const PeReQuickTurnRule *r = pe_re_quick_turn_rule();
    CHECK(r && r->frames > 0 && r->half == 2048);
    PeReQuickTurn q;
    pe_re_quick_turn_reset(&q);
    int turn = 1, total = 0, frames = 0;
    CHECK(!pe_re_quick_turn_step(&q, r, 1, 1, &turn) && turn == 0);   /* held through a reset: no turn */
    CHECK(!pe_re_quick_turn_step(&q, r, 1, 0, &turn));                /* back alone steps back as usual */
    CHECK(!pe_re_quick_turn_step(&q, r, 0, 1, &turn));                /* run alone too */
    while (pe_re_quick_turn_step(&q, r, frames < 2, frames < 2, &turn)) {   /* let go early: it still ends */
        CHECK(turn > 0);
        total += turn, frames++;
        CHECK(frames <= r->frames);
    }
    CHECK(frames == r->frames && total == r->half);
    CHECK(pe_re_quick_turn_step(&q, r, 1, 1, &turn) && turn > 0);     /* let go, then pressed again: again */
    for (int k = 0; k < r->frames + 4; k++) pe_re_quick_turn_step(&q, r, 1, 1, &turn);
    CHECK(q.left == 0 && turn == 0);                                  /* held on: once only */
    pe_re_quick_turn_reset(&q);
    pe_re_quick_turn_step(&q, r, 0, 0, NULL);
    CHECK(!pe_re_quick_turn_step(&q, NULL, 1, 1, &turn) && turn == 0);   /* switched off */
    const PeReQuickTurnRule none = {0, 2048};
    CHECK(!pe_re_quick_turn_step(&q, &none, 1, 1, &turn));
}

/* Steering round corners and turning (pe_re_steer.h), against a made-up wall: a box from x 0 to 1000, z 0 to
 * 1000, that stops a body at its edge and lets it slide along its faces. */
static void box_try(void *ctx, double dx, double dz, double *mx, double *mz) {
    const double *at = ctx, r = 100;                       /* her place, and her radius */
    double x = at[0] + dx, z = at[1] + dz;
    if (x > -r && x < 1000 + r && z > -r && z < 1000 + r) {   /* in the box: out by its nearest face */
        const double out[4] = {x + r, 1000 + r - x, z + r, 1000 + r - z};
        int k = 0;
        for (int i = 1; i < 4; i++) if (out[i] < out[k]) k = i;
        if (k == 0) x = -r; else if (k == 1) x = 1000 + r; else if (k == 2) z = -r; else z = 1000 + r;
    }
    *mx = x - at[0], *mz = z - at[1];
}
static void test_steer(void) {
    const PeReSteerRule *r = pe_re_steer_rule();
    CHECK(r && r->nudge_tries > 0 && r->turn > 0);
    double ox, oz;
    double open_at[2] = {-500, -500};                      /* nothing in the way: the asked step */
    pe_re_steer_step(r, 30, 0, box_try, open_at, &ox, &oz);
    CHECK(ox == 30 && oz == 0);
    double wall_at[2] = {500, -100};                       /* straight at the wall's face: nothing helps */
    pe_re_steer_step(r, 0, 30, box_try, wall_at, &ox, &oz);
    double mx, mz;
    box_try(wall_at, ox, oz, &mx, &mz);
    CHECK(fabs(mz) < 1e-9);
    double corner_at[2] = {1060, -100};                    /* clipping the corner: steered past it */
    box_try(corner_at, 0, 30, &mx, &mz);
    const double straight = mz;
    pe_re_steer_step(r, 0, 30, box_try, corner_at, &ox, &oz);
    box_try(corner_at, ox, oz, &mx, &mz);
    CHECK(straight < 1 && mz > 0.4 * 30 && ox > 0);        /* round the edge, away from the box */
    CHECK(hypot(ox, oz) > 29.9 && hypot(ox, oz) < 30.1);   /* the step's own length, turned */
    const PeReSteerRule off = {0, 0.26, 0.4, 0.85, 0};
    pe_re_steer_step(&off, 0, 30, box_try, corner_at, &ox, &oz);
    CHECK(ox == 0 && oz == 30);
    pe_re_steer_step(NULL, 0, 30, box_try, corner_at, &ox, &oz);
    CHECK(ox == 0 && oz == 30);
    /* turning: at most r->turn a frame, the short way, and exactly there at the end */
    CHECK(pe_re_steer_face(r, 0, 100) == 100);
    CHECK(pe_re_steer_face(r, 0, 2000) == r->turn);
    CHECK(pe_re_steer_face(r, 100, 3000) == ((100 - r->turn) & 4095));   /* through 0, not round */
    CHECK(pe_re_steer_face(r, 100, 4000) == 4000);                       /* close: there at once */
    int f = 0, frames = 0;
    while (f != 2048 && frames < 100) f = pe_re_steer_face(r, f, 2048), frames++;
    CHECK(f == 2048 && frames == (2048 + r->turn - 1) / r->turn);
    CHECK(pe_re_steer_face(NULL, 0, 2048) == 2048 && pe_re_steer_face(&off, 0, 2048) == 2048);
}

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

static void test_player_neck(void) {
    /* PLAYER.C Pl_neck: 45-frame cadence, 7000 range, +-0x400 front cone, NECK_SCE respected */
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    run.works[0][0] = 1;
    run.works[0][PE_RE_MEMBER_POS_X] = 0, run.works[0][PE_RE_MEMBER_POS_Z] = 0, run.works[0][PE_RE_MEMBER_CDIR_Y] = 0;
    /* work 2: behind player (-2000, 0); work 3: ahead (+4000, -1000); work 4: too far (+8000, 0) */
    run.works[2][0] = 1, run.works[2][PE_RE_MEMBER_POS_X] = -2000;
    run.works[3][0] = 1, run.works[3][PE_RE_MEMBER_POS_X] = 4000, run.works[3][PE_RE_MEMBER_POS_Z] = -1000;
    run.works[4][0] = 1, run.works[4][PE_RE_MEMBER_POS_X] = 8000;
    CHECK(pe_re_scd_player_neck(&run, NULL) == 3);
    CHECK(run.looks.neck[0].set && run.looks.neck[0].point[0] == 3);
    pe_re_scd_neck_step(&run, 0);
    int16_t yaw = 0, pitch = 0;
    CHECK(pe_re_scd_neck_turn(&run, 0, &yaw, &pitch) && yaw > 0);
    /* During the next 44 frames, cadence holds work 3 without rescanning */
    run.works[3][0] = 0;
    for (int i = 0; i < 44; i++) CHECK(pe_re_scd_player_neck(&run, NULL) == 3);
    /* On the 45th frame, rescan sees no valid target and clears NECK_TARGET */
    CHECK(pe_re_scd_player_neck(&run, NULL) == 0);
    /* Cutscene lock (NECK_SCE = 0x80) prevents Pl_neck from overriding */
    run.works[3][0] = 1;
    run.looks.player_neck_cnt = 0;
    run.looks.neck[0].set = 1, run.looks.neck[0].flags = 0x80;
    CHECK(pe_re_scd_player_neck(&run, NULL) == 0);

    /* SPL.C Spl_Damage / Spl_Die / Spl_Dead + SPL_AUTO.C Spl_dm00/01 / Spl_die00 */
    memset(&run, 0, sizeof run);
    PeReFlags pflags = {0};
    pe_re_flag_set(&pflags, PE_RE_FG_STATUS, 3, 1); /* STAT_SUB_PLAYER */
    pflags.work[PE_RE_WORK_SPL_LIFE] = 40;
    pflags.work[PE_RE_WORK_SPL_STATE] = (int16_t)0x8000;
    run.works[1][0] = 1, run.works[1][PE_RE_MEMBER_ROUTINE0] = 1, run.works[1][PE_RE_MEMBER_POS_X] = 1000;
    run.pl_motion[1] = (PeReSceneMotion){.active = 1, .routine = 1};
    CHECK(pe_re_scd_partner_hurt(&run, &pflags, 15, 1, PE_RE_PARTNER_PUSHED) == 1);      /* from behind: thrown forward */
    CHECK(pe_re_scd_partner_life(&pflags) == 25 && run.works[1][PE_RE_MEMBER_ROUTINE0] == 5 && run.pl_motion[1].move == 4);
    CHECK(pe_re_scd_partner_hurt(&run, &pflags, 15, 0, 0) == 0); /* invulnerable while hurt */
    double pdx = 0, pdz = 0, went = 0;
    for (int i = 0; i < 25; i++) {
        pe_re_scd_partner_follow(NULL, &run, &pflags, 0, &pdx, &pdz);
        went += pdx;
        pe_re_scd_partner_animate(&run);
    }
    CHECK(went > 550 && went < 650 && run.works[1][PE_RE_MEMBER_ROUTINE0] == 1); /* three frames of 200, and back to follow */
    CHECK(pe_re_scd_partner_hurt(&run, &pflags, 50, 0, PE_RE_PARTNER_SPARED) == 1 && pe_re_scd_partner_life(&pflags) == 0);
    for (int i = 0; i < 30; i++) pe_re_scd_partner_follow(NULL, &run, &pflags, 0, &pdx, &pdz), pe_re_scd_partner_animate(&run);
    CHECK(pe_re_scd_partner_hurt(&run, &pflags, 50, 0, 0) == 2);                        /* under 0: she dies */
    CHECK(pe_re_scd_partner_life(&pflags) == 0 && run.works[1][PE_RE_MEMBER_ROUTINE0] == 6 &&
          pe_re_flag(&pflags, PE_RE_FG_SYSTEM, PE_RE_SYS_GAME_OVER) == 1);
    for (int i = 0; i < 30; i++) pe_re_scd_partner_follow(NULL, &run, &pflags, 0, &pdx, &pdz), pe_re_scd_partner_animate(&run);
    CHECK(run.works[1][PE_RE_MEMBER_ROUTINE0] == 7); /* Spl_Dead */
    printf("ok: Pl_neck target tracking, St_chenge_pl swap, and Spl_Damage/Spl_die00\n");
}

/* SPL_AUTO.C Spl_Root_ck_sys, Sherry_mv00, Aida_mv05_w1_t0 and EM_SUB.C Rot_neck: the partner who follows turns her
 * head to the player's (pEnemy_neck) while Neck_flg lets it; Sherry sat down holds it ahead, and looks up at him once
 * he comes within 6000 of the place beside him; Ada's gun holds it */
static void test_partner_looks_at_player(void) {
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    PeReFlags flags = {0};
    pe_re_flag_set(&flags, PE_RE_FG_STATUS, 3, 1);         /* STAT_SUB_PLAYER */
    flags.work[PE_RE_WORK_SPL_LIFE] = 40;
    flags.work[PE_RE_WORK_SPL_STATE] = (int16_t)0x8000;
    int16_t *me = run.works[0], *her = run.works[1];
    me[0] = 1;
    her[0] = 1, her[PE_RE_MEMBER_ROUTINE0] = 1, her[PE_RE_MEMBER_ID] = 0x45;
    her[PE_RE_MEMBER_POS_X] = 20000, her[PE_RE_MEMBER_CDIR_Y] = 0x800;   /* far from him, facing -x */
    run.looks.neck[1].set = 1;                             /* placed to follow: Neck_flg 0 */
    run.partner_mind.apart = 1;                            /* left behind */
    double dx, dz;
    int16_t yaw, pitch;
    for (int i = 0; i < 40; i++) pe_re_scd_partner_follow(NULL, &run, &flags, 0, &dx, &dz), pe_re_scd_partner_animate(&run);
    CHECK(run.partner_step == 5 && run.looks.neck[1].follows == 1);    /* sat down */
    CHECK((run.looks.neck[1].flags & 0x12) == 0x12 && !pe_re_scd_neck_turn(&run, 1, &yaw, &pitch));
    me[PE_RE_MEMBER_POS_X] = 16000, me[PE_RE_MEMBER_POS_Z] = 3000;     /* he comes within 6000, not 3000 */
    for (int i = 0; i < 10; i++) pe_re_scd_partner_follow(NULL, &run, &flags, 0, &dx, &dz), pe_re_scd_partner_animate(&run);
    CHECK(run.partner_step == 5 && !(run.looks.neck[1].flags & 0x12));
    CHECK(pe_re_scd_neck_turn(&run, 1, &yaw, &pitch) && yaw > 380 && yaw < 460);   /* 0x60 a frame, to his neck */
    me[PE_RE_MEMBER_POS_X] = 0, me[PE_RE_MEMBER_POS_Z] = 0;            /* beyond 6000: straight ahead again */
    for (int i = 0; i < 10; i++) pe_re_scd_partner_follow(NULL, &run, &flags, 0, &dx, &dz), pe_re_scd_partner_animate(&run);
    CHECK(run.partner_step == 5 && (run.looks.neck[1].flags & 0x12) == 0x12 && !pe_re_scd_neck_turn(&run, 1, &yaw, &pitch));
    /* the scene's Sherry who comes to follow still has Spl_Init's scene speeds (NECK_SCE): she looks up at him too */
    me[PE_RE_MEMBER_POS_X] = 16000, me[PE_RE_MEMBER_POS_Z] = 3000;
    run.looks.neck[1].flags |= 0x80, run.looks.neck[1].attr = 0x6060;
    for (int i = 0; i < 10; i++) pe_re_scd_partner_follow(NULL, &run, &flags, 0, &dx, &dz), pe_re_scd_partner_animate(&run);
    CHECK(pe_re_scd_neck_turn(&run, 1, &yaw, &pitch) && yaw > 380 && yaw < 460);
    /* nobody else's head follows him: a person in a scene with Neck_flg 0 looks ahead */
    run.works[2][0] = 1, run.works[2][PE_RE_MEMBER_POS_X] = 3000, run.works[2][PE_RE_MEMBER_POS_Z] = 3000;
    run.looks.neck[2].set = 1;
    for (int i = 0; i < 10; i++) pe_re_scd_neck_step(&run, 2);
    CHECK(!pe_re_scd_neck_turn(&run, 2, &yaw, &pitch));

    /* Ada beside him: her head turns to him, until she raises her gun */
    memset(&run, 0, sizeof run);
    me[0] = 1, me[PE_RE_MEMBER_POS_Z] = 1500;
    her[0] = 1, her[PE_RE_MEMBER_ROUTINE0] = 1, her[PE_RE_MEMBER_ID] = 0x41, her[PE_RE_MEMBER_POS_X] = 1000;
    run.looks.neck[1].set = 1;
    for (int i = 0; i < 10; i++) pe_re_scd_partner_follow(NULL, &run, &flags, 0, &dx, &dz), pe_re_scd_partner_animate(&run);
    CHECK(!pe_re_scd_partner_shoots(&run) && pe_re_scd_neck_turn(&run, 1, &yaw, &pitch) && yaw != 0);
    run.partner_mind.aims = 1;
    pe_re_scd_partner_follow(NULL, &run, &flags, 0, &dx, &dz);
    CHECK(pe_re_scd_partner_shoots(&run) && (run.looks.neck[1].flags & 0x12) == 0x12);
    pe_re_scd_partner_rests(&run);                         /* Aida_mv05_w1_t3 */
    CHECK(!(run.looks.neck[1].flags & 0x12));
    printf("ok: the partner's head follows the player's; Sherry sat looks up at him within 6000\n");
}


int main(void) {
    test_cutscene_turn();
    test_person_walk_clips();
    test_walk_climbs_stairs();
    test_hold_command();
    test_stand_still();
    test_zombie_grab();
    test_wall_arm();
    test_wall_arm_waits();
    test_rooted_arm();
    test_zombie_break_in();
    test_tentacle_model();
    test_crow_fly_in();
    test_zombie_window_reach();
    test_tank_rule();
    test_walk_axes_through_cut();
    test_quick_turn();
    test_steer();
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
    test_player_neck();
    test_partner_looks_at_player();
    if (s_fail) return 1;
    puts("re-session-actors: ok");
    return 0;
}
