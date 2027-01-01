/* Standalone session subsystem unit tests (reactions, feedback, title switcher, puzzles, pickups,
 * game packs, new-game modes, ammo routing). Split from pe_mod_re_session_test.c so CTest runs them
 * in parallel and feature PRs don't collide on one 8,000-line test file. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_imp.h"
#include "pe_imp_enemy.h"
#include "pe_imp_world.h"
#include "pe_imp_internal.h"
#include "pe_imp_logic.h"
#include "pe_imp_room.h"
#include "pe_re_assist.h"
#include "pe_re_battle.h"
#include "pe_re_mount.h"
#include "pe_re_door.h"
#include "pe_re_movie.h"
#include "pe_re_music.h"
#include "pe_re_objects.h"
#include "pe_re_reach.h"
#include "pe_re_walk_axes.h"
#include "pe_re_tank.h"
#include "pe_re_solid.h"
#include "pe_re_clips.h"
#include "pe_re_reaction.h"
#include "pe_re_feedback.h"
#include "pe_re_game_pack.h"
#include "pe_re_computer.h"
#include "pe_re_question.h"
#include "pe_re_item_rules.h"
#include "pe_re_tuning.h"
#include "pe_re_save.h"
#include "pe_re_session.h"
#include "pe_re_skip.h"
#include "pe_re_tex_slots.h"
#include "pe_re_title.h"
#include "pe_src_re2.h"
#include "pe_trip_result.h"
#include "re_encounter_rooms.h"
#include "pe_re_game_re2.h"

static int s_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_fail = 1; } } while (0)

static unsigned routed_rounds;
static int route_test_pickup(const char *game, uint16_t item, unsigned count) {
    if (strcmp(game, "re2") || item != 0x14) return 0;
    if (count > 999 - routed_rounds) return -1;
    routed_rounds += count;
    return 1;
}

static void test_weapon_look_id(void) {
    char id[48];
    CHECK(!pe_re_weapon_look_id("re2", 0, 0x07, 0, id, sizeof id) && !strcmp(id, "re2:weapon/pl00w07/held"));
    CHECK(!pe_re_weapon_look_id("re2", 1, 0x0E, 0, id, sizeof id) && !strcmp(id, "re2:weapon/pl01w0e/held"));
    CHECK(!pe_re_weapon_look_id("re2", 12, 0x02, 0, id, sizeof id) && !strcmp(id, "re2:weapon/pl0cw02/held"));
    CHECK(!pe_re_weapon_look_id("re2", 0, 0x09, 0x19, id, sizeof id) && !strcmp(id, "re2:weapon/pl00w0a/held"));
    CHECK(!pe_re_weapon_look_id("re2", 1, 0x09, 0x1A, id, sizeof id) && !strcmp(id, "re2:weapon/pl01w0b/held"));
    CHECK(!pe_re_weapon_look_id("re2", 0, 0x09, 0x18, id, sizeof id) && !strcmp(id, "re2:weapon/pl00w09/held"));
    CHECK(pe_re_weapon_look_id("re2", 0, 0, 0, id, sizeof id) && !id[0]);
    CHECK(pe_re_weapon_look_id("re3", 0, 0x07, 0, id, sizeof id) && !id[0]);
    CHECK(pe_re_weapon_melee("re2", 0x01) && !pe_re_weapon_melee("re2", 0x02) && !pe_re_weapon_melee("re3", 0x01));
    printf("ok: RE2's own weapon model for the weapon in hand\n");
}

static void test_door_squeeze(void) {
    PeImpFace tri[2];
    memset(tri, 0, sizeof tri);
    const int16_t a[3] = {0, 0, 100}, b[3] = {10, 0, 100}, c[3] = {0, 10, -3}, d[3] = {10, 10, 100};
    memcpy(tri[0].v[0], a, 6), memcpy(tri[0].v[1], b, 6), memcpy(tri[0].v[2], c, 6);
    memcpy(tri[1].v[0], b, 6), memcpy(tri[1].v[1], d, 6), memcpy(tri[1].v[2], c, 6);
    PeImpPart part = {.tri = tri, .tris = 2};
    pe_re_door_squeeze(&part, 256);
    CHECK(tri[0].v[0][2] == 100 && tri[0].v[2][2] == -3);         /* 256: as it was */
    pe_re_door_squeeze(&part, 128);
    CHECK(tri[0].v[0][2] == 50 && tri[1].v[1][2] == 50);           /* in one triangle: once */
    CHECK(tri[0].v[1][2] == 25 && tri[1].v[0][2] == 25);           /* shared: twice */
    CHECK(tri[0].v[2][2] == -1 && tri[1].v[2][2] == -1);           /* -3 -> -2 -> -1, rounded down */
    pe_re_door_squeeze(&part, 128);
    CHECK(tri[0].v[0][2] == 25 && tri[0].v[1][2] == 6 && tri[1].v[2][2] == -1);   /* it builds up */
    CHECK(tri[0].v[0][0] == 0 && tri[1].v[1][1] == 10);            /* x and y kept */
    printf("ok: a door model's attr2 0x2000 squeezes its depth each frame as DoorSort does\n");
}

static void test_move_pocket_ammo(void) {
    PeReProgress p = {0};
    CHECK(!pe_re_give(&p, 0x14, 15) && !pe_re_give(&p, 0x1D, 36) && !pe_re_give(&p, 0x5A, 1));
    routed_rounds = 990;
    CHECK(pe_re_move_ammo(&p, "re2", route_test_pickup) == 0 && pe_re_has(&p, 0x14));   /* no room yet */
    routed_rounds = 0;
    CHECK(pe_re_move_ammo(&p, "re2", route_test_pickup) == 1 && routed_rounds == 15);
    CHECK(!pe_re_has(&p, 0x14) && pe_re_has(&p, 0x1D) && pe_re_has(&p, 0x5A) && p.held == 2);
    CHECK(pe_re_move_ammo(&p, "re2", NULL) == 0);
}

static int s_mock_movie_on, s_mock_draw_calls;
static int mock_title_movie_start(const char *asset) { (void)asset; s_mock_movie_on = 1; return 1; }
static int mock_title_movie_tick(uint8_t *rgb, unsigned dt) { (void)rgb; (void)dt; return s_mock_movie_on; }
static void mock_title_movie_stop(void) { s_mock_movie_on = 0; }
static void mock_title_draw(const uint8_t *rgb, int y, int h) { (void)rgb; (void)y; (void)h; s_mock_draw_calls++; }
static int mock_title_snap(uint8_t *rgb) { memset(rgb, 0x22, RE_TITLE_W * RE_TITLE_H * 3); return 1; }

/* The title's Easy and arrange game (STATUS.C Status_init, the EMxx life tables) */
static unsigned s_routed_item, s_routed_count;
static int route_gatling(const char *game, uint16_t item, unsigned count) {
    (void)game;
    if (item != 0x12 && item != 0x11) return 0;
    s_routed_item = item, s_routed_count = count;
    return 1;
}

static void test_new_game_modes(void) {
    static PeReSession s;
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2");
    s.progress.slot_width = pe_re_item_rules_re2.slot_width;
    CHECK(pe_re_session_life_percent(&s, 0x10) == 100);
    pe_re_session_new_game_mode(&s, 0);                    /* Normal: no flags, 18 bullets, the handgun in the box */
    CHECK(s.progress.held == 1 && s.progress.pocket[0].item == 0x14 && s.progress.pocket[0].count == 18);
    CHECK(!pe_re_flag(&s.progress.flags, PE_RE_FG_SYSTEM, PE_RE_SYS_EASY_MODE) &&
          s.progress.boxed == 1 && s.progress.box[0].item == 0x02 && s.progress.box[0].count == 18 &&
          !s.progress.equipped_weapon);
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2");
    s.player = 1;
    pe_re_session_new_game_mode(&s, 0);                    /* Claire's, with her 13 */
    CHECK(s.progress.boxed == 1 && s.progress.box[0].item == 0x03 && s.progress.box[0].count == 13);
    CHECK(s.progress.held == 1 && s.progress.pocket[0].item == 0x14 && s.progress.pocket[0].count == 18);
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2");
    s.progress.slot_width = pe_re_item_rules_re2.slot_width;
    pe_re_session_new_game_mode(&s, PE_RE_MODE_EASY);
    CHECK(pe_re_flag(&s.progress.flags, PE_RE_FG_SYSTEM, PE_RE_SYS_EASY_MODE) &&
          pe_re_flag(&s.progress.flags, PE_RE_FG_STATUS, PE_RE_STAT_EASY_MODE) &&
          !pe_re_flag(&s.progress.flags, PE_RE_FG_SYSTEM, PE_RE_SYS_ARRANGE));
    CHECK(s.progress.held == 2 && s.progress.pocket[0].item == 0x14 && s.progress.pocket[0].count == 120);
    CHECK(s.progress.pocket[1].item == PE_RE2_HINTS_LEON && pe_re_slots_used(&s.progress) == 1);   /* a file takes no slot */
    CHECK(s.progress.boxed == 4 && s.progress.box[2].item == 0x23);
    CHECK(s.progress.box[3].item == 0x02 && s.progress.box[3].count == 18);   /* Leon's handgun waits, loaded 18 */
    CHECK(!s.progress.weapons[0].item && !s.progress.equipped_weapon);         /* Aya's own stays in hand */
    CHECK(pe_re_session_life_percent(&s, 0x10) == 72 && pe_re_session_life_percent(&s, 0x36) == 67 &&
          pe_re_session_life_percent(&s, 0x21) == 100);

    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2");
    s.player = 1;
    s.progress.slot_width = pe_re_item_rules_re2.slot_width;
    pe_re_session_new_game_mode(&s, PE_RE_MODE_ARRANGE);
    CHECK(pe_re_flag(&s.progress.flags, PE_RE_FG_SYSTEM, PE_RE_SYS_EASY_MODE) &&
          pe_re_flag(&s.progress.flags, PE_RE_FG_SYSTEM, PE_RE_SYS_ARRANGE));
    CHECK(s.progress.held == 1 && s.progress.pocket[0].item == PE_RE2_HINTS_CLAIRE && pe_re_slots_used(&s.progress) == 0);
    CHECK(s.progress.weapons[0].item == 0x0F && s.progress.weapons[0].loaded == 0xFF &&
          s.progress.equipped_weapon == 0x0F);
    CHECK(s.progress.box[0].count == 0xFF && s.progress.box[4].count == 0xFF);           /* endless */
    CHECK(s.progress.boxed == 8 && s.progress.box[0].item == 0x12 && s.progress.box[4].item == 0x11 &&
          s.progress.box[5].item == 0x01 && s.progress.box[6].item == 0x03 && s.progress.box[6].count == 13 &&
          s.progress.box[7].item == 0x14);
    { int handguns = 0; for (unsigned i = 0; i < s.progress.boxed; i++) handguns += s.progress.box[i].item == 0x03;
      CHECK(handguns == 1); }                                              /* Arrange's own, not given twice */
    /* taking the Gatling Gun out goes to the host's guns, the knife to the pocket */
    CHECK(!pe_re_box_take_routed(&s.progress, 0, "re2", route_gatling) && s_routed_item == 0x12 &&
          s_routed_count == 0xFF && s.progress.boxed == 7 && s.progress.held == 1);
    CHECK(!pe_re_box_take_routed(&s.progress, 4, "re2", route_gatling) && s.progress.held == 2 &&
          s.progress.pocket[1].item == 0x01);
}

/* The all weapons cheat: into the box, then what the host's bag holds comes out */
static int s_bag_left;
static int route_bag(const char *game, uint16_t item, unsigned count) {
    (void)game; (void)count;
    if (item == 0x01) return 0;                            /* the knife isn't a gun */
    return s_bag_left > 0 ? (s_bag_left--, 1) : -1;
}

static void test_all_weapons(void) {
    static PeReSession s;
    memset(&s, 0, sizeof s);
    CHECK(pe_re_session_all_weapons(&s) == -1);             /* no game */
    s.game = pe_re_game_named("re2");
    s.progress.slot_width = pe_re_item_rules_re2.slot_width;
    pe_re_session_new_game_mode(&s, 0);
    CHECK(pe_re_session_all_weapons(&s) == 13 && s.progress.boxed == 14);   /* the kit's handgun isn't doubled */
    CHECK(pe_re_session_all_weapons(&s) == 0 && s.progress.boxed == 14);
    CHECK(!pe_re_session_carry_weapons(&s));                /* no host to carry them */
    s.pickup_weapon = route_bag;
    s_bag_left = 5;
    CHECK(pe_re_session_carry_weapons(&s) == 5 && s.progress.boxed == 9 && s.progress.box[0].item == 0x02 &&
          s.progress.box[1].item == 0x0C);         /* the strongest first */
    s_bag_left = 50;
    CHECK(pe_re_session_carry_weapons(&s) == 8 && s.progress.boxed == 1 && s.progress.box[0].item == 0x01);

    memset(&s, 0, sizeof s);                                /* Arrange: the SMG in hand and its box stay as they are */
    s.game = pe_re_game_named("re2");
    s.progress.slot_width = pe_re_item_rules_re2.slot_width;
    pe_re_session_new_game_mode(&s, PE_RE_MODE_ARRANGE);
    CHECK(pe_re_session_all_weapons(&s) == 9 && s.progress.weapons[0].loaded == 0xFF);
    for (int i = 0; i < s.progress.boxed; i++) CHECK(s.progress.box[i].item != 0x0F);
}

/* A title sheet with every strip drawn but, for the 1998 release's, the one at 0xB0 */
static int s_mock_sheet_1998;
static int mock_title_picture(const char *id, unsigned palette, uint8_t **rgba, unsigned *w, unsigned *h) {
    (void)palette;
    if (strcmp(id, "re2:title/ui")) return 0;
    *w = 384, *h = 256;
    if (!(*rgba = malloc(384 * 256 * 4))) return 0;
    memset(*rgba, 0xFF, 384 * 256 * 4);
    if (s_mock_sheet_1998) for (unsigned y = 0xB0; y < 0xC0; ++y) for (unsigned x = 0; x < 256; ++x) memset(*rgba + (y * 384 + x) * 4, 0, 3);
    return 1;
}

static void title_step(PeReTitle *t, const ReHost *host, unsigned buttons, unsigned ms, ReHostTitleEvent *ev) {
    *ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .dt_ms = 33};
    pe_re_title_event(t, host, ev);
    *ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = buttons, .dt_ms = ms};
    pe_re_title_event(t, host, ev);
}

/* The game list is made again whenever a title screen opens and after a scan: the title stays on its game. */
static void test_title_keeps_its_place(void) {
    PeReTitle t;
    ReHostTitleEvent ev;
    ReHost host = {
        .struct_size = sizeof host, .title_draw_rgb24 = mock_title_draw, .title_snapshot_native = mock_title_snap,
        .title_movie_start = mock_title_movie_start, .title_movie_tick = mock_title_movie_tick,
        .title_movie_stop = mock_title_movie_stop, .title_picture = mock_title_picture,
    };
#define LIST(with_re2) do { pe_re_title_clear_games(&t); if (with_re2) pe_re_title_add_known(&t, "re2", 1); \
        pe_re_title_games_ready(&t, &host); } while (0)
    s_mock_movie_on = 0;
    s_mock_sheet_1998 = 1;
    pe_re_title_init(&t);
    LIST(1);
    CHECK(t.active_game == 0 && t.game_count == 2 && t.state == RE_TITLE_STATE_NATIVE);
    /* One other game: right goes straight to it */
    t.intro_seen_mask = ~0u;
    title_step(&t, &host, RE_TITLE_RIGHT, 33, &ev);
    CHECK(t.state == RE_TITLE_STATE_TRANSITION && t.target_game == 1 && ev.suppress_native);
    LIST(1);                                              /* a scan ends on the way there */
    CHECK(t.state == RE_TITLE_STATE_TRANSITION && t.target_game == 1);
    for (int i = 0; i < 12; ++i) title_step(&t, &host, 0, 100, &ev);
    CHECK(t.state == RE_TITLE_STATE_RE_MENU && t.active_game == 1);

    /* The 1998 menu: Load, New, Option, and no Arrange to stop on */
    CHECK(t.ui_1998 && t.menu_cursor == RE_TITLE_ROW_LOAD);
    title_step(&t, &host, RE_TITLE_DOWN, 33, &ev);
    CHECK(t.menu_cursor == RE_TITLE_ROW_NEW);
    title_step(&t, &host, RE_TITLE_DOWN, 33, &ev);
    CHECK(t.menu_cursor == RE_TITLE_ROW_OPTION);
    title_step(&t, &host, RE_TITLE_DOWN, 33, &ev);
    CHECK(t.menu_cursor == RE_TITLE_ROW_OPTION);
    title_step(&t, &host, RE_TITLE_UP, 33, &ev);
    CHECK(t.menu_cursor == RE_TITLE_ROW_NEW);

    /* A scan ends while a submenu is open: still there. The Dual Shock version's sheet has Arrange. */
    title_step(&t, &host, RE_TITLE_CROSS, 33, &ev);
    s_mock_sheet_1998 = 0;
    LIST(1);
    CHECK(t.state == RE_TITLE_STATE_RE_SUBMENU && t.active_game == 1 && !t.ui_1998);
    title_step(&t, &host, 0, 200, &ev);
    title_step(&t, &host, RE_TITLE_CIRCLE, 33, &ev);
    for (int i = 0; i < 3; ++i) title_step(&t, &host, 0, 100, &ev);
    title_step(&t, &host, RE_TITLE_DOWN, 33, &ev);
    CHECK(t.state == RE_TITLE_STATE_RE_MENU && t.menu_cursor == RE_TITLE_ROW_ARRANGE);

    /* Load Game, then out of the card's screen: a new title screen, on RE2's menu, without the movie */
    t.menu_cursor = RE_TITLE_ROW_LOAD;
    title_step(&t, &host, RE_TITLE_CROSS, 33, &ev);
    CHECK(pe_re_title_take_action(&t, NULL, NULL) == RE_TITLE_ACT_LOAD_CARD);
    ev = (ReHostTitleEvent){.stage = 0};
    pe_re_title_event(&t, &host, &ev);
    CHECK(ev.skip_intro_video);
    LIST(1);
    ev = (ReHostTitleEvent){.stage = 1, .buttons = RE_TITLE_CROSS, .dt_ms = 33};     /* held since the card's screen */
    pe_re_title_event(&t, &host, &ev);
    CHECK(t.state == RE_TITLE_STATE_RE_MENU && t.active_game == 1 && ev.suppress_native && ev.skip_redraw);
    CHECK(pe_re_title_take_action(&t, NULL, NULL) == RE_TITLE_ACT_NONE);
    /* Then to the host's title, which hasn't been drawn yet, and it stays there */
    title_step(&t, &host, RE_TITLE_LEFT, 33, &ev);
    CHECK(t.state == RE_TITLE_STATE_TRANSITION && t.target_game == 0);
    for (int i = 0; i < 12; ++i) {
        ev = (ReHostTitleEvent){.stage = 1, .dt_ms = 100};
        pe_re_title_event(&t, &host, &ev);
    }
    /* its background, kept as this title screen opened, goes back on both pages; then the host draws on */
    CHECK(t.state == RE_TITLE_STATE_NATIVE && t.active_game == 0 && t.native_bar_dirty == 2 && t.native_snap_bare);
    for (int i = 0; i < 2; ++i) {
        ev = (ReHostTitleEvent){.stage = 2};
        pe_re_title_event(&t, &host, &ev);
    }
    ev = (ReHostTitleEvent){.stage = 1, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    CHECK(t.native_bar_dirty == 0 && !t.native_snap_valid && !ev.suppress_native && !ev.skip_redraw);

    /* The game on the screen is no longer imported: the host's title, not its menu */
    for (int i = 0; i < 2; ++i) title_step(&t, &host, i ? 0 : RE_TITLE_RIGHT, 33, &ev);
    for (int i = 0; i < 12; ++i) title_step(&t, &host, 0, 100, &ev);
    CHECK(t.state == RE_TITLE_STATE_RE_MENU);
    LIST(0);
    CHECK(t.state == RE_TITLE_STATE_NATIVE && t.active_game == 0 && t.game_count == 1);
#undef LIST
    pe_re_title_shutdown(&t);
}

static void test_title_switcher(void) {
    PeReTitle t;
    ReHost host = {
        .struct_size = sizeof host,
        .title_draw_rgb24 = mock_title_draw,
        .title_snapshot_native = mock_title_snap,
        .title_movie_start = mock_title_movie_start,
        .title_movie_tick = mock_title_movie_tick,
        .title_movie_stop = mock_title_movie_stop,
    };
    s_mock_movie_on = 0;
    s_mock_draw_calls = 0;
    pe_re_title_init(&t);
    pe_re_title_clear_games(&t);
    CHECK(pe_re_title_add_known(&t, "re2", 1) == 1);
    CHECK(pe_re_title_add_known(&t, "re3", 0) == 1);
    CHECK(t.game_count == 3); /* the host game, RE2, RE3 */
    CHECK(!strcmp(t.games[0].id, "host") && !strcmp(t.games[0].label, "HOST GAME"));   /* no ReHostGame */
    {
        PeReTitle named;
        const ReHostGame game = {.id = "pe2", .label = "SECOND HOST", .name = "Second Host", .accent = {1, 2, 3}};
        pe_re_title_init(&named);
        pe_re_title_set_host_game(&named, &game);
        pe_re_title_clear_games(&named);
        CHECK(named.game_count == 1 && !strcmp(named.games[0].id, "pe2") && !strcmp(named.games[0].label, "SECOND HOST"));
        CHECK(named.games[0].accent[2] == 3 && !strcmp(named.host_game.crossover, "CROSSOVER"));
        pe_re_title_shutdown(&named);
    }

    /* 1. Browse without committing; cancel with Circle must suppress native until Circle is released. */
    ReHostTitleEvent ev = {.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_RIGHT, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    CHECK(t.state == RE_TITLE_STATE_BROWSE_SWITCHER && t.browse_game == 1 && ev.suppress_native == 1);

    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_CIRCLE, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    CHECK(t.state == RE_TITLE_STATE_NATIVE && t.active_game == 0 && ev.suppress_native == 1);
    /* While Circle is still held on the next frame, PE native input remains suppressed! */
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_CIRCLE, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    CHECK(ev.suppress_native == 1);
    /* Once released, PE native regains control cleanly. */
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = 0, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    CHECK(ev.suppress_native == 0);

    /* 2. First switch to RE2 kicks in the skippable intro movie; holding Cross from commit does NOT skip it. */
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_RIGHT, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_CROSS, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    CHECK(t.state == RE_TITLE_STATE_TRANSITION && t.target_game == 1);
    for (int i = 0; i < 4; ++i) {
        ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_CROSS, .dt_ms = 80};
        pe_re_title_event(&t, &host, &ev);
        CHECK(ev.suppress_native == 1 && ev.reset_timer == 1);
    }
    CHECK(t.state == RE_TITLE_STATE_RE_ATTRACT && t.active_game == 1 && s_mock_movie_on == 1);
    /* Release Cross, then tap Cross to skip intro -> lands on RE2 menu without bleeding into submenu! */
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = 0, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_CROSS, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    CHECK(t.state == RE_TITLE_STATE_RE_MENU && s_mock_movie_on == 0);
    /* Still holding Cross after skip: no bleed into submenu! */
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_CROSS, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    CHECK(t.state == RE_TITLE_STATE_RE_MENU);

    /* 2b. Switch back to PE, then back to RE2 a second time: already saw intro -> goes straight to RE2 menu! */
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = 0, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_LEFT, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_CROSS, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    for (int i = 0; i < 12; ++i) {
        ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = 0, .dt_ms = 80};
        pe_re_title_event(&t, &host, &ev);
    }
    CHECK(t.state == RE_TITLE_STATE_NATIVE && t.active_game == 0 && t.native_bar_dirty == 2);
    /* Both double-buffered VRAM pages must restore before PE native regains input. */
    for (int p = 0; p < 2; ++p) {
        ev = (ReHostTitleEvent){.stage = 2, .menu_ready = 1};
        pe_re_title_event(&t, &host, &ev);
    }
    CHECK(t.native_bar_dirty == 0);
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_RIGHT, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_CROSS, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    for (int i = 0; i < 12; ++i) {
        ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_CROSS, .dt_ms = 80};
        pe_re_title_event(&t, &host, &ev);
    }
    CHECK(t.state == RE_TITLE_STATE_RE_MENU && t.active_game == 1 && s_mock_movie_on == 0);

    /* RE2's own menu (TITLE.C): Load Game, New Game, Arrange, Option; the cursor stops at the ends.
     * New Game opens the difficulty choice, which slides in before it takes presses; then the scenario. */
#define TITLE_PRESS(b, ms) do { ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = 0, .dt_ms = 33}; \
        pe_re_title_event(&t, &host, &ev); \
        ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = (b), .dt_ms = (ms)}; \
        pe_re_title_event(&t, &host, &ev); } while (0)
    /* about 48 frames with nothing held: long enough for the option screen's fades (CONFIG.C) */
#define TITLE_SETTLE() do { for (int w_ = 0; w_ < 6; w_++) TITLE_PRESS(0, 100); } while (0)
    CHECK(t.menu_cursor == RE_TITLE_ROW_LOAD);
    TITLE_PRESS(RE_TITLE_UP, 33);
    CHECK(t.menu_cursor == RE_TITLE_ROW_LOAD && t.state == RE_TITLE_STATE_RE_MENU);   /* no wrap */
    TITLE_PRESS(RE_TITLE_DOWN, 33);
    CHECK(t.menu_cursor == RE_TITLE_ROW_NEW);
    TITLE_PRESS(RE_TITLE_CROSS, 33);
    CHECK(t.state == RE_TITLE_STATE_RE_SUBMENU && t.sub_kind == RE_TITLE_SUB_LEVEL && t.slide_dir == 1);
    TITLE_PRESS(RE_TITLE_RIGHT, 33);                                     /* still sliding: ignored */
    CHECK(t.easy == 0);
    TITLE_PRESS(0, 200);
    TITLE_PRESS(RE_TITLE_RIGHT, 33);                                     /* Easy */
    CHECK(t.easy == 1 && t.state == RE_TITLE_STATE_RE_SUBMENU);
    TITLE_PRESS(RE_TITLE_DOWN, 33);                                      /* Exit, then back out */
    TITLE_PRESS(RE_TITLE_CROSS, 33);
    CHECK(t.slide_dir == -1 && t.easy == 0);
    TITLE_PRESS(0, 200);
    CHECK(t.state == RE_TITLE_STATE_RE_MENU && t.menu_cursor == RE_TITLE_ROW_NEW);
    TITLE_PRESS(RE_TITLE_CROSS, 33);
    TITLE_PRESS(0, 200);
    TITLE_PRESS(RE_TITLE_CROSS, 33);                                     /* Normal: on to the scenario */
    CHECK(t.state == RE_TITLE_STATE_RE_SUBMENU && t.sub_kind == RE_TITLE_SUB_SCENARIO);
    TITLE_PRESS(RE_TITLE_DOWN, 33);
    TITLE_PRESS(RE_TITLE_CROSS, 33);
    {
        const char *game_id = NULL;
        int scenario = -1;
        CHECK(pe_re_title_take_action(&t, &game_id, &scenario) == RE_TITLE_ACT_NEW_GAME);
        CHECK(game_id && !strcmp(game_id, "re2") && scenario == 1 && pe_re_title_mode(&t) == 0);
    }
    CHECK(t.return_to_re == 1);
    /* Arrange: its own submenu, then the scenario, chosen as Easy and Arrange */
    t.state = RE_TITLE_STATE_RE_MENU;
    t.menu_cursor = RE_TITLE_ROW_ARRANGE;
    TITLE_PRESS(RE_TITLE_CROSS, 33);
    CHECK(t.sub_kind == RE_TITLE_SUB_ARRANGE);
    TITLE_PRESS(0, 200);
    TITLE_PRESS(RE_TITLE_CROSS, 33);
    TITLE_PRESS(RE_TITLE_CROSS, 33);
    CHECK(pe_re_title_take_action(&t, NULL, NULL) == RE_TITLE_ACT_NEW_GAME &&
          pe_re_title_mode(&t) == (RE_TITLE_MODE_EASY | RE_TITLE_MODE_ARRANGE));
    /* Option: RE2's option screen (CONFIG.C, pe_re_config.c), on the kept settings */
    {
        PeReConfigSettings kept;
        pe_re_config_defaults(&kept);
        pe_re_title_set_settings(&t, &kept);
        t.state = RE_TITLE_STATE_RE_MENU;
        t.menu_cursor = RE_TITLE_ROW_OPTION;
        TITLE_PRESS(RE_TITLE_CROSS, 33);
        TITLE_SETTLE();                                             /* it fades in (CONFIG.C) */
        CHECK(t.state == RE_TITLE_STATE_RE_SUBMENU && t.sub_kind == RE_TITLE_SUB_OPTION && t.cfg &&
              t.cfg->page == PE_RE_CFG_MAIN && t.cfg->cur[PE_RE_CFG_MAIN] == 0);
        TITLE_PRESS(RE_TITLE_DOWN, 33);
        TITLE_PRESS(RE_TITLE_DOWN, 33);
        TITLE_PRESS(RE_TITLE_CROSS, 33);                                 /* SOUND */
        TITLE_SETTLE();                                             /* the page fades out and in */
        CHECK(t.cfg && t.cfg->page == PE_RE_CFG_SOUND);
        TITLE_PRESS(RE_TITLE_DOWN, 33);
        TITLE_PRESS(RE_TITLE_LEFT, 33);                                  /* BGM 100 -> 99, at once */
        int bgm = 0, se = 0;
        pe_re_music_volumes(&bgm, &se);
        CHECK(bgm == 99 && se == 100);
        for (int i = 0; i < 40; ++i) {                                  /* held: repeats, then steps of 10 */
            ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_LEFT, .dt_ms = 33};
            pe_re_title_event(&t, &host, &ev);
        }
        pe_re_music_volumes(&bgm, &se);
        CHECK(bgm < 80 && bgm >= 0 && se == 100);
        TITLE_PRESS(RE_TITLE_CIRCLE, 33);                                /* back to the list */
        TITLE_SETTLE();
        CHECK(t.cfg && t.cfg->page == PE_RE_CFG_MAIN);
        TITLE_PRESS(RE_TITLE_CIRCLE, 33);                                /* and out, keeping it */
        TITLE_SETTLE();                                             /* once it has faded */
        CHECK(t.state == RE_TITLE_STATE_RE_MENU && !t.cfg && t.settings_changed && kept.bgm == bgm);
        TITLE_PRESS(0, 200);
        CHECK(pe_re_title_take_action(&t, NULL, NULL) == RE_TITLE_ACT_NONE);
        pe_re_title_set_settings(&t, NULL);
        t.settings_changed = 0;
    }
    pe_re_music_set_volumes(100, 100);
    /* Continue: RE-Play's own fifth row, there only while a room checkpoint can be resumed */
    t.state = RE_TITLE_STATE_RE_MENU;
    t.menu_cursor = RE_TITLE_ROW_OPTION;
    t.resume.has_continue = 0;
    TITLE_PRESS(RE_TITLE_DOWN, 33);
    CHECK(t.menu_cursor == RE_TITLE_ROW_OPTION);                         /* no row without a checkpoint */
    t.resume.has_continue = 1;
    TITLE_PRESS(RE_TITLE_DOWN, 33);
    CHECK(t.menu_cursor == RE_TITLE_ROW_CONTINUE);
    TITLE_PRESS(RE_TITLE_DOWN, 33);
    CHECK(t.menu_cursor == RE_TITLE_ROW_CONTINUE);                       /* the last row */
    TITLE_PRESS(RE_TITLE_CROSS, 33);
    {
        const char *game_id = NULL;
        int scenario = -1;
        CHECK(pe_re_title_take_action(&t, &game_id, &scenario) == RE_TITLE_ACT_CONTINUE);
        CHECK(game_id && !strcmp(game_id, "re2"));
    }
    t.resume.has_continue = 0;
    t.state = RE_TITLE_STATE_RE_MENU;
    t.menu_cursor = RE_TITLE_ROW_CONTINUE;                               /* the checkpoint went away */
    TITLE_PRESS(RE_TITLE_CROSS, 33);
    CHECK(t.state == RE_TITLE_STATE_RE_SUBMENU && t.sub_kind == RE_TITLE_SUB_OPTION);
    TITLE_SETTLE();
    TITLE_PRESS(RE_TITLE_CIRCLE, 33);
    TITLE_SETTLE();
    CHECK(t.state == RE_TITLE_STATE_RE_MENU && !t.cfg && t.menu_cursor == RE_TITLE_ROW_OPTION);
    t.settings_changed = 0;
#undef TITLE_PRESS
#undef TITLE_SETTLE

    /* 3. Stage 0 skips PE's intro FMV when returning to RE2. */
    ev = (ReHostTitleEvent){.stage = 0, .menu_ready = 0};
    pe_re_title_event(&t, &host, &ev);
    CHECK(ev.skip_intro_video == 1);

    /* 4. 30-second idle triggers attract movie; pressing Cross skips without opening submenu. */
    t.state = RE_TITLE_STATE_RE_MENU;
    t.idle_ms = 0;
    t.wait_release_mask = 0;
    t.prev_buttons = 0;
    for (int i = 0; i < 310; ++i) {
        ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = 0, .dt_ms = 100};
        pe_re_title_event(&t, &host, &ev);
    }
    CHECK(t.state == RE_TITLE_STATE_RE_ATTRACT && s_mock_movie_on == 1);
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_CROSS, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    CHECK(t.state == RE_TITLE_STATE_RE_MENU && s_mock_movie_on == 0);
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_CROSS, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    CHECK(t.state == RE_TITLE_STATE_RE_MENU); /* Cross from skip did not bleed! */

    /* 5. Render stage produces RGB24 output cleanly. */
    ev = (ReHostTitleEvent){.stage = 2, .menu_ready = 1};
    pe_re_title_event(&t, &host, &ev);
    CHECK(s_mock_draw_calls > 0);

    /* The card picker (Load Game) is available even without a session or a room checkpoint. */
    t.menu_cursor = RE_TITLE_ROW_LOAD;
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .dt_ms = 33};
    pe_re_title_event(&t, &host, &ev);
    ev.buttons = RE_TITLE_CROSS;
    pe_re_title_event(&t, &host, &ev);
    CHECK(ev.suppress_native);
    {
        const char *game_id = NULL;
        int scenario = -1;
        CHECK(pe_re_title_take_action(&t, &game_id, &scenario) == RE_TITLE_ACT_LOAD_CARD);
        CHECK(game_id && !strcmp(game_id, "re2") && scenario == 0);
        CHECK(pe_re_title_take_action(&t, NULL, NULL) == RE_TITLE_ACT_NONE);
    }

    /* A game with no scenario list launches New Game directly without a submenu. */
    {
        const ReTitleGameDesc single = {.id = "custom", .label = "CUSTOM GAME", .playable = 1};
        CHECK(pe_re_title_add_game(&t, &single) == 1);
        t.active_game = t.game_count - 1;
        t.state = RE_TITLE_STATE_RE_MENU;
        t.menu_cursor = 0;
        t.wait_release_mask = 0;
        t.prev_buttons = 0;
        ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_CROSS, .dt_ms = 33};
        pe_re_title_event(&t, &host, &ev);
        const char *game_id = NULL;
        int scenario = -1;
        CHECK(t.state == RE_TITLE_STATE_RE_MENU);
        CHECK(pe_re_title_take_action(&t, &game_id, &scenario) == RE_TITLE_ACT_NEW_GAME);
        CHECK(game_id && !strcmp(game_id, "custom") && scenario == 0);
    }

    pe_re_title_shutdown(&t);
}

static void test_re2_rig_mapping(void) {
    /* Guard against swapping chest/pelvis or arms/legs in RE2 human retargeting. The rig names
     * joints; the host maps them to its bones (PE1: pe1_skin_packer.c, g_pe1_skeleton). */
    const PeImpRig *r = &g_re2_human_rig;
    CHECK(r->parts == 15);
    CHECK(r->part[0].bone == PE_JOINT_CHEST);   /* RE2 bone 0 = chest */
    CHECK(r->part[1].bone == PE_JOINT_HIPS);    /* RE2 bone 1 = pelvis/hips */
    CHECK(r->part[2].bone == PE_JOINT_THIGH_L && r->part[3].bone == PE_JOINT_SHIN_L &&
          r->part[4].bone == PE_JOINT_FOOT_L);  /* RE2 bones 2..4 = one leg */
    CHECK(r->part[5].bone == PE_JOINT_THIGH_R && r->part[6].bone == PE_JOINT_SHIN_R &&
          r->part[7].bone == PE_JOINT_FOOT_R);  /* RE2 bones 5..7 = the other */
    CHECK(r->part[8].bone == PE_JOINT_HEAD);    /* RE2 bone 8 = head */
    CHECK(r->part[9].bone == PE_JOINT_UPPER_ARM_L && r->part[10].bone == PE_JOINT_FOREARM_L &&
          r->part[11].bone == PE_JOINT_HAND_L); /* RE2 bones 9..11 = one arm */
    CHECK(r->part[12].bone == PE_JOINT_UPPER_ARM_R && r->part[13].bone == PE_JOINT_FOREARM_R &&
          r->part[14].bone == PE_JOINT_HAND_R); /* RE2 bones 12..14 = the other */
}

/* Aya's own clips in a battle (pe_re_reaction.c, RE2's rules): a zombie's hold from the front plays its
 * second sub set's move 0 once then 1 over and over, from behind 3 then 4; let go 2 or 5, then nothing;
 * a lying zombie's (type bit 1) 6, 7, 8 and 10, 11, 12; killed while held 13 then 14 (15, 16 behind);
 * killed otherwise her own move 2, lying still at its end. A borrowed set is the lender's. Roaches: 0
 * then 1; plants: 0 then 1, let go 4, killed 2 held. A dog's hold has no RE2 clip; a game with no rules
 * shows nothing. */
static int fake_length(void *ctx, const char *asset, unsigned move) {
    (void)ctx;
    if (strstr(asset, "/moves")) return move == 2 ? 40 : 0;
    if (strcmp(asset, "re2:enemy/em10/sub1") && strcmp(asset, "re2:enemy/em29/sub1") &&
        strcmp(asset, "re2:enemy/em2e/sub1"))
        return 0;
    return move < 17 ? 10 + (int)move : 0;
}
static void test_player_reaction(void) {
    PeRePlayerState st = {sizeof st, PE_RE_PLAYER_HELD, 3, 0, 0};
    PeReReactFoe zombie = {0x10, 0, 0}, lying = {0x10, 1, 0}, lent = {0x15, 0, 0x10};
    PeRePlayerClip c;
    CHECK(pe_re_player_reaction("re2", &st, &zombie, 0, fake_length, NULL, &c));
    CHECK(!strcmp(c.asset, "re2:enemy/em10/sub1") && c.move == 0 && c.frame == 0 && !c.loop);
    st.frames = 9;
    CHECK(pe_re_player_reaction("re2", &st, &zombie, 0, fake_length, NULL, &c) && c.move == 0 && c.frame == 9);
    st.frames = 10 + 11 + 3;      /* move 0 is 10 frames, move 1 is 11: the second round of the struggle */
    CHECK(pe_re_player_reaction("re2", &st, &zombie, 0, fake_length, NULL, &c) && c.move == 1 && c.loop && c.frame == 3);
    CHECK(pe_re_player_reaction("re2", &st, &lent, 0, fake_length, NULL, &c) && !strcmp(c.asset, "re2:enemy/em10/sub1"));
    st.frames = 16 + 2;           /* lying: 6 is 16 frames, then 7 */
    CHECK(pe_re_player_reaction("re2", &st, &lying, 0, fake_length, NULL, &c) && c.move == 7 && c.frame == 2 && c.loop);
    st.behind = 1, st.frames = 14;
    CHECK(pe_re_player_reaction("re2", &st, &zombie, 0, fake_length, NULL, &c) && c.move == 4 && c.frame == 1);
    CHECK(pe_re_player_reaction("re2", &st, &lying, 0, fake_length, NULL, &c) && c.move == 10 && c.frame == 14);
    st.state = PE_RE_PLAYER_LET_GO, st.frames = 2;
    CHECK(pe_re_player_reaction("re2", &st, &zombie, 0, fake_length, NULL, &c) && c.move == 5 && c.frame == 2);
    CHECK(pe_re_player_reaction("re2", &st, &lying, 0, fake_length, NULL, &c) && c.move == 12);
    st.frames = 15;               /* move 5 is over: back to her own pose */
    CHECK(!pe_re_player_reaction("re2", &st, &zombie, 0, fake_length, NULL, &c));
    st.state = PE_RE_PLAYER_DIED_HELD, st.behind = 0, st.frames = 23 + 30;
    /* move 14 is 24 frames + 12-frame pause: frame 30 sits in the pause holding frame 23, frame 38 wraps to frame 2 */
    CHECK(pe_re_player_reaction("re2", &st, &zombie, 0, fake_length, NULL, &c) && c.move == 14 && !c.loop && c.frame == 23);
    st.frames = 23 + 36 + 2;
    CHECK(pe_re_player_reaction("re2", &st, &zombie, 0, fake_length, NULL, &c) && c.move == 14 && !c.loop && c.frame == 2);
    CHECK(pe_re_player_reaction("re2", &st, &lying, 0, fake_length, NULL, &c) && c.move == 14);
    const PeReReactFoe licker = {0x22, 0, 0}, dog = {0x20, 0, 0}, roach = {0x29, 0, 0}, plant = {0x2E, 0, 0};
    st.state = PE_RE_PLAYER_DIED, st.frames = 100;
    CHECK(pe_re_player_reaction("re2", &st, &licker, 1, fake_length, NULL, &c));
    CHECK(!strcmp(c.asset, "re2:player/pl01/moves") && c.move == 2 && c.frame == 39 && !c.loop);
    CHECK(pe_re_player_reaction("re2", &st, NULL, 0, fake_length, NULL, &c) && !strcmp(c.asset, "re2:player/pl00/moves"));
    st.state = PE_RE_PLAYER_DIED_HELD;   /* held by an enemy RE2's rules have no kill clips for: her own death */
    CHECK(pe_re_player_reaction("re2", &st, &roach, 12, fake_length, NULL, &c) && !strcmp(c.asset, "re2:player/pl0c/moves"));
    CHECK(pe_re_player_reaction("re2", &st, &plant, 0, fake_length, NULL, &c) && c.move == 2 && c.frame == 11 && !c.loop);
    st.state = PE_RE_PLAYER_HELD, st.frames = 10 + 11 * 5 + 4, st.behind = 1;
    CHECK(pe_re_player_reaction("re2", &st, &roach, 0, fake_length, NULL, &c) && c.move == 1 && c.frame == 4 && c.loop);
    CHECK(pe_re_player_reaction("re2", &st, &plant, 0, fake_length, NULL, &c) && !strcmp(c.asset, "re2:enemy/em2e/sub1") &&
          c.move == 1);
    st.state = PE_RE_PLAYER_LET_GO, st.frames = 3;
    CHECK(pe_re_player_reaction("re2", &st, &plant, 0, fake_length, NULL, &c) && c.move == 4 && c.frame == 3);
    CHECK(!pe_re_player_reaction("re2", &st, &roach, 0, fake_length, NULL, &c));
    st.state = PE_RE_PLAYER_HELD, st.frames = 0;
    CHECK(!pe_re_player_reaction("re2", &st, &dog, 0, fake_length, NULL, &c));
    const PeReReactFoe other = {0x11, 0, 0};
    CHECK(!pe_re_player_reaction("re2", &st, &other, 0, fake_length, NULL, &c));   /* em11's set not imported */
    CHECK(!pe_re_player_reaction("re3", &st, &zombie, 0, fake_length, NULL, &c));
    st.state = PE_RE_PLAYER_FREE;
    CHECK(!pe_re_player_reaction("re2", &st, &zombie, 0, fake_length, NULL, &c));
}

/* Struck by blows she lives through (pe_re_reaction.c, RE2): a stagger is her own 5, a push to the side
 * her own 3 from the front and 4 from behind; Mr. X's punches his 2 for 4 frames then 3 at twice the speed (from
 * behind 4, 1 twice as fast, her own 6); the Super Tyrant's push its 3 then 4 fast; G's first form knocks
 * her down: 2, 3, lying in 4 for her down time (30 frames at full life, 160 at a tenth) less 5 a press
 * (3 knocked forward), then 1 and her own 6. A licker's claw shows no clip; a blow the rules don't name
 * shows none. Own moves here last 20 + move frames, the enemies' second sets 10 + move. */
static int struck_length(void *ctx, const char *asset, unsigned move) {
    (void)ctx;
    if (strstr(asset, "/moves")) return 20 + (int)move;
    if (strcmp(asset, "re2:enemy/em2a/sub1") && strcmp(asset, "re2:enemy/em2b/sub1") &&
        strcmp(asset, "re2:enemy/em30/sub1") && strcmp(asset, "re2:enemy/em20/sub1") && strcmp(asset, "re2:enemy/em33/sub1"))
        return 0;
    return 10 + (int)move;
}
static void test_player_struck(void) {
    PeRePlayerState st = {sizeof st, PE_RE_PLAYER_STRUCK, 2, 0, 3, -1, 1, 1000, 0};
    const PeReReactFoe spider = {0x26, 0, 0}, dog = {0x20, 0, 0}, licker = {0x24, 0, 0}, mr_x = {0x2A, 0, 0},
                       tyrant = {0x2B, 0, 0}, g1 = {0x30, 0, 0};
    PeRePlayerClip c;
    CHECK(pe_re_player_reaction("re2", &st, &spider, 0, struck_length, NULL, &c) &&
          !strcmp(c.asset, "re2:player/pl00/moves") && c.move == 5 && c.frame == 3 && !c.loop);
    st.frames = 25;                                         /* the stagger is over */
    CHECK(!pe_re_player_reaction("re2", &st, &spider, 0, struck_length, NULL, &c));
    st.frames = 0;
    CHECK(pe_re_player_reaction("re2", &st, &dog, 0, struck_length, NULL, &c) && c.move == 3);
    st.behind = 1;
    CHECK(pe_re_player_reaction("re2", &st, &dog, 0, struck_length, NULL, &c) && c.move == 4);
    st.behind = 0, st.blow = 7;
    CHECK(pe_re_player_reaction("re2", &st, &licker, 0, struck_length, NULL, &c) && c.move == 5);
    st.blow = 32;
    CHECK(pe_re_player_reaction("re2", &st, &licker, 0, struck_length, NULL, &c) && c.move == 3);
    st.blow = 15;                                           /* its claw: no clip of hers */
    CHECK(!pe_re_player_reaction("re2", &st, &licker, 0, struck_length, NULL, &c));
    st.blow = 6, st.frames = 3;                             /* 2 only while she blends in: 4 frames */
    CHECK(pe_re_player_reaction("re2", &st, &mr_x, 0, struck_length, NULL, &c) && !strcmp(c.asset, "re2:enemy/em2a/sub1") &&
          c.move == 2 && c.frame == 3);
    st.frames = 4 + 3;                                      /* 3 is 13 frames, played in 7 */
    CHECK(pe_re_player_reaction("re2", &st, &mr_x, 0, struck_length, NULL, &c) && c.move == 3 && c.frame == 6);
    st.frames = 4 + 7;
    CHECK(!pe_re_player_reaction("re2", &st, &mr_x, 0, struck_length, NULL, &c));
    st.behind = 1, st.frames = 14 + 6 + 2;                  /* 4, then 1 (11 in 6), then her own 6 */
    CHECK(pe_re_player_reaction("re2", &st, &mr_x, 0, struck_length, NULL, &c) &&
          !strcmp(c.asset, "re2:player/pl00/moves") && c.move == 6 && c.frame == 25 - 2);   /* up again: from its last frame to its first */
    st.behind = 0, st.blow = 12, st.frames = 0;
    CHECK(pe_re_player_reaction("re2", &st, &mr_x, 0, struck_length, NULL, &c) && c.move == 5 &&
          !strcmp(c.asset, "re2:player/pl00/moves"));
    st.blow = 99;
    CHECK(!pe_re_player_reaction("re2", &st, &mr_x, 0, struck_length, NULL, &c));
    st.blow = 8, st.frames = 5 + 1;                         /* 5 frames of its 3 at twice the speed */
    CHECK(pe_re_player_reaction("re2", &st, &tyrant, 0, struck_length, NULL, &c) && c.move == 4 && c.frame == 2);
    st.blow = 9, st.frames = 0;
    CHECK(pe_re_player_reaction("re2", &st, &tyrant, 0, struck_length, NULL, &c) && c.move == 5);
    st.blow = 8, st.behind = 1, st.frames = 16 + 6 + 2;     /* 6, 2 (12 in 6), then up at twice the speed */
    CHECK(pe_re_player_reaction("re2", &st, &tyrant, 0, struck_length, NULL, &c) && c.move == 6 && c.frame == 25 - 4 &&
          !strcmp(c.asset, "re2:player/pl00/moves"));
    st.behind = 0;

    /* Claire is handed her own archive's clips; and all but the room's are lined up with their player standing */
    {
        const PeReGamePack *pack = pe_re_game_pack("re2");
        const PeReReactRules *rules = pe_re_react_rules("re2");
        char id[PE_IMP_ID_MAX], stand[PE_IMP_ID_MAX];
        CHECK(!rules->asset(PE_RE_REACT_FOE_SUB1, 0x30, 1, id, sizeof id) && !strcmp(id, "re2:enemy/em30-cdemd1/sub1"));
        CHECK(pack->moves_stand(id, stand, sizeof stand) == 2 && !strcmp(stand, "re2:weapon/pl01w00/moves"));
        CHECK(!rules->asset(PE_RE_REACT_FOE_SUB1, 0x30, 0, id, sizeof id) && !strcmp(id, "re2:enemy/em30/sub1"));
        CHECK(pack->moves_stand(id, stand, sizeof stand) == 2 && !strcmp(stand, "re2:weapon/pl00w00/moves"));
        CHECK(pack->moves_stand("re2:player/pl01/moves", stand, sizeof stand) == 2 && !strcmp(stand, "re2:weapon/pl01w00/moves"));
        /* a room's moves for her: 2-02's go on from her crouch, so their first frame is no standing pose */
        CHECK(pack->moves_stand("re2:roomanim/202-0-p0", stand, sizeof stand) == 2 && !strcmp(stand, "re2:weapon/pl00w00/moves"));
        CHECK(pack->moves_stand("re2:roomanim/202-0-p1", stand, sizeof stand) == 2 && !strcmp(stand, "re2:weapon/pl01w00/moves"));
        /* 6-04: Leon holds Ada (0x1C) and they kiss (0x1D); not his other moves there, nor Claire's */
        PeReSceneHold hold = {-1, {-1, -1, -1}};
        CHECK(pack->scene_touch("re2:roomanim/604-0-p0", 0x1C, &hold) && pack->scene_touch("re2:roomanim/604-0-p0", 0x1D, &hold));
        CHECK(!pack->scene_touch("re2:roomanim/604-0-p0", 0x11, &hold) && !pack->scene_touch("re2:roomanim/604-0-p1", 0x1D, &hold));
        CHECK(pack->scene_touch("re2:roomanim/604-0-p0", 0x1D, &hold) && hold.back == 12 && hold.left[1] < 0 && hold.close_up);
        const int kiss = hold.left[0];
        CHECK(pack->scene_touch("re2:roomanim/604-0-p0", 0x1C, &hold) && hold.left[1] < 0 && hold.left[0] < kiss && hold.palm[1] > 0);
        CHECK(hold.lean[0] < 0 && hold.elbow[1] > 0 && hold.close_up);            /* in towards her, the elbow down */
        CHECK(pack->scene_touch("re2:roomanim/611-0-p0", 0x15, &hold) && !hold.back && !hold.left[0] && !hold.left[1] && !hold.left[2] && !hold.fingers[0] && !hold.palm[1] && !hold.lean[0] && !hold.elbow[1] && !hold.close_up);
        static const struct { const char *asset; int first, last; } held[] = {
            {"re2:roomanim/611-0-p0", 0x15, 0x16}, {"re2:roomanim/611-0-p0", 0x1C, 0x1C}, {"re2:roomanim/505-0-p0", 0x15, 0x16},
            {"re2:roomanim/10e-0-p1", 0x0E, 0x13}, {"re2:roomanim/21b-0-p1", 0x1E, 0x23}, {"re2:roomanim/21b-0-p1", 0x12, 0x12},
            {"re2:roomanim/40e-0-p1", 0x18, 0x1A}};
        for (size_t i = 0; i < sizeof held / sizeof *held; i++) {
            for (int m = held[i].first; m <= held[i].last; m++) CHECK(pack->scene_touch(held[i].asset, (unsigned)m, &hold));
            CHECK(!pack->scene_touch(held[i].asset, (unsigned)held[i].first - 1, &hold) && !pack->scene_touch(held[i].asset, (unsigned)held[i].last + 1, &hold));
        }
        CHECK(pack->moves_stand("re2:roomanim/202-0", stand, sizeof stand) < 0);
        CHECK(pack->moves_stand("re2:enemy/em30/own", stand, sizeof stand) < 0);
        /* a script's move from her sub set 0 is the gun's in her hand, or the empty hand's */
        CHECK(!pe_re_game_pack_hand_moves(pack, 0, 2, stand, sizeof stand) && !strcmp(stand, "re2:weapon/pl00w02/moves"));
        CHECK(!pe_re_game_pack_hand_moves(pack, 0, 0, stand, sizeof stand) && !strcmp(stand, "re2:weapon/pl00w00/moves"));
        CHECK(!pe_re_game_pack_hand_moves(pack, 1, 0x40, stand, sizeof stand) && !strcmp(stand, "re2:weapon/pl01w00/moves"));
    }

    /* G's second form: its swing pushes her, its claws stagger her, its lunge pushes her back from either side; its
     * third form's combo plays the push without moving her, and its last blow knocks her down */
    {
        const PeReReactFoe g2 = {0x31, 0, 0}, g3 = {0x33, 0, 0};
        static const struct { int kind, blow, behind, move; double slide; } k[] = {
            {0x31, 6, 0, 3, -200}, {0x31, 7, 1, 4, 200}, {0x31, 12, 0, 5, 0}, {0x31, 13, 1, 5, 0},
            {0x31, 11, 0, 3, -200}, {0x31, 11, 1, 3, -200}, {0x33, 7, 0, 3, -200}, {0x33, 9, 0, 3, 0},
            {0x33, 9, 1, 4, 0}, {0x33, 0x109, 0, 2, -800}, {0x33, 0x109, 1, 5, 400}};
        for (size_t i = 0; i < sizeof k / sizeof *k; i++) {
            st.blow = k[i].blow, st.behind = k[i].behind, st.frames = 0;
            CHECK(pe_re_player_reaction("re2", &st, k[i].kind == 0x31 ? &g2 : &g3, 0, struck_length, NULL, &c) &&
                  c.move == (unsigned)k[i].move && c.slide == k[i].slide);
        }
        st.behind = 0;
    }

    /* the giant spider's bite, the moth's body and a dog push her aside by side, 200 (Em25_Pl_to_dmg, Em3a_Pl_to_dmg); a death
     * of any of them but the dog's own kill is her plain one, her 2 (Em20_Pl_to_die, Em25_Pl_to_die) */
    for (int k = 0; k < 3; k++) {
        const PeReReactFoe foe = {(int[]){0x20, 0x25, 0x3A}[k], 0, 0};
        PeRePlayerState s2 = st;
        s2.state = PE_RE_PLAYER_STRUCK, s2.blow = (int[]){20, 1, 4}[k], s2.frames = 0;
        for (s2.behind = 0; s2.behind < 2; s2.behind++)
            CHECK(pe_re_player_reaction("re2", &s2, &foe, 0, struck_length, NULL, &c) && c.move == 3u + s2.behind &&
                  c.slide == (s2.behind ? 200 : -200));
        s2.state = PE_RE_PLAYER_DIED, s2.behind = 0;
        CHECK(pe_re_player_reaction("re2", &s2, &foe, 0, struck_length, NULL, &c) && c.move == 2 && !strcmp(c.asset, "re2:player/pl00/moves"));
    }

    /* the plants' arm pushes her aside, as a dog does (EM2E Em2e_Pl_to_dmg); its catch and bite are not blows that push her */
    {
        const PeReReactFoe ivy = {0x2E, 0, 0}, poison = {0x39, 0, 0};
        st.blow = 2, st.frames = 0, st.behind = 0;
        CHECK(pe_re_player_reaction("re2", &st, &ivy, 0, struck_length, NULL, &c) && c.move == 3 && c.slide == -200 &&
              !strcmp(c.asset, "re2:player/pl00/moves"));
        st.behind = 1;
        CHECK(pe_re_player_reaction("re2", &st, &poison, 0, struck_length, NULL, &c) && c.move == 4 && c.slide == 200);
        st.frames = 3;
        CHECK(pe_re_player_reaction("re2", &st, &ivy, 0, struck_length, NULL, &c) && c.move == 4 && !c.slide);
        st.blow = 9, st.frames = 0, st.behind = 0;
        CHECK(!pe_re_player_reaction("re2", &st, &ivy, 0, struck_length, NULL, &c) || c.move != 3 || !c.slide);
        st.blow = 0;
    }

    /* G's knock-back from the front: 4 frames of its 2, its 13 frames of 3, and she stands: no fall */
    PeReReactMemo memo = {-1, 0, 0, 0};
    st.blow = 3, st.frames = 4 + 12;
    CHECK(pe_re_player_reaction_ex("re2", &st, &g1, 0, struck_length, NULL, &memo, &c) && c.move == 3 && c.frame == 12);
    st.frames = 4 + 13;
    CHECK(!pe_re_player_reaction_ex("re2", &st, &g1, 0, struck_length, NULL, &memo, &c));
    /* a wall met on frame 2 (in the 2): its 0 (10 frames), then lying in 4 from frame 12 */
#define G1_WALL() (memset(&memo, 0, sizeof memo), memo.lie_step = -1, st.frames = 2, st.wall = 1, \
                   pe_re_player_reaction_ex("re2", &st, &g1, 0, struck_length, NULL, &memo, &c) && c.move == 0 && \
                   c.frame == 0 && !c.slide && (st.wall = 0, 1))
    CHECK(G1_WALL());
    st.frames = 12 + 30;
    CHECK(pe_re_player_reaction_ex("re2", &st, &g1, 0, struck_length, NULL, &memo, &c) && c.move == 4 && c.loop);
    st.frames = 12 + 31;                                    /* her 30 frames are up: getting up */
    CHECK(pe_re_player_reaction_ex("re2", &st, &g1, 0, struck_length, NULL, &memo, &c) && c.move == 1 && c.frame == 0);
    st.frames = 12 + 31 + 11 + 4;
    CHECK(pe_re_player_reaction_ex("re2", &st, &g1, 0, struck_length, NULL, &memo, &c) &&
          !strcmp(c.asset, "re2:player/pl00/moves") && c.move == 6 && c.frame == 25 - 4);
    st.presses = 2;                                         /* presses before she lay down don't count */
    CHECK(G1_WALL());
    st.frames = 12;
    CHECK(pe_re_player_reaction_ex("re2", &st, &g1, 0, struck_length, NULL, &memo, &c) && c.move == 4);
    st.frames = 12 + 10, st.presses = 6;                    /* 4 presses lying: 30 - 20 */
    CHECK(pe_re_player_reaction_ex("re2", &st, &g1, 0, struck_length, NULL, &memo, &c) && c.move == 4);
    st.frames = 12 + 11;
    CHECK(pe_re_player_reaction_ex("re2", &st, &g1, 0, struck_length, NULL, &memo, &c) && c.move == 1 && c.frame == 0);
    st.frames = 12 + 11 + 5, st.presses = 40;               /* up: more presses change nothing */
    CHECK(pe_re_player_reaction_ex("re2", &st, &g1, 0, struck_length, NULL, &memo, &c) && c.move == 1 && c.frame == 5);
    st.presses = 0, st.life = 100;                          /* a tenth of her life: 160 frames down */
    CHECK(G1_WALL());
    st.frames = 12 + 160;
    CHECK(pe_re_player_reaction_ex("re2", &st, &g1, 0, struck_length, NULL, &memo, &c) && c.move == 4);
    st.frames = 12 + 161;
    CHECK(pe_re_player_reaction_ex("re2", &st, &g1, 0, struck_length, NULL, &memo, &c) && c.move == 1);
    /* a wall once she is in its 3 changes nothing; nor one with no memo to keep it */
    memset(&memo, 0, sizeof memo), memo.lie_step = -1, st.life = 1000, st.frames = 6, st.wall = 1;
    CHECK(pe_re_player_reaction_ex("re2", &st, &g1, 0, struck_length, NULL, &memo, &c) && c.move == 3 && !memo.wall_at &&
          !c.wall_counts);
    st.frames = 2;
    CHECK(pe_re_player_reaction("re2", &st, &g1, 0, struck_length, NULL, &c) && c.move == 2);
    st.wall = 0;
#undef G1_WALL
    /* how she slides: speed this frame along her facing (minus: back), RE2's Spd_x */
    st.behind = 0, st.blow = -1;
#define SLIDE(foe, fr, v) (st.frames = (fr), pe_re_player_reaction_ex("re2", &st, &(foe), 0, struck_length, NULL, &memo, &c) && \
                           c.slide == (v))
    memset(&memo, 0, sizeof memo), memo.lie_step = -1;
    CHECK(SLIDE(dog, 0, -200) && SLIDE(dog, 2, -200) && SLIDE(dog, 3, 0) && !c.slide_by_foe);   /* pushed aside */
    st.behind = 1;
    CHECK(SLIDE(dog, 1, 200));
    st.behind = 0, st.blow = 3;
    CHECK(SLIDE(g1, 0, -800) && c.wall_counts && SLIDE(g1, 1, -650) && SLIDE(g1, 3, -350) && SLIDE(g1, 4, -200) &&
          !c.wall_counts && SLIDE(g1, 5, -185) && SLIDE(g1, 16, -20));
    st.behind = 1;                                          /* knocked forward: 20 less, twice, then 50 */
    CHECK(SLIDE(g1, 0, 400) && SLIDE(g1, 2, 360) && SLIDE(g1, 3, 310) && SLIDE(g1, 9, 10) && SLIDE(g1, 10, 0) &&
          !c.wall_counts);
    st.behind = 0, st.blow = 8;                             /* the Super Tyrant's dash: along its own facing */
    CHECK(SLIDE(tyrant, 0, 700) && c.slide_by_foe && SLIDE(tyrant, 5, 200) && SLIDE(tyrant, 6, 190));
    st.blow = 6;
    CHECK(SLIDE(mr_x, 0, -600) && SLIDE(mr_x, 4, -152) && SLIDE(mr_x, 5, -137));
    st.blow = -1;
    CHECK(SLIDE(spider, 0, 0));                             /* a stagger: she stays put */
#undef SLIDE
    st.behind = 0, st.wall = 0;
    st.behind = 1, st.life = 1000, st.frames = 15 + 2;      /* knocked forward: 5, then lying in 4 */
    CHECK(pe_re_player_reaction("re2", &st, &g1, 0, struck_length, NULL, &c) && c.move == 4 && c.loop);

    /* killed by a dog's leap from the front (its move 23): the dog's 0, held at its end; by a bite, her own death */
    st.state = PE_RE_PLAYER_DIED, st.behind = 0, st.frames = 50, st.blow = 23;
    CHECK(pe_re_player_reaction("re2", &st, &dog, 0, struck_length, NULL, &c) && !strcmp(c.asset, "re2:enemy/em20/sub1") &&
          c.move == 0 && c.frame == 9 && !c.loop);
    st.behind = 1, st.blow = 20;
    CHECK(pe_re_player_reaction("re2", &st, &dog, 0, struck_length, NULL, &c) && !strcmp(c.asset, "re2:player/pl00/moves") &&
          c.move == 2);

    /* a battle built before the later fields: no blow (any rule still fits), full life */
    const PeRePlayerState old = {offsetof(PeRePlayerState, blow), PE_RE_PLAYER_STRUCK, 2, 0, 1, 0, 0, 0, 0};
    CHECK(pe_re_player_reaction("re2", &old, &spider, 0, struck_length, NULL, &c) && c.move == 5);
    CHECK(!pe_re_player_reaction("re2", &old, &licker, 0, struck_length, NULL, &c));
}

/* The kills and blows of RE2's bosses and later forms (pe_re_reaction.c). Her own moves here last 20 +
 * move frames, the enemies' second sets 40 + move (the Tyrant's 150 + move), the room's 30 + move. */
static int kill_length(void *ctx, const char *asset, unsigned move) {
    (void)ctx;
    if (strstr(asset, "/moves")) return 20 + (int)move;
    if (!strcmp(asset, "test:room")) return 30 + (int)move;
    if (!strcmp(asset, "re2:enemy/em2b/sub1")) return 150 + (int)move;
    if (strstr(asset, "re2:enemy/em") && strstr(asset, "/sub1")) return 40 + (int)move;
    return 0;
}
static int kill_clip(int state, int kind, int blow, int behind, unsigned frames, const char *room, PeRePlayerClip *c) {
    const PeRePlayerState st = {sizeof st, state, 2, behind, frames, blow, 0, 0, 0};
    const PeReReactFoe foe = {kind, 0, 0, room};
    return pe_re_player_reaction("re2", &st, &foe, 0, kill_length, NULL, c);
}
#define KILLS(kind, blow, f, mv, fr) (kill_clip(PE_RE_PLAYER_DIED, kind, blow, 0, f, NULL, &c) && c.move == (mv) && \
                                      c.frame == (fr) && !c.loop)
static void test_boss_kills(void) {
    PeRePlayerClip c;
    /* the alligator: her own 2 held 14 frames, then its 1 held; touching it, its 0 from frame 3 */
    CHECK(KILLS(0x23, 4, 5, 2, 0) && !strcmp(c.asset, "re2:player/pl00/moves"));
    CHECK(KILLS(0x23, 4, 14 + 3, 1, 3) && !strcmp(c.asset, "re2:enemy/em23/sub1"));
    CHECK(KILLS(0x23, 4, 500, 1, 40));
    CHECK(KILLS(0x23, 0, 0, 0, 3) && KILLS(0x23, 0, 500, 0, 39));
    /* Mr. X's grab: 3 to frame 26 (at half speed from 6), 0 from 16 held 36, 5 to frame 12 held */
    CHECK(KILLS(0x2A, 2, 2, 3, 2) && KILLS(0x2A, 2, 6 + 4, 3, 8));
    CHECK(KILLS(0x2A, 2, 48 + 5, 0, 21) && KILLS(0x2A, 2, 48 + 24 + 10, 0, 39));
    CHECK(KILLS(0x2A, 2, 48 + 60 + 2, 5, 2) && KILLS(0x2A, 2, 1000, 5, 12));
    /* the Tyrant's: hurt as it draws her in, then its 0 to frame 108, held */
    CHECK(KILLS(0x2B, 9, 4, 5, 4) && KILLS(0x2B, 9, 35, 5, 9));
    CHECK(KILLS(0x2B, 9, 36 + 30, 0, 30) && KILLS(0x2B, 9, 1000, 0, 108) && KILLS(0x2B, 4, 1000, 0, 108));
    /* G's later forms */
    CHECK(KILLS(0x30, 6, 3, 7, 3) && KILLS(0x31, 5, 3, 0, 3) && KILLS(0x33, 7, 3, 6, 3));
    CHECK(KILLS(0x34, 27, 41 + 2, 2, 2) && !strcmp(c.asset, "re2:enemy/em34/sub1") && KILLS(0x34, 3, 1000, 0, 39) && KILLS(0x34, 4, 3, 0, 3));
    CHECK(KILLS(0x36, 0, 1000, 0, 39));
    /* other blows of theirs: her own death */
    CHECK(kill_clip(PE_RE_PLAYER_DIED, 0x2A, 12, 0, 3, NULL, &c) && !strcmp(c.asset, "re2:player/pl00/moves"));
    CHECK(kill_clip(PE_RE_PLAYER_DIED, 0x30, 2, 0, 3, NULL, &c) && !strcmp(c.asset, "re2:player/pl00/moves"));

    /* the alligator's bites she lives through, on the room's own moves: none without them */
    CHECK(!kill_clip(PE_RE_PLAYER_STRUCK, 0x23, 4, 0, 2, NULL, &c));
    CHECK(kill_clip(PE_RE_PLAYER_STRUCK, 0x23, 4, 0, 2, "test:room", &c) && !strcmp(c.asset, "test:room") &&
          c.move == 0x12 && c.frame == 2);
    CHECK(kill_clip(PE_RE_PLAYER_STRUCK, 0x23, 4, 0, 4 + 3, "test:room", &c) && c.move == 0x13 && c.frame == 6);
    CHECK(!kill_clip(PE_RE_PLAYER_STRUCK, 0x23, 4, 0, 4 + 25, "test:room", &c));
    CHECK(kill_clip(PE_RE_PLAYER_STRUCK, 0x23, 4, 1, 50 + 24 + 3, "test:room", &c) &&
          !strcmp(c.asset, "re2:player/pl00/moves") && c.move == 6 && c.frame == 25 - 3);
    /* the adult G's strike: its 0; G4's bite: its 1, 2, then her own 6 */
    CHECK(kill_clip(PE_RE_PLAYER_STRUCK, 0x28, 1, 0, 3, NULL, &c) && !strcmp(c.asset, "re2:enemy/em28/sub1") && c.move == 0);
    CHECK(kill_clip(PE_RE_PLAYER_STRUCK, 0x34, 27, 0, 41 + 42 + 1, NULL, &c) && c.move == 6 &&
          !strcmp(c.asset, "re2:player/pl00/moves"));
    /* crows clinging: their 0 then 1 over and over; let go, 2 */
    CHECK(kill_clip(PE_RE_PLAYER_HELD, 0x21, -1, 0, 40 + 5, NULL, &c) && !strcmp(c.asset, "re2:enemy/em21/sub1") &&
          c.move == 1 && c.loop && c.frame == 5);
    CHECK(kill_clip(PE_RE_PLAYER_LET_GO, 0x21, -1, 0, 3, NULL, &c) && c.move == 2 && c.frame == 3);
    /* the G young: its 0 over and over, 4 off her; its kill: 1 over and over for 61 frames, 2 for 60, then 3 to
     * its end */
    CHECK(kill_clip(PE_RE_PLAYER_HELD, 0x27, -1, 0, 5, NULL, &c) && !strcmp(c.asset, "re2:enemy/em27/sub1") && c.move == 0 && c.loop);
    CHECK(kill_clip(PE_RE_PLAYER_LET_GO, 0x27, -1, 0, 5, NULL, &c) && c.move == 4);
    CHECK(kill_clip(PE_RE_PLAYER_DIED, 0x2E, 10, 0, 3, NULL, &c) && !strcmp(c.asset, "re2:enemy/em2e/sub1") && c.move == 0 && c.frame == 3);
    CHECK(kill_clip(PE_RE_PLAYER_DIED, 0x2E, 10, 0, 900, NULL, &c) && c.move == 2 && !c.loop);
    CHECK(kill_clip(PE_RE_PLAYER_DIED, 0x2E, 2, 0, 3, NULL, &c) && !strcmp(c.asset, "re2:player/pl00/moves"));   /* one the wrong way round */
    CHECK(kill_clip(PE_RE_PLAYER_DIED_HELD, 0x27, 8, 0, 60, NULL, &c) && c.move == 1 && c.loop);
    CHECK(kill_clip(PE_RE_PLAYER_DIED_HELD, 0x27, 8, 0, 61, NULL, &c) && c.move == 2 && c.frame == 0);
    CHECK(kill_clip(PE_RE_PLAYER_DIED_HELD, 0x27, 8, 0, 121 + 4, NULL, &c) && c.move == 3 && c.frame == 4 && !c.loop);
    CHECK(kill_clip(PE_RE_PLAYER_DIED_HELD, 0x27, 8, 0, 900, NULL, &c) && c.move == 3 && c.frame > 4);
    /* the moth: 1 then 2 over and over, let go 3; killed by it, her own death */
    CHECK(kill_clip(PE_RE_PLAYER_HELD, 0x3A, -1, 0, 5, NULL, &c) && !strcmp(c.asset, "re2:enemy/em3a/sub1") && c.move == 1);
    CHECK(kill_clip(PE_RE_PLAYER_LET_GO, 0x3A, -1, 0, 5, NULL, &c) && c.move == 3);
    CHECK(kill_clip(PE_RE_PLAYER_DIED_HELD, 0x3A, 10, 0, 5, NULL, &c) && !strcmp(c.asset, "re2:player/pl00/moves"));
}
#undef KILLS

/* Those kills' own shakes, in place of her death's (pe_re_feedback.c): a STOP after each kill's cues. */
static int kill_shakes(int kind, int blow, int *generic) {
    PeRePlayerState st = {sizeof st, PE_RE_PLAYER_DIED, 2, 0, 0, blow, 0, 0, 0};
    PeReCueMemo memo = {0};
    const PeReCue *due[32];
    const int n = pe_re_cues_due("re2", &st, kind, &memo, due, 32);
    int shakes = 0;
    *generic = 0;
    for (int i = 0; i < n; i++) {
        if (due[i]->what == PE_RE_CUE_BLOOD) continue;
        if (due[i]->what != PE_RE_CUE_SHAKE) return -1;
        shakes++;
        if (due[i]->b == 90 && due[i]->c == 200) *generic = 1;
    }
    return shakes;
}
static void test_kill_shakes(void) {
    static const struct { int kind, blow, shakes, generic; } k[] = {
        {0x23, 4, 10, 0}, {0x23, 0, 1, 0}, {0x2A, 2, 3, 0}, {0x2B, 9, 7, 0}, {0x30, 6, 11, 0},
        {0x31, 5, 13, 0}, {0x33, 9, 16, 0}, {0x34, 27, 1, 0}, {0x34, 3, 8, 0}, {0x34, 4, 8, 0},
        {0x20, 23, 9, 0}, {0x20, 20, 3, 1}, {0x36, 0, 0, 0}, {0x2A, 12, 3, 1}, {0x2B, 4, 3, 1}, {0x10, -1, 3, 1},
    };
    for (size_t i = 0; i < sizeof k / sizeof *k; i++) {
        int generic;
        const int n = kill_shakes(k[i].kind, k[i].blow, &generic);
        CHECK(n == k[i].shakes && generic == k[i].generic);
        if (n != k[i].shakes) fprintf(stderr, "  kill shakes: kind 0x%X blow %d gave %d\n", k[i].kind, k[i].blow, n);
    }
    /* RE2's longest kill fits the motors' requests */
    CHECK(PE_RE_RUMBLE_REQS >= 16);
}

/* Knocked back from the front: into a wall, the room's thud (and with G's first form two shakes), once; with none
 * in the way the room's landing sound, on frame 4 or 5; from behind neither. */
static int knocked(int kind, int blow, int behind, unsigned wall_at, uint32_t *code, unsigned *at, int *shakes) {
    PeRePlayerState st = {sizeof st, PE_RE_PLAYER_STRUCK, 0, behind, 0, blow, 0, 1000, 0};
    PeReCueMemo memo = {0};
    const PeReCue *due[16];
    int sounds = 0;
    *shakes = 0;
    for (; st.frames < 20; st.frames++) {
        memo.wall = wall_at && st.frames + 1 >= wall_at ? wall_at : 0;
        const int n = pe_re_cues_due("re2", &st, kind, &memo, due, 16);
        for (int i = 0; i < n; i++) {
            if (due[i]->what == PE_RE_CUE_ROOM_SOUND) sounds++, *code = (uint32_t)due[i]->a, *at = st.frames;
            if (due[i]->what == PE_RE_CUE_SHAKE && due[i]->when == PE_RE_CUE_WALL) ++*shakes;
        }
    }
    return sounds;
}
static void test_wall_thuds(void) {
    uint32_t code = 0;
    unsigned at = 0;
    int shakes;
    CHECK(knocked(0x30, 1, 0, 3, &code, &at, &shakes) == 1 && code == 0x2290001 && at == 2 && shakes == 2);
    CHECK(knocked(0x30, 1, 0, 1, &code, &at, &shakes) == 1 && code == 0x2290001 && at == 0 && shakes == 2);
    CHECK(knocked(0x30, 1, 0, 0, &code, &at, &shakes) == 1 && code == 0x22A0001 && at == 4 && !shakes);
    CHECK(knocked(0x2B, 4, 0, 5, &code, &at, &shakes) == 1 && code == 0x2290001 && at == 4 && !shakes);
    CHECK(knocked(0x2B, 8, 0, 0, &code, &at, &shakes) == 1 && code == 0x22A0001 && at == 5 && !shakes);
    CHECK(!knocked(0x30, 1, 1, 0, &code, &at, &shakes) && !knocked(0x2B, 8, 1, 0, &code, &at, &shakes));
    CHECK(knocked(0x37, PE_RE_BLOW_THROWN, 0, 7, &code, &at, &shakes) == 1 && code == 0x2290001 && at == 6 && shakes == 2);
    CHECK(!knocked(0x2B, 2, 0, 0, &code, &at, &shakes) && !knocked(0x2A, 12, 0, 0, &code, &at, &shakes));
}

/* G's arm (EM37's own routines for her): a sweep drags her toward G in her own 4 or 3, half as fast each frame; one
 * that meets her far out throws her in its 2 until a wall, which counts from the fifth frame; a stab drags her into its
 * 4 (5 the second time); without its clips, the push the rest give her */
static int arm_length(void *ctx, const char *asset, unsigned move) {
    static const int k_sub1[6] = {24, 16, 10, 25, 21, 50};
    if (strcmp(asset, "re2:enemy/em37/sub1")) return move < 7 ? 20 : 0;
    return !ctx && move < 6 ? k_sub1[move] : 0;
}
static void test_arm_throw(void) {
    const PeReReactFoe arm = {0x37, 0, 0, NULL};
    PeRePlayerState st = {sizeof st, PE_RE_PLAYER_STRUCK, 1, 0, 0, 7, 1, 1000, 0};
    PeReReactMemo memo = {-1, 0, 0, 0};
    PeRePlayerClip c;
#define ARM() pe_re_player_reaction_ex("re2", &st, &arm, 0, arm_length, NULL, &memo, &c)
    CHECK(ARM() && c.move == 4 && !strcmp(c.asset, "re2:player/pl00/moves") && c.slide == 800 && c.slide_by_foe == 2);
    st.frames = 3;
    CHECK(ARM() && c.slide == 100);
    st.frames = 0, st.behind = 1;
    CHECK(ARM() && c.move == 3 && c.slide == 800);
    st.behind = 0, st.blow = PE_RE_BLOW_THROWN;
    CHECK(ARM() && c.move == 2 && c.frame == 6 && !strcmp(c.asset, "re2:enemy/em37/sub1") && c.slide == 800 && c.slide_by_foe == 3);
    st.frames = 3, st.wall = 1;
    CHECK(ARM() && c.move == 2 && c.frame == 9 && c.slide == 800 && !memo.wall_at);
    st.frames = 60, st.wall = 0;
    CHECK(ARM() && c.move == 2 && c.frame == 9 && c.slide == 800 && c.wall_counts);
    st.frames = 61, st.wall = 1;
    CHECK(ARM() && c.move == 0 && !c.frame && !c.slide);
    st.frames = 61 + 12, st.wall = 0;
    CHECK(ARM() && c.move == 1 && !c.slide);
    st.frames = 61 + 12 + 8;
    CHECK(ARM() && c.move == 6 && !strcmp(c.asset, "re2:player/pl00/moves"));
    st.frames = 61 + 12 + 8 + 20;
    CHECK(!ARM());
    memset(&memo, 0, sizeof memo), memo.lie_step = -1;
    st.frames = 0, st.blow = 21;
    CHECK(ARM() && c.move == 4 && c.frame == 7 && c.slide == 600 && c.slide_by_foe == 2);
    st.frames = 28;                                                   /* 14 frames at half the speed */
    CHECK(ARM() && c.move == 3 && !c.slide);
    st.frames = 28 + 16;
    CHECK(ARM() && c.move == 1);
    st.frames = 0, st.blow = PE_RE_BLOW_AGAIN;
    CHECK(ARM() && c.move == 5 && !c.frame);
    CHECK(pe_re_player_reaction("re2", &st, &arm, 0, arm_length, &st, &c) && c.move == 3 && c.slide == -200);
#undef ARM
}

/* The sounds, shakes and blood with what a battle does to her (pe_re_feedback.c, RE2): a zombie taking
 * hold its sound 10 and the large motor rising; each bite its sound 3, two shakes on each motor; letting
 * go one shake; killed as it feeds its blood; a licker's leap its sound 10 from its own set (9 for EM24)
 * and three shakes; Mr. X's swing his sound 2; her death three shakes. Each once. Then the motors: the
 * strongest request on each, the large one stepping from one power to another after its delay. */
static void test_battle_feedback(void) {
    PeRePlayerState st = {sizeof st, PE_RE_PLAYER_HELD, 2, 0, 0, -1, 0, 1000, 0};
    PeReCueMemo memo = {0};
    const PeReCue *due[16];
    int n = pe_re_cues_due("re2", &st, 0x10, &memo, due, 16);
    CHECK(n == 2 && due[0]->what == PE_RE_CUE_SOUND && due[0]->a == 10 && due[0]->bank == 0);
    CHECK(due[1]->what == PE_RE_CUE_SHAKE && due[1]->a == PE_RE_MOTOR_LARGE && due[1]->b == 20 && due[1]->d == 250);
    st.frames = 1;
    CHECK(pe_re_cues_due("re2", &st, 0x10, &memo, due, 16) == 0);
    st.frames = 2, st.hits = 1;                             /* a bite */
    n = pe_re_cues_due("re2", &st, 0x10, &memo, due, 16);
    CHECK(n == 5 && due[0]->what == PE_RE_CUE_SOUND && due[0]->a == 3);
    st.frames = 3;
    CHECK(pe_re_cues_due("re2", &st, 0x10, &memo, due, 16) == 0);
    st.state = PE_RE_PLAYER_LET_GO, st.frames = 0;
    n = pe_re_cues_due("re2", &st, 0x10, &memo, due, 16);
    CHECK(n == 1 && due[0]->e == 10);
    st.state = PE_RE_PLAYER_DIED_HELD;
    n = pe_re_cues_due("re2", &st, 0x10, &memo, due, 16);
    CHECK(n == 1 && due[0]->what == PE_RE_CUE_BLOOD && due[0]->a == 0x1000 && due[0]->c == 8 + 1);   /* on her neck */
    st.state = PE_RE_PLAYER_STRUCK, st.blow = 32;
    n = pe_re_cues_due("re2", &st, 0x24, &memo, due, 16);
    CHECK(n == 5 && due[0]->what == PE_RE_CUE_SOUND && due[0]->bank == 9 && due[0]->a == 10);
    {                                                       /* EM22.C func_80104204, EM24.C Dm_eff_bite_blood: frames 0, 2, 4 and 6 */
        PeReCueMemo leap = {0};
        PeRePlayerState by = st;
        const PeReCue *on[32];
        int drops = 0;
        for (by.frames = 0; by.frames < 12; by.frames++) {
            const int k = pe_re_cues_due("re2", &by, 0x22, &leap, on, 32);
            for (int i = 0; i < k; i++) {
                if (on[i]->what != PE_RE_CUE_BLOOD) continue;
                CHECK(by.frames == (unsigned)drops * 2 && on[i]->a == 0x22400 && on[i]->c == 0 + 1 && on[i]->about);
                CHECK(on[i]->off[0] == 350 && on[i]->off[1] == -400 + drops * 100 && on[i]->off[2] == 400 - drops * 150 && !on[i]->dir);
                drops++;
            }
        }
        CHECK(drops == 4);
        PeReCueMemo over = {0};                             /* EM23.C Pl_stumble_blood: six on each of three frames */
        by.state = PE_RE_PLAYER_DIED, by.blow = 1;
        static const int part[3] = {4, 3, 1}, dir[3] = {2128, 1334, 2534};
        for (by.frames = 0; by.frames < 5; by.frames++) {
            const int k = pe_re_cues_due("re2", &by, 0x23, &over, on, 32);
            int sprays = 0;
            for (int i = 0; i < k; i++) {
                if (on[i]->what != PE_RE_CUE_BLOOD) continue;
                CHECK(by.frames < 3 && on[i]->c == part[by.frames] + sprays % 3 + 1);
                CHECK(on[i]->dir == dir[by.frames] + (sprays < 3 ? 0 : 0x400) && !on[i]->about);
                if (sprays == 1) CHECK(on[i]->a == 0x21000);
                if (sprays == 5) CHECK(on[i]->a == 0x1000);
                sprays++;
            }
            CHECK(sprays == (by.frames < 3 ? 6 : 0));
        }
        PeReCueMemo head = {0};                             /* its bite's kill has its own */
        by.blow = 4, by.frames = 0;
        for (int i = 0, k = pe_re_cues_due("re2", &by, 0x23, &head, on, 32); i < k; i++) CHECK(on[i]->what != PE_RE_CUE_BLOOD);
    }
    st.blow = 15, st.hits = 2;                              /* a claw on EM24: blood and shakes */
    n = pe_re_cues_due("re2", &st, 0x24, &memo, due, 16);
    CHECK(n == 3 && due[0]->what == PE_RE_CUE_BLOOD && due[0]->a == 0x2400 && due[0]->c == 0 + 1);   /* on her chest */
    st.blow = 12;
    n = pe_re_cues_due("re2", &st, 0x2A, &memo, due, 16);
    CHECK(n == 1 && due[0]->bank == 12 && due[0]->a == 2);
    st.blow = 8, st.hits = 3;                               /* G's arm's second swing: its sound 3, two shakes */
    n = pe_re_cues_due("re2", &st, 0x37, &memo, due, 16);
    CHECK(n == 3 && due[0]->what == PE_RE_CUE_SOUND && due[0]->bank == 25 && due[0]->a == 3);
    CHECK(due[2]->what == PE_RE_CUE_SHAKE && due[2]->a == PE_RE_MOTOR_LARGE && due[2]->b == 10 && due[2]->c == 250);
    st.blow = 5, st.hits = 4;                               /* a crow's peck */
    n = pe_re_cues_due("re2", &st, 0x21, &memo, due, 16);
    CHECK(n == 3 && due[0]->bank == 7 && due[0]->a == 2 && due[2]->e == 1);
    st.blow = 9, st.hits = 5;                               /* G's third form's combo: shakes, no sound */
    n = pe_re_cues_due("re2", &st, 0x33, &memo, due, 16);
    CHECK(n == 2 && due[0]->what == PE_RE_CUE_SHAKE && due[1]->e == 4);
    st.state = PE_RE_PLAYER_DIED, st.frames = 0;
    CHECK(pe_re_cues_due("re2", &st, 0x2A, &memo, due, 16) == 3);
    st.frames = 1;
    CHECK(pe_re_cues_due("re2", &st, 0x2A, &memo, due, 16) == 0);
    st.state = PE_RE_PLAYER_FREE, st.frames = 0;
    CHECK(pe_re_cues_due("re2", &st, 0x10, &memo, due, 16) == 0);
    st.state = PE_RE_PLAYER_HELD;
    CHECK(pe_re_cues_due("re3", &st, 0x10, &memo, due, 16) == 0);

    PeReRumble r;
    int small = -1, large = -1;
    pe_re_rumble_clear(&r);
    CHECK(!pe_re_rumble_step(&r, &small, &large) && !small && !large);
    pe_re_rumble_start(&r, PE_RE_MOTOR_LARGE, 4, 0, 255, 2);
    pe_re_rumble_start(&r, PE_RE_MOTOR_SMALL, 3, 255, 255, 0);
    const int want_large[] = {0, 0, 0, 63, 127, 191}, want_small[] = {1, 1, 1, 0, 0, 0};
    for (int i = 0; i < 6; i++) {
        CHECK(pe_re_rumble_step(&r, &small, &large));
        CHECK(large == want_large[i] && small == want_small[i]);
    }
    CHECK(!pe_re_rumble_step(&r, &small, &large) && !large);
    pe_re_rumble_start(&r, PE_RE_MOTOR_LARGE, 2, 100, 100, 0);
    pe_re_rumble_start(&r, PE_RE_MOTOR_LARGE, 2, 200, 200, 0);
    CHECK(pe_re_rumble_step(&r, &small, &large) && large == 200);
    pe_re_rumble_clear(&r);
    CHECK(!pe_re_rumble_step(&r, &small, &large));
    /* PL_WEP.C Pl_weapon_vib: RE2 per-weapon recoil table (items 2..19) */
    CHECK(!pe_re_rumble_weapon("re2", &r, 1));
    CHECK(pe_re_rumble_weapon("re2", &r, 0x02));           /* H&K VP70: small 3f, large 5f @ 0xFA */
    CHECK(pe_re_rumble_step(&r, &small, &large) && small == 1 && large == 0xFA);
    pe_re_rumble_clear(&r);
    CHECK(pe_re_rumble_weapon("re2", &r, 0x11));           /* Rocket Launcher: 15f @ 0xFA + 20f fade 0xFA..0 */
    int rl_frames = 0;
    while (pe_re_rumble_step(&r, &small, &large) && rl_frames < 100) rl_frames++;
    CHECK(rl_frames == 35);
}

static const PeRe2RoomCollision *s_test_om_walls;
static const PeRe2RoomCollision *test_om_walls_cb(void) { return s_test_om_walls; }

/* T0-11: Pushable & solid room objects (OM.C Om_move), PE_RE_SAT_OBJECT pressure plates, and locked drawers. */
static void test_pushable_objects_and_puzzles(void) {
    /* Build a minimal RE2 room with:
     *   - Trigger id 3: SAT_UNDER | SAT_OBJECT (0x44), PE_RE_ZONE_FLAG (6) setting Common (4) bit 0x22 = 1
     *     covering x=[2000..3000], z=[-500..500] on floor 0.
     *   - Trigger id 4: SAT_PLAYER | SAT_MANUAL | SAT_FRONT (0x31), PE_RE_ZONE_DRAWER (13),
     *     key_bit=5, item_aot=5, cut=0, at x=[-1000..-500], z=[-500..500].
     *   - Pickup id 5: item 0x20 (Handgun Bullets), count 15, model 0. */
    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0x0C, 0);
    CHECK(b != NULL);
    if (!b) return;
    const PeImpTrigger plate = {
        .zone = {.id = 3, .sce = PE_RE_ZONE_FLAG, .sat = PE_RE_SAT_UNDER | PE_RE_SAT_OBJECT, .floor = 0,
                 .x = {2000, 3000, 3000, 2000}, .z = {-500, -500, 500, 500}},
        .data = {4, 0, 0x22, 0, 1, 0}
    };
    const PeImpTrigger drawer = {
        .zone = {.id = 4, .sce = PE_RE_ZONE_DRAWER, .sat = PE_RE_SAT_PLAYER | PE_RE_SAT_MANUAL | PE_RE_SAT_FRONT, .floor = 0,
                 .x = {-1000, -500, -500, -1000}, .z = {-500, -500, 500, 500}},
        .data = {5, 0, 5, 0, 0, 0}
    };
    const PeImpPickup drawer_item = {
        .zone = {.id = 5, .sce = PE_RE_ZONE_ITEM, .sat = PE_RE_SAT_PLAYER | PE_RE_SAT_MANUAL | PE_RE_SAT_FRONT, .floor = 0,
                 .x = {-1000, -500, -500, -1000}, .z = {-500, -500, 500, 500}},
        .item = 0x20, .count = 15, .flag = 12, .model = 0
    };
    const PeImpTrigger trigs[2] = {plate, drawer};
    CHECK(!pe_imp_logic_add_trigger(b, trigs, 2));
    CHECK(!pe_imp_logic_add_pickup(b, &drawer_item, 1));
    PeImpRoomLogic *logic = pe_imp_logic_finish(b);
    CHECK(logic != NULL);
    if (!logic) return;

    static PeReSession s;
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2");
    s.logic = logic;
    s.auto_message = -1;
    s.at_zone = 255;

    /* 1. Solid non-pushable object at (1000, 0) with half-extents (400, 400, 900) blocks player walking +X. */
    int16_t *om0 = s.run.works[18];
    om0[0] = 0x0001;                                        /* OM_ENABLED, NOT pushable */
    om0[PE_RE_MEMBER_POS_X] = 1000;
    om0[PE_RE_MEMBER_POS_Y] = 0;
    om0[PE_RE_MEMBER_POS_Z] = 0;
    om0[PE_RE_MEMBER_NFLOOR] = 0;
    om0[PE_RE2_MEMBER_OFS_Y] = -900;
    om0[PE_RE2_MEMBER_AT_W] = 400;
    om0[PE_RE2_MEMBER_AT_D] = 400;
    om0[PE_RE2_MEMBER_AT_H] = 900;

    s.x = 100.0; s.z = 0.0; s.moved = 0;
    s.facing = 3072, s.walk = PE_RE_TANK_WALK;              /* walking +X, the way she faces */
    char why[64] = "";
    pe_re_session_step(&s, NULL, 400.0, 0.0, 0, why, sizeof why);
    CHECK(s.moved == 1);                                    /* pushed cleanly out of AABB */
    CHECK(s.x == 149.0);                                    /* 1000 - (400 + 450 + 1): RE2's own box for Leon */
    CHECK(om0[PE_RE_MEMBER_POS_X] == 1000);                 /* non-pushable object did not move */

    /* 2. Make om0 pushable (OM_PLAYER_PUSH = 0x80) and push it +X onto plate id 3 (x=[2000..3000]). */
    om0[0] = 0x0081;
    s.x = 200.0; s.z = 0.0; s.moved = 0;
    for (int f = 0; f < 5; f++) {
        pe_re_session_step(&s, NULL, s.x + 120.0, 0.0, 0, why, sizeof why);
        CHECK(om0[PE_RE_MEMBER_POS_X] == 1000);             /* windup frames 1..5 */
    }
    /* Frame 6: sets STAT_OM_MOVE, restores pos (RE2 1-frame windup). */
    pe_re_session_step(&s, NULL, s.x + 120.0, 0.0, 0, why, sizeof why);
    CHECK(pe_re_flag(&s.progress.flags, PE_RE_FG_STATUS, PE_RE_STAT_OM_MOVE) == 1);
    CHECK(om0[PE_RE_MEMBER_POS_X] == 1000);
    /* Frames 7+: object moves smoothly +X until it reaches the pressure plate at x >= 2000. */
    for (int f = 0; f < 25 && om0[PE_RE_MEMBER_POS_X] < 2200; f++) {
        pe_re_session_step(&s, NULL, s.x + 120.0, 0.0, 0, why, sizeof why);
    }
    CHECK(om0[PE_RE_MEMBER_POS_X] >= 2000);
    CHECK(!pe_re_flag(&s.progress.flags, 4, 0x22));
    pe_re_session_tick(&s);
    CHECK(om0[PE_RE_MEMBER_AT_SCE_NO] == 3);
    CHECK(pe_re_flag(&s.progress.flags, 4, 0x22) == 1);     /* PE_RE_SAT_OBJECT fired FLAG zone! */

    /* 3. Wall with SCA_OM (0x4000) at x=[2700..3200] blocks pushing om0 further +X. */
    PeRe2RoomCollision walls = {0};
    walls.count = 1;
    walls.entries[0] = (PeRe2Collider){.x0 = 2700, .z0 = -1000, .x1 = 3200, .z1 = 1000,
                                       .shape = 0, .floors = 1u, .id = 0xC000u};
    s_test_om_walls = &walls;
    s.collision = test_om_walls_cb;
    om0[PE_RE_MEMBER_POS_X] = 2290;                         /* edge at 2690, just 10 units from wall */
    s.run.om_push_cnt[0] = 6;
    s.x = 2290.0 - 760.0; s.z = 0.0; s.moved = 0;
    pe_re_session_step(&s, NULL, s.x + 100.0, 0.0, 0, why, sizeof why);
    CHECK(om0[PE_RE_MEMBER_POS_X] == 2290);                 /* blocked by SCA_OM wall */
    CHECK(s.run.om_push_cnt[0] == 0);
    s.collision = NULL;
    s_test_om_walls = NULL;

    /* 4. Second solid WORK_OM blocks pushing om0 into it. */
    int16_t *om1 = s.run.works[19];
    om1[0] = 0x0001;
    om1[PE_RE_MEMBER_POS_X] = 3100;
    om1[PE_RE_MEMBER_POS_Y] = 0;
    om1[PE_RE_MEMBER_POS_Z] = 0;
    om1[PE_RE_MEMBER_NFLOOR] = 0;
    om1[PE_RE2_MEMBER_OFS_Y] = -900;
    om1[PE_RE2_MEMBER_AT_W] = 400;
    om1[PE_RE2_MEMBER_AT_D] = 400;
    om1[PE_RE2_MEMBER_AT_H] = 900;
    om0[PE_RE_MEMBER_POS_X] = 2290;
    s.run.om_push_cnt[0] = 6;
    s.x = 2290.0 - 760.0; s.z = 0.0;
    pe_re_session_step(&s, NULL, s.x + 100.0, 0.0, 0, why, sizeof why);
    CHECK(om0[PE_RE_MEMBER_POS_X] == 2290);                 /* blocked by om1 */
    CHECK(s.run.om_push_cnt[0] == 0);

    /* 5. Locked desk drawer (PE_RE_ZONE_DRAWER): locked without key, opens with Small Key (0x1F). */
    s.x = -200.0; s.z = 0.0; s.facing = 1024;               /* facing -X toward drawer at x=[-1000..-500] */
    PeReFieldPrompt prompt;
    CHECK(pe_re_session_peek_prompt(&s, -200.0, 0.0, &prompt) == 1);
    CHECK(!strcmp(prompt.label, "Locked Drawer"));
    CHECK(pe_re_session_step(&s, NULL, -200.0, 0.0, 1, why, sizeof why) == PE_RE_SAID);
    CHECK(!strcmp(s.said, "The drawer is locked."));
    CHECK(!pe_re_flag(&s.progress.flags, PE_RE_FG_KEY, 5));

    /* With a Small Key (0x1F): asked first, and a yes unlocks it and uses the key up; the item stays inside
     * (SCE_AT.C Hikidashi_entrance steps 1 and 2). */
    pe_re_give(&s.progress, 0x1F, 1);
    CHECK(pe_re_session_step(&s, NULL, -200.0, 0.0, 1, why, sizeof why) == PE_RE_OFFER);
    CHECK(!pe_re_flag(&s.progress.flags, PE_RE_FG_KEY, 5) && pe_re_has(&s.progress, 0x1F));
    CHECK(pe_re_session_take_offered(&s) == PE_RE_SAID);
    CHECK(pe_re_flag(&s.progress.flags, PE_RE_FG_KEY, 5) == 1);
    CHECK(!pe_re_has(&s.progress, 0x1F) && !pe_re_has(&s.progress, 0x20));
    CHECK(pe_re_session_take_offered(&s) == PE_RE_STAY);    /* only once */

    /* The next look opens it: 30 frames through its own camera (Sce_Hikidashi, steps 0x23 to 5), she out of the
     * picture and held, then the item. */
    const int camera_was = s.camera;
    int frames = 0;
    PeReChange got = pe_re_session_step(&s, NULL, -200.0, 0.0, 1, why, sizeof why);
    CHECK(got == PE_RE_STAY && s.run.player_hidden && pe_re_session_controls_locked(&s));
    CHECK(pe_re_session_step(&s, NULL, -200.0, 0.0, 1, why, sizeof why) == PE_RE_STAY);   /* it is opening already */
    do got = pe_re_session_tick(&s), frames++; while (got != PE_RE_SAID && frames < 100);
    CHECK(frames == 32 && s.camera == camera_was && !s.run.player_hidden && !pe_re_session_controls_locked(&s));
    CHECK(pe_re_has(&s.progress, 0x20));                    /* Got item inside drawer */
    CHECK(pe_re_session_step(&s, NULL, -200.0, 0.0, 1, why, sizeof why) == PE_RE_SAID);
    CHECK(!strcmp(s.said, "There is nothing more inside."));

    free(logic);
}

/* T2-4: with confirm_pickups an examined pickup is offered, and only a yes to one that is still there takes it. */
/* The last use of a key (SCE_AT.C Key_lost): the door is unlocked and she is asked whether to throw it away. A no
 * keeps it, a yes takes it, and either way the next press goes on through. */
static void test_used_up_key(void) {
    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0x0C, 0);
    CHECK(b != NULL);
    if (!b) return;
    const PeImpDoor door = {.zone = {.id = 4, .sce = PE_RE_ZONE_DOOR, .sat = PE_RE_SAT_PLAYER | PE_RE_SAT_MANUAL | PE_RE_SAT_FRONT,
                                     .x = {-1000, -500, -500, -1000}, .z = {-500, -500, 500, 500}},
                            .stage = PE_RE_STAGE_HERE, .room = 0xEE, .lock_id = 139, .lock_type = 89};
    CHECK(!pe_imp_logic_add_door(b, &door, 1));
    PeImpRoomLogic *logic = pe_imp_logic_finish(b);
    CHECK(logic != NULL);
    if (!logic) return;
    char why[200];
    for (int yes = 0; yes < 2; yes++) {
        static PeReSession s;
        memset(&s, 0, sizeof s);
        s.game = pe_re_game_named("re2"), s.logic = logic, s.x = -200.0, s.facing = 1024;
        pe_re_give(&s.progress, 89, 1);
        CHECK(pe_re_session_step(&s, NULL, -200.0, 0.0, 1, why, sizeof why) == PE_RE_OFFER && strstr(s.said, "Throw it away?"));
        CHECK(pe_re_flag(&s.progress.flags, PE_RE_FG_KEY, 139 & 0x3F) && pe_re_has(&s.progress, 89));
        if (yes) CHECK(pe_re_session_take_offered(&s) == PE_RE_STAY && !pe_re_carries(&s.progress, 89));
        else s.offered = 0;
        CHECK(pe_re_session_step(&s, NULL, -200.0, 0.0, 1, why, sizeof why) == PE_RE_STAY && *why);   /* on through: no such room */
        CHECK(pe_re_has(&s.progress, 89) == !yes);
        s.logic = NULL;
    }
    free(logic);
}

static void test_confirm_pickups(void) {
    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0x0C, 0);
    CHECK(b != NULL);
    if (!b) return;
    const uint8_t manual = PE_RE_SAT_PLAYER | PE_RE_SAT_MANUAL | PE_RE_SAT_FRONT;
    const PeImpTrigger drawer = {
        .zone = {.id = 4, .sce = PE_RE_ZONE_DRAWER, .sat = manual, .floor = 0,
                 .x = {-1000, -500, -500, -1000}, .z = {-500, -500, 500, 500}},
        .data = {5, 0, 5, 0, 0, 0}
    };
    const PeImpPickup items[2] = {
        {.zone = {.id = 5, .sce = PE_RE_ZONE_ITEM, .sat = manual, .floor = 0,
                  .x = {-1000, -500, -500, -1000}, .z = {-500, -500, 500, 500}}, .item = 0x20, .count = 15, .flag = 12},
        {.zone = {.id = 6, .sce = PE_RE_ZONE_ITEM, .sat = manual, .floor = 0,
                  .x = {500, 1000, 1000, 500}, .z = {-500, -500, 500, 500}}, .item = 0x20, .count = 10, .flag = 13},
    };
    CHECK(!pe_imp_logic_add_trigger(b, &drawer, 1));
    CHECK(!pe_imp_logic_add_pickup(b, items, 2));
    PeImpRoomLogic *logic = pe_imp_logic_finish(b);
    CHECK(logic != NULL);
    if (!logic) return;

    static PeReSession s;
    char why[64] = "";
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2");
    s.logic = logic;
    s.auto_message = -1;
    s.at_zone = 255;
    s.confirm_pickups = 1;
    s.x = 200.0; s.facing = 3072;                           /* facing +X, toward pickup 6 */

    CHECK(pe_re_session_take_offered(&s) == PE_RE_STAY);    /* a yes to nothing */

    /* asked, and nothing is taken before the answer or after a no */
    CHECK(pe_re_session_step(&s, NULL, 200.0, 0.0, 1, why, sizeof why) == PE_RE_OFFER);
    CHECK(!strncmp(s.said, "Take the ", 9) && strstr(s.said, "(10)?"));
    CHECK(!pe_re_has(&s.progress, 0x20));
    CHECK(!s.asking);
    s.offered = 0;
    CHECK(pe_re_session_take_offered(&s) == PE_RE_STAY);
    CHECK(!pe_re_has(&s.progress, 0x20));

    /* stale: the room was left and entered again while the question was up */
    CHECK(pe_re_session_step(&s, NULL, 200.0, 0.0, 1, why, sizeof why) == PE_RE_OFFER);
    s.room_loads++;
    CHECK(pe_re_session_take_offered(&s) == PE_RE_STAY);
    CHECK(!pe_re_has(&s.progress, 0x20));

    /* stale: another item is in its place */
    CHECK(pe_re_session_step(&s, NULL, 200.0, 0.0, 1, why, sizeof why) == PE_RE_OFFER);
    s.offer.item = 0x21;
    CHECK(pe_re_session_take_offered(&s) == PE_RE_STAY);
    CHECK(!pe_re_has(&s.progress, 0x20) && !pe_re_has(&s.progress, 0x21));

    /* yes takes it once; a second yes takes nothing */
    CHECK(pe_re_session_step(&s, NULL, 200.0, 0.0, 1, why, sizeof why) == PE_RE_OFFER);
    CHECK(pe_re_session_take_offered(&s) == PE_RE_SAID);
    CHECK(pe_re_has(&s.progress, 0x20));
    const PeReProgress after = s.progress;
    CHECK(pe_re_session_take_offered(&s) == PE_RE_STAY);
    CHECK(!memcmp(&after, &s.progress, sizeof after));

    /* stale: taken by something else meanwhile */
    s.x = -200.0; s.facing = 1024;                          /* the drawer */
    pe_re_give(&s.progress, 0x1F, 1);
    CHECK(pe_re_session_step(&s, NULL, -200.0, 0.0, 1, why, sizeof why) == PE_RE_OFFER);
    CHECK(pe_re_session_take_offered(&s) == PE_RE_SAID);
    CHECK(pe_re_flag(&s.progress.flags, PE_RE_FG_KEY, 5));  /* unlocked, its item still inside */
    PeReChange got = pe_re_session_step(&s, NULL, -200.0, 0.0, 1, why, sizeof why);
    for (int f = 0; f < 40 && got != PE_RE_OFFER; f++) got = pe_re_session_tick(&s);
    CHECK(got == PE_RE_OFFER && !strncmp(s.said, "Take the ", 9));   /* opened, and asked about */
    CHECK(pe_re_session_take_offered(&s) == PE_RE_SAID);
    const PeReProgress taken = s.progress;
    s.offered = 1;
    CHECK(pe_re_session_take_offered(&s) == PE_RE_STAY);
    CHECK(!memcmp(&taken, &s.progress, sizeof taken));
    free(logic);
}

/* T0-22: one place to add a game. RE2's pack lists every rule family the lookups return; a made-up game
 * registers its own pack and gets its own rules, and none of RE2's behaviour. */
static PeReItemCategory fixture_category(uint16_t item) { return item == 0x09 ? PE_RE_CAT_KEY : PE_RE_CAT_MISC; }
static const PeReCombineRecipe k_fixture_recipe = {0x05, 0x06, 0x09, 1, 1, 1, 0};
static const PeReCombineRecipe *fixture_recipe(uint16_t a, uint16_t b) {
    return (a == 0x05 && b == 0x06) || (a == 0x06 && b == 0x05) ? &k_fixture_recipe : NULL;
}
static const PeReItemRules k_fixture_items = {.game = "fixture", .box_slots = 8, .category = fixture_category,
                                              .combine_recipe = fixture_recipe};
static int fixture_life(unsigned kind) { return kind == 0x10 ? 50 : 100; }
/* boss shares as a pack might get them wrong: slot 0 lists no life, 2 has no fights' total, 3 a negative share */
static int fixture_part(const PeReSession *s, unsigned slot, PeReBossPart *out) {
    (void)s;
    static const PeReBossPart parts[] = {{100, 0, 300, 0}, {100, 300, 300, 1}, {100, 300, 0, 0}, {-1, 300, 300, 0}};
    if (slot >= sizeof parts / sizeof parts[0]) return 0;
    *out = parts[slot];
    return 1;
}

static void test_game_packs(void) {
    const PeReGamePack *re2 = pe_re_game_pack("re2");
    CHECK(re2 && re2 == &pe_re_game_pack_re2 && pe_re_game_pack_first() == re2);
    CHECK(!pe_re_game_pack("nope") && !pe_re_game_pack(NULL) && !pe_re_game_pack(""));
    /* every family lookup is the pack's table */
    CHECK(pe_re_item_rules("re2") == re2->items && pe_re_battle_rules("re2") == re2->battle);
    CHECK(pe_re_computer_rules("re2") == re2->computers && pe_re_object_rules("re2") == re2->objects);
    CHECK(pe_re_question_rules("re2") == re2->questions && pe_re_reach_rules("re2") == re2->reaches);
    CHECK(pe_re_react_rules("re2") == re2->reactions && pe_re_skip_rules("re2") == re2->skips);
    CHECK(pe_re_tank_rule("re2") == re2->tank && pe_re_tuning_for("re2", 0) == &re2->tuning[0]);
    for (int i = 0; i < PE_RE_GAMES; i++) {   /* every game the store knows maps back from the importer's number */
        const PeReGame *g = pe_re_game(i);
        CHECK(pe_re_game_imported_as(g->imp_game) == g);
    }

    static PeReGamePack fixture;
    memset(&fixture, 0, sizeof fixture);
    fixture.game = "fixture";
    fixture.items = &k_fixture_items;
    fixture.easy_life_percent = fixture_life;
    fixture.melee_item = 0x07;
    CHECK(pe_re_game_pack_register(NULL) == -1 && pe_re_game_pack_register(&pe_re_game_pack_re2) == -1);
    CHECK(pe_re_game_pack_register(&fixture) == 0 && pe_re_game_pack_register(&fixture) == -1);
    CHECK(pe_re_game_pack("fixture") == &fixture && pe_re_item_rules("fixture") == &k_fixture_items);
    {   /* a share of nothing never reaches the fight's tuning, which divides by both totals */
        static const PeReGame fixture_game = {.game = "fixture"};
        PeReSession fs;
        PeReBossPart part;
        memset(&fs, 0, sizeof fs);
        fs.game = &fixture_game;
        fixture.boss_part = fixture_part;
        CHECK(!pe_re_session_boss_part(&fs, 0, &part) && !part.listed && !part.life);
        CHECK(pe_re_session_boss_part(&fs, 1, &part) && part.life == 100 && part.listed == 300 && part.last);
        CHECK(!pe_re_session_boss_part(&fs, 2, &part) && !pe_re_session_boss_part(&fs, 3, &part));
        CHECK(!pe_re_session_boss_part(&fs, 9, &part) && !pe_re_session_boss_part(&fs, 1, NULL));
        fixture.boss_part = NULL;
    }
    /* what it leaves out, it doesn't have: no RE2 tables stand in */
    CHECK(!pe_re_battle_rules("fixture") && !pe_re_tank_rule("fixture") && !pe_re_reach_rules("fixture"));
    CHECK(!pe_re_skip_rules("fixture") && !pe_re_react_rules("fixture") && !pe_re_computer_rules("fixture"));
    CHECK(pe_re_tuning_for("fixture", 0) != &re2->tuning[0]);
    CHECK(re2->menus_hold_room && !fixture.menus_hold_room);   /* RE2's menus stop the room; one left out doesn't */

    static const PeReGame game = {"fixture", "Fixture", 0, 0, 1, .players = 0};
    static PeReSession s;
    memset(&s, 0, sizeof s);
    s.game = &game;
    CHECK(pe_re_session_pack(&s) == &fixture);
    pe_re_session_new_game_mode(&s, PE_RE_MODE_EASY);         /* the flags, but none of RE2's kit */
    CHECK(pe_re_flag(&s.progress.flags, PE_RE_FG_SYSTEM, PE_RE_SYS_EASY_MODE) && !s.progress.held && !s.progress.boxed);
    CHECK(pe_re_session_life_percent(&s, 0x10) == 50 && pe_re_session_life_percent(&s, 0x36) == 100);
    CHECK(pe_re_combined(&s, 0x06, 0x05) == 0x09 && !pe_re_combined(&s, 0x38, 0x39));
    CHECK(!pe_re_session_alligator(&s, 0) && !pe_re_session_final_tyrant(&s, 0) && pe_re_session_ready_boss(&s) == -1);
    CHECK(pe_re_weapon_melee("fixture", 0x07) && !pe_re_weapon_melee("fixture", 0x01) && pe_re_weapon_melee("re2", 0x01));
    char look[48];
    CHECK(pe_re_weapon_look_id("fixture", 0, 0x02, 0, look, sizeof look) == -1 && !look[0]);
    PeReEnemyPlacement e = {0};
    e.kind = 0x10;
    CHECK(pe_re_session_walk_speed(&s, &e) == 0 && !pe_re_session_walk_sound(&s, 0, 0, 0));
    /* none of RE2's music, movies, title entry, names, enemy rules or chase */
    CHECK(pe_re_session_music_room(&s, 0, 0) == -1 && !fixture.music && !fixture.movies && !fixture.title);
    CHECK(!strcmp(pe_re_player_name(&fixture, 0), "Player 1") && !strcmp(pe_re_player_name(&fixture, 1), "Player 2"));
    CHECK(!fixture.pursuer && !fixture.list_enemy && pe_re_session_chase_field(&s, NULL, NULL, 0, 0, 0, 0, NULL, 0, 0, 0) == 0);
    /* RE2's pack carries each of them */
    CHECK(re2->music && re2->movies && re2->title && re2->pursuer && re2->list_enemy && re2->music_room);
    CHECK(re2->weapon_names && !fixture.weapon_names);   /* RE2's guns keep RE2's names in Aya's menu */
    CHECK(!strcmp(pe_re_player_name(re2, 1), "Claire") && re2->player_assets[0] && re2->extra_player_asset);
    CHECK(pe_re_item_rules("re2")->save_token_name && !k_fixture_items.save_token_name);
    /* RE2's keys sit in the item slots, so the host sets PE's key pocket aside; a pack that says nothing keeps it */
    CHECK(re2->keys_in_bag && !fixture.keys_in_bag);
    char why[96] = "";
    static PeReSession hunk;
    CHECK(pe_re_session_start_hunk(&hunk, NULL, &game, why, sizeof why) == -1 && why[0]);
    /* the RE2 session still gets RE2's */
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2");
    CHECK(pe_re_combined(&s, 0x39, 0x38) == 0x37 && pe_re_combined(&s, 0x41, 0x40) == 0x42);
    CHECK(!pe_re_combined(&s, 0x21, 0x21));                   /* herbs mix in the menu, not in the story */
    pe_re_game_pack_unregister("fixture");
    CHECK(!pe_re_game_pack("fixture") && !pe_re_item_rules("fixture"));
}

/* Everyone a room's scripts can place, for reading ahead: each kind once, in order, two instructions alike. */
static void test_room_kinds(void) {
    static const uint8_t kinds[] = {0x10, 0x1f, 0x10, 0x48, 0x1f, 0x00, 0xff};
    uint8_t records[7 * PE_IMP_LOGIC_ENEM_BYTES] = {0}, out[8];
    for (unsigned i = 0; i < 7; i++) records[i * PE_IMP_LOGIC_ENEM_BYTES] = 0x44, records[i * PE_IMP_LOGIC_ENEM_BYTES + 3] = kinds[i];
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    CHECK(!pe_imp_logic_add(builder, PE_IMP_LOGIC_ENEM, 7, records, sizeof records));
    PeImpRoomLogic *logic = pe_imp_logic_finish(builder);
    CHECK(logic != NULL);
    CHECK(pe_re_room_kinds(logic, out, 8) == 5);
    CHECK(out[0] == 0x10 && out[1] == 0x1f && out[2] == 0x48 && out[3] == 0x00 && out[4] == 0xff);
    CHECK(pe_re_room_kinds(logic, out, 2) == 2);
    free(logic);
    CHECK(!pe_re_room_kinds(NULL, out, 8));
    builder = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    logic = pe_imp_logic_finish(builder);                 /* an empty room */
    CHECK(!pe_re_room_kinds(logic, out, 8));
    free(logic);
}


static int s_vm_enter_n, s_vm_tick_n, s_vm_exec_n, s_vm_msg_closed_n, s_vm_msg_ans_n;
static unsigned s_vm_last_ans;
static void mock_vm_enter(const PeImpRoomLogic *l, PeReFlags *f, const PeReScdHost *h, PeReScdRun *r) {
    (void)l, (void)f, (void)h, (void)r;
    s_vm_enter_n++;
}
static void mock_vm_tick(const PeImpRoomLogic *l, PeReFlags *f, const PeReScdHost *h, PeReScdRun *r) {
    (void)l, (void)f, (void)h, (void)r;
    s_vm_tick_n++;
}
static void mock_vm_exec(const PeImpRoomLogic *l, PeReScdRun *r, unsigned level, unsigned proc) {
    (void)l, (void)r, (void)level, (void)proc;
    s_vm_exec_n++;
}
static void mock_vm_msg_closed(PeReFlags *f, PeReScdRun *r) {
    (void)f;
    r->stop_held = 0;
    s_vm_msg_closed_n++;
}
static void mock_vm_msg_ans(PeReFlags *f, PeReScdRun *r, unsigned answer) {
    (void)f;
    r->asking = 0;
    s_vm_last_ans = answer;
    s_vm_msg_ans_n++;
}

static void test_custom_script_vm(void) {
    static const PeReScriptVm k_vm = {
        .enter = mock_vm_enter,
        .tick = mock_vm_tick,
        .exec = mock_vm_exec,
        .message_closed = mock_vm_msg_closed,
        .message_answer = mock_vm_msg_ans,
    };
    static PeReGamePack pack;
    memset(&pack, 0, sizeof pack);
    pack.game = "mock_vm";
    pack.script_vm = &k_vm;
    CHECK(pe_re_game_pack_register(&pack) == 0);

    s_vm_enter_n = s_vm_tick_n = s_vm_exec_n = s_vm_msg_closed_n = s_vm_msg_ans_n = 0;
    s_vm_last_ans = 99;

    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    PeImpRoomLogic *logic = pe_imp_logic_finish(b);
    CHECK(logic != NULL);

    static const PeReGame game = {"mock_vm", "Mock VM", 0, 0, 1, .players = 0};
    static PeReSession s;
    memset(&s, 0, sizeof s);
    s.game = &game;
    s.logic = logic;
    s.run.message = -1;
    s.run.stop_held = 1;

    /* Tick closes the held message and runs the custom VM tick instead of Capcom's pe_re_scd_tick. */
    (void)pe_re_session_tick(&s);
    CHECK(s_vm_msg_closed_n == 1 && s_vm_tick_n == 1 && !s.run.stop_held);

    /* Answering a question dispatches through the custom VM's message_answer callback. */
    s.run.asking = 1;
    s.question.asks = 1;
    s.question.count = 2;
    CHECK(pe_re_session_answer(&s, 1) == 0);
    CHECK(s_vm_msg_ans_n == 1 && s_vm_last_ans == 1 && !s.run.asking);

    /* RE2's pack still uses Capcom's built-in SCD VM (script_vm == NULL). */
    CHECK(pe_re_game_pack("re2")->script_vm == NULL);

    free(logic);
    pe_re_game_pack_unregister("mock_vm");
}

int main(void) {
    test_game_packs();
    test_custom_script_vm();
    test_room_kinds();
    test_re2_rig_mapping();
    test_player_reaction();
    test_player_struck();
    test_boss_kills();
    test_kill_shakes();
    test_battle_feedback();
    test_wall_thuds();
    test_arm_throw();
    test_title_switcher();
    test_title_keeps_its_place();
    test_move_pocket_ammo();
    test_door_squeeze();
    test_weapon_look_id();
    test_pushable_objects_and_puzzles();
    test_confirm_pickups();
    test_used_up_key();
    test_new_game_modes();
    test_all_weapons();
    if (s_fail) return 1;
    puts("re-session-ext: ok");
    return 0;
}
