/* Standalone session world, looks, lighting, objects, AOT/doors, audio, and item-pocket unit tests.
 * Split from pe_mod_re_session_test.c so CTest runs them in parallel. */
#include "pe_re_repaint_re2.h"
#include "pe_mod_re_session_test_helpers.h"
#include "pe_re_game_re2.h"

/* a host's drawn neck: its place, and the head's own turn in the clip (the root's none) */
static double s_neck_at[3];
static int16_t s_neck_clip[3];
static int sitting_neck(void *ctx, unsigned work, unsigned part, int16_t m[3][3], int32_t t[3]) {
    (void)ctx;
    memset(m, 0, sizeof(int16_t[3][3]));
    for (int k = 0; k < 3; k++) m[k][k] = 4096, t[k] = (int32_t)s_neck_at[k];
    return work == 2 && part == 8;
}
static int sitting_turn(void *ctx, unsigned work, unsigned part, int16_t out[3]) {
    (void)ctx;
    for (int k = 0; k < 3; k++) out[k] = part == 8 ? s_neck_clip[k] : 0;
    return work == 2;
}

static void test_actor_looks(void) {
    const uint8_t code[] = {
        0x38, 2, 1, 0x38, 3, 0,                                          /* floor records 2 and 3: none here */
        0x2e, 1, 0, 0x32, 0, 0xe8, 0x03, 0, 0, 0, 0,                     /* the player at x 1000 */
        0x33, 0, 0, 0, 0x00, 0x04, 0, 0,                                 /* facing 0x400 */
        0x2e, 3, 0,                                                      /* enemy 0 rides on the player: */
        0x48, 0, 0x40, 0, 100, 0, 0, 0, 0, 0, 0, 0, 0, 0x04, 0, 0,       /* 100 along its x, turned 0x400 */
        0x6e, 0, 3, 5, 0x11, 0x11, 0x6e, 0, 3, 5, 0x34, 0x12,            /* part 3 field 5: the latest kept */
        0x41, 5, 2, 0, 0, 0, 0, 0, 0x22, 0x11,                           /* neck: trace the partner */
        0x60, 3, 0, 10, 20, 30, 0, 1, 0x80, 0, 4, 0, 0xfc, 0xff,         /* enemy 0's shadow */
        0x45, 1, 2, 3, 4,                                                /* no colour change on an enemy */
        0x4a, 7, 0x63, 0x6c,                                             /* aiming, step 7; gun_eff; rbj */
    };
    PeImpRoomLogic *logic = script_room(code, sizeof code);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, NULL, &run);
    const PeReLooks *lk = &run.looks;
    CHECK(run.skipped == 0);
    CHECK(lk->floor_set[2] == 0 && lk->floor_set[3] == 0);              /* past the room's records: nothing */
    int x, y, z, dir;
    CHECK(lk->super[2] == 0x140);
    CHECK(pe_re_scd_world(&run, 2, &x, &y, &z, &dir) && x == 1000 && y == 0 && z == -100 && dir == 0x800);
    CHECK(lk->nparts == 1 && lk->part_edit[0].work == 2 && lk->part_edit[0].part == 3 &&
          lk->part_edit[0].field == 5 && lk->part_edit[0].value == 0x1234);
    CHECK(lk->neck[2].set && lk->neck[2].flags == (0x80 | 4) && lk->neck[2].point[0] == 1 && lk->neck[2].point[1] == -0x8000 &&
          lk->neck[2].attr == 0x1122);
    CHECK(lk->shadow[2].set && lk->shadow[2].rgb[2] == 30 && lk->shadow[2].half_x == 0x100 &&
          lk->shadow[2].half_z == 0x80 && lk->shadow[2].off_x == 4 && lk->shadow[2].off_z == -4);
    {   /* pe_re_scd_body_shadows resolves work 2 (on parent at 1000,0,-100 facing 0x800 = 180 deg,
         * so rotated off=(4,-4) flips to (-4,+4)) and drops dead/zero-rgb/zero-size shadows. */
        run.works[2][0] = 1;
        PeReActorShadow sh[4];
        int n = pe_re_scd_body_shadows(&run, NULL, 0, sh, 4);
        CHECK(n == 1 && sh[0].work == 2 && sh[0].r == 10 && sh[0].g == 20 && sh[0].b == 30);
        CHECK(sh[0].half_x == 0x100 && sh[0].half_z == 0x80);
        CHECK(fabs(sh[0].x - 996.0) < 0.01 && fabs(sh[0].y - 0.0) < 0.01 && fabs(sh[0].z - (-96.0)) < 0.01);
        run.em_dead[0] = 1;
        CHECK(pe_re_scd_body_shadows(&run, NULL, 0, sh, 4) == 0);
        run.em_dead[0] = 0;
        run.looks.shadow[2].rgb[0] = run.looks.shadow[2].rgb[1] = run.looks.shadow[2].rgb[2] = 0;
        CHECK(pe_re_scd_body_shadows(&run, NULL, 0, sh, 4) == 0);
    }
    CHECK(!lk->color_cycle[2].set);
    CHECK(run.works[2][PE_RE_MEMBER_ROUTINE0] == 4 && run.works[2][PE_RE_MEMBER_ROUTINE1] == 7);
    CHECK(lk->rbj_resets == 1);
    {   /* Plc_neck resolved for drawing: the head's turn from the body, clamped as a neck can. */
        int16_t yaw, pitch;
        PeReScdRun *r = &run;
        memset(r->looks.super, 0, sizeof r->looks.super);
        memset(&r->looks.neck[2], 0, sizeof r->looks.neck[2]);
        r->looks.neck[2].set = 1, r->looks.neck[2].flags = 0x80 | 4;   /* Plc_neck COORD */
        r->looks.neck[2].point[0] = 1000, r->looks.neck[2].point[1] = -2600, r->looks.neck[2].point[2] = -1000;
        CHECK(pe_re_scd_neck(r, NULL, 2, 0, 0, 0, 0, &yaw, &pitch) && yaw == 512 && pitch == 0);   /* 45 deg left */
        CHECK(pe_re_scd_neck(r, NULL, 2, 0, 0, 0, 512, &yaw, &pitch) == 0 && yaw == 0);           /* already facing */
        r->looks.neck[2].point[0] = -1000, r->looks.neck[2].point[2] = 0;                    /* behind: clamped */
        CHECK(pe_re_scd_neck(r, NULL, 2, 0, 0, 0, 0, &yaw, &pitch) && (yaw == PE_RE_NECK_YAW_MAX || yaw == -PE_RE_NECK_YAW_MAX));
        r->looks.neck[2].point[0] = 1000, r->looks.neck[2].point[1] = 0;                     /* at the feet: down */
        CHECK(pe_re_scd_neck(r, NULL, 2, 0, 0, 0, 0, &yaw, &pitch) && yaw == 0 && pitch == PE_RE_NECK_PITCH_MAX);
        r->looks.neck[2].flags = 0x80 | 0x10 | 2;                                             /* front */
        CHECK(pe_re_scd_neck(r, NULL, 2, 0, 0, 0, 0, &yaw, &pitch) == 0 && yaw == 0 && pitch == 0);
        r->looks.neck[2].flags = 0x80 | 4;                                                    /* trace */
        r->looks.neck[2].point[0] = 0, r->looks.neck[2].point[1] = -0x8000, r->looks.neck[2].point[2] = 0;
        r->works[0][PE_RE_MEMBER_POS_X] = 0, r->works[0][PE_RE_MEMBER_POS_Y] = 0, r->works[0][PE_RE_MEMBER_POS_Z] = 2000;
        CHECK(pe_re_scd_neck(r, NULL, 2, 0, 0, 0, 0, &yaw, &pitch) && yaw == -PE_RE_NECK_YAW_MAX && pitch == 0);
        r->looks.neck[2].point[0] = 5;                                                        /* an absent enemy */
        r->works[5][0] = 0;
        CHECK(pe_re_scd_neck(r, NULL, 2, 0, 0, 0, 0, &yaw, &pitch) < 0);                         /* nothing to aim at */
        CHECK(pe_re_scd_neck(r, NULL, 40, 0, 0, 0, 0, &yaw, &pitch) == 0);                        /* not a look actor */
    }
    {   /* Rot_neck: the head turns toward the aim a step a frame at Plc_neck's speed, within the limits;
         * a nod (mode 3) dips and comes back the record's count of times, then the head rests ahead. */
        int16_t yaw, pitch;
        PeReScdRun *r = &run;
        int x, y, z, dir;
        CHECK(pe_re_scd_world(r, 2, &x, &y, &z, &dir));
        memset(&r->looks.neck[2], 0, sizeof r->looks.neck[2]);
        r->looks.neck[2].set = 1, r->looks.neck[2].flags = 0x80 | 8;   /* an angle */
        r->looks.neck[2].point[1] = 0x180, r->looks.neck[2].attr = 0x2040;                       /* 0x40 a frame */
        pe_re_scd_neck_step(r, 2);
        CHECK(pe_re_scd_neck_turn(r, 2, &yaw, &pitch) && yaw == 0x40 && pitch == 0);
        for (int f = 0; f < 10; f++) pe_re_scd_neck_step(r, 2);
        CHECK(pe_re_scd_neck_turn(r, 2, &yaw, &pitch) && yaw == 0x180 && pitch == 0);
        r->looks.neck[2].point[1] = 0x700;                                                       /* past the limit */
        for (int f = 0; f < 10; f++) pe_re_scd_neck_step(r, 2);
        CHECK(pe_re_scd_neck_turn(r, 2, &yaw, &pitch) && yaw == PE_RE_NECK_YAW_MAX);
        r->looks.neck[2].flags = 0x80 | 2 | 0x10;                                                /* front */
        for (int f = 0; f < 20; f++) pe_re_scd_neck_step(r, 2);
        CHECK(!pe_re_scd_neck_turn(r, 2, &yaw, &pitch) && yaw == 0 && pitch == 0);
        r->looks.neck[2].flags = 0x80 | 2 | 8 | 0x20;                                            /* nod twice */
        r->looks.neck[2].point[0] = 2, r->looks.neck[2].point[1] = r->looks.neck[2].point[2] = 0;
        int lowest = 0, dips = 0, was_down = 0;
        for (int f = 0; f < 200 && r->looks.neck[2].flags != (2 | 0x10); f++) {
            pe_re_scd_neck_step(r, 2);
            pe_re_scd_neck_turn(r, 2, &yaw, &pitch);
            if (pitch > lowest) lowest = pitch;
            if (pitch == PE_RE_NECK_PITCH_MAX && !was_down) dips++;
            was_down = pitch == PE_RE_NECK_PITCH_MAX;
        }
        CHECK(r->looks.neck[2].flags == (2 | 0x10) && dips == 2 && lowest == PE_RE_NECK_PITCH_MAX && yaw == 0);
        memset(&r->looks.neck[2], 0, sizeof r->looks.neck[2]);
    }
    {   /* Rot_neck with the host's drawn parts: somebody sitting looks from where their neck is, and the clip's own turn
         * of the head counts toward the aim instead of coming on top of it. */
        int16_t yaw, pitch;
        PeReScdRun *r = &run;
        PeReFlags none = {0};
        PeReScdHost host = {.part_matrix = sitting_neck, .part_angles = sitting_turn};
        static PeReScdRun kept;
        kept = *r;
        r->ran = 1;
        r->works[2][0] = 1, r->works[2][PE_RE_MEMBER_ID] = 0x4a, r->actor_stopped[2] = 0;
        memset(&r->looks.neck[2], 0, sizeof r->looks.neck[2]);
        int x, y, z, dir;
        CHECK(pe_re_scd_world(r, 2, &x, &y, &z, &dir));
        s_neck_at[0] = x, s_neck_at[1] = y - 900, s_neck_at[2] = z;
        const double way = dir * (acos(-1.0) / 2048.0);
        r->looks.neck[2].set = 1, r->looks.neck[2].flags = 0x80 | 4, r->looks.neck[2].attr = 0x1e3c;
        r->looks.neck[2].point[0] = (int16_t)lround(x + 2000 * cos(way));
        r->looks.neck[2].point[1] = (int16_t)(y - 900);                                         /* level with the neck */
        r->looks.neck[2].point[2] = (int16_t)lround(z - 2000 * sin(way));
        for (int f = 0; f < 40; f++) pe_re_scd_tick(logic, &none, &host, r);
        pe_re_scd_neck_turn(r, 2, &yaw, &pitch);
        CHECK(abs(yaw) <= 1 && abs(pitch) <= 1);                                               /* not down at its limit */
        s_neck_clip[1] = 100, s_neck_clip[2] = -50;
        for (int f = 0; f < 40; f++) pe_re_scd_tick(logic, &none, &host, r);
        pe_re_scd_neck_turn(r, 2, &yaw, &pitch);
        CHECK(abs(yaw + 100) <= 1 && abs(pitch - 50) <= 1);                                     /* clip + turn = the aim */
        r->looks.neck[2].flags = 0x80 | 2 | 0x10;                                              /* front: the clip's own */
        for (int f = 0; f < 40; f++) pe_re_scd_tick(logic, &none, &host, r);
        CHECK(!pe_re_scd_neck_turn(r, 2, &yaw, &pitch));
        *r = kept;
    }
    {   /* Marvin's turn (SPL.C Spl_mv4a: Spl_chenge00, and Spl_chenge01 keeping the twins on his bones): Type 0x200
         * fades his seven parts into their zombie twins together, 127 frames, the bit clearing as it ends; placed with
         * 0x200 (Spl_in4a) he is turned already. */
        PeReScdRun *r = &run;
        PeReFlags none = {0};
        static PeReScdRun kept;
        kept = *r;
        r->ran = 1, r->looks.nparts = 0;
        memset(r->em_twins, 0, sizeof r->em_twins);
        r->works[2][0] = 1, r->works[2][PE_RE_MEMBER_ID] = 0x4a, r->actor_stopped[2] = 0;
        r->works[2][PE_RE_MEMBER_TYPE] = 0;
        pe_re_scd_tick(logic, &none, NULL, r);                              /* placed as himself */
        PeReSceneActor a = {0};
        pe_re_scd_part_edits(r, 2, &a);
        CHECK(a.twins.n == 7 && a.twins.at[0].part == 0x08 && a.twins.at[0].solid == 0x08 && !a.twins.at[0].ghost);
        r->works[2][PE_RE_MEMBER_TYPE] = 0x200;
        int ticks = 0;
        while ((r->works[2][PE_RE_MEMBER_TYPE] & 0x200) && ticks < 200) {
            pe_re_scd_tick(logic, &none, NULL, r), ticks++;
            if (ticks == 32) {
                pe_re_scd_part_edits(r, 2, &a);
                CHECK(a.twins.at[6].solid == 0x0B && a.twins.at[6].ghost == 0x16 + 1 && a.twins.at[6].ghost_level == 32);
            }
        }
        CHECK(ticks == 127);
        pe_re_scd_part_edits(r, 2, &a);
        CHECK(a.twins.at[2].solid == 0x0F && a.twins.at[2].solid_level == 0x80 && !a.twins.at[2].ghost &&
              (a.twins.twins >> 0x16 & 1));
        memset(r->em_twins, 0, sizeof r->em_twins);                         /* back in the room after he turned */
        r->works[2][PE_RE_MEMBER_TYPE] = 0x200;
        pe_re_scd_tick(logic, &none, NULL, r);
        pe_re_scd_part_edits(r, 2, &a);
        CHECK(!(r->works[2][PE_RE_MEMBER_TYPE] & 0x300) && a.twins.at[0].solid == 0x11 && !a.twins.at[0].ghost);
        r->works[2][PE_RE_MEMBER_ID] = 0x40;                                /* another person: no twins */
        memset(r->em_twins, 0, sizeof r->em_twins);
        pe_re_scd_tick(logic, &none, NULL, r);
        pe_re_scd_part_edits(r, 2, &a);
        CHECK(!a.twins.n);
        *r = kept;
    }
    {   /* A young G out of Irons (SPL_SP.C Spl_sp40_00, by SPL.C Spl_Sp_Move on Routine_0 8): the room's move once, his
         * chest swelling on Blk[1], the one inside (G.pEnemy[3]) told to come out at frame 70, then Timer0's count with
         * two more nudges; his chest's twin, part 16, hidden until it begins (Spl_in40). Without a host the move is
         * taken as 80 frames long. */
        PeReScdRun *r = &run;
        PeReFlags none = {0};
        static PeReScdRun kept;
        kept = *r;
        r->ran = 1, r->looks.nparts = 0;
        memset(r->em_carrier, 0, sizeof r->em_carrier);
        memset(&r->em_shape[0], 0, sizeof r->em_shape[0]);
        r->em_part_hidden[0] = 0;
        r->works[2][0] = 1, r->works[2][PE_RE_MEMBER_ID] = 0x40, r->actor_stopped[2] = 0;
        r->works[2][PE_RE_MEMBER_TYPE] = 0;
        r->works[2][PE_RE_MEMBER_ROUTINE0] = 0;
        r->scene[0] = (PeReSceneMotion){0};
        r->works[5][0] = 1, r->works[5][PE_RE_MEMBER_ROUTINE2] = 2, r->actor_stopped[5] = 1;   /* the young, riding */
        pe_re_scd_tick(logic, &none, NULL, r);
        CHECK(r->em_carrier[0].rule && !pe_re_carrier_shown(&r->em_carrier[0]) && (r->em_part_hidden[0] >> 16 & 1));
        r->works[2][PE_RE_MEMBER_ROUTINE0] = 8, r->works[2][PE_RE_MEMBER_ROUTINE1] = 0, r->works[2][PE_RE_MEMBER_ROUTINE2] = 0;
        int ticks = 0;
        while (r->works[5][PE_RE_MEMBER_ROUTINE2] != 5 && ticks < 200) {
            pe_re_scd_tick(logic, &none, NULL, r), ticks++;
            if (ticks == 1) CHECK(r->works[2][PE_RE_MEMBER_ROUTINE2] == 1 && r->em_shape[0].weight[16][1] == 512 + 200);
        }
        CHECK(ticks == 71 && r->em_shape[0].weight[0][1] == 4096);
        CHECK(pe_re_carrier_shown(&r->em_carrier[0]) && !(r->em_part_hidden[0] >> 16 & 1) &&
              pe_re_carrier_paint(&r->em_carrier[0]) == &pe_re2_irons_opening[1]);
        while (r->works[2][PE_RE_MEMBER_ROUTINE2] != 4 && ticks < 400) pe_re_scd_tick(logic, &none, NULL, r), ticks++;
        CHECK(ticks == 80 + 151 && r->works[5][PE_RE_MEMBER_ROUTINE2] == 7);    /* case 2 falls into case 3 */
        pe_re_scd_tick(logic, &none, NULL, r);
        CHECK(r->works[2][PE_RE_MEMBER_ROUTINE2] == 4 && r->works[5][PE_RE_MEMBER_ROUTINE2] == 7);
        *r = kept;
    }
    {   /* Parts_set's own fields (SCENARIO.H PARTS_*): 2 Be_flg low half (PARTS_BE_PRESENT draws the
         * part), 4-6 Cdir (angles); 0-1 colour and 3 Be_flg high half are kept, not drawn. */
        PeReScdRun *r = &run;
        r->looks.nparts = 0;
        const PeRePartEdit e[] = {{2, 3, PE_RE2_PARTS_BE_FLAG0, 0}, {2, 4, PE_RE2_PARTS_CDIR_Y, 0x100},
                                  {2, 4, PE_RE2_PARTS_POLY_RGB0, 50}, {2, 5, PE_RE2_PARTS_POLY_RGB1, 9},
                                  {3, 4, PE_RE2_PARTS_CDIR_Y, 70}, {2, 6, PE_RE2_PARTS_BE_FLAG0, 0},
                                  {2, 6, PE_RE2_PARTS_BE_FLAG0, PE_RE2_PARTS_BE_PRESENT | PE_RE2_PARTS_BE_CUT_CK},
                                  {2, 7, PE_RE2_PARTS_BE_FLAG1, 0}, {2, 8, 12, 50}};
        memcpy(r->looks.part_edit, e, sizeof e);
        r->looks.nparts = (int)(sizeof e / sizeof e[0]);
        PeReSceneActor a = {0};
        pe_re_scd_part_edits(r, 2, &a);
        CHECK(a.part_hidden == 1u << 3);                    /* colour 0 on part 4 hides nothing */
        CHECK(a.nedits == 1 && a.edit[0].part == 4 && a.edit[0].pos_set == 0 &&
              a.edit[0].rot_set == 2 && a.edit[0].rot[1] == 0x100);
        pe_re_scd_part_edits(r, 3, &a);
        CHECK(a.part_hidden == 0 && a.nedits == 1 && a.edit[0].rot[1] == 70);
        r->looks.nparts = 0, a.nedits = 0;
        pe_re2_petals(r, 3, &a);                            /* the plant's flower (EM2E.C Set_flower): shut */
        CHECK(!a.nedits);
        r->em_flower[3] = 0x40;
        pe_re2_petals(r, 3, &a);
        CHECK(a.nedits == 3 && a.edit[0].part == 11 && a.edit[0].rot_set == 4 && a.edit[0].rot[2] == -0x40 &&
              a.edit[1].rot_set == 6 && a.edit[1].rot[1] == 0x40 && a.edit[1].rot[2] == 0x80);
        r->em_flower[3] = 0;
    }
    free(logic);

    const uint8_t off[] = {                                              /* off the parent, then onto it */
        0x2e, 1, 0, 0x32, 0, 0xe8, 0x03, 0, 0, 0, 0, 0x33, 0, 0, 0, 0x00, 0x04, 0, 0,
        0x2e, 3, 0, 0x48, 0, 0x40, 0, 100, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x49, 0, 1, 0, 2, 0, 3, 0,                                       /* reset: stays at (1000, -100) */
        0x2e, 3, 1, 0x72, 0, 0x40, 0, 0, 0, 0, 0, 200, 0, 0, 0, 0, 0x01, 0, 0,   /* enemy 1 200 ahead */
    };
    logic = script_room(off, sizeof off);
    CHECK(logic);
    if (!logic) return;
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.skipped == 0 && run.looks.super[2] == 0);
    CHECK(run.works[2][PE_RE_MEMBER_POS_X] == 1000 && run.works[2][PE_RE_MEMBER_POS_Z] == -100);
    CHECK(run.works[2][14] == 1 && run.works[2][PE_RE_MEMBER_CDIR_Y] == 2 && run.works[2][16] == 3);
    CHECK(run.works[3][PE_RE_MEMBER_POS_X] == 1200 && run.works[3][PE_RE_MEMBER_POS_Z] == 0 &&
          run.works[3][PE_RE_MEMBER_CDIR_Y] == 0x500 && run.works[3][14] == 0 && run.works[3][16] == 0x1000);
    free(logic);

    /* Super_on's pitch (Bow_3D: a +X tipped up by Rz(0x200) reads as pitch 0x200, kept as 0x200 + 0x1000
     * less 0x400 plus 0x400), and SUPER_WORK_TYPE_ENEMY's n is G.pEnemy[n]: 0x81 is the partner. */
    const uint8_t on_partner[] = {
        0x2e, 2, 0, 0x32, 0, 0xe8, 0x03, 0, 0, 0, 0, 0x33, 0, 0, 0, 0, 0, 0, 0,   /* partner at x 1000 */
        0x2e, 3, 0, 0x72, 0, 0x81, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x02,  /* enemy 0 on it, tipped */
        0x2e, 3, 1, 0x48, 0, 0x82, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,     /* enemy 1 rides enemy 0 */
    };
    logic = script_room(on_partner, sizeof on_partner);
    CHECK(logic);
    if (!logic) return;
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.skipped == 0 && run.works[2][PE_RE_MEMBER_POS_X] == 1000);
    CHECK(run.works[2][14] == 0 && run.works[2][PE_RE_MEMBER_CDIR_Y] == 0 && (run.works[2][16] & 0xFFF) == 0x200);
    CHECK(run.looks.super[3] == 0x182);
    run.looks.super[3] = 0;
    free(logic);

    /* Super_on + Super_set rotation (parent pitched 90 deg around X = 0x400:
     * local +Y=(0, 100, 0) maps to (0, 0, +100))
     * and Col_chg_set colour-cycle stepping + PeReSceneActor propagation. */
    const uint8_t rot3d[] = {
        0x2e, 1, 0, 0x32, 0, 0, 0, 0, 0, 0, 0,                           /* player at origin */
        0x33, 0, 0x00, 0x04, 0, 0, 0, 0,                                 /* player pitched rx=0x400 (+90 deg) */
        0x2e, 3, 0,                                                      /* enemy 0: Super_on local (0,100,0), rx=0x200 */
        0x72, 0, 0x40, 0, 0, 0, 100, 0, 0, 0, 0x00, 0x02, 0, 0, 0, 0,
        0x2e, 3, 1,                                                      /* enemy 1: Super_set on player, local (0,100,0), rx=0x100 */
        0x48, 0, 0x40, 0, 0, 0, 100, 0, 0, 0, 0x00, 0x01, 0, 0, 0, 0,
        0x45, 0x07, 0, 0, 3,                                             /* enemy 1 has no colour change: nothing */
        0x2D, 0, 0, 0x81, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,   /* object 0 with one (ctr 0x81) */
        0x2e, 4, 0,
        0x45, 0x07, 0, 0, 3,                                             /* ping-pong colour cycle (red boosted, 3 steps, wait=0) */
    };
    logic = script_room(rot3d, sizeof rot3d);
    CHECK(logic);
    if (!logic) return;
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.skipped == 0);
    /* Rx(+90): (0, 100, 0) -> (0, 0, +100). Super_on turns it by PL_WEP2.C Bow_3D of the world +X,
     * which both turns about X leave alone: no yaw, and a level pitch (Cdir_z 0xC00 + 0x400). */
    CHECK(run.works[2][PE_RE_MEMBER_POS_X] == 0 && run.works[2][PE_RE_MEMBER_POS_Y] == 0 &&
          run.works[2][PE_RE_MEMBER_POS_Z] == 100);
    CHECK(run.works[2][14] == 0 && run.works[2][PE_RE_MEMBER_CDIR_Y] == 0 && run.works[2][16] == 0x1000);
    int wx = 0, wy = 0, wz = 0, wrx = 0, wry = 0, wrz = 0;
    CHECK(pe_re_scd_world_rot(&run, 3, &wx, &wy, &wz, &wrx, &wry, &wrz));
    CHECK(wx == 0 && wy == 0 && wz == 100 && wrx == 0x500 && wry == 0 && wrz == 0);
    /* SCE2.C Col_chg_set only reaches a Cc_parts slot, which SCE1.C Obj_model_set makes for an object */
    unsigned frame = 9;
    CHECK(pe_re_scd_color_frame(&run, 3, &frame) == PE_RE_CC_NONE && frame == 0);
    CHECK(run.looks.color_cycle[18].set && run.looks.color_cycle[18].ctr == 0x87 && run.looks.color_cycle[18].num == 3);
    CHECK(pe_re_scd_color_frame(&run, 18, &frame) == PE_RE_CC_COLOUR && frame == 0);
    pe_re_scd_tick(logic, &flags, NULL, &run);                     /* step 7: OM.C Col_chg has none */
    CHECK(pe_re_scd_color_frame(&run, 18, &frame) == PE_RE_CC_COLOUR && frame == 0 && run.looks.color_cycle[18].cnt == 0);
    /* OM.C Tex_ctr: a colour change counting round (2), wait 2 of 3 blocks */
    PeReColorCycle *cc = &run.looks.color_cycle[18];
    *cc = (PeReColorCycle){.set = 1, .inited = 1, .ctr = 0x82, .wait = 2, .num = 3};
    static const uint8_t round[] = {0, 0, 1, 1, 2, 2, 0, 0};
    for (int i = 0; i < 8; i++) {
        pe_re_scd_tick(logic, &flags, NULL, &run);
        CHECK(pe_re_scd_color_frame(&run, 18, &frame) == PE_RE_CC_COLOUR && frame == round[i]);
    }
    /* up and down (3 then 4), wait 1 */
    *cc = (PeReColorCycle){.set = 1, .inited = 1, .ctr = 0x83, .wait = 1, .num = 3};
    static const uint8_t bounce[] = {0, 1, 2, 1, 0, 1, 2, 1, 0};
    for (int i = 0; i < 9; i++) {
        pe_re_scd_tick(logic, &flags, NULL, &run);
        CHECK(pe_re_scd_color_frame(&run, 18, &frame) == PE_RE_CC_COLOUR && frame == bounce[i]);
    }
    /* once (1): up to the last block and stays */
    *cc = (PeReColorCycle){.set = 1, .inited = 1, .ctr = 0x81, .wait = 1, .num = 3};
    for (int i = 0; i < 6; i++) pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(pe_re_scd_color_frame(&run, 18, &frame) == PE_RE_CC_COLOUR && frame == 2 && cc->cnt == 2);
    /* a texture change counting round wraps to wait: its block 0 is the page's own, drawn over */
    *cc = (PeReColorCycle){.set = 1, .inited = 1, .ctr = 0x42, .wait = 1, .num = 4, .cnt = 1};
    static const uint8_t pages[] = {1, 2, 3, 1, 2};
    for (int i = 0; i < 5; i++) {
        pe_re_scd_tick(logic, &flags, NULL, &run);
        CHECK(pe_re_scd_color_frame(&run, 18, &frame) == PE_RE_CC_TEXTURE && frame == pages[i]);
    }
    *cc = (PeReColorCycle){.set = 1, .inited = 1, .ctr = 0x40, .num = 5};   /* step 0: block num, from VRAM's corner */
    pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(pe_re_scd_color_frame(&run, 18, &frame) == PE_RE_CC_TEXTURE_VRAM && frame == 5);
    *cc = (PeReColorCycle){.set = 1, .inited = 1, .ctr = 0x82, .wait = 1, .num = 3};
    pe_re_flag_set(&flags, PE_RE_FG_STOP, 31 - 27, 1);             /* Om_move waits */
    for (int i = 0; i < 3; i++) pe_re_scd_tick(logic, &flags, NULL, &run);
    CHECK(cc->cnt == 0);
    pe_re_flag_set(&flags, PE_RE_FG_STOP, 31 - 27, 0);
    /* PeReSceneActor exposes the 3D pitch and roll. */
    run.works[3][0] = 1;
    run.works[3][PE_RE_MEMBER_ID] = 0x3f;
    PeReSceneActor actors[4];
    int nact = pe_re_scd_scene_actors(&run, actors, 4);
    CHECK(nact == 1 && actors[0].slot == 1 && actors[0].dir_x == 0x500 && actors[0].z == 100);
    memset(run.looks.color_cycle, 0, sizeof run.looks.color_cycle);
    free(logic);
}

static unsigned s_map_hint = 0xFFFF;
static void note_map_hint(void *ctx, unsigned map) { (void)ctx; s_map_hint = map; }

/* SCE2.C's room opcodes: the lights (this cut's and a named cut's), Mirror_set, Mizu_div_set,
 * Sce_scr_move, the line moves (for the frame), Door_model_set, Sce_espr_control / espr3d / espr_task,
 * St_map_hint. */
/* A door file's sounds: Se_on(0, n) through the file's head (EDT0, read as DOOR_SND_HEAD cut down) and
 * its VAB, as SND.C Snd_se_stad; wave n + 1 where there's no table or it names no wave. */
static void test_door_sounds(void) {
    static uint8_t vab[0x820 + 512];
    memset(vab, 0, sizeof vab);
    memcpy(vab, "pBAV", 4);
    vab[18] = 1, vab[22] = 3;                                            /* 1 program, 3 waves */
    vab[0x820 + 1 * 32 + 22] = 3, vab[0x820 + 2 * 32 + 22] = 1, vab[0x820 + 3 * 32 + 22] = 2;   /* tones 1-3 */
    static const uint8_t head[16] = {
        0, 0, 0x10, 0x20,                                                /* SE 0: program 0, tone 1 and one more */
        1, 0, 0x30, 0,                                                   /* SE 1: tone 3 */
        16, 0, 0, 0, 0, 0, 0, 0};                                        /* Vh_offset 16, Pad */
    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    pe_imp_logic_add(b, PE_IMP_DOOR_EDT0, 0, head, sizeof head);
    pe_imp_logic_add(b, PE_IMP_DOOR_VAB0, 0, vab, sizeof vab);
    PeImpRoomLogic *l = pe_imp_logic_finish(b);
    PeReSeTone w[8];
    CHECK(l && pe_re_door_se_tones(l, 0, w) == 2 && w[0].wave == 3 && w[1].wave == 1);
    CHECK(pe_re_door_se_tones(l, 1, w) == 1 && w[0].wave == 2);             /* the closing sound */
    CHECK(pe_re_door_se_tones(l, 2, w) == 1 && w[0].wave == 3);             /* past the table: n + 1 */
    free(l);
    b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);                         /* imported before EDT0 was kept */
    pe_imp_logic_add(b, PE_IMP_DOOR_VAB0, 0, vab, sizeof vab);
    l = pe_imp_logic_finish(b);
    CHECK(l && pe_re_door_se_tones(l, 0, w) == 1 && w[0].wave == 1);
    CHECK(pe_re_door_se_tones(NULL, 4, w) == 1 && w[0].wave == 5);
    free(l);
}

/* A door file's scene (DOOR.C): its script on tasks 10-13, its models, sounds and layer change. */
static void test_door_scene(void) {
    static const uint8_t script[] = {
        4, 0, 48, 0,                                                     /* procedures 0 and 1 */
        /* procedure 0 (task 10): door 0 = the file's model 2, brightness ramp (0x100), closing sound (0x800),
         * layer change at frame 3 (0x400, type 3) from 0xC0 */
        0x4d, 0, 0, 3, 1, 2, 0xc0, 0x0d, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x04, 0, 0,
        0x36, 0, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0,                           /* Se_on: the door bank's sound 3 */
        0x04, 14, 0, 1,                                                  /* Evt_exec 14: the first free door task */
        0x09, 0x0a, 10, 0,                                               /* Sleep 10 */
        0x01, 0,                                                         /* Evt_end: the door is done */
        /* procedure 1 (task 11) */
        0x36, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x09, 0x0a, 3, 0,
        0x01, 0,
    };
    uint8_t scene[8 + sizeof script + 4] = {0};
    const uint32_t end = 8 + sizeof script;                              /* the model and texture after the script */
    scene[0] = (uint8_t)end, scene[4] = (uint8_t)end;
    memcpy(scene + 8, script, sizeof script);
    CHECK(sizeof script == 4 + 44 + 18 && sizeof script < 256);
    static PeReScdRun run;
    PeReFlags flags = {0};
    flags.work[12] = 1, flags.work[13] = 1, flags.work[15] = 7;          /* DSce_work as Door_init sets it */
    CHECK(!pe_re_scd_door_start(scene, 6, &flags, NULL, &run));          /* no script */
    CHECK(pe_re_scd_door_start(scene, sizeof scene, &flags, NULL, &run) && run.task[0].status && !run.task[1].status);
    PeReDoorModelDraw doors[PE_RE_DOOR_MODELS];
    CHECK(pe_re_scd_door_models(&run, doors, PE_RE_DOOR_MODELS) == 0);
    CHECK(pe_re_scd_door_tick(scene, sizeof scene, &flags, NULL, &run) == 1);
    CHECK(pe_re_scd_door_models(&run, doors, PE_RE_DOOR_MODELS) == 1 && doors[0].index == 0 && doors[0].model == 2 &&
          doors[0].rgb == 8 && (doors[0].attr2 & 0xC0) == 0xC0);       /* the ramp's first step */
    CHECK(run.door_se_count == 2 && run.door_se[0] == 3 && run.door_se[1] == 5);   /* task 11 ran too */
    CHECK(run.door_close_sound && run.task[1].status && run.task[1].proc == 1 && !run.task[2].status);
    run.door_se_count = 0;
    pe_re_scd_door_tick(scene, sizeof scene, &flags, NULL, &run);
    pe_re_scd_door_tick(scene, sizeof scene, &flags, NULL, &run);
    CHECK((run.looks.door[0].attr2 & 0xC0) == 0xC0);
    pe_re_scd_door_tick(scene, sizeof scene, &flags, NULL, &run);        /* frame 3: DoorSort's layer change */
    CHECK((run.looks.door[0].attr2 & 0xC0) == 0x40 && run.door_frames == 4);
    CHECK(!run.task[1].status && run.door_se_count == 0);                /* task 11's Sleep 3 is over */
    int frames = 4;
    while (pe_re_scd_door_tick(scene, sizeof scene, &flags, NULL, &run) && frames < 40) frames++;
    CHECK(frames == 10 && !run.task[0].status);                          /* task 10's Sleep 10, then Evt_end */
    CHECK(!pe_re_scd_door_tick(scene, sizeof scene, &flags, NULL, &run));
    CHECK(run.skipped == 0);
}

static void test_room_looks(void) {
    const uint8_t code[] = {
        0x6a, 0, 1, 12, 0xf4, 0x01,                                      /* this cut's light 1 y = 500 */
        0x6b, 2, 0x80, 0,                                                /* its light 2's brightness */
        0x7c, 0, 9, 8, 7, 0,                                             /* its light 0's colour */
        0x7d, 5, 1, 12, 0x58, 0x02,                                      /* cut 5's light 1 y = 600 */
        0x7e, 0, 5, 2, 0x40, 0,
        0x7f, 5, 0, 1, 2, 3,
        0x6a, 0, 1, 12, 0xbc, 0x02,                                      /* this cut's light 1 y again: 700 */
        0x73, 1, 100, 0, 0xfb, 0xff, 50, 0,                              /* the mirror */
        0x5d, 4, 0x6d, 0, 0xf0, 0xff,                                    /* water strips; scroll -16 */
        0x77, 0, 7, 0, 0x78, 10, 0xfe, 0xff, 1, 0, 0x78, 11, 2, 0, 0, 0, 0x79,   /* line 10; 11 skipped */
        0x4d, 1, 3, 4, 1, 9, 0x10, 0x08, 0, 0, 10, 0, 20, 0, 30, 0, 0, 0, 0, 0x04, 0, 0,   /* door model 1 */
        0x52, 1, 2, 3, 4, 5,
        0x54, 0, 0x02, 0x01, 3, 0, 0x10, 0, 1, 0, 2, 0, 3, 0, 4, 0, 5, 0, 6, 0, 0xff, 0xff,
        0x75, 0, 0x02, 0x01, 1, 0, 0x10, 0, 1, 0, 2, 0, 3, 0, 4, 0, 5, 0, 6, 0, 0, 0,
        0x82, 3, 0,                                                      /* enemy 0's sprites gone */
        0x84, 7,
    };
    PeImpRoomLogic *logic = script_room(code, sizeof code);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    flags.work[PE_RE_WORK_CUT] = 3;
    PeReScdHost host = {0};
    host.map_hint = note_map_hint;
    pe_re_scd_run(logic, &flags, &host, &run);
    const PeReLooks *lk = &run.looks;
    CHECK(run.skipped == 0);
    CHECK(lk->nlight == 6);
    CHECK(lk->light[0].cut == 3 && lk->light[0].kind == PE_RE_LIGHT_POS && lk->light[0].index == 1 &&
          lk->light[0].axis == 1 && lk->light[0].value == 700);
    CHECK(lk->light[1].cut == 3 && lk->light[1].kind == PE_RE_LIGHT_KIDO && lk->light[1].index == 2 &&
          lk->light[1].value == 0x80);
    CHECK(lk->light[2].kind == PE_RE_LIGHT_COLOR && lk->light[2].rgb[0] == 9 && lk->light[2].rgb[2] == 7);
    CHECK(lk->light[3].cut == 5 && lk->light[3].value == 600);
    CHECK(lk->light[4].cut == 5 && lk->light[4].index == 2 && lk->light[4].value == 0x40);
    CHECK(lk->light[5].cut == 5 && lk->light[5].index == 0 && lk->light[5].rgb[1] == 2);
    CHECK(lk->mirror.on && lk->mirror.flg == 1 && lk->mirror.pos == 100 && lk->mirror.min == -5 && lk->mirror.max == 50);
    CHECK(pe_re_flag(&flags, PE_RE_FG_STATUS, 31 - 16));     /* STAT_MIRROR_MATRIX */
    {   /* Set_room's mask on the next room: the mirror and the status screen go, bits 14 and 20 up stay */
        PeReFlags next = flags;
        pe_re_flag_set(&next, PE_RE_FG_STATUS, 31 - 15, 1);
        pe_re_flag_set(&next, PE_RE_FG_STATUS, 31 - 14, 1);
        pe_re_flag_set(&next, PE_RE_FG_STATUS, 31 - 20, 1);
        static PeReScdRun again;
        pe_re_scd_run(logic, &next, NULL, &again);
        CHECK(!pe_re_flag(&next, PE_RE_FG_STATUS, 31 - 15));
        CHECK(pe_re_flag(&next, PE_RE_FG_STATUS, 31 - 14) && pe_re_flag(&next, PE_RE_FG_STATUS, 31 - 20));
        CHECK(pe_re_flag(&next, PE_RE_FG_STATUS, 31 - 16));   /* the room's script sets the mirror again */
    }
    CHECK(lk->mizu_div == 4 && lk->scroll_set && lk->scroll_y == -16);
    int dx, dy;
    CHECK(lk->line_on && lk->line_prio == 7 && lk->nlines == 1);
    CHECK(pe_re_scd_line(&run, 10, &dx, &dy) && dx == -2 && dy == 1 && !pe_re_scd_line(&run, 11, NULL, NULL));
    CHECK(lk->door[1].set && lk->door[1].id == 3 && lk->door[1].model == 9 && lk->door[1].attr2 == 0x810 &&
          lk->door[1].pos[2] == 30 && lk->door[1].dir[1] == 0x400);
    CHECK(run.works[51][0] == 1 && run.works[51][PE_RE_MEMBER_POS_Y] == 20);
    {   /* the doors to draw: door 1's model at its work; its attr2 0x10 puts it on door 0 once that is there */
        PeReDoorModelDraw doors[PE_RE_DOOR_MODELS];
        CHECK(pe_re_scd_door_models(&run, doors, PE_RE_DOOR_MODELS) == 1 && doors[0].index == 1 && doors[0].model == 9 &&
              doors[0].x == 10 && doors[0].y == 20 && doors[0].z == 30 && doors[0].dir_y == 0x400 && !doors[0].asset[0]);
        run.works[50][0] = 1, run.works[50][PE_RE_MEMBER_POS_X] = 1000;     /* door 0's work, not a model */
        CHECK(pe_re_scd_door_models(&run, doors, PE_RE_DOOR_MODELS) == 1 && doors[0].x == 1010 &&
              doors[0].y == 20 && doors[0].z == 30 && doors[0].dir_y == 0x400);
        run.works[50][0] = 0, run.works[50][PE_RE_MEMBER_POS_X] = 0;
        run.works[51][0] = 0;                                               /* a door gone from the room */
        CHECK(pe_re_scd_door_models(&run, doors, PE_RE_DOOR_MODELS) == 0);
        run.works[51][0] = 1;
        CHECK(pe_re_scd_door_models(&run, doors, 0) == 0);
    }
    CHECK(lk->espr_ctrls == 1 && lk->espr_ctrl[4] == 5);
    CHECK(lk->nespr3d == 1 && lk->espr3d[0].on2 && lk->espr3d[0].kind == 1 && lk->espr3d[0].d0 == 0x102 &&
          lk->espr3d[0].pos2[2] == 6);
    CHECK(lk->map_hint == 8 && lk->map_phase == 1 && s_map_hint == 0xFFFF);   /* the map waits for the fade out */
    uint8_t stop0[4];
    memcpy(stop0, flags.bits[PE_RE_FG_STOP], 4);
    pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(!pe_re_scd_line(&run, 10, NULL, NULL) && run.looks.nlines == 0 && run.skipped == 0);
    {   /* GAME.C's door demo: the stops from bit 24 on, six frames to black, the map, then back in */
        CHECK(lk->map_phase == 2 && pe_re_flag(&flags, PE_RE_FG_STOP, 0) && pe_re_flag(&flags, PE_RE_FG_STOP, 7));
        CHECK(run.fade[0].shown && run.fade[0].blend == 2 && run.fade[0].kido == 0x1800);
        int t = 1;
        while (lk->map_phase == 2 && t < 30) pe_re_scd_tick(logic, &flags, &host, &run), t++;
        CHECK(t == 7 && s_map_hint == 7 && lk->map_phase == 3 && run.fade[0].kido == 0x7FFF);
        static const uint8_t none[4];
        CHECK(!memcmp(flags.bits[PE_RE_FG_STOP], none, 4));
        const uint32_t ticks = run.ticks;
        pe_re_scd_tick(logic, &flags, &host, &run);         /* the map's frame: the room waits */
        CHECK(lk->map_phase == 3 && run.ticks == ticks);
        pe_re_scd_tick(logic, &flags, &host, &run);         /* closed: the fade in, the stops but bit 28 */
        CHECK(lk->map_phase == 4 && pe_re_flag(&flags, PE_RE_FG_STOP, 0) && !pe_re_flag(&flags, PE_RE_FG_STOP, 3));
        t = 0;
        while (lk->map_phase == 4 && t < 30) pe_re_scd_tick(logic, &flags, &host, &run), t++;
        CHECK(t == 5 && !memcmp(flags.bits[PE_RE_FG_STOP], stop0, 4));
    }
    free(logic);
}

/* Sce_espr3d_on / on2 start the same sprites as Sce_espr_on: here from the common bank (the room has no
 * effects of its own), at Mag = the record's Bit, on the world or a work, run by ESP.C and ESP_R.C:
 * the first move step (Esp_01) sets Be_flg from its Free3 (0xB203: drawn, half, flat, moving, animating)
 * and goes on to the second, whose Transx/Transy stay; the frames show 4 and 5 game frames and then
 * the effect ends. Sce_espr_task and Esp_kill* end them sooner. */
static const uint8_t s_fake_block[] = {
    2, 0, 1, 0, 0x40, 0, 0x1e, 0,                                 /* frames, sprites, Clut, Tpage */
    0, 1, 3, 0, 0, 0, 0, 0,  0, 1, 4, 0, 0, 0, 0, 0,              /* two frames of one sprite */
};
static const uint8_t s_fake_sprites[] = {0, 0, 0, 0};
static const uint8_t s_fake_moves[16 + 8 + 48] = {
    4, 0, 4, 0, 4, 0, 4, 0, 4, 0, 4, 0, 4, 0, 4, 0,            /* every type's table at word 4 */
    1, 0, 0, 0,  2, 0, 0, 0,                                   /* one group of two steps */
    1, 0, 0, 0, 0x00, 0x08, 0x00, 0x10, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0x03, 0xb2, 0, 0, 0, 0,   /* Esp_01 */
    0, 0, 0, 0, 0x00, 0x08, 0x00, 0x10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,         /* Esp_00 */
};
static int s_core_asks;
static int fake_core_effect(void *ctx, unsigned id, unsigned palette, PeImpRe2CoreEffect *out) {
    (void)ctx;
    s_core_asks++;
    if (id != 0x20 || palette != 1) return -1;
    *out = (PeImpRe2CoreEffect){.sequence = {.frames = s_fake_block + 8, .sprites = s_fake_sprites,
                                             .frame_count = 2, .sprite_count = 1,
                                             .moves = s_fake_moves, .move_size = sizeof s_fake_moves}};
    return 0;
}

static void test_espr3d_effects(void) {
    const uint8_t code[] = {
        0x54, 4, 0x20, 0x08, 0, 0, 0, 0x30, 100, 0, 0xce, 0xff, 200, 0, 0, 4, 0, 0, 0, 0, 0, 0,   /* world, lying flat */
        0x75, 5, 0x20, 0x08, 1, 0, 0, 0, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,             /* on the player */
        0x54, 6, 0x21, 0x08, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,             /* not in the bank */
    };
    PeImpRoomLogic *logic = script_room(code, sizeof code);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    PeReScdHost host = {0};
    host.core_effect = fake_core_effect;
    s_core_asks = 0;
    pe_re_scd_run(logic, &flags, &host, &run);                      /* the scripts, then one Esp_move */
    CHECK(run.skipped == 0 && run.looks.nespr3d == 3 && s_core_asks == 2);   /* 0x20 asked once, then kept */
    PeReEffect effects[PE_RE_EFFECT_MAX];
    run.works[0][PE_RE_MEMBER_POS_X] = 1000, run.works[0][PE_RE_MEMBER_CDIR_Y] = 0;
    CHECK(pe_re_scd_effects(&run, effects) == 2);
    CHECK(effects[0].id == 0x20 && effects[0].type == 0x08 && effects[0].scale == 0x30 && effects[0].handle == 0 &&
          !effects[0].tagged && effects[0].x == 100 && effects[0].y == -50 && effects[0].z == 200 &&
          effects[0].frame == 0);
    /* a quarter turn about x lays the picture on the floor: its x along the room's x, its y along z */
    CHECK(effects[0].ax[0] == 4096 && !effects[0].ax[1] && !effects[0].ax[2]);
    CHECK(!effects[0].ay[0] && !effects[0].ay[1] && effects[0].ay[2] == 4096);
    CHECK(effects[0].mag == 0x3000 && effects[0].transx == 0x800 && effects[0].transy == 0x1000 && effects[0].flat &&
          effects[0].half && effects[0].routine == 0);
    CHECK(effects[1].mag == 0 && effects[1].scale == 0 && effects[1].tagged && effects[1].handle == 5 &&
          effects[1].attachment == 1 && effects[1].x == 1010);
    CHECK(effects[1].ax[0] == 4096 && effects[1].ay[1] == 4096);
    run.works[0][PE_RE_MEMBER_CDIR_Y] = 0x400;                      /* one on the player turns with the body */
    CHECK(pe_re_scd_effects(&run, effects) == 2 && effects[1].x == 1000 && effects[1].z == -10);
    CHECK(!effects[1].ax[0] && effects[1].ax[2] == -4096 && effects[1].ay[1] == 4096);
    run.works[0][PE_RE_MEMBER_CDIR_Y] = 0;
    int frame1 = 0;
    for (int i = 0; i < 6; i++) {
        pe_re_scd_tick(logic, &flags, &host, &run);
        CHECK(pe_re_scd_effects(&run, effects) == 2);
        frame1 |= effects[0].frame == 1;
    }
    CHECK(frame1);
    pe_re_scd_tick(logic, &flags, &host, &run);                     /* 8 game frames: both done */
    CHECK(pe_re_scd_effects(&run, effects) == 0);
    free(logic);

    const uint8_t kill[] = {
        0x54, 4, 0x20, 0x08, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x75, 5, 0x20, 0x08, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x82, 1, 0,                                                      /* the player's sprites gone */
    };
    logic = script_room(kill, sizeof kill);
    CHECK(logic);
    if (!logic) return;
    pe_re_scd_run(logic, &flags, &host, &run);
    CHECK(run.skipped == 0 && pe_re_scd_effects(&run, effects) == 1 && effects[0].attachment == 0);
    CHECK(run.looks.nespr3d == 1 && run.looks.espr3d[0].kind == 0);
    free(logic);

    /* ESP.C Esp_kill on a position (kind 0): Get_matrix gives GsIDMATRIX for every work no, so the
     * kill takes the position sprites of that id and type whatever their no. */
    const uint8_t kill_pos[] = {
        0x54, 4, 0x20, 0x08, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x54, 5, 0x20, 0x08, 0, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x54, 6, 0x20, 0x08, 1, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x4C, 0x20, 0x08, 0, 7,                                          /* both position sprites */
    };
    logic = script_room(kill_pos, sizeof kill_pos);
    CHECK(logic);
    if (!logic) return;
    pe_re_scd_run(logic, &flags, &host, &run);
    CHECK(run.skipped == 0 && pe_re_scd_effects(&run, effects) == 1 && effects[0].attachment == 1);
    free(logic);

    /* ESP.C Esp_kill2: Id2 is ins[1] only for the *2 calls and 0 for the rest, so 0 takes those. */
    const uint8_t kill_id2[] = {
        0x54, 4, 0x20, 0x08, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x75, 5, 0x20, 0x08, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x65, 0,                                                         /* the untagged one */
    };
    logic = script_room(kill_id2, sizeof kill_id2);
    CHECK(logic);
    if (!logic) return;
    pe_re_scd_run(logic, &flags, &host, &run);
    CHECK(run.skipped == 0 && pe_re_scd_effects(&run, effects) == 1 && effects[0].tagged && effects[0].handle == 5);
    free(logic);

    /* On the player's body (0x80 | part) and the partner's (0xA0 | part), as SCE2.C Get_matrix reads
     * the work kind: the RE2 part's joint on the person's own side (part 11 holds the weapon: the right
     * hand), the offset turned with the body, placed at the body's origin until a host moves it. */
    const uint8_t body[] = {
        0x3a, 1, 0x20, 0x08, 0x8b, 0, 0, 8, 100, 0, 0xec, 0xff, 0, 0, 0, 0,     /* the player's right hand */
        0x64, 2, 0x20, 0x08, 0xa8, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0,             /* the partner's head */
        0x3a, 3, 0x20, 0x08, 0x8f, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0,             /* part 15: no such part */
        0x3a, 4, 0x20, 0x08, 0x4b, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0,             /* 0x40: no part in RE2 */
    };
    logic = script_room(body, sizeof body);
    CHECK(logic);
    if (!logic) return;
    pe_re_scd_run(logic, &flags, &host, &run);
    run.works[0][PE_RE_MEMBER_POS_X] = 1000, run.works[0][PE_RE_MEMBER_POS_Z] = 500;
    run.works[0][PE_RE_MEMBER_CDIR_Y] = 0x400;
    run.works[1][PE_RE_MEMBER_POS_X] = -300, run.works[1][PE_RE_MEMBER_CDIR_Y] = 0;
    CHECK(run.skipped == 2 && pe_re_scd_effects(&run, effects) == 2);
    CHECK(effects[0].body_joint == PE_JOINT_HAND_R + 1 && effects[0].body_off[0] == 0 && effects[0].body_off[1] == -20 &&
          effects[0].body_off[2] == -100 && effects[0].x == 1000 && effects[0].y == -20 && effects[0].z == 400);
    CHECK(effects[1].body_joint == PE_JOINT_HEAD + 1 && effects[1].x == -300 && effects[1].tagged);
    free(logic);
}

/* RDT LIT section (section 9) + Light_*_set(*2) overrides + pe_re_light_sample attenuation. */
static void test_room_light_sampling(void) {
    uint8_t rdt[240];
    memset(rdt, 0, sizeof rdt);
    rdt[1] = 2; /* 2 cameras */
    rdt[8 + 9 * 4] = 100;  /* pLit: 2 x 40 bytes at 100..179 */
    rdt[8 + 16 * 4] = 180; /* pScdx at 180 */

    /* Camera 0 base LIT at 100: ambient (40, 40, 40), light 0 rgb (100, 50, 0) at (1000, 0, 0) kido 2000 */
    uint8_t *c0 = rdt + 100;
    c0[0] = 2, c0[2] = 1;                               /* Mag 2; light 1 a fixed direction */
    c0[4] = 100; c0[5] = 50; c0[6] = 0;
    c0[13] = 40; c0[14] = 40; c0[15] = 40;
    c0[16] = (uint8_t)(1000 & 0xFF); c0[17] = (uint8_t)(1000 >> 8);
    c0[34] = (uint8_t)(2000 & 0xFF); c0[35] = (uint8_t)(2000 >> 8);

    /* Camera 1 base LIT at 140: ambient (20, 30, 80), light 1 rgb (0, 200, 0) at (0, 0, 0) kido 1000 */
    uint8_t *c1 = rdt + 140;
    c1[7] = 0; c1[8] = 200; c1[9] = 0;
    c1[13] = 20; c1[14] = 30; c1[15] = 80;
    c1[36] = (uint8_t)(1000 & 0xFF); c1[37] = (uint8_t)(1000 >> 8);

    /* Script at 180: override camera 0 light 0 colour to (200, 100, 0), and camera 1 light 1 kido to 0 (off) */
    rdt[180] = 2; rdt[181] = 0;
    uint8_t *p = rdt + 182;
    *p++ = 0x7C; *p++ = 0; *p++ = 200; *p++ = 100; *p++ = 0; *p++ = 0;       /* Light_color_set(0, 200,100,0) */
    *p++ = 0x7E; *p++ = 0; *p++ = 1; *p++ = 1; *p++ = 0; *p++ = 0;           /* Light_kido_set2(cut=1, idx=1, 0) */
    *p++ = 0x01; *p++ = 0;

    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(b && !pe_imp_logic_add(b, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(b);
    CHECK(logic);
    if (!logic) return;

    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.skipped == 0);

    PeReRoomLight l0, l1, none;
    uint8_t rgb[3];
    /* Camera 0: base LIT + script colour override (200, 100, 0) at (1000, 0, 0) radius 2000 */
    CHECK(pe_re_scd_room_light(logic, &run, 0, &l0) && l0.active);
    CHECK(l0.mag == 2 && l0.light[0].type == 0 && l0.light[1].type == 1);
    CHECK(l0.ambient[0] == 40 && l0.light[0].rgb[0] == 200 && l0.light[0].rgb[1] == 100 &&
          l0.light[0].pos[0] == 1000 && l0.light[0].kido == 2000);
    pe_re_light_sample(&l0, 1000.0, 0.0, 0.0, rgb);            /* at light: full ambient + colour */
    CHECK(rgb[0] == 240 && rgb[1] == 140 && rgb[2] == 40);
    pe_re_light_sample(&l0, 0.0, 0.0, 0.0, rgb);              /* half radius: ambient + 50% colour */
    CHECK(rgb[0] == 140 && rgb[1] == 90 && rgb[2] == 40);
    pe_re_light_sample(&l0, -2000.0, 0.0, 0.0, rgb);          /* past radius: ambient only */
    CHECK(rgb[0] == 40 && rgb[1] == 40 && rgb[2] == 40);

    /* Camera 1: script turned light 1 kido to 0 -> ambient only */
    CHECK(pe_re_scd_room_light(logic, &run, 1, &l1) && l1.active && l1.light[1].kido == 0);
    pe_re_light_sample(&l1, 0.0, 0.0, 0.0, rgb);
    CHECK(rgb[0] == 20 && rgb[1] == 30 && rgb[2] == 80);

    /* Inactive / missing camera falls back to neutral (255, 255, 255) */
    CHECK(!pe_re_scd_room_light(logic, &run, 9, &none) && !none.active);
    pe_re_light_sample(&none, 0.0, 0.0, 0.0, rgb);
    CHECK(rgb[0] == 255 && rgb[1] == 255 && rgb[2] == 255);
    free(logic);
}

/* SUB.C Set_light and gte_ncct: a light falls only on what faces it. The gun shop's camera 5, from the disc:
 * a red neon sign (a point light), and a white light of a fixed direction (its direction made up here). */
static void test_model_light(void) {
    PeReRoomLight shop = {.active = 1, .ambient = {103, 103, 103}, .mag = 1};
    shop.light[0] = (PeReRoomLightSource){.pos = {-14390, -1800, -15400}, .kido = 3700, .rgb = {248, 48, 48}};
    shop.light[1] = (PeReRoomLightSource){.pos = {0, 0, -4096}, .kido = 6000, .rgb = {148, 148, 148}, .type = 1};
    const uint8_t own[3] = {128, 128, 128};
    const double to_sign[3] = {4096, 0, 0}, away[3] = {-4096, 0, 0}, front[3] = {0, 0, 4096}, back[3] = {0, 0, -4096};
    PeReModelLight m;
    uint8_t rgb[3];
    /* 1850 from the sign on the floor plane, at its height: 115 of its 231 (in sixteenths) left */
    pe_re_light_model(&shop, -16240, -1800, -15400, &m);
    CHECK(m.on && m.dir[0][0] == 4096 && m.dir[0][1] == 0 && m.dir[0][2] == 0 && m.dir[1][2] == 4096);
    CHECK(m.color[0][0] == (248 * 115 / 231) << 4 && m.color[0][1] == (48 * 115 / 231) << 4);
    pe_re_light_corner(&m, away, own, rgb);                   /* the side turned from both: the ambient alone */
    CHECK(rgb[0] == 51 && rgb[1] == 51 && rgb[2] == 51);
    pe_re_light_corner(&m, back, own, rgb);
    CHECK(rgb[0] == 51 && rgb[1] == 51 && rgb[2] == 51);
    pe_re_light_corner(&m, to_sign, own, rgb);                /* the sign's side: red */
    CHECK(rgb[0] > 110 && rgb[0] < 116 && rgb[1] == rgb[2] && rgb[1] < 65);
    pe_re_light_corner(&m, front, own, rgb);                  /* the fixed light's side: grey, at full strength */
    CHECK(rgb[0] == (103 + 148) / 2 && rgb[1] == rgb[0] && rgb[2] == rgb[0]);
    /* a fixed light is the same anywhere; a point light ends at its reach, whatever the height */
    pe_re_light_model(&shop, 20000, 0, 20000, &m);
    CHECK(m.color[0][0] == 0 && m.color[1][0] == 148 << 4);
    pe_re_light_model(&shop, -14390, 30000, -15400, &m);
    CHECK(m.color[0][0] == 248 << 4 && m.dir[0][1] == -4096);
    /* Mag 2: twice the fall, and the sum stops at 255 */
    shop.mag = 2;
    pe_re_light_model(&shop, -16240, -1800, -15400, &m);
    CHECK(m.dir[1][2] == 8192);
    pe_re_light_corner(&m, front, own, rgb);
    CHECK(rgb[0] == (103 + 2 * 148) / 2);
    const uint8_t bright[3] = {255, 255, 255};
    pe_re_light_corner(&m, front, bright, rgb);
    CHECK(rgb[0] == 255);
    /* no light data: the model's own colour */
    pe_re_light_model(NULL, 0, 0, 0, &m);
    pe_re_light_corner(&m, front, own, rgb);
    CHECK(!m.on && rgb[0] == 128 && rgb[1] == 128 && rgb[2] == 128);
}

/* RDT FLR section (section 11) + Flr_set overrides + the sound number Snd_se_walk makes of them. */
static void test_floor_surface_footsteps(void) {
    uint8_t rdt[220];
    memset(rdt, 0, sizeof rdt);
    rdt[1] = 1;
    rdt[8 + 11 * 4] = 100; /* pFlr: u16 count + 3 x 12 bytes = 38 bytes at 100..137 */
    rdt[8 + 16 * 4] = 140; /* pScdx at 140 */

    /* 3 floor zones:
     * 0: x=0..1000, z=0..1000, se_no=2 (metal), floor=0
     * 1: x=1001..2000, z=0..1000, type 1, floor 0x80 (off initially)
     * 2: x=0..1000, z=0..1000, se_no=3 (wood), floor=1 */
    uint8_t *flr = rdt + 100;
    flr[0] = 3;
    uint8_t *r0 = flr + 2;
    r0[4] = (uint8_t)(1000 & 0xFF); r0[5] = (uint8_t)(1000 >> 8);
    r0[6] = (uint8_t)(1000 & 0xFF); r0[7] = (uint8_t)(1000 >> 8);
    r0[8] = 2; r0[10] = 0;
    uint8_t *r1 = flr + 14;
    r1[0] = (uint8_t)(1001 & 0xFF); r1[1] = (uint8_t)(1001 >> 8);
    r1[4] = (uint8_t)(999 & 0xFF); r1[5] = (uint8_t)(999 >> 8);
    r1[6] = (uint8_t)(1000 & 0xFF); r1[7] = (uint8_t)(1000 >> 8);
    r1[8] = 1; r1[10] = 0x80;
    uint8_t *r2 = flr + 26;
    r2[4] = (uint8_t)(1000 & 0xFF); r2[5] = (uint8_t)(1000 >> 8);
    r2[6] = (uint8_t)(1000 & 0xFF); r2[7] = (uint8_t)(1000 >> 8);
    r2[8] = 3; r2[10] = 1;

    /* Init script: Flr_set(0, 0) mutes zone 0; Flr_set(1, 1) enables zone 1; Flr_set(3, 1) is past the
     * room's 3 records and does nothing. */
    uint8_t *sc = rdt + 140;
    sc[0] = 2; sc[1] = 0;
    const uint8_t init_code[] = {0x38, 0, 0, 0x38, 1, 1, 0x38, 3, 1, 0x01};
    memcpy(sc + 2, init_code, sizeof init_code);

    char why[160] = "";
    PeImpRoomLogic *logic = pe_imp_rdt_logic(PE_IMP_RE2, 0, 0, 0, rdt, sizeof rdt, why, sizeof why);
    CHECK(logic != NULL);
    if (!logic) return;

    /* Before script overrides: zone 0 = 2, zone 1 muted = -1, zone 2 on floor 1 = 3, outside = -1. */
    CHECK(pe_re_scd_floor_surface(logic, NULL, 500.0, 500.0, 0) == 2);
    CHECK(pe_re_scd_floor_surface(logic, NULL, 1500.0, 500.0, 0) == -1);
    CHECK(pe_re_scd_floor_surface(logic, NULL, 500.0, 500.0, 1) == 3);
    CHECK(pe_re_scd_floor_surface(logic, NULL, 3000.0, 500.0, 0) == -1);
    CHECK(pe_re_scd_floor_surface(logic, NULL, 1000.0, 1000.0, 0) == 2);   /* the far edges count (Hit_ck_box) */

    /* After script Flr_set overrides: zone 0 muted (-1), zone 1 unmuted (1), zone 2 unchanged (3). */
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.skipped == 0);
    CHECK(pe_re_scd_floor_surface(logic, &run, 500.0, 500.0, 0) == -1);
    CHECK(pe_re_scd_floor_surface(logic, &run, 1500.0, 500.0, 0) == 1);
    CHECK(pe_re_scd_floor_surface(logic, &run, 500.0, 500.0, 1) == 3);
    CHECK(run.looks.floor_set[3] == 0);

    /* Snd_se_walk's number: the floor's type, one more for a run, 0x1D off every record, 0x1A in water */
    CHECK(pe_re_scd_walk_se(logic, NULL, 500.0, 500.0, 0, 0, 0) == 2);
    CHECK(pe_re_scd_walk_se(logic, NULL, 500.0, 500.0, 0, 0, 1) == 3);
    CHECK(pe_re_scd_walk_se(logic, &run, 500.0, 500.0, 0, 0, 0) == 0x1D);
    CHECK(pe_re_scd_walk_se(logic, NULL, 3000.0, 500.0, 0, 0, 1) == 0x1E);
    CHECK(pe_re_scd_walk_se(logic, NULL, 500.0, 500.0, 0, -300, 0) == 0x1A);
    CHECK(pe_re_scd_walk_se(logic, NULL, 500.0, 500.0, 0, -300, 1) == 0x1B);
    free(logic);
}

/* A step plays the room's own sound for that floor (SND.C Snd_se_walk): the wave its bank's table names,
 * one tone only, and nothing where the table has no entry. */
static void test_walk_sound(void) {
    static uint8_t rdt[3200];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;                                 /* main script */
    rdt[8 + 0 * 4] = 200;                                  /* EDT, 48 entries */
    rdt[8 + 1 * 4] = 392 & 0xFF, rdt[8 + 1 * 4 + 1] = 392 >> 8;     /* VAB header */
    rdt[8 + 11 * 4] = 120;                                 /* pFlr: one record of type 5 */
    const uint8_t script[] = {2, 0, 0x01, 0};
    memcpy(rdt + 100, script, sizeof script);
    uint8_t *flr = rdt + 120;
    flr[0] = 1;
    flr[2 + 4] = (uint8_t)(1000 & 0xFF), flr[2 + 5] = (uint8_t)(1000 >> 8);
    flr[2 + 6] = (uint8_t)(1000 & 0xFF), flr[2 + 7] = (uint8_t)(1000 >> 8);
    flr[2 + 8] = 5;
    memset(rdt + 200, 0xFF, 192);
    const uint8_t walk[4] = {0, 1, 0x20, 0x20}, run_se[4] = {0, 0, 0x00, 0};   /* walk: an extra tone, not played */
    memcpy(rdt + 200 + 5 * 4, walk, 4);
    memcpy(rdt + 200 + 6 * 4, run_se, 4);
    uint8_t *vh = rdt + 392;
    memcpy(vh, "pBAV", 4);
    vh[22] = 9;
    vh[0x820 + 512 + 2 * 32 + 22] = 7;
    vh[0x820 + 512 + 3 * 32 + 22] = 8;
    vh[0x820 + 22] = 3;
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
    const int32_t on[3] = {500, 0, 500}, off[3] = {5000, 0, 500};
    CHECK(pe_re_scd_walk_sound(logic, &flags, NULL, &run, on, 0, 0, 0) == 1);
    CHECK(run.sound_count == 1 && run.sound_cues[0] == 7 && run.sound_bank[0] == PE_RE_SOUND_ROOM);
    CHECK(pe_re_scd_walk_sound(logic, &flags, NULL, &run, on, 0, 1, 0) == 1);
    CHECK(run.sound_count == 2 && run.sound_cues[1] == 3 && run.sound_bank[1] == PE_RE_SOUND_ROOM);
    CHECK(!pe_re_scd_walk_sound(logic, &flags, NULL, &run, off, 0, 0, 0) && run.sound_count == 2);   /* 0x1D: no entry */
    free(logic);
    printf("ok: footsteps play the room's own sound for the floor\n");
}

/* The field's texture table cleared under its users (a fight, a new room): each reference reads as gone,
 * also once its slot is someone else's, and letting go of a stale one leaves the new owner alone. */
static void test_texture_slots(void) {
    static PeReTexSlots t;
    const PeReTexRef none = {0, 0};
    CHECK(pe_re_tex_slot(&t, none) == -1);
    const PeReTexRef prop = pe_re_tex_take(&t, 2), foe = pe_re_tex_take(&t, 2);
    CHECK(pe_re_tex_slot(&t, prop) == 0 && pe_re_tex_slot(&t, foe) == 1);
    CHECK(!pe_re_tex_take(&t, 2).serial);                  /* full */
    const uint32_t failure = pe_re_tex_failure(&t);
    CHECK(pe_re_tex_failed(&t, failure) && !pe_re_tex_failed(&t, 0));
    pe_re_tex_clear(&t);                                   /* the crash in 1-1A: prop drawn after this */
    CHECK(pe_re_tex_slot(&t, prop) == -1 && pe_re_tex_slot(&t, foe) == -1);
    CHECK(!pe_re_tex_failed(&t, failure) && !pe_re_tex_failed(&t, 0));   /* there's room: asks again */
    const PeReTexRef next = pe_re_tex_take(&t, 2);
    CHECK(pe_re_tex_slot(&t, next) == 0 && pe_re_tex_slot(&t, prop) == -1);
    pe_re_tex_drop(&t, prop);
    CHECK(pe_re_tex_slot(&t, next) == 0);
    pe_re_tex_drop(&t, next);
    CHECK(pe_re_tex_slot(&t, next) == -1);
    printf("ok: texture references go stale, never dangle\n");
}

static void test_map_screen(void) {
    PeReSession s;
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2");                     /* its area names */
    s.stage = 0;
    s.room = 0x03;

    /* Mark rooms 1-00, 1-03 (current), 1-0A, and 2-01 visited in Map_flg. */
    pe_re_flag_set(&s.progress.flags, PE_RE_FG_MAP, (unsigned)pe_re_map_bit(0, 0x00), 1);
    pe_re_flag_set(&s.progress.flags, PE_RE_FG_MAP, (unsigned)pe_re_map_bit(0, 0x03), 1);
    pe_re_flag_set(&s.progress.flags, PE_RE_FG_MAP, (unsigned)pe_re_map_bit(0, 0x0A), 1);
    pe_re_flag_set(&s.progress.flags, PE_RE_FG_MAP, (unsigned)pe_re_map_bit(1, 0x01), 1);

    CHECK(pe_re_session_stage_visited_count(&s, 0) == 3);
    CHECK(pe_re_session_stage_visited_count(&s, 1) == 1);
    CHECK(pe_re_session_stage_visited_count(&s, 2) == 0);

    uint8_t rooms[8] = {0};
    CHECK(pe_re_session_stage_rooms(&s, 0, rooms, 8) == 3);
    CHECK(rooms[0] == 0x00 && rooms[1] == 0x03 && rooms[2] == 0x0A);

    /* Attach a room logic with two live doors: 1-00 (visited) and 1-05 (new). */
    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0x03);
    PeImpDoor doors[2] = {
        {.stage = 0, .room = 0x00, .zone = {.id = 1, .sce = 1}},
        {.stage = 0, .room = 0x05, .zone = {.id = 2, .sce = 1}},
    };
    pe_imp_logic_add_door(b, doors, 2);
    s.logic = pe_imp_logic_finish(b);
    CHECK(s.logic != NULL);

    char text[256] = "";
    CHECK(pe_re_session_format_map(&s, 0, text, sizeof text) > 0);
    CHECK(strstr(text, "Stage 1 (Streets & R.P.D. 1F):") != NULL);
    CHECK(strstr(text, "1-00, 1-03*, 1-0A") != NULL);
    CHECK(strstr(text, "1-00(visited)") != NULL);
    CHECK(strstr(text, "1-05(new)") != NULL);

    char empty[128] = "";
    CHECK(pe_re_session_format_map(&s, 2, empty, sizeof empty) > 0);
    CHECK(strstr(empty, "no rooms visited yet.") != NULL);

    free(s.logic);
}

/* PAD.C's vibration queues: Vib_set0 (the small motor, after its delay), Vib_set1 (the large one at a
 * power), Vib_fade_set (the large one ramping); each tick the strongest request runs its motor. */
static void test_vibration(void) {
    const uint8_t code[] = {
        0x8a, 0, 2, 0, 1, 0,                                             /* small: 2 frames after 1 */
        0x8b, 200, 3, 0, 0, 0,                                           /* large 200 for 3 frames */
        0x8c, 0, 0, 128, 4, 0, 0, 0,                                     /* large 0 to 128 over 4 */
        0x8a, 0, 0, 0, 0, 0,                                             /* no time: nothing */
    };
    PeImpRoomLogic *logic = script_room(code, sizeof code);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.skipped == 0);
    const int want[5][2] = { {0, 200}, {1, 200}, {1, 200}, {0, 128}, {0, 0} };
    for (int i = 0; i < 5; i++) {
        int small = -1, large = -1;
        pe_re_scd_tick(logic, &flags, NULL, &run);
        const int on = pe_re_scd_rumble(&run, &small, &large);
        if (want[i][0] || want[i][1]) CHECK(on && small == want[i][0] && large == want[i][1]);
        else CHECK(!on);
    }
    free(logic);
}

static int s_first_visit;
static int first_visit(void *ctx) { (void)ctx; return s_first_visit; }

/* Item_aot_set2 / Sce_em_set2 (Extreme Battle): set as their plain forms, but on a first visit each
 * rolls: at rate 100 ExData's bit (it stays), at rate 0 the main group's (gone: no spawn). */
static void test_extreme_placements(void) {
    uint8_t code[4 * 24];
    memset(code, 0, sizeof code);
    for (int i = 0; i < 2; i++) {                          /* items: zone 5 + i, flag 40 + i, rate 100 / 0 */
        uint8_t *p = code + 24 * i;
        p[0] = 0x8d, p[1] = (uint8_t)(5 + i), p[0x12] = (uint8_t)(40 + i), p[0x14] = 0xff, p[0x16] = i ? 0 : 100;
    }
    for (int i = 0; i < 2; i++) {                          /* enemies 0 and 1, flags 20 + i, rate 100 / 0 */
        uint8_t *p = code + 48 + 24 * i;
        p[0] = 0x8e, p[2] = (uint8_t)i, p[3] = 0x10, p[9] = (uint8_t)(20 + i), p[22] = i ? 0 : 100;
    }
    PeImpRoomLogic *logic = script_room(code, sizeof code);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    PeReScdHost host = {0};
    host.first_visit = first_visit;
    s_first_visit = 1;
    pe_re_scd_run(logic, &flags, &host, &run);
    CHECK(run.skipped == 0 && run.slot[5] && run.slot[6]);
    CHECK(pe_re_flag(&flags, PE_RE_FG_EX0, 40) && !pe_re_flag(&flags, PE_RE_FG_ITEM, 40));
    CHECK(pe_re_flag(&flags, PE_RE_FG_ITEM, 41) && !pe_re_flag(&flags, PE_RE_FG_EX0, 41));
    CHECK(pe_re_flag(&flags, PE_RE_FG_EX0 + 2, 20) && run.works[2][0] == 1);
    CHECK(pe_re_flag(&flags, PE_RE_FG_ENEMY, 21) && run.works[3][0] == 0);
    PeReFlags later = {0};                                  /* not a first visit: no roll, all there */
    s_first_visit = 0;
    pe_re_scd_run(logic, &later, &host, &run);
    CHECK(!pe_re_flag(&later, PE_RE_FG_ITEM, 41) && run.works[2][0] == 1 && run.works[3][0] == 1);
    free(logic);
}

/* Session Map_flg tracking (PE_RE_FG_MAP, bit (stage << 5) | room) and Extreme Battle first_visit. */

int main(void) {
    test_actor_looks();
    test_door_sounds();
    test_door_scene();
    test_room_looks();
    test_espr3d_effects();
    test_room_light_sampling();
    test_model_light();
    test_floor_surface_footsteps();
    test_walk_sound();
    test_texture_slots();
    test_map_screen();
    test_vibration();
    test_extreme_placements();
    if (s_fail) return 1;
    puts("re-session-world: ok");
    return 0;
}
