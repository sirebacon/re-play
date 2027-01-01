/* Synthetic room-builder, door, pickup, ammo-routing, and session state unit tests (no disc required). */
#include "pe_mod_re_session_test_helpers.h"

static const char *s_store = "pe-re-session-synth-test/store";

static unsigned routed_rounds;
static unsigned weapon_grants;
static int weapon_bag_full;

static int route_test_weapon(const char *game, uint16_t item, unsigned count) {
    if (strcmp(game, "re2") || item != 0x07) return 0;
    if (count != 5 || weapon_bag_full) return -1;
    weapon_grants++;
    return 1;
}

static int route_test_pickup(const char *game, uint16_t item, unsigned count) {
    if (strcmp(game, "re2") || item != 0x14) return 0;
    if (count > 999 - routed_rounds) return -1;
    routed_rounds += count;
    return 1;
}

/* A host's ammo route as the PE1 host's: the preset's carry cap (pe_re_ammo_fits) before PE's 999. */
static int capped_rounds;
static int route_test_capped(const char *game, uint16_t item, unsigned count) {
    if (item != 0x14) return 0;
    if (!pe_re_ammo_fits(game, item, capped_rounds, count)) return PE_RE_ROUTE_CAPPED;
    capped_rounds += (int)count;
    return 1;
}

/* Pocket ammo moves into the reserve whole, when it fits; other items stay. */
/* Sce_Item_get as STATUS.C Set_item: its own slot every time, the count as given, a two-slot weapon
 * first; Keep_Item_ck finds a slot whatever its count, or an RE gun the host carries */

int main(void) {
    pe_imp_world_types_register();
    char why[200] = "";

    {   /* Story triggers depend on the room's live work fields, including the train's parked flag. */
        PeReSession boss = {.game = pe_re_game_named("re2"), .stage = 4, .room = 9};
        int16_t *work = boss.run.works[2];
        work[0] = 1;
        work[PE_RE_MEMBER_ID] = 0x31;
        work[PE_RE_MEMBER_SCE_FREE0] = 1;
        CHECK(pe_re_session_ready_boss(&boss) == -1);
        work[PE_RE_MEMBER_SCE_FREE0] = 3;
        CHECK(pe_re_session_ready_boss(&boss) == -1);
        work[PE_RE_MEMBER_SCE_FREE0] = 4;
        CHECK(pe_re_session_ready_boss(&boss) == 0);
        work[PE_RE_MEMBER_ID] = 0x33;
        work[PE_RE_MEMBER_SCE_FREE0] = 3;
        CHECK(pe_re_session_ready_boss(&boss) == -1);
        work[PE_RE_MEMBER_SCE_FREE1] = 1;
        CHECK(pe_re_session_ready_boss(&boss) == 0);
        boss.stage = 5; boss.room = 0x17;
        work[PE_RE_MEMBER_ID] = 0x34;
        work[PE_RE_MEMBER_SCE_FREE0] = 0;
        CHECK(pe_re_session_ready_boss(&boss) == -1);
        boss.run.em_ready[0] = 1;
        CHECK(pe_re_session_ready_boss(&boss) == 0);
        CHECK(!pe_re_session_beaten(&boss, 0, 0xff) && pe_re_session_ready_boss(&boss) == -1);
        boss.stage = 6; boss.room = 4;
        boss.run.em_dead[0] = 0;
        work[PE_RE_MEMBER_ID] = 0x36;
        work[PE_RE_MEMBER_SCE_FREE0] = 1;
        work[PE_RE_MEMBER_TYPE] = (int16_t)0x8000;
        CHECK(pe_re_session_ready_boss(&boss) == -1);
        work[PE_RE_MEMBER_TYPE] = 0;
        CHECK(pe_re_session_ready_boss(&boss) == 0);
    }

    /* A script can replace or move a placement without changing the list length. */
    {
        const PeReEnemyPlacement original[] = {{.slot = 1, .kind = 3, .killed_flag = 8, .x = 20}};
        PeReEnemyPlacement updated[] = {original[0]};
        CHECK(pe_re_enemy_lists_equal(original, updated, 1));
        updated[0].x = 21;
        CHECK(!pe_re_enemy_lists_equal(original, updated, 1));
        updated[0] = original[0];
        updated[0].kind = 4;
        CHECK(!pe_re_enemy_lists_equal(original, updated, 1));
        CHECK(pe_re_enemy_lists_equal(original, updated, 0));
    }

    /* zones: a square and a slanted four-corner zone */
    int16_t x[4], z[4];
    rect(x, z, 0, 0, 1000, 1000);
    CHECK(pe_re_in_quad(x, z, 500, 500) && !pe_re_in_quad(x, z, 1500, 500) && !pe_re_in_quad(x, z, 500, -1));
    const int16_t sx[4] = {0, 1000, 1500, 500}, sz[4] = {0, 0, 1000, 1000};
    CHECK(pe_re_in_quad(sx, sz, 1200, 800) && !pe_re_in_quad(sx, sz, 100, 800));

    /* the game's zone check (pe_re_zone.h) on made-up zones */
    {
        double fx, fz;
        pe_re_front(0, 0, 0, &fx, &fz);
        CHECK(fx > -1 && fx < 1 && fz > -621 && fz < -619);    /* facing 0: -z */
        pe_re_front(0, 0, 1024, &fx, &fz);
        CHECK(fx > -621 && fx < -619 && fz > -1 && fz < 1);    /* 1024: -x */
        CHECK(pe_re_scd_keys(0x0040) == (1u << 6 | 1u << 7 | 1u << 12));   /* Cross */
        CHECK(pe_re_scd_keys(0x1000) == (1u << 0 | 1u << 4) && pe_re_scd_keys(0x0020) == 1u << 14);
        PeImpTrigger tz[4];
        memset(tz, 0, sizeof tz);
        tz[0].zone.id = 3, tz[0].zone.sce = PE_RE_ZONE_MESSAGE, tz[0].zone.sat = 0x31;      /* examine, in front */
        rect(tz[0].zone.x, tz[0].zone.z, 0, 0, 1000, 1000);
        tz[0].data[0] = 7;
        tz[1].zone.id = 1, tz[1].zone.sce = PE_RE_ZONE_NOTHING, tz[1].zone.sat = 0x31;      /* kind 0: only F_atari */
        rect(tz[1].zone.x, tz[1].zone.z, 0, 0, 1000, 1000);
        tz[2].zone.id = 4, tz[2].zone.sce = PE_RE_ZONE_EVENT, tz[2].zone.sat = 0x41;        /* walk-in, underfoot */
        rect(tz[2].zone.x, tz[2].zone.z, 0, 1000, 1000, 2000);
        tz[2].data[0] = 10, tz[2].data[3] = 2;
        tz[3].zone.id = 5, tz[3].zone.sce = PE_RE_ZONE_FLAG, tz[3].zone.sat = 0x41, tz[3].zone.floor = 1;   /* upstairs */
        rect(tz[3].zone.x, tz[3].zone.z, 0, 1000, 1000, 2000);
        PeImpLogicBuilder *zb = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
        CHECK(zb && !pe_imp_logic_add_trigger(zb, tz, 4));
        PeImpRoomLogic *zl = pe_imp_logic_finish(zb);
        CHECK(zl != NULL);
        if (zl) {
            PeReProgress zp;
            PeReZoneHit hit[4];
            memset(&zp, 0, sizeof zp);
            int16_t *w = zp.flags.work;
            w[0] = w[1] = -1;
            /* standing in it facing away: the front point is outside; facing it from 620 off: a hit */
            CHECK(pe_re_zone_check(zl, NULL, &zp, 500, 500, 2048, 0, 1, w, hit, 1) == 0 && w[0] == -1);
            CHECK(pe_re_zone_check(zl, NULL, &zp, 500, 1100, 0, 0, 1, w, hit, 1) == 1 && hit[0].id == 3 &&
                  hit[0].data[0] == 7 && w[0] == 3);           /* zone 1 (kind 0) hit first, looked past */
            CHECK(pe_re_zone_check(zl, NULL, &zp, 500, 1100, 0, 0, 0, w, hit, 4) == 1 && hit[0].id == 4 && w[1] == 4);
            CHECK(pe_re_zone_check(zl, NULL, &zp, 500, 1500, 0, 1, 0, w, hit, 4) == 1 && hit[0].id == 5);   /* floor 1 */
            CHECK(pe_re_zone_check(zl, NULL, &zp, 500, 5000, 0, 0, 0, w, hit, 4) == 0);
            /* Examine nearby (pe_re_zone_examine): straight ahead it is the game's own check; turned tries only
             * add to it, and say which way she now faces. */
            {
                int to = -1;
                w[0] = w[1] = -1;
                CHECK(pe_re_zone_examine(zl, NULL, &zp, 500, 1300, 0, 0, 1, w, hit, &to) == 1 && hit[0].id == 3 &&
                      to == 0 && w[0] == 3);                     /* facing it: no turn */
                w[0] = w[1] = -1;                                /* too far to the side even turned 45 degrees */
                CHECK(pe_re_zone_examine(zl, NULL, &zp, 1500, 1300, 512, 0, 1, w, hit, &to) == 0 && to == 512 &&
                      w[0] == -1);
                int found = 0;                                   /* beside its corner, every way she can face */
                for (int f = 0; f < 4096; f += 128) {
                    const int straight = pe_re_zone_check(zl, NULL, &zp, 1100, 1300, f, 0, 1, NULL, hit, 1);
                    w[0] = w[1] = -1;
                    CHECK(pe_re_zone_examine(zl, NULL, &zp, 1100, 1300, f, 0, 0, w, hit, &to) == straight && to == f);
                    w[0] = w[1] = -1;
                    const int near = pe_re_zone_examine(zl, NULL, &zp, 1100, 1300, f, 0, 1, w, hit, &to);
                    CHECK(near >= straight);                      /* never finds less than the game */
                    if (!near) CHECK(to == f && w[0] == -1);      /* a miss changes nothing */
                    if (near && !straight) {
                        const int d = ((to - f + 2048) & 4095) - 2048;
                        double fx, fz;
                        pe_re_front(1100, 1300, to, &fx, &fz);
                        CHECK((d == 256 || d == -256 || d == 512 || d == -512) && hit[0].id == 3 && w[0] == 3 &&
                              fx >= 0 && fx <= 1000 && fz >= 0 && fz <= 1000);   /* turned to face it */
                        found++;
                    }
                }
                CHECK(found > 0);
            }
            free(zl);
        }
    }
    {   /* Water_ck: a water zone's surface y wherever it lies, whatever its floor and check bits */
        PeImpTrigger wz[2];
        memset(wz, 0, sizeof wz);
        wz[0].zone.id = 2, wz[0].zone.sce = PE_RE_ZONE_WATER, wz[0].zone.sat = 0x41, wz[0].zone.floor = 3;
        rect(wz[0].zone.x, wz[0].zone.z, 0, 0, 1000, 1000);
        wz[0].data[0] = (uint8_t)(-600 & 0xFF), wz[0].data[1] = (uint8_t)((-600 >> 8) & 0xFF);   /* -600 */
        wz[1].zone.id = 6, wz[1].zone.sce = PE_RE_ZONE_MESSAGE, wz[1].zone.sat = 0x41;
        rect(wz[1].zone.x, wz[1].zone.z, 2000, 0, 3000, 1000);
        wz[1].data[0] = 9;
        PeImpLogicBuilder *wb = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
        CHECK(wb && !pe_imp_logic_add_trigger(wb, wz, 2));
        PeImpRoomLogic *wl = pe_imp_logic_finish(wb);
        CHECK(wl != NULL);
        if (wl) {
            CHECK(pe_re_zone_water(wl, NULL, 500, 500) == -600);
            CHECK(pe_re_zone_water(wl, NULL, 2500, 500) == 0);     /* a message zone isn't water */
            CHECK(pe_re_zone_water(wl, NULL, 500, 1500) == 0);
            CHECK(pe_re_zone_water(NULL, NULL, 500, 500) == 0);
            free(wl);
        }
    }

    /* the pocket (eight slots), losing items, the item box, using an item */
    {
        static PeReProgress ip;
        memset(&ip, 0, sizeof ip);
        for (uint16_t it = 1; it <= PE_RE_POCKET_SLOTS; it++) CHECK(!pe_re_give(&ip, it, 1));
        CHECK(pe_re_give(&ip, 99, 1) < 0 && !pe_re_give(&ip, 3, 5) && ip.held == PE_RE_POCKET_SLOTS);   /* full; stacks */
        CHECK(!pe_re_lose(&ip, 3, 2) && pe_re_has(&ip, 3) && ip.pocket[2].count == 4);
        CHECK(!pe_re_lose(&ip, 3, 0) && !pe_re_has(&ip, 3) && ip.held == 7 && ip.pocket[2].item == 4);   /* moved up */
        CHECK(pe_re_lose(&ip, 3, 0) < 0);
        {   /* Sce_Item_lost2 on a UCHAR: taking 3 of 2 leaves 255, and the slot stays */
            PeReProgress w = {0};
            w.pocket[0] = (PeReHeld){.item = 7, .count = 2}, w.held = 1;
            CHECK(!pe_re_lose(&w, 7, 3) && w.held == 1 && w.pocket[0].count == 255);
            CHECK(!pe_re_lose(&w, 7, 255) && w.held == 0);
        }
        CHECK(!pe_re_box_put(&ip, 0) && ip.boxed == 1 && ip.box[0].item == 1 && !pe_re_has(&ip, 1) && ip.held == 6);
        CHECK(!pe_re_give(&ip, 1, 2) && !pe_re_box_put(&ip, ip.held - 1) && ip.boxed == 1 && ip.box[0].count == 3);
        CHECK(!pe_re_box_take(&ip, 0) && ip.boxed == 0 && pe_re_has(&ip, 1) && pe_re_box_take(&ip, 0) < 0);
        while (ip.held < PE_RE_POCKET_SLOTS) pe_re_give(&ip, (uint16_t)(50 + ip.held), 1);
        ip.box[0].item = 77, ip.box[0].count = 1, ip.boxed = 1;
        CHECK(pe_re_box_take(&ip, 0) < 0 && ip.boxed == 1);   /* pocket full: stays in the box */
        static PeReSession us;
        memset(&us, 0, sizeof us);
        us.game = pe_re_game_named("re2");
        pe_re_give(&us.progress, 0x40, 1);
        us.progress.flags.work[PE_RE_WORK_USE_ID] = -1;
        CHECK(pe_re_session_use(&us, 0x40) == PE_RE_SAID && strstr(us.said, "can't use") &&
              us.progress.flags.work[PE_RE_WORK_USE_ID] == -1);
        pe_re_flag_set(&us.progress.flags, PE_RE_FG_USE, 0x40, 1);
        CHECK(pe_re_session_use(&us, 0x40) == PE_RE_STAY && us.progress.flags.work[PE_RE_WORK_USE_ID] == 0x40);
        CHECK(pe_re_session_use(&us, 0x41) == PE_RE_STAY && us.uses == 1);   /* not held: nothing */
    }

    /* a made-up room: camera 0 -> 1 past x 2000, back past x 1800; a door at the far end */
    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    PeImpCameraZone cz[4];                  /* as RE2 stores them: each camera's own area first */
    memset(cz, 0, sizeof cz);
    for (int i = 0; i < 4; i++) cz[i].flag = 0xff01;  /* enabled on every floor */
    cz[0].from = 0, cz[0].to = 0, rect(cz[0].x, cz[0].z, 0, 0, 2100, 1000);
    cz[1].from = 0, cz[1].to = 1, rect(cz[1].x, cz[1].z, 2000, 0, 4000, 1000);
    cz[2].from = 1, cz[2].to = 0, rect(cz[2].x, cz[2].z, 0, 0, 4000, 1000);   /* camera 1's area, not a switch */
    cz[3].from = 1, cz[3].to = 0, rect(cz[3].x, cz[3].z, 0, 0, 1800, 1000);
    PeImpDoor door;
    memset(&door, 0, sizeof door);
    rect(door.zone.x, door.zone.z, 3800, 0, 4000, 1000);
    door.stage = 14, door.room = 0xEE, door.camera = 2, door.next_x = 100, door.next_z = 200, door.next_dir = 1024;
    CHECK(b && !pe_imp_logic_add_camera_zone(b, cz, 4) && !pe_imp_logic_add_door(b, &door, 1));
    PeImpRoomLogic *l = pe_imp_logic_finish(b);
    CHECK(l != NULL);
    if (l) {
        CHECK(pe_re_camera_at(l, 0, 0, 1000, 500) == 0 && pe_re_camera_at(l, 0, 0, 2500, 500) == 1);
        CHECK(pe_re_camera_at(l, 1, 0, 1900, 500) == 1 && pe_re_camera_at(l, 1, 0, 1000, 500) == 0);   /* no flicker at the seam */
        CHECK(pe_re_camera_at(l, 1, 0, 3000, 500) == 1);          /* in camera 1's own area: stays */
        /* Joint_trans2's Cccut: a character shows only in the shown camera's own area */
        CHECK(pe_re_in_camera_area(l, NULL, 0, 1000, 500) && !pe_re_in_camera_area(l, NULL, 0, 3000, 500));
        CHECK(pe_re_in_camera_area(l, NULL, 1, 3000, 500) && !pe_re_in_camera_area(l, NULL, 1, 3000, 5000));
        CHECK(pe_re_in_camera_area(l, NULL, 9, 3000, 5000));       /* a camera with no zone hides nobody */
        CHECK(pe_re_in_camera_area(NULL, NULL, 0, 3000, 5000));
        {
            PeReScdRun swapped;                                    /* cut_replace: camera 0 shows 1's view */
            memset(&swapped, 0, sizeof swapped);
            swapped.cut_swapped = 1, swapped.cut_from[0] = 1;
            CHECK(pe_re_in_camera_area(l, &swapped, 0, 3000, 500));
        }
        PeImpDoor d;
        CHECK(pe_re_door_at(l, NULL, 3900, 500, &d) == 0 && d.room == 0xEE && pe_re_door_at(l, NULL, 3000, 500, NULL) < 0);
        PeReSession s;                                          /* steps on a session holding it */
        memset(&s, 0, sizeof s);
        s.game = pe_re_game_named("re2"), s.logic = l;
        CHECK(pe_re_session_step(&s, s_store, 1000, 500, 0, why, sizeof why) == PE_RE_STAY && s.camera == 0);
        CHECK(pe_re_session_step(&s, s_store, 2500, 500, 0, why, sizeof why) == PE_RE_CAMERA && s.camera == 1);
        CHECK(pe_re_session_step(&s, s_store, 3900, 500, 0, why, sizeof why) == PE_RE_STAY);   /* no Cross */
        CHECK(pe_re_session_step(&s, s_store, 3900, 500, 1, why, sizeof why) == PE_RE_STAY && *why);   /* room F-EE: no such room */
        printf("made-up door: %s\n", why);
        /* A battle took the picture on to another camera: out here camera 0 has no switch, so a room still on it
         * would stay there for good. It goes on from the camera that is up. */
        s.camera = 0;
        CHECK(pe_re_session_step(&s, s_store, 5000, 500, 0, why, sizeof why) == PE_RE_STAY && s.camera == 0);
        CHECK(!pe_re_session_take_camera(&s, -1) && !pe_re_session_take_camera(&s, 0) && s.camera == 0);
        CHECK(pe_re_session_take_camera(&s, 1) && s.camera == 1);
        CHECK(pe_re_session_step(&s, s_store, 1000, 500, 0, why, sizeof why) == PE_RE_CAMERA && s.camera == 0);
        /* the battle asks the room which camera to show: none while a script holds it */
        CHECK(pe_re_session_camera_for(&s, 0, 2500, 500) == 1 && pe_re_session_camera_for(&s, 1, 1000, 500) == 0);
        CHECK(pe_re_session_camera_for(&s, 0, 1000, 500) == 0 && s.camera == 0);
        s.run.ran = s.run.camera_lock = 1;
        CHECK(pe_re_session_camera_for(&s, 0, 2500, 500) == 0);
        s.run.ran = s.run.camera_lock = 0;
        s.picture_held = 6;                                     /* a script's cut kept camera 5's picture up */
        CHECK(pe_re_session_camera_for(&s, 5, 1000, 500) == 5 && pe_re_session_camera_for(&s, 5, 2500, 500) == 1);
        CHECK(pe_re_session_take_camera(&s, 1) && s.camera == 1 && !s.picture_held);
        pe_re_session_end(&s);                                  /* frees l */
    }

    /* rules on made-up records: a keyed door, a bolted pair, a pickup, a message */
    PeReProgress pr;
    memset(&pr, 0, sizeof pr);
    PeImpDoor kd;
    char say[200];
    memset(&kd, 0, sizeof kd);
    kd.lock_id = 138, kd.lock_type = 88;
    CHECK(!pe_re_door_would_open(&pr, &kd));
    CHECK(pe_re_door_try(&pr, &kd, NULL, say, sizeof say) == PE_RE_DOOR_LOCKED && !strcmp(say, "It's locked. It needs the item 88."));
    CHECK(!pe_re_give(&pr, 88, 1) && pe_re_has(&pr, 88));
    CHECK(pe_re_door_try(&pr, &kd, NULL, say, sizeof say) == PE_RE_DOOR_KEY_SPENT && strstr(say, "Used the") && strstr(say, "Throw it away?"));
    CHECK(pe_re_has(&pr, 88));                                  /* SCE_AT.C Key_lost: hers until she says yes */
    CHECK(pe_re_door_would_open(&pr, &kd));
    CHECK(pe_re_door_try(&pr, &kd, NULL, say, sizeof say) == PE_RE_DOOR_OPEN && !*say);   /* stays open */
    PeImpDoor kd2 = kd, kd3 = kd;
    kd2.lock_id = 139, kd3.lock_id = 140, kd2.lock_type = kd3.lock_type = 89;
    CHECK(!pe_re_give(&pr, 89, 2));
    CHECK(pe_re_door_try(&pr, &kd2, NULL, say, sizeof say) == PE_RE_DOOR_UNLOCKED && !strstr(say, "anymore") && pe_re_has(&pr, 89));
    CHECK(pe_re_door_try(&pr, &kd3, NULL, say, sizeof say) == PE_RE_DOOR_KEY_SPENT && strstr(say, "anymore") && pe_re_has(&pr, 89));
    PeImpDoor far = kd, near = kd;                              /* one lock, two sides */
    far.lock_id = near.lock_id = 131, far.lock_type = PE_RE_LOCK_OTHER_SIDE, near.lock_type = PE_RE_LOCK_BOLT;
    CHECK(pe_re_door_try(&pr, &far, NULL, say, sizeof say) == PE_RE_DOOR_LOCKED && strstr(say, "other side"));
    CHECK(!pe_re_door_would_open(&pr, &far) && pe_re_door_would_open(&pr, &near));   /* asking opens nothing */
    CHECK(pe_re_door_try(&pr, &far, NULL, say, sizeof say) == PE_RE_DOOR_LOCKED);
    CHECK(pe_re_door_try(&pr, &near, NULL, say, sizeof say) == PE_RE_DOOR_UNLOCKED);
    CHECK(pe_re_door_try(&pr, &far, NULL, say, sizeof say) == PE_RE_DOOR_OPEN);
    b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 5);
    PeImpPickup pk[2];
    PeImpTrigger tg;
    memset(pk, 0, sizeof pk), memset(&tg, 0, sizeof tg);
    rect(pk[0].zone.x, pk[0].zone.z, 0, 0, 500, 500), pk[0].item = 88, pk[0].count = 1, pk[0].flag = 4;
    pk[1] = pk[0];                                              /* the same pickup on another branch */
    rect(tg.zone.x, tg.zone.z, 1000, 0, 1500, 500), tg.zone.sce = PE_RE_SCE_MESSAGE, tg.zone.sat = 0x31, tg.data[0] = 1;
    static const char text[] = "\nFirst.\0A paper,#\nnothing useful.\0";
    CHECK(b && !pe_imp_logic_add_pickup(b, pk, 2) && !pe_imp_logic_add_trigger(b, &tg, 1) &&
          !pe_imp_logic_add(b, PE_IMP_LOGIC_TEXT, 2, text, sizeof text - 1));
    l = pe_imp_logic_finish(b);
    CHECK(l != NULL);
    if (l) {
        PeReProgress q;
        PeImpPickup got;
        memset(&q, 0, sizeof q);
        CHECK(pe_re_pickup_at(l, NULL, &q, 100, 100, &got) == 0 && got.item == 88);
        CHECK(!pe_re_take(&q, l, &got, NULL, say, sizeof say) && !strcmp(say, "Picked up the item 88.") && pe_re_has(&q, 88));
        CHECK(pe_re_pickup_at(l, NULL, &q, 100, 100, NULL) < 0);     /* both copies gone: same flag */
        memset(&q, 0, sizeof q);
        got.item = 0x14;
        got.count = 15;
        routed_rounds = 990;
        CHECK(pe_re_take_routed(&q, l, &got, NULL, say, sizeof say, "re2", route_test_pickup) < 0);
        CHECK(routed_rounds == 990 && q.ntaken == 0 && !q.held);
        CHECK(pe_re_pickup_at(l, NULL, &q, 100, 100, NULL) == 0);
        routed_rounds = 900;
        CHECK(!pe_re_take_routed(&q, l, &got, NULL, say, sizeof say, "re2", route_test_pickup));
        CHECK(routed_rounds == 915 && q.ntaken == 1 && !q.held);
        CHECK(pe_re_pickup_at(l, NULL, &q, 100, 100, NULL) < 0);
        {   /* over the carry cap (Classic: one RE2 slot, 250): stays whole and says why; under it, taken */
            const int was = pe_re_tuning_get_preset();
            pe_re_tuning_set_preset(PE_RE_TUNING_CLASSIC);
            memset(&q, 0, sizeof q);
            capped_rounds = 240;
            CHECK(pe_re_take_routed(&q, l, &got, NULL, say, sizeof say, "re2", route_test_capped) < 0);
            CHECK(capped_rounds == 240 && !q.ntaken && strstr(say, "carry any more") != NULL);
            CHECK(pe_re_pickup_at(l, NULL, &q, 100, 100, NULL) == 0);
            capped_rounds = 235;
            CHECK(!pe_re_take_routed(&q, l, &got, NULL, say, sizeof say, "re2", route_test_capped) && capped_rounds == 250);
            pe_re_tuning_set_preset(PE_RE_TUNING_PE_RPG);                       /* RPG: two slots' worth */
            memset(&q, 0, sizeof q);
            capped_rounds = 480;
            CHECK(!pe_re_take_routed(&q, l, &got, NULL, say, sizeof say, "re2", route_test_capped) && capped_rounds == 495);
            pe_re_tuning_set_preset(was);
        }
        memset(&q, 0, sizeof q);
        got.item = 0x07;
        got.count = 5;
        weapon_bag_full = 1;
        CHECK(pe_re_take_equipment_or_item(&q, l, &got, NULL, say, sizeof say, "re2",
                                           route_test_weapon, route_test_pickup) < 0);
        CHECK(!q.ntaken && !q.held && !weapon_grants);
        weapon_bag_full = 0;
        CHECK(!pe_re_take_equipment_or_item(&q, l, &got, NULL, say, sizeof say, "re2",
                                            route_test_weapon, route_test_pickup));
        CHECK(q.ntaken == 1 && !q.held && weapon_grants == 1);
        CHECK(pe_re_take_equipment_or_item(&q, l, &got, NULL, say, sizeof say, "re2",
                                           route_test_weapon, route_test_pickup) < 0 && weapon_grants == 1);
        memset(&q, 0, sizeof q);
        CHECK(!pe_re_take_equipment_or_item(&q, l, &got, NULL, say, sizeof say, "re3",
                                            route_test_weapon, route_test_pickup));
        CHECK(q.ntaken == 1 && pe_re_has(&q, 0x07) && weapon_grants == 1);
        CHECK(pe_re_message_at(l, NULL, 1200, 100) == 1 && pe_re_message_at(l, NULL, 600, 100) < 0);
        CHECK(!pe_re_message(l, 1, say, sizeof say) && !strcmp(say, "A paper, nothing useful."));
        CHECK(!pe_re_message(l, 0, say, sizeof say) && !strcmp(say, "First.") && pe_re_message(l, 2, say, sizeof say));
        CHECK(!pe_re_message_told(l, 1, say, sizeof say) && !strcmp(say, "A paper,\f\nnothing useful.") && pe_re_message_told(l, 9, say, sizeof say));
        free(l);
    }

    /* ramps: a slope rising toward +x to floor 1; stairs rising toward -z from floor 1 to floor 2 */
    static PeRe2RoomCollision ramps;
    memset(&ramps, 0, sizeof ramps);
    ramps.count = 3;
    ramps.entries[0] = (PeRe2Collider){0, 0, 1000, 500, 11, (uint16_t)(1u << 6 | 0u << 4), 1};
    ramps.entries[1] = (PeRe2Collider){2000, 0, 2500, 1000, 12, (uint16_t)(2u << 6 | 3u << 4), 2};
    ramps.entries[2] = (PeRe2Collider){-500, 0, -400, 500, 0, 0, 2, 0x8000, 3};   /* a wall on floor 1 only */
    double gy = 1;
    CHECK(pe_imp_re2_ground(&ramps, 0, 250, &gy) && gy == 0);
    CHECK(pe_imp_re2_ground(&ramps, 400, 250, &gy) && gy == -720 && pe_re_floor_of((int)gy) == 0);
    CHECK(pe_imp_re2_ground(&ramps, 500, 250, &gy) && gy == -900 && pe_re_floor_of((int)gy) == 1);   /* halfway: up, as the game rounds */
    CHECK(pe_imp_re2_ground(&ramps, 1000, 250, &gy) && gy == -1800 && pe_re_floor_of((int)gy) == 1);
    CHECK(pe_imp_re2_ground(&ramps, 2200, 1000, &gy) && gy == -1800);   /* stairs' bottom: their lowest floor */
    CHECK(pe_imp_re2_ground(&ramps, 2200, 0, &gy) && gy == -3600 && pe_re_floor_of((int)gy) == 2);
    CHECK(!pe_imp_re2_ground(&ramps, 1500, 250, &gy));
    CHECK(!pe_imp_re2_blocked_on(&ramps, 0, 500, 250, 50));           /* ramps never block */
    CHECK(pe_imp_re2_blocked_on(&ramps, 1, -450, 250, 50) && !pe_imp_re2_blocked_on(&ramps, 0, -450, 250, 50));
    {   /* shape 10 (SCA_JUMP_DOWN, e.g. 1-18 dumpster sides): blocks walking off floor 1 into midair, open on floor 0 */
        const PeRe2RoomCollision drop = {.count = 1, .entries = {{
            .x0 = -25131, .z0 = -7975, .x1 = -23362, .z1 = -5177, .shape = 10, .type = 0x904a, .floors = 2u, .id = 0xfc0a
        }}};
        CHECK(pe_imp_re2_blocked_on(&drop, 1, -24000, -6500, 50));
        CHECK(!pe_imp_re2_blocked_on(&drop, 0, -24000, -6500, 50));
    }

    /* RPD main hall 2-00: the upper landing's wall exists on floor 0
     * and reaches within Aya's collision radius of the stair midpoint. */
    static const PeRe2RoomCollision rpd_stair = {.count = 2, .entries = {
        {-15614, -22780, -11384, -21700, 12, 0x907c, 3, 0xde0c, 6},
        {-17014, -32000, -9814, -22110, 0, 0x900c, 1, 0xfe80, 24},
    }};
    double stair_x = -13500, stair_y = -1800, stair_z = -23000;
    int stair_floor = 1;
    for (int i = 0; i < 16; i++)
        pe_imp_re2_walk(&rpd_stair, &stair_floor, &stair_x, &stair_y, &stair_z, 0, 100, 280);
    CHECK(stair_z == -21400 && stair_floor == 0 && stair_y == 0);
    for (int i = 0; i < 16; i++)
        pe_imp_re2_walk(&rpd_stair, &stair_floor, &stair_x, &stair_y, &stair_z, 0, -100, 280);
    CHECK(stair_z == -23000 && stair_floor == 1 && stair_y == -1800);
    stair_z = -22220, stair_floor = 0;
    for (int i = 0; i < 8; i++)
        pe_imp_re2_walk(&rpd_stair, &stair_floor, &stair_x, &stair_y, &stair_z, 0, 100, 280);
    CHECK(stair_z == -21420 && stair_floor == 0 && stair_y == 0);
    stair_z = -23000, stair_floor = 1;
    pe_imp_re2_walk(&rpd_stair, &stair_floor, &stair_x, &stair_y, &stair_z, 0, 1600, 280);
    CHECK(fabs(stair_z + 21400) < 0.01 && stair_floor == 0 && stair_y == 0);

    /* Field chase uses the encounter snapshot and the same floor-filtered walls as walking. */
    PeReSession chase = {.game = pe_re_game_named("re2"), .stage = 1};
    PeReEnemyPlacement foes[] = {
        {.slot = 0, .kind = 0x1f, .killed_flag = 1},
        {.slot = 1, .kind = 0x20, .killed_flag = 2, .behaviour = 2, .z = 400},
        {.slot = 2, .kind = 0x1f, .killed_flag = 3, .floor = 1, .y = -1800},
        {.slot = 3, .kind = 0x1f, .killed_flag = 4, .behaviour = 2},
        {.slot = 4, .kind = 0x1f, .killed_flag = 5, .behaviour = 0x4000},
        {.slot = 5, .kind = 0x1f, .killed_flag = 6},
    };
    for (unsigned i = 0; i < sizeof foes / sizeof *foes; i++) {
        chase.run.works[2 + i][0] = 1;
        chase.run.works[2 + i][PE_RE_MEMBER_ID] = foes[i].kind;
    }
    chase.run.task[2].status = 1;
    chase.run.task[2].work = 7;
    static PeRe2RoomCollision chase_room = {
        .count = 1, .entries = {{600, -5000, 660, 5000, 0, 0, 1, 0x8400, 0}}
    };
    CHECK(pe_re_session_chase(&chase, &chase_room, foes, 6, 2300, 0, 0) == 2);
    CHECK(foes[0].x > 0 && foes[1].x > foes[0].x && foes[0].dir == 0);
    CHECK(foes[2].x == 0 && foes[3].x == 0 && foes[4].x == 0 && foes[5].x == 0);
    CHECK(chase.run.works[2][PE_RE_MEMBER_POS_X] == foes[0].x);
    for (int tick = 0; tick < 64; tick++) pe_re_session_chase(&chase, &chase_room, foes, 6, 2300, 0, 0);
    CHECK(foes[0].x < 360 && foes[1].x < 390);  /* each body stops short of the wall */
    pe_imp_re2_collision_set_id(&chase_room, 0, 0);  /* the room script opens it */
    for (int tick = 0; tick < 64; tick++) pe_re_session_chase(&chase, &chase_room, foes, 6, 2300, 0, 0);
    CHECK(foes[0].x > 660 && foes[1].x > 660);
    CHECK(pe_re_session_chase(&chase, &chase_room, foes, 6, 2300, 0, 1) == 1);
    CHECK(foes[2].x > 0 && foes[2].y == -1800);

    /* A dog can skirt a short counter. Its hearing target expires after
     * two field ticks, then it pursues the player again. */
    {
        static PeRe2RoomCollision desk = {
            .count = 1, .entries = {{900, -350, 1100, 350, 0, 0, 1, 0x8400, 0}}
        };
        PeReEnemyPlacement dog = foes[1];
        dog.x = dog.z = dog.dir = 0;
        unsigned listening[PE_RE_ENEMIES_MAX] = {0, 2};
        for (int tick = 0; tick < 2; ++tick)
            CHECK(pe_re_session_chase_field(&chase, &desk, &dog, 1, -3200, 0, 0, listening, 3200, 0, 2400));
        CHECK(!listening[1] && dog.x > 0);
        const int before = dog.x;
        pe_re_session_chase_field(&chase, &desk, &dog, 1, -3200, 0, 0, listening, 3200, 0, 2400);
        CHECK(dog.x < before);
        for (int tick = 0; tick < 200; ++tick) {
            pe_re_session_chase(&chase, &desk, &dog, 1, 3200, 0, 0);
            CHECK(!pe_imp_re2_blocked_on(&desk, 0, dog.x, dog.z, 210));
        }
        CHECK(dog.x > 1100);
        /* Offset walls require first moving up the aisle and then
         * crossing back. Neither constant lateral offset can clear both. */
        static PeRe2RoomCollision aisle = {.count = 2, .entries = {
            {600, -3000, 700, 200, 0, 0, 1, 0x8400, 0},
            {1900, -200, 2000, 3000, 0, 0, 1, 0x8400, 1}
        }};
        dog.x = dog.z = dog.dir = 0;
        for (int tick = 0; tick < 300; ++tick) {
            pe_re_session_chase(&chase, &aisle, &dog, 1, 3600, 0, 0);
            CHECK(!pe_imp_re2_blocked_on(&aisle, 0, dog.x, dog.z, 210));
        }
        CHECK(dog.x > 2000);
    }

    /* RE2's dogs before they notice her (pe_re_dogs_re2.c) */
    {
        static PeRe2RoomCollision pen = {.count = 4, .entries = {
            {-3000, -3000, -2900, 3000, 0, 0, 1, 0x8400, 0}, {2900, -3000, 3000, 3000, 0, 0, 1, 0x8400, 1},
            {-3000, -3000, 3000, -2900, 0, 0, 1, 0x8400, 2}, {-3000, 2900, 3000, 3000, 0, 0, 1, 0x8400, 3}
        }};
        static const struct { unsigned type, near, far; int then; } k_dogs[] = {
            {0, 3900, 9000, 0}, {4, 3900, 9000, 4}, {5, 3400, 3600, 1}
        };
        for (int k = 0; k < 3; k++) {
            PeReEnemyPlacement dog = foes[1];
            int16_t *w = chase.run.works[3];
            dog.x = dog.z = dog.dir = 0, dog.behaviour = (uint16_t)k_dogs[k].type;
            w[PE_RE_MEMBER_TYPE] = (int16_t)k_dogs[k].type;
            w[PE_RE_MEMBER_POS_X] = w[PE_RE_MEMBER_POS_Z] = w[PE_RE_MEMBER_CDIR_Y] = 0;
            chase.run.em_alerted[1] = 0, chase.run.scene[1] = (PeReSceneMotion){0};
            chase.run.em_routine[1] = (PeReEnemyRoutine){0};
            double most = 0;
            for (int tick = 0; tick < 400; tick++) {
                pe_re_session_chase(&chase, &pen, &dog, 1, dog.x + k_dogs[k].far, dog.z, 0);
                CHECK(!chase.run.em_alerted[1] && dog.x == w[PE_RE_MEMBER_POS_X]);
                CHECK(!pe_imp_re2_blocked_on(&pen, 0, dog.x, dog.z, 209));
                if (hypot(dog.x, dog.z) > most) most = hypot(dog.x, dog.z);
            }
            CHECK(chase.run.scene[1].move == (k == 2 ? 14 : chase.run.em_routine[1].step == 2 ? 0 : 1));
            CHECK(k == 2 ? most == 0 : most > 2000);           /* it goes about, or stays at its meal */
            for (int tick = 0; tick < 31; tick++) pe_re_session_chase(&chase, &pen, &dog, 1, dog.x + k_dogs[k].near, dog.z, 0);
            CHECK(chase.run.em_alerted[1] && w[PE_RE_MEMBER_TYPE] == k_dogs[k].then);
        }
        /* Em20_Move_sleep: the room holds its sleeping dog until the wake and look finish. */
        PeReEnemyPlacement sleeper = foes[1];
        int16_t *sleep_work = chase.run.works[3];
        sleeper.x = sleeper.z = sleeper.dir = 0;
        sleeper.behaviour = 0x2003;
        sleep_work[PE_RE_MEMBER_TYPE] = 0x2003;
        sleep_work[PE_RE_MEMBER_POS_X] = sleep_work[PE_RE_MEMBER_POS_Z] = 0;
        chase.run.em_alerted[1] = 0;
        chase.run.scene[1] = (PeReSceneMotion){0};
        chase.run.em_routine[1] = (PeReEnemyRoutine){0};
        pe_re_session_chase(&chase, &pen, &sleeper, 1, 3501, 0, 0);
        CHECK(chase.run.scene[1].move == 6 && !pe_re2_proximity_enemy(&sleeper, 0));
        pe_re_session_chase(&chase, &pen, &sleeper, 1, 3500, 0, 0);
        CHECK(chase.run.scene[1].move == 8 && !chase.run.em_alerted[1]);
        for (int tick = 0; tick < 29; ++tick) pe_re_session_chase(&chase, &pen, &sleeper, 1, 3500, 0, 0);
        CHECK(sleeper.behaviour == 3 && !pe_re2_proximity_enemy(&sleeper, 0));
        pe_re_session_chase(&chase, &pen, &sleeper, 1, 3500, 0, 0);
        CHECK(chase.run.scene[1].move == 0);
        for (int tick = 0; tick < 30 && sleeper.behaviour == 3; ++tick)
            pe_re_session_chase(&chase, &pen, &sleeper, 1, 3500, 0, 0);
        CHECK(sleeper.behaviour == 1 && chase.run.em_alerted[1] && pe_re2_proximity_enemy(&sleeper, 0));
        static PeRe2RoomCollision cage = {.count = 4, .entries = {
            {-1600, -1600, -1500, 1600, 0, 0, 1, 0x8400, 0}, {1500, -1600, 1600, 1600, 0, 0, 1, 0x8400, 1},
            {-1600, -1600, 1600, -1500, 0, 0, 1, 0x8400, 2}, {-1600, 1500, 1600, 1600, 0, 0, 1, 0x8400, 3}
        }};
        /* in a kennel (Em20_mv_house00, Em20_mv_house10): it goes round, and leaps at the wire; nothing of hers wakes it; then the script lets it out */
        PeReEnemyPlacement dog = foes[1];
        int16_t *w = chase.run.works[3];
        dog.x = dog.z = dog.dir = 0, dog.behaviour = 7, w[PE_RE_MEMBER_TYPE] = 7;
        w[PE_RE_MEMBER_POS_X] = w[PE_RE_MEMBER_POS_Z] = w[PE_RE_MEMBER_CDIR_Y] = 0;
        chase.run.em_alerted[1] = 0, chase.run.scene[1] = (PeReSceneMotion){0}, chase.run.em_routine[1] = (PeReEnemyRoutine){0};
        chase.run.esp.random = 0x1234;
        int hits = 0, paces = 0;
        for (int tick = 0; tick < 6000; tick++) {
            pe_re_session_chase(&chase, &cage, &dog, 1, dog.x + 500, dog.z, 0);
            CHECK(!pe_imp_re2_blocked_on(&cage, 0, dog.x, dog.z, 209) && dog.y <= 0 && dog.y > -1500 && dog.behaviour == 7);
            if (!tick) CHECK(chase.run.scene[1].move == 0);
            if (tick == 1) CHECK(chase.run.scene[1].move == 11 && chase.run.scene[1].elapsed < 32);
            if (chase.run.scene[1].move == 26) paces++;
            if (w[PE_RE_MEMBER_SCE_FREE0]) {
                CHECK(chase.run.scene[1].move == 22 && !chase.run.scene[1].elapsed);
                hits++;
                w[PE_RE_MEMBER_SCE_FREE0] = 0;
            }
        }
        CHECK(hits > 2 && paces > 0);
        CHECK(!pe_re2_proximity_enemy(&dog, 0));
        w[PE_RE_MEMBER_ROUTINE1] = 14;
        int out = 0;
        while (out < 200 && dog.behaviour == 7) pe_re_session_chase(&chase, &pen, &dog, 1, dog.x + 500, dog.z, 0), out++;
        CHECK(out > 20 && out < 120 && dog.behaviour == 2 && dog.y == 0 && chase.run.em_alerted[1]);
        CHECK(pe_re2_proximity_enemy(&dog, 0));
        w[PE_RE_MEMBER_ROUTINE1] = 0;
        chase.run.em_routine[1] = (PeReEnemyRoutine){0};
        dog.behaviour = 8, w[PE_RE_MEMBER_TYPE] = 8;                       /* the other waits, then runs */
        const int at = dog.x;
        for (int tick = 0; tick < 100; tick++) pe_re_session_chase(&chase, &pen, &dog, 1, dog.x + 500, dog.z, 0);
        CHECK(dog.x == at && dog.behaviour == 8);
        w[PE_RE_MEMBER_ROUTINE1] = 2;
        pe_re_session_chase(&chase, &pen, &dog, 1, dog.x + 500, dog.z, 0);
        CHECK(dog.behaviour == 2);
        w[PE_RE_MEMBER_ROUTINE1] = 0, w[PE_RE_MEMBER_TYPE] = 0, chase.run.scene[1] = (PeReSceneMotion){0};
    }

    /* Use the behaviour words from the opening street's room script. */
    chase.stage = 0;
    foes[4].behaviour = 0x1040;
    foes[5].behaviour = 0x10c6;
    chase.run.task[2].status = 0;
    CHECK(pe_re_session_chase(&chase, &chase_room, foes + 4, 2, 2300, 0, 0) == 2);
    foes[5].behaviour = 0x50c2;  /* the prone zombie stays down */
    const int prone_x = foes[5].x;
    CHECK(pe_re_session_chase(&chase, &chase_room, foes + 4, 2, 2300, 0, 0) == 1);
    CHECK(foes[5].x == prone_x);
    CHECK(chase.enemy_state[4] == PE_RE_ENEMY_MOVING && chase.enemy_state[5] == PE_RE_ENEMY_PRONE);

    chase.room = 1;
    foes[4].behaviour = 0;
    chase.run.works[6][PE_RE_MEMBER_ROUTINE0] = 8;
    CHECK(!pe_re_session_chase(&chase, &chase_room, foes + 4, 1, 2300, 0, 0));
    CHECK(chase.enemy_state[4] == PE_RE_ENEMY_SCRIPTED);
    chase.run.works[6][PE_RE_MEMBER_ROUTINE0] = 1;
    CHECK(pe_re_session_chase(&chase, &chase_room, foes + 4, 1, 2300, 0, 0) == 1);
    const int before_cut = foes[4].x;
    chase.camera++;
    CHECK(pe_re_session_chase(&chase, &chase_room, foes + 4, 1, 2300, 0, 0) == 1);
    CHECK(foes[4].x > before_cut && chase.run.works[6][PE_RE_MEMBER_POS_X] == foes[4].x);
    const int before_idle = foes[4].x;
    const double stationary_aya = before_idle + 3800; /* outside acquisition, inside retention */
    for (int tick = 0; tick < 3; tick++)
        CHECK(pe_re_session_chase(&chase, &chase_room, foes + 4, 1, stationary_aya, 0, 0) == 1);
    CHECK(foes[4].x > before_idle && chase.run.em_alerted[foes[4].slot]);

    chase.stage = 1;
    foes[4].kind = 0x22;
    chase.run.works[6][PE_RE_MEMBER_ID] = 0x22;
    foes[4].behaviour = 0x4510;
    CHECK(!pe_re_session_chase(&chase, &chase_room, foes + 4, 1, 3100, 0, 0));
    foes[4].behaviour = 0x0510;
    CHECK(pe_re_session_chase(&chase, &chase_room, foes + 4, 1, 3100, 0, 0) == 1);

    /* An idle zombie does not acquire Aya from behind on distance alone.
     * After its idle check, the first turn is bounded and the step is forward. */
    foes[4].kind = 0x1f, foes[4].behaviour = 0, foes[4].dir = 0;
    chase.run.works[6][PE_RE_MEMBER_ID] = 0x1f;
    chase.run.em_alerted[4] = 0;
    chase.run.em_idle_ticks[4] = 0;
    const int zombie_x = foes[4].x;
    CHECK(!pe_re_session_chase(&chase, &chase_room, foes + 4, 1, zombie_x - 2500, 0, 0));
    CHECK(foes[4].x == zombie_x && foes[4].dir == 0);
    chase.run.em_idle_ticks[4] = 299;
    CHECK(pe_re_session_chase(&chase, &chase_room, foes + 4, 1, zombie_x - 2500, 0, 0) == 1);
    CHECK(foes[4].dir == 4096 - 24 && foes[4].x > zombie_x);

    /* Near enough to stop walking, each still turns to her as she goes round it: a zombie bit by bit, a dog at once */
    foes[4].dir = 0, chase.run.em_alerted[4] = 1;
    const int near_x = foes[4].x, near_z = foes[4].z;
    CHECK(pe_re_session_chase(&chase, &chase_room, foes + 4, 1, near_x - 900, near_z, 0) == 1);
    CHECK(foes[4].dir == 24 || foes[4].dir == 4096 - 24);
    for (int tick = 0; tick < 100; tick++) pe_re_session_chase(&chase, &chase_room, foes + 4, 1, near_x - 900, near_z, 0);
    CHECK(foes[4].dir == 2048 && chase.run.works[6][PE_RE_MEMBER_CDIR_Y] == 2048);
    CHECK(foes[4].x == near_x && foes[4].z == near_z && chase.enemy_state[4] == PE_RE_ENEMY_CLOSE);
    CHECK(!pe_re_session_chase(&chase, &chase_room, foes + 4, 1, near_x - 900, near_z, 0));
    PeReEnemyPlacement near_dog = foes[1];
    near_dog.dir = 0;
    chase.run.em_alerted[1] = 1;
    CHECK(pe_re_session_chase(&chase, &chase_room, &near_dog, 1, near_dog.x - 900, near_dog.z, 0) == 1);
    CHECK(near_dog.dir == 2048 && near_dog.x == foes[1].x);

    /* A no-defeat-flag crawler animates and advances as field scenery. */
    foes[4].behaviour = 0x2003, foes[4].killed_flag = 0xff, foes[4].dir = 0;
    CHECK(!pe_re2_proximity_enemy(&foes[4], 0));
    CHECK(pe_re_session_chase(&chase, &chase_room, foes + 4, 1, foes[4].x + 2400, 0, 0) == 1);
    CHECK(chase.enemy_state[4] == PE_RE_ENEMY_MOVING);
    foes[4].behaviour = 5;
    CHECK(!pe_re_session_chase(&chase, &chase_room, foes + 4, 1, 2300, 0, 0));
    CHECK(chase.enemy_state[4] == PE_RE_ENEMY_CORPSE);
    foes[4].behaviour = 8;
    CHECK(!pe_re_session_chase(&chase, &chase_room, foes + 4, 1, 2300, 0, 0));
    CHECK(chase.enemy_state[4] == PE_RE_ENEMY_FEEDING);
    foes[4].behaviour = 0x0a;
    CHECK(!pe_re_session_chase(&chase, &chase_room, foes + 4, 1, 2300, 0, 0));
    CHECK(chase.enemy_state[4] == PE_RE_ENEMY_VARIANT);

    char id[PE_IMP_ID_MAX];
    pe_re_logic_id("re2", 0, 0x0a, 1, id, sizeof id);
    CHECK(!strcmp(id, "re2:logic/10a-1"));
    pe_re_logic_id("re3", 1, 0x10, 0, id, sizeof id);
    CHECK(!strcmp(id, "re3:logic/210"));
    pe_re_room_id("re1", 0, 6, id, sizeof id);
    CHECK(!strcmp(id, "re1:room/106"));
    CHECK(pe_re_game_named("re2")->playable && !pe_re_game_named("re1")->playable && !pe_re_game_named("dc1"));

    if (s_fail) return 1;
    puts("re-session-synth: ok");
    return 0;
}
