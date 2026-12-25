/* Standalone session AOT zones, scene objects, music table, item pocket, and 3D sound unit tests. */
#include "pe_mod_re_session_test_helpers.h"

static void test_map_flg_and_first_visit(void) {
    CHECK(pe_re_map_bit(0, 0) == 0);
    CHECK(pe_re_map_bit(1, 3) == 0x23);
    CHECK(pe_re_map_bit(7, 31) == 255);
    CHECK(pe_re_map_bit(8, 0) == -1 && pe_re_map_bit(0, 32) == -1);

    /* Room 1-00: checks Map_flg bit 0 (0 -> sets Common bit 0x70; 1 -> sets Common bit 0x71),
     * plus Extreme Battle Item_aot_set2 (flag 50, rate 0 -> rolled away on first visit) and
     * Sce_em_set2 (slot 0, flag 30, rate 100 -> kept on first visit in ExData2). */
    uint8_t code100[2 * 14 + 2 * 24];
    memset(code100, 0, sizeof code100);
    uint8_t *p = code100;
    /* if (!Ck(FG_MAP, 0, 1)) Set(Common, 0x70, 1) */
    *p++ = 0x06; *p++ = 0; *p++ = 10; *p++ = 0;  /* IF block len 10 */
    *p++ = 0x21; *p++ = PE_RE_FG_MAP; *p++ = 0; *p++ = 0;  /* Ck(FG_MAP, 0) == 0 */
    *p++ = 0x22; *p++ = 4; *p++ = 0x70; *p++ = 1;          /* Set(Common, 0x70, 1) */
    *p++ = 0x08; *p++ = 0;                                 /* ENDIF */
    /* if (Ck(FG_MAP, 0, 1)) Set(Common, 0x71, 1) */
    *p++ = 0x06; *p++ = 0; *p++ = 10; *p++ = 0;
    *p++ = 0x21; *p++ = PE_RE_FG_MAP; *p++ = 0; *p++ = 1;  /* Ck(FG_MAP, 0) == 1 */
    *p++ = 0x22; *p++ = 4; *p++ = 0x71; *p++ = 1;          /* Set(Common, 0x71, 1) */
    *p++ = 0x08; *p++ = 0;
    /* Item_aot_set2 (24 bytes): zone 7, flag 50, rate 0 */
    p[0] = 0x8d; p[1] = 7; p[0x12] = 50; p[0x14] = 0xff; p[0x16] = 0;
    p += 24;
    /* Sce_em_set2 (24 bytes): slot 0, id 0x10, flag 30, rate 100 */
    p[0] = 0x8e; p[2] = 0; p[3] = 0x10; p[9] = 30; p[22] = 100;
    p += 24;
    const size_t len100 = (size_t)(p - code100);

    /* Room 2-03: Item_aot_set2 (zone 8, flag 51, rate 0) */
    uint8_t code203[24];
    memset(code203, 0, sizeof code203);
    code203[0] = 0x8d; code203[1] = 8; code203[0x12] = 51; code203[0x14] = 0xff; code203[0x16] = 0;

    const char *store = "pe-re-map-flg-test";
    char sha[65], f0[180], f1[180], cat_path[180];
    memset(sha, 'c', 64);
    sha[64] = 0;
    snprintf(f0, sizeof f0, "%s/re2/%s/0", store, sha);
    snprintf(f1, sizeof f1, "%s/re2/%s/1", store, sha);
    CHECK(!pe_imp_mkdirs(f0) && !pe_imp_mkdirs(f1));
    PeImpRoomLogic *l0 = script_room(code100, len100);
    PeImpRoomLogic *l1 = script_room(code203, sizeof code203);
    CHECK(l0 && l1);
    if (!l0 || !l1) { free(l0); free(l1); return; }
    CHECK(!pe_imp_logic_save(l0, f0, NULL, 0) && !pe_imp_logic_save(l1, f1, NULL, 0));
    free(l0); free(l1);
    snprintf(cat_path, sizeof cat_path, "%s/re2/catalog.json", store);
    FILE *cat = fopen(cat_path, "wb");
    CHECK(cat);
    if (!cat) return;
    fprintf(cat,
            "{\"re2:logic/100-0\":{\"type\":\"RoomLogic\",\"sources\":[{\"sha256\":\"%s\",\"item\":\"0\"}]},"
            "\"re2:logic/203-0\":{\"type\":\"RoomLogic\",\"sources\":[{\"sha256\":\"%s\",\"item\":\"1\"}]},"
            "\"re2:room/100\":{\"type\":\"ImageSet\"}}\n",
            sha, sha);
    CHECK(!fclose(cat));

    static PeReSession s, resumed;
    char why[128] = "";
    const PeReGame *g = pe_re_game_named("re2");
    CHECK(!pe_re_session_start(&s, store, g, 0, why, sizeof why));
    /* First visit to 1-00: init script saw Map_flg clear, rolled Extreme Battle placements, then Map_flg was set. */
    CHECK(pe_re_flag(&s.progress.flags, 4, 0x70) && !pe_re_flag(&s.progress.flags, 4, 0x71));
    CHECK(pe_re_flag(&s.progress.flags, PE_RE_FG_ITEM, 50) && pe_re_flag(&s.progress.flags, PE_RE_FG_EX0 + 2, 30));
    CHECK(pe_re_session_room_visited(&s, 0, 0) && !pe_re_session_room_visited(&s, 1, 3) &&
          !pe_re_session_room_visited(&s, 0, 5) && !pe_re_session_room_visited(&s, 8, 0));
    CHECK(!s.first_visit);

    /* Visit 2-03: Map_flg bit 0x23 set, item 51 rolled away on first visit. */
    CHECK(!pe_re_session_enter(&s, store, 1, 3, 0, 0, 0, 0, why, sizeof why));
    CHECK(pe_re_session_room_visited(&s, 0, 0) && pe_re_session_room_visited(&s, 1, 3));
    CHECK(pe_re_flag(&s.progress.flags, PE_RE_FG_ITEM, 51));

    /* Return to 1-00: Map_flg already set -> revisited branch runs, and clearing item 50 stays clear (no re-roll). */
    pe_re_flag_set(&s.progress.flags, PE_RE_FG_ITEM, 50, 0);
    CHECK(!pe_re_session_enter(&s, store, 0, 0, 0, 0, 0, 0, why, sizeof why));
    CHECK(pe_re_flag(&s.progress.flags, 4, 0x71));
    CHECK(!pe_re_flag(&s.progress.flags, PE_RE_FG_ITEM, 50));

    /* Save and resume round-trip preserves Map_flg and avoids re-rolling on resume. */
    uint8_t bytes[PE_RE_SAVE_SIZE];
    PeReSaved saved;
    pe_re_flag_set(&s.progress.flags, PE_RE_FG_ITEM, 51, 0);
    CHECK(!pe_re_session_enter(&s, store, 1, 3, 0, 0, 0, 0, why, sizeof why));
    CHECK(!pe_re_flag(&s.progress.flags, PE_RE_FG_ITEM, 51));
    pe_re_save_encode(&s, 1, bytes);
    CHECK(!pe_re_save_decode(bytes, &saved));
    CHECK(!pe_re_session_resume(&resumed, store, &saved, why, sizeof why));
    CHECK(pe_re_session_room_visited(&resumed, 0, 0) && pe_re_session_room_visited(&resumed, 1, 3));
    CHECK(!pe_re_flag(&resumed.progress.flags, PE_RE_FG_ITEM, 51));

    pe_re_session_end(&resumed);
    pe_re_session_end(&s);
}

static int s_poison, s_heals;
static int test_poisoned(void *ctx) { (void)ctx; return s_poison; }
static void test_cure(void *ctx) { (void)ctx; s_poison = 0; }
static void test_heal(void *ctx) { (void)ctx; s_heals++, s_poison = 0; }

/* Poison_ck asks the host; Poison_clr and Plc_heal tell it. */
static void test_player_condition(void) {
    const uint8_t code[] = {
        0x06, 0, 7, 0, 0x86, 0x22, 4, 0x60, 1, 0x08, 0,        /* poisoned: bit 0x60 */
        0x87,                                                  /* cured */
        0x06, 0, 7, 0, 0x86, 0x22, 4, 0x61, 1, 0x08, 0,        /* poisoned still: bit 0x61 */
        0x83,                                                  /* healed */
    };
    PeImpRoomLogic *logic = script_room(code, sizeof code);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    PeReScdHost host = {0};
    host.poisoned = test_poisoned, host.cure_poison = test_cure, host.heal = test_heal;
    s_poison = 1, s_heals = 0;
    pe_re_scd_run(logic, &flags, &host, &run);
    CHECK(run.skipped == 0 && pe_re_flag(&flags, 4, 0x60) && !pe_re_flag(&flags, 4, 0x61));
    CHECK(s_heals == 1 && run.heals == 1 && !s_poison);
    pe_re_scd_run(logic, &flags, NULL, &run);              /* no host: never poisoned, heal counted */
    CHECK(run.skipped == 0 && run.heals == 1);
    free(logic);
}

/* calc's shifts by 16-31, as the R3000 shifts (the count's low 5 bits): a value shifted out, or down
 * to its sign. */
static void test_calc_shifts(void) {
    static uint8_t rdt[300];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    int at = 104;
    const uint8_t setup[] = {
        0x24, 8, 0x34, 0x12,   0x26, 0, 9, 8, 16, 0,       /* work 8 = 0x1234 << 16 */
        0x24, 9, 0xfe, 0xff,   0x26, 0, 11, 9, 20, 0,      /* work 9 = -2 >> 20 (arithmetic) */
        0x24, 10, 0xfe, 0xff,  0x26, 0, 10, 10, 17, 0,     /* work 10 = 0xFFFE >> 17 (logical) */
        0x24, 11, 0xf0, 0x00,  0x26, 0, 9, 11, 36, 0       /* work 11 = 0xF0 << 36: by 4 */
    };
    memcpy(rdt + at, setup, sizeof setup), at += (int)sizeof setup;
    const uint8_t zero8[] = { 0x23, 0, 8, 0, 0, 0 }, minus9[] = { 0x23, 0, 9, 0, 0xff, 0xff };
    const uint8_t zero10[] = { 0x23, 0, 10, 0, 0, 0 }, by4[] = { 0x23, 0, 11, 0, 0x00, 0x0f };
    put_if(rdt, &at, zero8, 6, 0x60);
    put_if(rdt, &at, minus9, 6, 0x61);
    put_if(rdt, &at, zero10, 6, 0x62);
    put_if(rdt, &at, by4, 6, 0x63);
    rdt[at++] = 0x01, rdt[at++] = 0;
    rdt[100] = 4, rdt[102] = (uint8_t)(at - 100);
    rdt[at++] = 0x01, rdt[at++] = 0;
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, (uint32_t)at));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(pe_re_flag(&flags, 4, 0x60));
    CHECK(pe_re_flag(&flags, 4, 0x61));
    CHECK(pe_re_flag(&flags, 4, 0x62));
    CHECK(pe_re_flag(&flags, 4, 0x63));
    free(logic);
}

/* SCE1.C Member_set, Member_copy, Member_cmp and Member_calc on the fields as ENEMY_WORK sizes them:
 * a byte field keeps the low byte, Member_calc on Routine_0 carries into Routine_1, an unsigned
 * field's 0x8000 isn't equal to the s16 -32768, MEMBER_SPD_X_BYTE is Spd_x's low byte, and an
 * operator past CMP_AND is false. Damage_cnt carries into Sce_free0, the next byte, and a Work_set
 * kind with no case keeps the work. */
static void test_member_fields(void) {
    static uint8_t rdt[340];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    int at = 104;
    const uint8_t setup[] = {
        0x2e, 2, 0,                                     /* the partner */
        0x34, 2, 0xff, 0x01,                            /* Routine_0 = 0x1FF: 0xFF */
        0x34, 3, 0x01, 0x00,                            /* Routine_1 = 1 */
        0x34, 7, 0x00, 0x80,                            /* Type = 0x8000 */
        0x34, 27, 0x34, 0x12,                           /* Spd_x's low byte = 0x34 */
        0x55, 0, 0x00, 0x02, 0x01, 0x00,                /* Routine_0 += 1: 0x01FF + 1, so 0 and Routine_1 2 */
        0x34, 43, 0xff, 0x00,                           /* Damage_cnt = 0xFF */
        0x34, 23, 0x10, 0x00,                           /* Sce_free0 = 0x10 */
        0x55, 0, 0x00, 43, 0x01, 0x00,                  /* Damage_cnt += 1: carries into Sce_free0's low byte */
        0x2e, 0, 0,                                     /* Work_set kind 0 has no case: the partner stays */
        0x34, 24, 0x05, 0x00,                           /* Sce_free1 = 5 */
        0x3d, 8, 7, 0x3d, 9, 3, 0x3d, 10, 27,           /* work 8, 9, 10 = Type, Routine_1, Spd_x's low byte */
    };
    memcpy(rdt + at, setup, sizeof setup), at += (int)sizeof setup;
    const uint8_t type_eq[] = { 0x3e, 0, 7, 0, 0x00, 0x80 }, type_and[] = { 0x3e, 0, 7, 6, 0x00, 0x80 };
    const uint8_t op7[] = { 0x3e, 0, 2, 7, 0, 0 }, ge[] = { 0x3e, 0, 2, 2, 0, 0 };
    put_if(rdt, &at, type_eq, 6, 0x60);
    put_if(rdt, &at, type_and, 6, 0x61);
    put_if(rdt, &at, op7, 6, 0x62);
    put_if(rdt, &at, ge, 6, 0x63);
    rdt[at++] = 0x01, rdt[at++] = 0;
    rdt[100] = 4, rdt[102] = (uint8_t)(at - 100);
    rdt[at++] = 0x01, rdt[at++] = 0;
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, (uint32_t)at));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.works[1][PE_RE_MEMBER_ROUTINE0] == 0 && run.works[1][PE_RE_MEMBER_ROUTINE1] == 2);
    CHECK(run.works[1][PE_RE2_MEMBER_SPD_X] == 0x34);
    CHECK(run.works[1][PE_RE2_MEMBER_DAMAGE_CNT] == 0 && run.works[1][PE_RE2_MEMBER_SCE_FREE0] == 0x11);
    CHECK(run.works[1][PE_RE2_MEMBER_SCE_FREE1] == 5);
    CHECK(flags.work[8] == -32768 && flags.work[9] == 2 && flags.work[10] == 0x34);
    CHECK(!pe_re_flag(&flags, 4, 0x60));
    CHECK(pe_re_flag(&flags, 4, 0x61));
    CHECK(!pe_re_flag(&flags, 4, 0x62));
    CHECK(pe_re_flag(&flags, 4, 0x63));
    free(logic);
    printf("ok: member fields sized as ENEMY_WORK\n");
}

/* SCE1.C Aot_set, Aot_set_4p, Door_aot_set: G.Sce_aot[id] points at the record that ran last, and
 * running the same record again leaves an Aot_reset of it in place (RE2 rewrote the record itself). */
static void test_aot_sets(void) {
    static uint8_t rdt[320];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    int at = 106;                                          /* after a table of three procedures */
    rdt[at++] = 0x18, rdt[at++] = 1;                       /* Gosub 1: Aot_set zone 5 */
    const uint8_t aot_reset[] = { 0x46, 5, 2, 1, 0x11, 0x00, 0x22, 0x00, 0x33, 0x00 };
    memcpy(rdt + at, aot_reset, sizeof aot_reset), at += (int)sizeof aot_reset;
    rdt[at++] = 0x18, rdt[at++] = 1;                       /* the same Aot_set again */
    rdt[at++] = 0x18, rdt[at++] = 2;                       /* Gosub 2: Aot_set_4p zone 6, Door_aot_set zone 7 */
    rdt[at++] = 0x01, rdt[at++] = 0;
    const int proc1 = at;
    rdt[at] = 0x2c, rdt[at + 1] = 5, rdt[at + 2] = 1, at += 0x14;
    rdt[at++] = 0x01, rdt[at++] = 0;
    const int proc2 = at;
    rdt[at] = 0x67, rdt[at + 1] = 6, rdt[at + 2] = 1, at += 0x1C;
    const int door = at;
    rdt[at] = 0x3b, rdt[at + 1] = 7, rdt[at + 2] = 1, at += 0x20;
    rdt[at++] = 0x01, rdt[at++] = 0;
    rdt[100] = 6, rdt[102] = (uint8_t)(proc1 - 100), rdt[104] = (uint8_t)(proc2 - 100);
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, (uint32_t)at));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.slot[5] == (uint32_t)proc1 && run.slot[6] == (uint32_t)proc2 && run.slot[7] == (uint32_t)door);
    CHECK(pe_re_scd_live(&run, (uint32_t)proc2) && pe_re_scd_live(&run, (uint32_t)door));
    uint8_t data[6] = {0};
    CHECK(pe_re_zone_kind(&run, 5, 9, data) == 2 && data[0] == 0x11 && data[2] == 0x22);
    free(logic);
    printf("ok: Aot_set, Aot_set_4p and Door_aot_set\n");
}

/* SCE1.C Aot_on calls the zone's handler inside the command (SCE_AT.C): a flag zone's flag is there for
 * the next command, an event zone's task starts at once (and runs in the same frame, being later in the
 * order); a message zone is left for the session after the frame's scripts. */
static void test_aot_on_now(void) {
    static uint8_t rdt[320];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    int at = 106;                                          /* after a table of three procedures */
    for (int z = 2; z <= 4; z++) {                         /* Aot_set: 2 a flag zone, 3 an event, 4 a message */
        uint8_t *r = rdt + at;
        r[0] = 0x2c, r[1] = (uint8_t)z, r[2] = z == 2 ? 6 : z == 3 ? 5 : 4, r[3] = 1;
        if (z == 2) r[14] = 4, r[16] = 0x40, r[18] = 1;     /* Common 0x40 on */
        if (z == 3) r[14] = 0xff, r[17] = 2;                /* the first free task, procedure 2 */
        at += 0x14;
    }
    const uint8_t code[] = {
        0x47, 2, 0x21, 4, 0x40, 1, 0x22, 4, 0x41, 1,       /* Aot_on 2; Ck Common 0x40 (waits); Set 0x41 */
        0x47, 3, 0x47, 4, 0x01, 0
    };
    memcpy(rdt + at, code, sizeof code), at += (int)sizeof code;
    const int proc1 = at;
    rdt[at++] = 0x01, rdt[at++] = 0;
    const int proc2 = at;
    rdt[at++] = 0x22, rdt[at++] = 4, rdt[at++] = 0x42, rdt[at++] = 1;
    rdt[at++] = 0x01, rdt[at++] = 0;
    rdt[100] = 6, rdt[102] = (uint8_t)(proc1 - 100), rdt[104] = (uint8_t)(proc2 - 100);
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, (uint32_t)at));
    PeImpTrigger zones[3];                                 /* as the importer reads the three Aot_sets */
    memset(zones, 0, sizeof zones);
    for (int z = 0; z < 3; z++) {
        const uint8_t *r = rdt + 106 + 0x14 * z;
        zones[z].zone.id = r[1], zones[z].zone.sce = r[2], zones[z].zone.sat = r[3];
        memcpy(zones[z].data, r + 14, 6);
        zones[z].at = (uint32_t)(106 + 0x14 * z);
    }
    CHECK(!pe_imp_logic_add_trigger(builder, zones, 3));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(pe_re_flag(&flags, 4, 0x40) && pe_re_flag(&flags, 4, 0x41));   /* in the same frame */
    CHECK(pe_re_flag(&flags, 4, 0x42));                                   /* the event ran too */
    CHECK(run.naot_on == 1 && run.aot_on[0] == 4);                        /* the message: for the session */
    free(logic);
    printf("ok: Aot_on acts inside the command\n");
}

/* Aot_on on a door: SCE_AT.C Sce_Door raises Stop_flg's top byte in the command when the door opens
 * (unlocked, or its lock's Key_flg set), not when it's locked; the later commands see the game stopped.
 * The session takes the door after the frame, and the stops come back as they were. */
static void test_aot_on_door_stops(void) {
    for (int keyed = 0; keyed < 2; keyed++) {
        static uint8_t rdt[200];
        memset(rdt, 0, sizeof rdt);
        rdt[8 + 17 * 4] = 100;
        int at = 104;
        const uint8_t on8[] = {0x47, 8}, on7[] = {0x47, 7}, stopped[] = {0x21, 2, 0, 1};
        memcpy(rdt + at, on8, 2), at += 2;
        put_if(rdt, &at, stopped, 4, 0x50);
        memcpy(rdt + at, on7, 2), at += 2;
        put_if(rdt, &at, stopped, 4, 0x51);
        rdt[at++] = 0x01, rdt[at++] = 0;
        rdt[100] = 4, rdt[102] = (uint8_t)(at - 100);
        rdt[at++] = 0x01, rdt[at++] = 0;
        PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
        CHECK(builder);
        if (!builder) return;
        CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, (uint32_t)at));
        PeImpDoor doors[2];
        memset(doors, 0, sizeof doors);
        doors[0].zone.id = 7, doors[0].zone.sce = 1, doors[0].zone.sat = 1;                   /* open */
        doors[1].zone.id = 8, doors[1].zone.sce = 1, doors[1].zone.sat = 1, doors[1].lock_id = 0x81;   /* lock 1 */
        doors[1].lock_type = 0x3B;
        CHECK(!pe_imp_logic_add_door(builder, doors, 2));
        PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
        CHECK(logic);
        if (!logic) return;
        static PeReScdRun run;
        memset(&run, 0, sizeof run);
        PeReFlags flags = {0};
        pe_re_flag_set(&flags, PE_RE_FG_STOP, 3, 1);                   /* a stop already on stays */
        if (keyed) pe_re_flag_set(&flags, PE_RE_FG_KEY, 1, 1);
        pe_re_scd_run(logic, &flags, NULL, &run);
        CHECK(pe_re_flag(&flags, 4, 0x50) == keyed);                   /* the locked door: only with its key */
        CHECK(pe_re_flag(&flags, 4, 0x51));
        CHECK(run.naot_on == 2);                                       /* both doors: for the session */
        CHECK(pe_re_flag(&flags, PE_RE_FG_STOP, 0) && pe_re_flag(&flags, PE_RE_FG_STOP, 7));
        pe_re_scd_aot_stops_release(&flags, &run);
        CHECK(!pe_re_flag(&flags, PE_RE_FG_STOP, 0) && !pe_re_flag(&flags, PE_RE_FG_STOP, 7));
        CHECK(pe_re_flag(&flags, PE_RE_FG_STOP, 3));
        free(logic);
    }
    printf("ok: Aot_on on a door that opens stops the game in the command\n");
}

/* A door set off by a script and a message in the same frame (3-0A's way to 3-09, examined again as its question is answered): the door's stops
 * end with the frame and the message's own go on; its closing leaves only what was on before both. */
static void test_aot_on_door_then_message(void) {
    static uint8_t rdt[200];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    int at = 104;
    const uint8_t code[] = {0x47, 7, 0x2b, 0, 1, 0, 0x00, 0x20};    /* Aot_on 7; Message_on 1, stop bit 29 */
    memcpy(rdt + at, code, sizeof code), at += sizeof code;
    rdt[at++] = 0x01, rdt[at++] = 0;
    rdt[100] = 4, rdt[102] = (uint8_t)(at - 100);
    rdt[at++] = 0x01, rdt[at++] = 0;
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, (uint32_t)at));
    PeImpDoor door;
    memset(&door, 0, sizeof door);
    door.zone.id = 7, door.zone.sce = 1, door.zone.sat = 1;
    CHECK(!pe_imp_logic_add_door(builder, &door, 1));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    PeReFlags flags = {0};
    pe_re_flag_set(&flags, PE_RE_FG_STOP, 3, 1);                       /* a stop already on stays */
    pe_re_scd_run(logic, &flags, NULL, &run);
    CHECK(run.looks.aot_stopped && run.stop_held && flags.bits[PE_RE_FG_STOP][0] == 0xFF);
    pe_re_scd_aot_stops_release(&flags, &run);
    CHECK(flags.bits[PE_RE_FG_STOP][0] == (1 << 3 | 1 << (31 - 29)));  /* the message is still up */
    pe_re_scd_message_closed(&flags, &run);
    CHECK(flags.bits[PE_RE_FG_STOP][0] == 1 << 3);
    free(logic);
    printf("ok: a message in the frame a script opens a door keeps none of the door's stops\n");
}

/* A room's script opens a door itself (5-03's way to 5-08): the tick says the room changed, as a door she opens does,
 * and what the next room's scripts set off waits for the next frame. The mod dropped it: the old picture stayed up
 * over the new room, and a battle there looked its camera up in the freed one. */
static void test_script_door_changes_room(void) {
    const char *store = "pe-re-script-door-test";
    static const uint8_t opens[] = {0x09, 0x0A, 1, 0, 0x47, 7, 0x47, 8};      /* a frame on: Aot_on 7, Aot_on 8 */
    static const uint8_t next[] = {0x47, 9};                                /* as it starts: Aot_on 9 */
    char sha[65], path[180];
    memset(sha, 'd', 64), sha[64] = 0;
    for (int r = 0; r < 2; r++) {
        static uint8_t rdt[200];
        const uint8_t *code = r ? next : opens;
        const size_t len = r ? sizeof next : sizeof opens;
        memset(rdt, 0, sizeof rdt);
        rdt[8 + 17 * 4] = 100;
        rdt[100] = 4, rdt[102] = (uint8_t)(4 + len + 2);
        memcpy(rdt + 104, code, len);
        rdt[104 + len] = 0x01, rdt[106 + len] = 0x01;
        PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
        CHECK(builder);
        if (!builder) return;
        CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, (uint32_t)(108 + len)));
        PeImpDoor doors[2];
        memset(doors, 0, sizeof doors);
        for (int i = 0; i < 2; i++) {
            doors[i].zone.id = (uint8_t)(r ? 9 + i : 7 + i), doors[i].zone.sce = 1, doors[i].zone.sat = 1;
            doors[i].stage = r ? 0 : 1, doors[i].room = r ? 0 : 3, doors[i].camera = 2, doors[i].next_x = (int16_t)(500 + i);
        }
        CHECK(!pe_imp_logic_add_door(builder, doors, 2));
        PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
        CHECK(logic);
        if (!logic) return;
        snprintf(path, sizeof path, "%s/re2/%s/%d", store, sha, r);
        CHECK(!pe_imp_mkdirs(path) && !pe_imp_logic_save(logic, path, NULL, 0));
        free(logic);
    }
    snprintf(path, sizeof path, "%s/re2/catalog.json", store);
    FILE *cat = fopen(path, "wb");
    CHECK(cat);
    if (!cat) return;
    fprintf(cat, "{\"re2:logic/100-0\":{\"type\":\"RoomLogic\",\"sources\":[{\"sha256\":\"%s\",\"item\":\"0\"}]},"
                 "\"re2:logic/203-0\":{\"type\":\"RoomLogic\",\"sources\":[{\"sha256\":\"%s\",\"item\":\"1\"}]},"
                 "\"re2:room/100\":{\"type\":\"ImageSet\"}}\n", sha, sha);
    CHECK(!fclose(cat));
    static PeReSession s;
    char why[128] = "";
    CHECK(!pe_re_session_start(&s, store, pe_re_game_named("re2"), 0, why, sizeof why));
    if (!s.game) return;
    PeReChange c = PE_RE_STAY;
    for (int f = 0; f < 4 && c == PE_RE_STAY; f++) c = pe_re_session_tick(&s);
    CHECK(c == PE_RE_ROOM && s.stage == 1 && s.room == 3);
    CHECK(s.doors_taken == 1 && s.door.camera == 2 && s.x == 500.0);           /* the first door, and it alone */
    CHECK(s.run.naot_on == 1 && s.run.aot_on[0] == 9);                         /* the next room's own: still to come */
    CHECK(pe_re_session_tick(&s) == PE_RE_ROOM && s.stage == 0 && s.room == 0 && s.doors_taken == 2);
    pe_re_session_end(&s);
    printf("ok: a door a script opens changes the room as one she opens\n");
}

/* SCE1.C Cut_replace swaps two cameras' numbers in the switch zones, then looks the camera's zones up
 * again (Cut_change) only if the ones it read are now named for the first camera. Swapping away the
 * camera it's on leaves it reading zones named for another, so none switch until the camera changes;
 * swapping back then names them for the first camera, and it changes to the second. */
static void test_cut_replace_timing(void) {
    const uint8_t code[] = { 0x02, 0x4b, 0, 6, 0x02, 0x4b, 0, 6 };
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    static PeReScdRun run;
    PeReFlags flags = {0};
    pe_re_scd_run(room, &flags, NULL, &run);               /* on camera 0 */
    CHECK(run.camera == 0 && !pe_re_scd_cut_stale(&run, 0));
    pe_re_scd_tick(room, &flags, NULL, &run);
    CHECK(run.camera == 0 && pe_re_scd_cut_stale(&run, 0) && run.cut_to[0] == 6);
    pe_re_scd_tick(room, &flags, NULL, &run);
    CHECK(run.camera == 6 && !pe_re_scd_cut_stale(&run, 6) && run.cut_to[0] == 0);
    flags = (PeReFlags){0};
    flags.work[PE_RE_WORK_CUT] = 6;                        /* on camera 6: its zones follow the swap */
    pe_re_scd_run(room, &flags, NULL, &run);
    pe_re_scd_tick(room, &flags, NULL, &run);
    CHECK(run.camera == 6 && !pe_re_scd_cut_stale(&run, 6) && run.cut_from[6] == 0);
    free(room);
    printf("ok: Cut_replace as RE2 times it\n");
}

/* An item zone's object model: a taken item's model is put away (Be_flg's top bit, kept as 0x8000)
 * with its action byte cleared; an untaken one takes the action byte, and bit 2 puts it away too. */
static void test_item_models(void) {
    uint8_t code[3 * 0x16 + 0x1E];
    memset(code, 0, sizeof code);
    for (int i = 0; i < 3; i++) {
        uint8_t *r = code + i * 0x16;
        r[0] = 0x4e, r[1] = (uint8_t)(i + 1), r[0x12] = (uint8_t)(0x20 + i), r[0x14] = (uint8_t)(3 + i);
        r[0x15] = i == 0 ? 5 : i == 1 ? 2 : 1;
    }
    uint8_t *q = code + 3 * 0x16;                          /* Item_aot_set_4p: object 6, taken */
    q[0] = 0x69, q[1] = 4, q[0x1A] = 0x30, q[0x1C] = 6, q[0x1D] = 1;
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    PeReFlags flags = {0};
    pe_re_flag_set(&flags, PE_RE_FG_ITEM, 0x20, 1);
    pe_re_flag_set(&flags, PE_RE_FG_ITEM, 0x30, 1);
    static PeReScdRun run;
    pe_re_scd_run(room, &flags, NULL, &run);
    CHECK(run.works[21][0] == (int16_t)0x8000 && run.looks.item_action[3] == 0);   /* taken */
    CHECK(run.works[22][0] == (int16_t)0x8000 && run.looks.item_action[4] == 2);   /* action bit 2 */
    CHECK(run.works[23][0] == 0 && run.looks.item_action[5] == 1);                  /* shown */
    CHECK(run.works[24][0] == (int16_t)0x8000 && run.looks.item_action[6] == 0);   /* 4p, taken */
    /* the zone is Nothing as the command found it: a flag changed later doesn't move it either way */
    CHECK(pe_re_scd_zone_nothing(&run, 1) && !pe_re_scd_zone_nothing(&run, 2) && !pe_re_scd_zone_nothing(&run, 3));
    CHECK(pe_re_scd_zone_nothing(&run, 4));
    PeReProgress progress = {0};
    PeImpPickup pk = {.item = 1, .flag = 0x22};
    pk.zone.id = 3;
    pe_re_flag_set(&progress.flags, PE_RE_FG_ITEM, 0x22, 1);   /* set after its Item_aot_set ran */
    CHECK(!pe_re_pickup_gone(room, &run, &progress, &pk));
    pk.zone.id = 1, pk.flag = 0x20;                        /* cleared after: still Nothing */
    CHECK(pe_re_pickup_gone(room, &run, &progress, &pk));
    /* Picking up item zone 3 (model 5) immediately hides its room object model and retires the zone. */
    run.works[23][0] = 1;
    pe_re_scd_take_item(&run, 3, 5);
    CHECK(run.works[23][0] == (int16_t)0x8000 && run.looks.item_action[5] == 0);
    CHECK(pe_re_scd_zone_nothing(&run, 3));
    free(room);
    printf("ok: item zones put their models away as the game does\n");
}

/* SCE1.C Obj_model_set: Sup_flg (byte 7) puts the object on a parent, as Super_set does a work; an
 * object whose entry in the room's object model table (RDT section 10) has no mesh stays off. An object
 * on an object rides that one's world matrix, so on whatever it rides too. */
static void test_obj_model_parent(void) {
    static uint8_t rdt[700];
    memset(rdt, 0, sizeof rdt);
    const uint8_t code[] = {
        0x2e, 1, 0, 0x32, 0, 0xe8, 0x03, 0, 0, 0, 0,                   /* the player at x 1000 */
        0x2d, 0, 5, 0, 0, 0, 0, 0x40, 0, 0, 0, 0, 0, 0, 100, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,                            /* object 0 on the player, 100 along x */
        0x2d, 1, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,                            /* object 1: no mesh in the room */
        0x2d, 2, 7, 0, 0, 0, 0, 0xc0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 50, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0                             /* object 2 (past the table) on object 0 */
    };
    rdt[2] = 2;                                                        /* nOmodel */
    rdt[8 + 17 * 4] = 100;
    rdt[8 + 10 * 4] = 0x80, rdt[8 + 10 * 4 + 1] = 2;                   /* object models at 640 */
    rdt[640 + 4] = 0x34, rdt[640 + 5] = 0x12;                          /* entry 0: a TMD; entry 1: none */
    const size_t n = sizeof code, end = 4 + n + 2;
    const uint8_t head[] = { 4, 0, (uint8_t)end, 0 };
    memcpy(rdt + 100, head, 4);
    memcpy(rdt + 104, code, n);
    rdt[104 + n] = 0x01;
    rdt[100 + end] = 0x01;
    CHECK(100 + end + 1 <= 640);
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder && !pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *room = builder ? pe_imp_logic_finish(builder) : NULL;
    CHECK(room);
    if (!room) return;
    PeReFlags flags = {0};
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    pe_re_scd_run(room, &flags, NULL, &run);
    int x, y, z, dir;
    CHECK(run.works[18][0] == 1 && run.looks.super[18] == 0x140);
    CHECK(pe_re_scd_world(&run, 18, &x, &y, &z, &dir) && x == 1100 && z == 0);
    CHECK(run.works[19][0] == 0 && run.looks.super[19] == 0);          /* no mesh: off */
    CHECK(run.works[20][0] == 1 && run.looks.super[20] == 0x1c0);
    CHECK(pe_re_scd_world(&run, 20, &x, &y, &z, &dir) && x == 1100 && z == 50);   /* object 0's Workm: on the player */
    free(room);
    printf("ok: object models ride their parents and need a mesh\n");
}

/* A stand-in renderer: part 3 of the player's body is turned +90 degrees about X, at (1000, 500, 0). */
static int calls_part_matrix;
static int stub_part_matrix(void *ctx, unsigned work, unsigned part, int16_t m[3][3], int32_t t[3]) {
    (void)ctx;
    calls_part_matrix++;
    if (work != 0 || part != 3) return 0;
    static const int16_t rx90[3][3] = {{4096, 0, 0}, {0, 0, -4096}, {0, 4096, 0}};
    memcpy(m, rx90, sizeof rx90);
    t[0] = 1000, t[1] = 500, t[2] = 0;
    return 1;
}

/* A host that knows only where the player's part 3 is (2): the body's own turn stands in. */
static int stub_part_place(void *ctx, unsigned work, unsigned part, int16_t m[3][3], int32_t t[3]) {
    (void)ctx, (void)m;
    if (work != 0 || part != 3) return 0;
    t[0] = 1000, t[1] = 500, t[2] = 0;
    return 2;
}

/* Super_set and Super_on with a body part (Sup_no bit 7): the part's place and turn from the host, and
 * the whole body when the host can't say. */
static void test_super_parts(void) {
    const uint8_t code[] = {
        0x2e, 1, 0, 0x32, 0, 0xe8, 0x03, 0, 0, 0, 0,                   /* the player at x 1000 */
        0x2e, 3, 0,                                                    /* enemy 0 on the player's part 3, 100 up */
        0x48, 0, 0x40, 0x83, 0, 0, 100, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x2e, 3, 1,                                                    /* enemy 1 put 100 along x of part 3 */
        0x72, 0, 0x40, 0x83, 100, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x2e, 3, 2,                                                    /* enemy 2 on part 5, which the host can't place */
        0x48, 0, 0x40, 0x85, 0, 0, 100, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    };
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    PeReFlags flags = {0};
    static PeReScdRun run;
    memset(&run, 0, sizeof run);
    const PeReScdHost host = {.part_matrix = stub_part_matrix};
    pe_re_scd_run(room, &flags, &host, &run);
    int x, y, z, rx, ry, rz;
    CHECK(run.looks.super[2] == 0x140 && run.looks.super_part[2] == 0x83 && run.part_frame[2].known);
    CHECK(pe_re_scd_world_rot(&run, 2, &x, &y, &z, &rx, &ry, &rz) && x == 1000 && y == 500 && z == 100 && rx == 0x400);
    CHECK(run.works[3][PE_RE_MEMBER_POS_X] == 1100 && run.works[3][PE_RE_MEMBER_POS_Y] == 500 &&
          run.works[3][PE_RE_MEMBER_POS_Z] == 0);
    CHECK(run.looks.super_part[4] == 0x85 && !run.part_frame[4].known);
    CHECK(pe_re_scd_world(&run, 4, &x, &y, &z, NULL) && x == 1000 && y == 100 && z == 0);   /* the whole body */
    calls_part_matrix = 0;
    pe_re_scd_tick(room, &flags, &host, &run);                         /* asked again each frame */
    CHECK(calls_part_matrix >= 2);
    static PeReScdRun bare;                                            /* no host: the whole body */
    memset(&bare, 0, sizeof bare);
    pe_re_scd_run(room, &flags, NULL, &bare);
    CHECK(pe_re_scd_world(&bare, 2, &x, &y, &z, NULL) && x == 1000 && y == 100 && z == 0);
    CHECK(bare.works[3][PE_RE_MEMBER_POS_X] == 1100 && bare.works[3][PE_RE_MEMBER_POS_Y] == 0);
    static PeReScdRun placed;                                          /* the place alone */
    memset(&placed, 0, sizeof placed);
    const PeReScdHost place_only = {.part_matrix = stub_part_place};
    pe_re_scd_run(room, &flags, &place_only, &placed);
    CHECK(pe_re_scd_world_rot(&placed, 2, &x, &y, &z, &rx, &ry, &rz) && x == 1000 && y == 600 && z == 0 && rx == 0);
    free(room);
    printf("ok: works ride body parts where the host can place them\n");
}

/* SCE1.C Obj_model_set: a second call takes a placed object off, OM_DISABLED_2 in the attribute
 * leaves OM_ENABLED clear, and the record's id, floor, type, offset and box go to the fields. */
static void test_obj_model_set(void) {
    uint8_t code[3 * 0x26];
    memset(code, 0, sizeof code);
    for (int i = 0; i < 3; i++) {
        uint8_t *r = code + i * 0x26;
        r[0] = 0x2d, r[1] = i == 2 ? 1 : 0, r[2] = 7, r[6] = 1, r[8] = 0x34, r[9] = 0x12, r[10] = 0x10;
        r[14] = 100, r[32] = 50, r[36] = 60;
        if (i == 2) r[12] = 0x20;                           /* object 1: OM_DISABLED_2 */
    }
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    PeReFlags flags = {0};
    static PeReScdRun run;
    pe_re_scd_run(room, &flags, NULL, &run);
    const int16_t *a = run.works[18], *b = run.works[19];
    CHECK(a[0] == 0 && a[PE_RE_MEMBER_POS_X] == 100);       /* set twice: off */
    CHECK(b[0] == 0x10 && b[PE_RE_MEMBER_ID] == 7 && b[PE_RE_MEMBER_NFLOOR] == 1 && b[PE_RE_MEMBER_TYPE] == 0x1234);
    CHECK(b[PE_RE2_MEMBER_ATTRIBUTE] == 0x20 && b[PE_RE2_MEMBER_AT_W] == 50 && b[PE_RE2_MEMBER_AT_D] == 60);
    free(room);
    printf("ok: Obj_model_set as SCE1.C\n");
}

/* Scene objects (pe_re_objects.c): RE2's rules pick the placed models, raise Id 2 by 900, take the look
 * from the attribute, name the model, skip an object taken away, and draw a water surface's quads cell
 * by cell; a game with no rules sends nothing. */
static void test_scene_objects(void) {
    int32_t m[3][3];
    pe_re_objects_rotation(0, 1024, 0, m);                  /* a quarter turn about y */
    CHECK(m[0][0] == 0 && m[0][2] == 4096 && m[1][1] == 4096 && m[2][0] == -4096 && m[2][2] == 0);
    pe_re_objects_rotation(0, 0, 0, m);
    CHECK(m[0][0] == 4096 && m[1][1] == 4096 && m[2][2] == 4096 && m[0][1] == 0);

    /* a 2 x 1 surface of quads on 1800 cells, and a triangle that isn't one */
    static PeImpFace quads[2], tris[1];
    memset(quads, 0, sizeof quads), memset(tris, 0, sizeof tris);
    for (int q = 0; q < 2; q++)
        for (int k = 0; k < 4; k++) {
            quads[q].v[k][0] = (int16_t)(q * 1800 + (k & 1) * 1800);
            quads[q].v[k][2] = (int16_t)((k >> 1) * 1800);
        }
    PeImpPart part;
    memset(&part, 0, sizeof part);
    part.quad = quads, part.quads = 2, part.tri = tris, part.tris = 1;
    PeImpModel model;
    memset(&model, 0, sizeof model);
    model.part = &part, model.parts = 1;
    static PeReSurfaceCells cells;
    memset(&cells, 0, sizeof cells);
    CHECK(pe_re_surface_cells(&model, 1800, &cells) == 0);
    CHECK(cells.faces == 3 && cells.cols == 2 && cells.rows == 1);
    CHECK(cells.col[0] == -1 && !cells.quad[0]);           /* the triangle comes first */
    CHECK(pe_re_surface_face(&cells, 0, 0) == 1 && pe_re_surface_face(&cells, 1, 0) == 2);
    CHECK(pe_re_surface_face(&cells, 0, 1) == -1);

    /* objects 0 (Id 2, see-through and unlit), 1 (water), 2 (plain), then 2 taken away */
    uint8_t code[3 * 0x26];
    memset(code, 0, sizeof code);
    for (int i = 0; i < 3; i++) {
        uint8_t *r = code + i * 0x26;
        r[0] = 0x2d, r[1] = (uint8_t)i, r[2] = (uint8_t)(i == 0 ? 2 : i == 1 ? 1 : 7), r[6] = 1;
        r[14] = 100, r[32] = 50, r[36] = 60;
        if (i == 0) r[12] = 0x12;
    }
    PeImpRoomLogic *room = script_room(code, sizeof code);
    CHECK(room);
    if (!room) return;
    static PeReSession s;
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2");
    s.store = "";
    s.stage = 0, s.room = 0x0b;
    PeReFlags flags = {0};
    pe_re_scd_run(room, &flags, NULL, &s.run);
    CHECK(s.run.works[18][0] & 1);
    s.run.works[20][0] = 0;                                 /* object 2 taken away */
    pe_re_objects_reset();
    snprintf(cells.asset, sizeof cells.asset, "re2:object/10b-1");
    pe_re_objects_surface_keep(&cells);
    static PeReObjectFrame f;
    CHECK(s.game && pe_re_objects_build(&s, &f) == 1);
    CHECK(f.count == 2 && f.pieces == 0);
    const PeReSceneObject *a = &f.object[0], *w = &f.object[1];
    CHECK(a->key == 0 && !strcmp(a->asset, "re2:object/10b-0"));
    CHECK(a->pos[0] == 100 && a->pos[1] == -900 && a->light_at[1] == -900);
    CHECK(a->flags == (PE_RE_SOBJ_BLEND | PE_RE_SOBJ_UNLIT) && a->rgb[0] == 128);
    CHECK(w->key == 1 && w->flags == (PE_RE_SOBJ_SURFACE | PE_RE_SOBJ_UNLIT));
    CHECK(pe_re_scene_face_hidden(w, 0) && !pe_re_scene_face_hidden(w, 1) && !pe_re_scene_face_hidden(w, 2));

    /* a colour change: block 3 of 4, from the first quad's row; a texture change: block 5, one on and
     * one down; one from VRAM's corner isn't passed on */
    PeReModelRows rows = {.asset = "re2:object/10b-0", .first_tri = 0, .first_quad = 1};
    pe_re_objects_model_rows_keep(&rows);
    s.run.looks.color_cycle[18] = (PeReColorCycle){.set = 1, .ctr = 0x80, .num = 3, .wait = 1, .frame = 3};
    CHECK(pe_re_objects_build(&s, &f) == 1 && f.count == 2);
    CHECK((a->flags & PE_RE_SOBJ_SWAP_COLOURS) && a->swap_row == 1 && a->swap_block == 3 && a->swap_blocks == 4);
    CHECK(!(a->flags & PE_RE_SOBJ_SWAP_TEXELS));
    s.run.looks.color_cycle[18] = (PeReColorCycle){.set = 1, .ctr = 0x41, .num = 8, .wait = 2, .frame = 5};
    CHECK(pe_re_objects_build(&s, &f) == 1);
    CHECK((a->flags & PE_RE_SOBJ_SWAP_TEXELS) && !(a->flags & PE_RE_SOBJ_SWAP_COLOURS));
    CHECK(a->tex_w == 64 && a->tex_h == 64 && a->tex_du == 64 && a->tex_dv == 64);
    s.run.looks.color_cycle[18] = (PeReColorCycle){.set = 1, .ctr = 0x40, .num = 2, .wait = 1, .frame = 2};
    CHECK(pe_re_objects_build(&s, &f) == 1 && !(a->flags & (PE_RE_SOBJ_SWAP_TEXELS | PE_RE_SOBJ_SWAP_COLOURS)));

    /* the palette starts 2 blocks along its row: block 3 is the row's 2nd, the cycle's 4 blocks its first
     * 2; block 1 is left of the palette, so that frame keeps the model's own colours */
    rows.first_quad_x = 2;
    pe_re_objects_model_rows_keep(&rows);
    s.run.looks.color_cycle[18] = (PeReColorCycle){.set = 1, .ctr = 0x80, .num = 3, .wait = 1, .frame = 3};
    CHECK(pe_re_objects_build(&s, &f) == 1);
    CHECK((a->flags & PE_RE_SOBJ_SWAP_COLOURS) && a->swap_row == 1 && a->swap_block == 1 && a->swap_blocks == 2);
    s.run.looks.color_cycle[18].frame = 1;
    CHECK(pe_re_objects_build(&s, &f) == 1 && !(a->flags & PE_RE_SOBJ_SWAP_COLOURS));

    /* a texture change shows on every model in its run of one picture: object 1's on object 0; then
     * object 2's (taken away, so not drawn) on object 1 once 1 and 2 share the picture instead */
    memset(&s.run.looks.color_cycle[18], 0, sizeof s.run.looks.color_cycle[18]);
    pe_re_objects_picture_keep("re2:object/10b-0", 5);
    pe_re_objects_picture_keep("re2:object/10b-1", 5);
    pe_re_objects_picture_keep("re2:object/10b-2", 6);
    s.run.looks.color_cycle[19] = (PeReColorCycle){.set = 1, .ctr = 0x41, .num = 8, .wait = 2, .frame = 6};
    CHECK(pe_re_objects_build(&s, &f) == 1 && f.count == 2);
    CHECK((a->flags & PE_RE_SOBJ_SWAP_TEXELS) && a->tex_du == 64 && a->tex_dv == 128);
    CHECK((w->flags & PE_RE_SOBJ_SWAP_TEXELS) && w->tex_du == 64 && w->tex_dv == 128);
    memset(&s.run.looks.color_cycle[19], 0, sizeof s.run.looks.color_cycle[19]);
    pe_re_objects_picture_keep("re2:object/10b-1", 6);
    s.run.looks.color_cycle[20] = (PeReColorCycle){.set = 1, .ctr = 0x41, .num = 8, .wait = 2, .frame = 1};
    CHECK(pe_re_objects_build(&s, &f) == 1 && f.count == 2);
    CHECK(!(a->flags & PE_RE_SOBJ_SWAP_TEXELS));
    CHECK((w->flags & PE_RE_SOBJ_SWAP_TEXELS) && w->tex_du == 0 && w->tex_dv == 64);
    memset(&s.run.looks.color_cycle[20], 0, sizeof s.run.looks.color_cycle[20]);

    s.game = pe_re_game_named("re1");
    CHECK(!pe_re_object_rules("re1") && pe_re_object_rules("re2") == &pe_re_objects_re2_rules);
    CHECK(pe_re_objects_build(&s, &f) == 0 && f.count == 0);
    pe_re_objects_reset();
    free(room);
    printf("ok: scene objects by RE2's rules\n");
}

/* RE2's own scheduler and command functions (pe_re_sce.c): a for loop, a gosub, if/else both ways, a
 * while left by break, a switch, Work_copy writing into the next command, and Sleep across a frame. */
typedef struct {
    unsigned count, stage, room;
    uint16_t cue;
} MusicTableWrite;

static int capture_music_table(void *ctx, unsigned stage, unsigned room, uint16_t cue)
{
    if (pe_re2_bgm_room_index(stage, room) < 0) return -1;
    MusicTableWrite *write = ctx;
    *write = (MusicTableWrite){write->count + 1, stage, room, cue};
    return 0;
}

static void test_music_table_script(void)
{
    const uint8_t rdt[] = {
        [8 + 17 * 4] = 100,
        [100] = 4, 0, 6, 0,
        0x01, 0,
        0x57, 0, 0x09, 0x01, 0x1e, 0x07, 0x40, 0x80,
        0x57, 0, 0xff, 0x01, 0xff, 0x00, 0, 0,
        0x01, 0
    };
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(builder);
    if (!builder) return;
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic);
    if (!logic) return;
    PeReFlags flags = {0};
    PeReScdRun run;
    MusicTableWrite write = {0};
    const PeReScdHost host = {.ctx = &write, .set_room_bgm = capture_music_table};
    pe_re_scd_run(logic, &flags, &host, &run);
    pe_re_scd_tick(logic, &flags, &host, &run);
    CHECK(write.count == 1 && write.stage == 0 && write.room == 9 && write.cue == 0x875e);
    CHECK(run.skipped_by_op[0x57] == 1);
    CHECK(pe_re2_bgm_room_index(6, 7) == 141 && pe_re2_bgm_room_index(6, 8) == -1);
    free(logic);
}


static void test_item_get(void) {
    PeReProgress p;
    memset(&p, 0, sizeof p);
    p.slot_width = pe_re_item_rules_re2.slot_width;          /* RE2's two-slot weapons and files */
    CHECK(!pe_re_get(&p, 0x14, 15) && !pe_re_get(&p, 0x14, 15) && p.held == 2);   /* never joins */
    CHECK(p.pocket[1].count == 15 && pe_re_slots_used(&p) == 2);
    CHECK(!pe_re_get(&p, 0x30, 0) && p.held == 3 && !pe_re_has(&p, 0x30) && pe_re_carries(&p, 0x30));
    CHECK(!pe_re_get(&p, 0x0F, 300) && p.pocket[0].item == 0x0F && p.pocket[0].count == 44);   /* a byte */
    CHECK(p.pocket[1].item == 0x14 && pe_re_slots_used(&p) == 5);
    CHECK(!pe_re_get(&p, 0x31, 1) && !pe_re_get(&p, 0x32, 1) && pe_re_slots_used(&p) == 7);
    CHECK(pe_re_get(&p, 0x10, 1) < 0 && !pe_re_get(&p, 0x33, 1) && pe_re_get(&p, 0x34, 1) < 0);   /* full */
    CHECK(pe_re_give(&p, 0x0E, 1) < 0);                     /* a room's pickup counts two for it too */
    CHECK(!pe_re_carries(&p, 0x09));
    p.weapons[3].item = 0x09;
    CHECK(pe_re_carries(&p, 0x09) && !pe_re_carries(&p, 0));
}

/* STATUS.C: the case holds 8 until Item_flg 0x3F (the Side Pack) and 10 after. Every way an item comes in (a
 * room's pickup, a script's grant) asks the session's game for its case size, and the flag rides in the save. */
static int twelve_slots(const PeReProgress *p, unsigned player) { (void)p, (void)player; return 12; }

static void test_side_pack(void) {
    static PeReProgress p;
    memset(&p, 0, sizeof p);
    p.slot_width = pe_re_item_rules_re2.slot_width;
    p.pocket_slots = pe_re_item_rules_re2.pocket_slots;
    CHECK(pe_re_pocket_capacity(&p) == PE_RE2_POCKET_SLOTS);
    for (uint16_t it = 0x30; it < 0x30 + PE_RE2_POCKET_SLOTS; it++) CHECK(!pe_re_give(&p, it, 1));
    CHECK(pe_re_give(&p, 0x40, 1) < 0 && pe_re_get(&p, 0x41, 1) < 0 && p.held == PE_RE2_POCKET_SLOTS);
    pe_re_flag_set(&p.flags, PE_RE_FG_ITEM, PE_RE2_SIDE_PACK_FLAG, 1);   /* the Side Pack chosen */
    CHECK(pe_re_pocket_capacity(&p) == PE_RE2_POCKET_SIDE_PACK);
    CHECK(!pe_re_give(&p, 0x40, 1) && !pe_re_get(&p, 0x41, 1) && p.held == PE_RE2_POCKET_SIDE_PACK);
    CHECK(pe_re_give(&p, 0x42, 1) < 0 && pe_re_get(&p, 0x43, 1) < 0);       /* 10 is full */
    {   /* another game's bigger case goes through the same path */
        static PeReProgress big;
        memset(&big, 0, sizeof big);
        big.pocket_slots = twelve_slots;
        for (uint16_t it = 1; it <= 12; it++) CHECK(!pe_re_get(&big, it, 1));
        CHECK(pe_re_give(&big, 13, 1) < 0 && big.held == 12);
        big.pocket_slots = NULL;                                                 /* no game hook: RE-Play's 8 */
        CHECK(pe_re_pocket_capacity(&big) == PE_RE_POCKET_SLOTS);
    }
    {   /* saved and loaded: the flag and all ten come back */
        static PeReSession s;
        static uint8_t bytes[PE_RE_SAVE_SIZE];
        PeReSaved saved;
        memset(&s, 0, sizeof s);
        s.game = pe_re_game_named("re2");
        s.progress = p;
        pe_re_save_encode(&s, 1, bytes);
        CHECK(!pe_re_save_decode(bytes, &saved) && saved.progress.held == PE_RE2_POCKET_SIDE_PACK);
        CHECK(pe_re_flag(&saved.progress.flags, PE_RE_FG_ITEM, PE_RE2_SIDE_PACK_FLAG));
        saved.progress.pocket_slots = pe_re_item_rules_re2.pocket_slots;     /* what a resume puts back */
        CHECK(pe_re_pocket_capacity(&saved.progress) == PE_RE2_POCKET_SIDE_PACK);
    }
    printf("ok: the Side Pack makes the case 10, any game's case size goes through give and get, and it saves\n");
}

/* SCE1.C Weapon_chg and SCE2.C Sce_Item_cmp: a weapon not carried, or Id 0, leaves Equip_item_no with no
 * pocket slot (0xFF, 0x80), so the count the check reads is 0 until the player picks a weapon. */
static PeImpRoomLogic *weapon_room(void) {
    static uint8_t rdt[300];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 17 * 4] = 100;
    int at = 104;
    const uint8_t seven[] = { 0x81, 0, 7 }, none[] = { 0x81, 0, 0 };
    const uint8_t chg_held[] = { 0x5A, 0x07 }, chg_gone[] = { 0x5A, 0x09 }, chg_off[] = { 0x5A, 0 };
    const uint8_t frame[] = { 0x09, 0x0A, 1, 0 };                  /* a frame on: the session's host */
    memcpy(rdt + at, frame, 4), at += 4;
    memcpy(rdt + at, chg_held, 2), at += 2;
    put_if(rdt, &at, seven, 3, 0x50);
    memcpy(rdt + at, chg_gone, 2), at += 2;
    put_if(rdt, &at, none, 3, 0x51);
    memcpy(rdt + at, chg_held, 2), at += 2;
    put_if(rdt, &at, seven, 3, 0x52);
    memcpy(rdt + at, chg_off, 2), at += 2;
    put_if(rdt, &at, none, 3, 0x53);
    rdt[at++] = 0x01, rdt[at++] = 0;
    rdt[100] = 4, rdt[102] = (uint8_t)(at - 100);
    rdt[at++] = 0x01, rdt[at++] = 0;
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    if (!builder) return NULL;
    if (pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, (uint32_t)at)) return NULL;
    return pe_imp_logic_finish(builder);
}

static void test_weapon_chg_slot(void) {
    PeImpRoomLogic *room = weapon_room();
    CHECK(room);
    if (!room) return;
    static PeReSession s;
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2");
    s.logic = room;
    s.progress.weapons[0].item = 0x07, s.progress.weapons[0].loaded = 7;
    pe_re_scd_run(room, &s.progress.flags, NULL, &s.run);
    for (int i = 0; i < 4; i++) pe_re_session_tick(&s);
    for (unsigned f = 0x50; f <= 0x53; f++) CHECK(pe_re_flag(&s.progress.flags, 4, f));
    CHECK(!s.progress.equipped_weapon && s.unheld_over == 1);
    free(room);
    printf("ok: Weapon_chg to a weapon not carried leaves Sce_Item_cmp counting 0\n");
}

/* DOOR.C DoorSort's attr2 0x2000: each triangle squeezes its corners' z by Sce_work[0] / 256 in place,
 * so a shared corner is squeezed once for every triangle it is in, and again the next frame. */
/* SND.C Snd_se_stad keys each tone at its lowest note with its own fine tune, at its VAB volume */
static void test_se_tones(void) {
    static uint8_t vh[0x820 + 2 * 512];
    memset(vh, 0, sizeof vh);
    memcpy(vh, "pBAV", 4);
    vh[22] = 9;                                            /* 9 waves */
    uint8_t *t = vh + 0x820 + 1 * 512 + 2 * 32;            /* program 1, tone 2 */
    t[2] = 100, t[4] = 60, t[5] = 7, t[6] = 55, t[22] = 4;
    t += 32;                                               /* tone 3: the extra tone */
    t[2] = 0x7F, t[4] = 60, t[5] = 0, t[6] = 72, t[22] = 5;
    const uint8_t edt[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x01, 0x20, 0x20};   /* se 1: program 1, tone 2, one extra */
    PeReSeTone tones[8];
    CHECK(pe_re_se_tones(edt, sizeof edt, 0, vh, sizeof vh, tones) == 0);
    CHECK(pe_re_se_tones(edt, sizeof edt, 1, vh, sizeof vh, tones) == 2);
    CHECK(tones[0].wave == 4 && tones[0].vol == 100 && tones[0].semis == -5);
    CHECK(tones[1].wave == 5 && tones[1].vol == 127 && tones[1].semis == 12);
    uint8_t waves[8];
    CHECK(pe_re_se_waves(edt, sizeof edt, 1, vh, sizeof vh, waves) == 2 && waves[0] == 4 && waves[1] == 5);
    printf("ok: SE tones keep their volume and note\n");
}

static void test_sound_3d(void) {
    /* Tables found in the game's program by length, sum and hash, never copied in */
    static uint8_t exe[1000];
    for (unsigned i = 0; i < sizeof exe; i++) exe[i] = (uint8_t)(i * 37 + 11);
    uint8_t want[32];
    for (unsigned i = 0; i < sizeof want; i++) want[i] = (uint8_t)(200 - i * 3);
    memcpy(exe + 333, want, sizeof want);
    uint32_t sum = 0;
    for (unsigned i = 0; i < sizeof want; i++) sum += want[i];
    memcpy(exe + 100, want, sizeof want);                 /* a decoy: same sum, other bytes */
    exe[100] += 1, exe[101] -= 1;
    CHECK(pe_re2_find_table(exe, sizeof exe, sizeof want, sum, pe_re2_fnv64(want, sizeof want)) == 333);
    CHECK(pe_re2_find_table(exe, sizeof exe, sizeof want, sum + 1, pe_re2_fnv64(want, sizeof want)) < 0);

    /* Direction_ck: straight along an axis, a corner, and the slope cut towards zero */
    CHECK(pe_re_scd_direction(0, 0, 0, 5) == 0xC00 && pe_re_scd_direction(0, 0, 0, -5) == 0x400);
    CHECK(pe_re_scd_direction(0, 0, 10, 0) == 0 && pe_re_scd_direction(0, 0, -10, 0) == 0x800);
    CHECK(pe_re_scd_direction(0, 0, 10, 10) == 0xE00);
    CHECK(pe_re_scd_direction(0, 0, 3, 1) == 0x1000 - 210 && pe_re_scd_direction(0, 0, -3, -1) == 0x800 - 210);

    /* Snd_se_3D on made-up tables: one side drops by the angle, both by the distance */
    PeReExeTables t;
    memset(&t, 0, sizeof t);
    for (unsigned i = 0; i < sizeof t.lrvt; i++) t.lrvt[i] = (uint8_t)(i / 2);
    t.panvt[4] = 5;
    t.have_sound = 1;
    const int32_t eye[3] = {0, 0, 0}, ahead[3] = {0, 0, 1000};
    const int32_t side_a[3] = {1000, 0, 0}, side_b[3] = {-1000, 0, 0};
    uint8_t l, r;
    pe_re_scd_sound_3d(&t, NULL, eye, ahead, ahead, 1, &l, &r);
    CHECK(l == 122 && r == 122);
    pe_re_scd_sound_3d(&t, NULL, eye, ahead, side_a, 1, &l, &r);
    CHECK(l == 59 && r == 122);
    pe_re_scd_sound_3d(&t, NULL, eye, ahead, side_b, 1, &l, &r);
    CHECK(l == 122 && r == 59);
    pe_re_scd_sound_3d(NULL, NULL, eye, ahead, side_a, 1, &l, &r);
    CHECK(l == 127 && r == 127);

    /* a sound wall (0x8400) between the camera and above the sound: both sides at 65% unless flag 2 */
    static PeRe2RoomCollision room;
    memset(&room, 0, sizeof room);
    room.count = 1;
    room.entries[0] = (PeRe2Collider){.x0 = -500, .z0 = -100, .x1 = 500, .z1 = 100, .shape = 0,
                                      .type = 1 << 6, .floors = 1, .id = 0x8400};
    const int32_t high_eye[3] = {0, -1000, -1000};
    pe_re_scd_sound_3d(&t, &room, high_eye, ahead, ahead, 1, &l, &r);
    CHECK(l == 82 && r == 82);
    pe_re_scd_sound_3d(&t, &room, high_eye, ahead, ahead, 2, &l, &r);
    CHECK(l == 127 && r == 127);
    printf("ok: placed sounds follow the camera, distance and walls\n");
}

/* With the disc: Capcom's sound and water tables found in its program by their fingerprints */


int main(void) {
    test_map_flg_and_first_visit();
    test_player_condition();
    test_calc_shifts();
    test_member_fields();
    test_aot_sets();
    test_aot_on_now();
    test_aot_on_door_stops();
    test_aot_on_door_then_message();
    test_script_door_changes_room();
    test_cut_replace_timing();
    test_item_models();
    test_obj_model_parent();
    test_super_parts();
    test_obj_model_set();
    test_scene_objects();
    test_music_table_script();
    test_item_get();
    test_side_pack();
    test_weapon_chg_slot();
    test_se_tones();
    test_sound_3d();
    if (s_fail) return 1;
    puts("re-session-objects: ok");
    return 0;
}
