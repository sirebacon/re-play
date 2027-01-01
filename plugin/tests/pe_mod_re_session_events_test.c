/* Standalone session event, condition, fade/shake, computer, question, and poison unit tests. */
#include "pe_mod_re_session_test_helpers.h"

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
        if (kind == 0x24) {   /* blind: it walks about until it hears her (Em22_mv00) */
            CHECK(pe_re_session_chase(&s, &room, &enemy, 1, -2400, 0, 0) == 1 && !s.run.em_alerted[0]);
            enemy = (PeReEnemyPlacement){.kind = kind};
            s.run.em_alerted[0] = 1;
        } else CHECK(!pe_re_session_chase(&s, &room, &enemy, 1, -2400, 0, 0));
        if (kind != 0x24) CHECK(!pe_re_session_chase(&s, &room, &enemy, 1, 2400, 0, 1));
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

/* PLAN 37: a licker on the floor that hears her steps rears and listens (EM22.C Em22_mv0e, its move 4 twice through). If she
 * stands still it settles (Em22_mv04, move 5) and creeps again (move 3); if she walks on, from its 11th frame listening
 * (Em22_search_lv1, and EM24.C Em24_search_lv1 the same) it goes for her. */
static void test_licker_listens(void) {
    static PeReSession s;
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2");
    s.room = 1;
    const PeRe2RoomCollision room = {0};
    int16_t *work = s.run.works[2];
    work[0] = 1, work[PE_RE_MEMBER_ID] = 0x24;
    PeReEnemyPlacement enemy = {.kind = 0x24};
    const PeReEnemyRoutine *r = &s.run.em_routine[0];
    double x = -2400;
    CHECK(pe_re_session_chase(&s, &room, &enemy, 1, x, 0, 0) == 1 && r->move == 3);
    CHECK(pe_re_session_chase(&s, &room, &enemy, 1, x += 50, 0, 0) == 1 && r->move == 4 && !s.run.em_alerted[0]);
    int ticks = 0;
    while (r->move == 4 && ticks < 200) { CHECK(pe_re_session_chase(&s, &room, &enemy, 1, x, 0, 0) == 1); ticks++; }
    CHECK(r->move == 5 && !s.run.em_alerted[0] && ticks > 30);
    while (r->move == 5 && ticks < 400) { CHECK(pe_re_session_chase(&s, &room, &enemy, 1, x, 0, 0) == 1); ticks++; }
    CHECK(r->move == 3 && !s.run.em_alerted[0]);
    /* she walks again, nearer than 3000: it rears and, as she goes on walking, goes for her on its 11th frame */
    CHECK(pe_re_session_chase(&s, &room, &enemy, 1, x += 50, 0, 0) == 1 && r->move == 4);
    for (int frame = 2; frame <= 10; frame++) CHECK(pe_re_session_chase(&s, &room, &enemy, 1, x += 50, 0, 0) == 1 && !s.run.em_alerted[0]);
    pe_re_session_chase(&s, &room, &enemy, 1, x += 50, 0, 0);
    CHECK(s.run.em_alerted[0]);
    printf("ok: a licker rears and listens before it goes for her (Em22_search_lv1)\n");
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
    /* a flash (0) lights the foreground and the actors with the picture; only 3 stays behind them */
    CHECK(pe_re_scd_fade_over(0) && pe_re_scd_fade_over(1) && pe_re_scd_fade_over(2) && !pe_re_scd_fade_over(3));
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
 * damage zone hurts her once, pushes her 200 away from its middle and plays the hit its kind names (her own
 * move 5 for kinds 0 and 1, pl_dm00), and not again until her hit is over and one more frame has passed. Left
 * with no life she plays her own death (move 2), the pad shakes as pl_die00's, and then the session says she
 * is dead. Every kind the game has is handled. */
static int s_hurt_amount, s_hurt_kind, s_hurt_heading, s_hurt_calls, s_zone_lost, s_life_left;
static int fake_zone_hurt(int amount, int kind, int heading) {
    s_hurt_amount = amount, s_hurt_kind = kind, s_hurt_heading = heading, s_hurt_calls++;
    return s_life_left;
}
static void fake_lose_life(void) { s_zone_lost++; }
static int fake_move_length(void *ctx, const char *asset, unsigned move) {
    (void)ctx;
    if (strcmp(asset, "re2:player/pl00/moves")) return 0;
    return move == 5 ? 20 : move == 3 || move == 4 ? 12 : move == 2 ? 40 : 0;
}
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

    s.zone_hurt = fake_zone_hurt, s.hit_length = fake_move_length, s_life_left = 500;
    pe_re_session_step(&s, NULL, 2500, 100, 0, why, sizeof why);     /* below its middle: pushed toward -z */
    CHECK(s_hurt_calls == 1 && s_hurt_amount == 5 && s_hurt_kind == 1 && s_hurt_heading == 0 && s.zone_hurts == 1);
    CHECK(fabs(s.x - 2500) < 0.01 && fabs(s.z - -100) < 0.01 && s.moved);   /* Spd_x 200, once */
    CHECK(s.run.looks.vib[0][0].on && s.run.looks.vib[1][0].on && s.run.looks.vib[1][0].pow == 0x96 &&
          s.run.looks.vib[1][0].time == 10);                    /* the pad shakes as in RE2 */
    char asset[PE_IMP_ID_MAX];
    unsigned move = 0, frame = 9;
    int loop = 1;
    CHECK(pe_re_session_hit_clip(&s, asset, sizeof asset, &move, &frame, &loop) && move == 5 && frame == 0 && !loop &&
          !strcmp(asset, "re2:player/pl00/moves"));
    CHECK(s.hurt_left == 20 && pe_re_session_controls_locked(&s) && !pe_re_session_dying(&s));
    pe_re_session_step(&s, NULL, 2500, 100, 0, why, sizeof why);
    CHECK(pe_re_session_hit_clip(&s, asset, sizeof asset, &move, &frame, &loop) && move == 5 && frame == 1);
    for (int f = 0; f < 19; f++) pe_re_session_step(&s, NULL, 2500, 100, 0, why, sizeof why);
    CHECK(s_hurt_calls == 1 && !pe_re_session_hit_clip(&s, asset, sizeof asset, &move, &frame, &loop) &&
          !pe_re_session_controls_locked(&s));                  /* her 5 played out, then one frame passes */
    pe_re_session_step(&s, NULL, 2900, 500, 0, why, sizeof why);  /* right of its middle: pushed toward +x */
    CHECK(s_hurt_calls == 2 && s_hurt_heading == 3072 && fabs(s.x - 3100) < 0.01);

    /* pushed aside (pl_dm01): her own 3 slides 200 back, 4 200 ahead, while RE2 blends into it */
    PeRePlayerState st = {sizeof st, PE_RE_PLAYER_STRUCK, -1, 0, 0, PE_RE_BLOW_ZONE + 2, 0, 1000, 0, 0};
    PeRePlayerClip clip;
    CHECK(pe_re_player_reaction("re2", &st, NULL, 0, fake_move_length, NULL, &clip) && clip.move == 3 && clip.slide == -200);
    st.frames = 3;
    CHECK(pe_re_player_reaction("re2", &st, NULL, 0, fake_move_length, NULL, &clip) && clip.move == 3 && clip.slide == 0);
    st.blow = PE_RE_BLOW_ZONE + 3, st.frames = 0;
    CHECK(pe_re_player_reaction("re2", &st, NULL, 0, fake_move_length, NULL, &clip) && clip.move == 4 && clip.slide == 200);
    st.blow = PE_RE_BLOW_ZONE + 4;                                  /* (pl_dm02 isn't carried) */
    CHECK(!pe_re_player_reaction("re2", &st, NULL, 0, fake_move_length, NULL, &clip));

    memset(&s.hit, 0, sizeof s.hit);
    s.zone_hurt = NULL, s.hit_length = NULL, s.lose_life = fake_lose_life, s.hurt_left = 0, s.hurt_skip = 0, s_zone_lost = 0;
    pe_re_session_step(&s, NULL, 2500, 900, 0, why, sizeof why);  /* no host hit and no clips: the life, the usual hurt */
    CHECK(s_zone_lost == 5 && s.hurt_left == 30 && s.zone_hurts == 3 && s_hurt_calls == 2);
    s.hurt_left = 0, s.hurt_skip = 0, s_zone_lost = 0, *pe_re_assist_level() = PE_RE_ASSIST_EASIER;
    pe_re_session_step(&s, NULL, 2500, 900, 0, why, sizeof why);  /* Assist: her share of it */
    CHECK(s_zone_lost == pe_re_assist_hurt(5) && s_zone_lost < 5);
    *pe_re_assist_level() = PE_RE_ASSIST_OFF;

    /* the last of her life: no push, her own death, its pad shakes, then she is dead */
    memset(&s.hit, 0, sizeof s.hit), memset(&s.run.looks.vib, 0, sizeof s.run.looks.vib);
    s.zone_hurt = fake_zone_hurt, s.hit_length = fake_move_length, s.hurt_left = 0, s.hurt_skip = 0, s_life_left = 0;
    s.moved = 0;
    pe_re_session_step(&s, NULL, 2500, 900, 0, why, sizeof why);
    CHECK(s_hurt_calls == 3 && pe_re_session_dying(&s) && !pe_re_session_dead(&s) && fabs(s.z - 900) < 0.01);
    CHECK(pe_re_session_hit_clip(&s, asset, sizeof asset, &move, &frame, &loop) && move == 2 && frame == 0);
    CHECK(s.run.looks.vib[1][0].on && s.run.looks.vib[1][0].pow == 200 && s.run.looks.vib[1][0].time == 8);
    for (int f = 0; f < 40; f++) pe_re_session_step(&s, NULL, 2500, 900, 0, why, sizeof why);
    CHECK(pe_re_session_dead(&s) && s_hurt_calls == 3);         /* no more hurts while she dies */
    CHECK(pe_re_session_hit_clip(&s, asset, sizeof asset, &move, &frame, &loop) && move == 2 && frame == 39);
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


static int s_bgm_unlock_hits;
static int bgm_unlock_rec(void *ctx, unsigned stage, unsigned room, uint16_t cue) {
    (void)ctx, (void)stage, (void)room;
    CHECK(cue == 0xFF34);
    s_bgm_unlock_hits++;
    return 0;
}

static void test_bgm_unlock_ck(void) {
    /* DOOR.C Bgm_unlock_ck: triggers once 7+ of Item_flg 0xF8..0xFF are set, sets Common_flg 0xFC,
     * and applies 0xFF34 to the exact 52 stage 1-3 rooms once (never twice). */
    const PeReGamePack *pack = pe_re_game_pack("re2");
    CHECK(pack && pack->music && pack->music->on_room_enter);
    if (!pack || !pack->music || !pack->music->on_room_enter) return;
    PeReFlags flags = {0};
    s_bgm_unlock_hits = 0;
    for (unsigned b = 0xF8; b < 0xFE; b++) pe_re_flag_set(&flags, PE_RE_FG_ITEM, b, 1); /* 6 bits: not yet */
    pack->music->on_room_enter(&flags, bgm_unlock_rec, NULL);
    CHECK(s_bgm_unlock_hits == 0 && !pe_re_flag(&flags, PE_RE2_FLAG_COMMON, 0xFC));
    pe_re_flag_set(&flags, PE_RE_FG_ITEM, 0xFE, 1); /* 7th bit: triggers */
    pack->music->on_room_enter(&flags, bgm_unlock_rec, NULL);
    CHECK(pe_re_flag(&flags, PE_RE2_FLAG_COMMON, 0xFC) && s_bgm_unlock_hits == 52);
    /* Second call is a no-op once Common_flg 0xFC is set */
    pack->music->on_room_enter(&flags, bgm_unlock_rec, NULL);
    CHECK(s_bgm_unlock_hits == 52);
    printf("ok: DOOR.C Bgm_unlock_ck progression BGM shift\n");
}

int main(void) {
    test_g_arm_trip();
    test_ground_enemy_variants();
    test_licker_listens();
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
    test_bgm_unlock_ck();
    if (s_fail) return 1;
    puts("re-session-events: ok");
    return 0;
}
