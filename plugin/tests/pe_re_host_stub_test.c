/* Proves the ReHost boundary (docs/RE_HOST_ADAPTERS.md) with a standalone second host adapter
 * (plugin/host-stub/re_host_stub.c) and no PE1 headers, globals or libraries. */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32)
#include <windows.h>
#else
#include <signal.h>
#include <unistd.h>
#endif

#include "pe_re_play_internal.h"
#include "pe_imp.h"
#include "pe_imp_logic.h"
#include "pe_mod_api.h"
#include "pe_mod_core.h"
#include "pe_re_play_runtime.h"
#include "re_host_stub.h"
#include "re_play_api.h"
#include "pe_trip_result.h"
#include "pe_re_menu.h"

/* Minimal mod-framework backend for the stub host (no engine hooks). */
const PeModBackend *pe_mod_backend(void) {
    static const PeModBackend backend = {sizeof(PeModBackend), 0, NULL, NULL, NULL, -1, 1, NULL, NULL};
    return &backend;
}
void pe_toast(const char *text) { (void)text; }

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

/* Build a tiny synthetic RE2 store with room 1-00 whose room script triggers fade, shake,
 * rumble, heal, poison check/cure, and weapon change — no disc required. */
static int build_synthetic_store(const char *store) {
    char sha[65], folder[512], cat_path[512];
    memset(sha, 'b', 64);
    sha[64] = 0;
    snprintf(folder, sizeof folder, "%s/re2/%s/0", store, sha);
    if (pe_imp_mkdirs(folder)) return -1;

    /* RDT0 init script (section 16, offset 100): starts main script proc 0 via Evt_exec.
     * RDT0 main script (section 17, offset 120): runs on room ticks and triggers fade, shake,
     * rumble, heal, poison cure, and weapon change across the ReHost boundary. */
    uint8_t rdt[320];
    memset(rdt, 0, sizeof rdt);
    rdt[8 + 9 * 4] = 280 & 0xFF; rdt[8 + 9 * 4 + 1] = 280 >> 8;  /* pLit (1 camera x 40 bytes at offset 280) */
    rdt[8 + 16 * 4] = 100; /* pScdx (init) */
    rdt[8 + 17 * 4] = 120; /* pScd  (main) */
    /* Base LIT entry for camera 0 at offset 280: ambient (50, 60, 70) */
    rdt[280 + 13] = 50; rdt[280 + 14] = 60; rdt[280 + 15] = 70;
    /* init proc 0 at offset 102 */
    rdt[100] = 2; rdt[101] = 0;
    uint8_t *p = rdt + 102;
    /* Evt_exec (4 bytes): op=0x04, level=0, 0x18, proc=0 */
    *p++ = 0x04; *p++ = 0; *p++ = 0x18; *p++ = 0;
    /* Evt_end (2 bytes) */
    *p++ = 0x01; *p++ = 0;

    /* main proc 0 at offset 122: yield one tick so live-frame host callbacks are bound,
     * then fire fade, rumble, heal, poison cure, weapon change, and shake. */
    rdt[120] = 2; rdt[121] = 0;
    p = rdt + 122;
    /* Evt_next (1 byte): yield across room load */
    *p++ = 0x02;
    /* Sce_fade_set (6 bytes): op, no, blend, mask, add_lo, add_hi */
    *p++ = 0x53; *p++ = 0; *p++ = 1; *p++ = 7; *p++ = 0x00; *p++ = 0x04;
    /* Vib_set0 (6 bytes): op, pad, time_lo, time_hi, delay_lo, delay_hi */
    *p++ = 0x8A; *p++ = 0; *p++ = 0x0A; *p++ = 0x00; *p++ = 0x00; *p++ = 0x00;
    /* Plc_heal (1 byte) */
    *p++ = 0x83;
    /* Poison_clr (1 byte) */
    *p++ = 0x87;
    /* Weapon_chg (2 bytes): op, id */
    *p++ = 0x5A; *p++ = 0;
    /* Sce_shake_on (3 bytes): op, slide, copy */
    *p++ = 0x5C; *p++ = 3; *p++ = 2;
    /* Kage_set (14 bytes): op=0x60, work_type=1 (player), id=0, rgb=(0x40,0x30,0x20),
     * half_x=300, half_z=250, off_x=10, off_z=-20 */
    *p++ = 0x60; *p++ = 1; *p++ = 0;
    *p++ = 0x40; *p++ = 0x30; *p++ = 0x20;
    *p++ = (uint8_t)(300 & 0xFF); *p++ = (uint8_t)(300 >> 8);
    *p++ = (uint8_t)(250 & 0xFF); *p++ = (uint8_t)(250 >> 8);
    *p++ = (uint8_t)(10 & 0xFF);  *p++ = (uint8_t)(10 >> 8);
    *p++ = (uint8_t)((uint16_t)(int16_t)-20 & 0xFF); *p++ = (uint8_t)((uint16_t)(int16_t)-20 >> 8);
    /* Light_color_set (6 bytes): op=0x7C, index=0, rgb=(200, 100, 50), pad */
    *p++ = 0x7C; *p++ = 0; *p++ = 200; *p++ = 100; *p++ = 50; *p++ = 0;
    /* Light_kido_set (4 bytes): op=0x6B, index=0, kido=4000 */
    *p++ = 0x6B; *p++ = 0; *p++ = (uint8_t)(4000 & 0xFF); *p++ = (uint8_t)(4000 >> 8);
    /* Light_pos_set (6 bytes): op=0x6A, pad, index=0, axis=11 (X), value=500 */
    *p++ = 0x6A; *p++ = 0; *p++ = 0; *p++ = 11; *p++ = (uint8_t)(500 & 0xFF); *p++ = (uint8_t)(500 >> 8);
    /* Door_model_set (22 bytes): op=0x4D, door 2, id, type, be, model 5, attr2, attr, pos (100, 0, -200),
     * dir (0, 0x400, 0) */
    {
        static const uint8_t door[] = {0x4D, 2, 1, 0, 0, 5, 0, 0, 0, 0, 100, 0, 0, 0, 0x38, 0xff, 0, 0, 0, 0x04, 0, 0};
        memcpy(p, door, sizeof door);
        p += sizeof door;
    }
    /* Evt_end (2 bytes) */
    *p++ = 0x01; *p++ = 0;
    if (p > rdt + 280) return -1;          /* the script must end before the LIT section */

    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    if (!b) return -1;
    if (pe_imp_logic_add(b, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt)) return -1;
    PeImpRoomLogic *logic = pe_imp_logic_finish(b);
    if (!logic) return -1;
    const int saved = pe_imp_logic_save(logic, folder, NULL, 0);
    free(logic);
    if (saved) return -1;

    /* Leon's own moves (three short ones): his death clip, move 2, is what a battle shows for her death
     * (pe_re_reaction.c), so a battle can put a clip on the host */
    char anim_sha[65], anim_folder[512];
    memset(anim_sha, 'c', 64);
    anim_sha[64] = 0;
    snprintf(anim_folder, sizeof anim_folder, "%s/re2/%s/0", store, anim_sha);
    if (pe_imp_mkdirs(anim_folder)) return -1;
    int16_t pose[4][6] = {{0}};
    uint16_t events[4] = {0};
    PeImpMove moves[3];
    for (int m = 0; m < 3; m++) moves[m] = (PeImpMove){4, &pose[0][0], events, NULL};
    const PeImpAnimation anim = {1, 30, 3, moves};
    if (pe_imp_animation_save(&anim, anim_folder, NULL, 0)) return -1;

    snprintf(cat_path, sizeof cat_path, "%s/re2/catalog.json", store);
    FILE *cat = fopen(cat_path, "wb");
    if (!cat) return -1;
    fprintf(cat,
            "{\"re2:logic/100-0\":{\"type\":\"RoomLogic\",\"sources\":[{\"sha256\":\"%s\",\"item\":\"0\"}]},"
            "\"re2:player/pl00/moves\":{\"type\":\"Animation\",\"sources\":[{\"sha256\":\"%s\",\"item\":\"0\"}]},"
            "\"re2:room/100\":{\"type\":\"ImageSet\"}}\n",
            sha, anim_sha);
    return fclose(cat) ? -1 : 0;
}

static void pump_frames(ReHostStubState *st, int n, uint16_t buttons) {
    st->buttons = buttons;
    for (int i = 0; i < n; i++) st->vblanks++, st->frame(NULL, NULL);
}

static void test_invalid_host_rejected(const char *store) {
    re_host_stub_reset(RE_STUB_MODE_INVALID);
    CHECK(pe_re_play_init(store) != 0);
}

static void test_minimal_host(const char *store) {
    re_host_stub_reset(RE_STUB_MODE_MINIMAL);
    ReHostStubState *st = re_host_stub_state();
    CHECK(pe_re_play_init(store) == 0);
    CHECK(st->init_calls == 1 && st->frame != NULL);
    CHECK(!st->progress_registered && !st->title_cb);

    const PeRePlayControls *ctl = pe_re_play_controls();
    ctl->start();
    pump_frames(st, 4, 0);
    CHECK(st->active && !strcmp(st->room, "re2:room/100"));
    /* Pause menu on a host without ReHostGame falls back to "Back to the host game". */
    pump_frames(st, 1, RE_HOST_SELECT);
    CHECK(st->dialogue_busy && !strcmp(st->title, "Paused"));
    int found_host_back = 0, found_title = 0;
    for (int i = 0; i < st->choice_count; i++) {
        if (!strcmp(st->choices[i], "Back to the host game")) found_host_back = 1;
        if (!strcmp(st->choices[i], "Title menu")) found_title = 1;
    }
    CHECK(found_host_back && found_title);
    pe_re_play_shutdown();
    CHECK(st->shutdown_calls == 1 && !st->active);
}

static void test_full_stub_host(const char *store) {
    re_host_stub_reset(RE_STUB_MODE_FULL);
    ReHostStubState *st = re_host_stub_state();
    st->is_poisoned = 1;
    CHECK(pe_re_play_init(store) == 0);
    CHECK(st->init_calls == 1 && st->frame && st->title_cb && st->progress_registered);
    CHECK(pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION) != NULL);

    /* Title switcher uses the stub host's own ReHostGame and invokes open_load_screen(). */
    ReHostTitleEvent ev = {.stage = 0};
    st->title_cb(&ev, st->title_user);
    /* a button already down when the menu comes up waits for its release, so the first frame has none */
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = 0, .dt_ms = 33};
    st->title_cb(&ev, st->title_user);
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_RIGHT, .dt_ms = 33};
    st->title_cb(&ev, st->title_user);
    CHECK(ev.suppress_native == 1);
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_CROSS, .dt_ms = 33};
    st->title_cb(&ev, st->title_user);
    for (int i = 0; i < 12; i++) {
        ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = 0, .dt_ms = 80};
        st->title_cb(&ev, st->title_user);
    }
    /* RE2's own menu opens on Load Game (row 0); confirm -> open_load_screen. */
    ev = (ReHostTitleEvent){.stage = 1, .menu_ready = 1, .buttons = RE_TITLE_CROSS, .dt_ms = 33};
    st->title_cb(&ev, st->title_user);
    CHECK(st->load_screen_calls == 1);

    /* Start the synthetic RE2 room and verify VM -> session -> ReHost data flow. */
    const PeRePlayControls *ctl = pe_re_play_controls();
    ctl->start();
    pump_frames(st, 3, 0);
    CHECK(st->active && !strcmp(st->room, "re2:room/100"));
    CHECK(st->ahead_calls == 0);              /* no opening movie: she is in the room already, nothing to read ahead */
    CHECK(st->saw_fade && st->fades[0].blend == 1);
    CHECK(st->saw_shake && st->last_shake_dx == -3 && st->last_shake_dy == -2);
    CHECK(st->saw_rumble);
    CHECK(st->heal_calls >= 1);
    CHECK(st->cure_poison_calls >= 1);
    CHECK(st->equip_calls >= 1 && st->equipped_item == 0);
    CHECK(st->saw_shadows && st->shadow_count == 1 && st->last_shadow_work == 0 &&
          st->last_shadow_rgb[0] == 0x40 && st->last_shadow_rgb[1] == 0x30 && st->last_shadow_rgb[2] == 0x20 &&
          st->last_shadow_half_x == 300 && st->last_shadow_half_z == 250);
    /* The room's script ran a Door_model_set: a door file's command, drawn only in a door's scene
     * (pe_re_door), so the room sends none. */
    CHECK(!st->saw_doors && st->door_count == 0 && !st->saw_door_scene);
    CHECK(st->saw_room_light && st->room_light_active &&
          st->last_light_ambient[0] == 50 && st->last_light_ambient[1] == 60 && st->last_light_ambient[2] == 70 &&
          st->last_light0_rgb[0] == 200 && st->last_light0_rgb[1] == 100 && st->last_light0_rgb[2] == 50 &&
          st->last_light0_kido == 4000 && st->last_light0_pos[0] == 500);
    /* Tank controls: off at first, the playing game's numbers once switched on, off again after. */
    CHECK(st->tank_calls > 0 && !st->tank_on);
    /* The quick turn: on at first, but only sent with tank controls; its switch off sends none. */
    CHECK(st->quick_turn_calls > 0 && !st->quick_turn_on && ctl->quick_turn && *ctl->quick_turn == 1);
    CHECK(ctl->examine_near && *ctl->examine_near == 1);   /* Examine nearby: on at first */
    /* Steering, walking by the screen: both parts on at first; each switch takes its own part out */
    CHECK(st->steer_calls > 0 && st->steer_on && st->steer_nudge > 0 && st->steer_turn > 0);
    *ctl->steer_corners = 0;
    pump_frames(st, 1, 0);
    CHECK(st->steer_on && st->steer_nudge == 0 && st->steer_turn > 0);
    *ctl->smooth_turn = 0;
    pump_frames(st, 1, 0);
    CHECK(!st->steer_on);
    *ctl->steer_corners = 1;
    pump_frames(st, 1, 0);
    CHECK(st->steer_on && st->steer_nudge > 0 && st->steer_turn == 0);
    *ctl->smooth_turn = 1;
    *ctl->tank = 1;
    pump_frames(st, 1, 0);
    CHECK(st->tank_on && st->quick_turn_on && !st->steer_on);   /* tank controls walk by the game's own rules */
    *ctl->quick_turn = 0;
    pump_frames(st, 1, 0);
    CHECK(st->tank_on && !st->quick_turn_on);
    *ctl->quick_turn = 1;
    *ctl->tank = 0;
    pump_frames(st, 1, 0);
    CHECK(!st->tank_on && !st->quick_turn_on);

    /* Pause menu uses ReHostGame.name ("Back to Stub Host") and neutral "Title menu". */
    pump_frames(st, 1, RE_HOST_SELECT);
    CHECK(st->dialogue_busy && !strcmp(st->title, "Paused"));
    int found_stub_back = 0, found_title = 0;
    for (int i = 0; i < st->choice_count; i++) {
        if (!strcmp(st->choices[i], "Back to Stub Host")) found_stub_back = 1;
        if (!strcmp(st->choices[i], "Title menu")) found_title = 1;
    }
    CHECK(found_stub_back && found_title);

    /* Stopping clears active per-frame outputs across the ReHost boundary. */
    ctl->stop();
    CHECK(!st->active);
    CHECK(st->fades[0].blend == -1);
    CHECK(st->shake_dx == 0 && st->shake_dy == 0);
    CHECK(st->rumble_small == 0 && st->rumble_large == 0);
    CHECK(st->shadow_count == 0);
    CHECK(st->door_count == 0);
    CHECK(!st->room_light_active);

    pe_re_play_shutdown();
    CHECK(st->shutdown_calls == 1);
}

/* T0-3: a battle, Stop in the middle of its trip, Continue, and a battle again, as the encounter side
 * (pe_enemy_import) drives it through the service. A battle belongs to the session it began in: once
 * stopped, nothing of it stays on the host, its late calls change nothing, Continue waits for its trip
 * to end, and its result isn't applied to the session that came after. */
static int died(const PeRePlayApi *api, unsigned frames) {
    PeRePlayerState st = {sizeof st, PE_RE_PLAYER_DIED, -1, 0, frames, -1, 0, 0, 0};
    return api->battle_player_state(&st);
}

/* The partner through a battle: with the host's onlookers, walking to where the battle has the player, her shadow
 * kept and only hers. */
static void test_battle_partner(const char *store) {
    re_host_stub_reset(RE_STUB_MODE_FULL);
    ReHostStubState *st = re_host_stub_state();
    CHECK(pe_re_play_init(store) == 0);
    const PeRePlayApi *api = pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION);
    CHECK(api != NULL);
    if (!api) return;
    pe_re_play_controls()->start();
    pump_frames(st, 3, 0);
    PeReSession *s = pe_re_play_session_ptr();
    static uint8_t rdt[45];                                  /* a room with a zombie and the partner (Sce_em_set) */
    rdt[1 + 3] = 0x10, rdt[1 + 9] = 3, rdt[23 + 2] = 0xFF, rdt[23 + 3] = 0x45, rdt[23 + 9] = 0xFF;
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, s->stage, s->room, 0);
    CHECK(builder && !pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    if (!builder) return;
    PeImpRoomLogic *own = s->logic, *with = pe_imp_logic_finish(builder);
    s->logic = with;
    s->run.nenemy = 2, s->run.enemy[0] = 1, s->run.enemy[1] = 23;
    int16_t *w = s->run.works[1], *e = s->run.works[2];
    e[0] = 1, e[PE_RE_MEMBER_ID] = 0x10, e[PE_RE_MEMBER_POS_X] = 500, e[PE_RE_MEMBER_POS_Z] = 0;
    CHECK(api->pause_for_battle() == 1);
    uint8_t slots[4];
    PeReEnemyPlacement joins[4];
    CHECK(api->battle_begin(0, slots, 4) == 1 && st->onlookers == RE_HOST_PARTNER);
    w[0] = 1, w[PE_RE_MEMBER_ROUTINE0] = 1, w[PE_RE_MEMBER_ID] = 0x45, w[PE_RE_MEMBER_POS_X] = 4000;
    pe_re_flag_set(&s->progress.flags, PE_RE_FG_STATUS, 3, 1);
    api->battle_step(0, 0, 0, joins, 4);
    CHECK(st->onlookers == RE_HOST_PARTNER && w[PE_RE_MEMBER_POS_X] == 4000);   /* the clock stands: so does she */
    st->shadow_count = -1, st->scene_actors = -1;
    for (int i = 0; i < 60; i++) api->battle_step(0, 0, 1, joins, 4);
    CHECK(w[PE_RE_MEMBER_POS_X] < 4000 && st->onlookers == RE_HOST_PARTNER && st->scene_actors == 1);
    CHECK(st->shadow_count >= 0 && (!st->shadow_count || st->last_shadow_work == 1));
    api->battle_end(0);
    api->resume_after_battle();
    CHECK(st->onlookers == 0);
    s->logic = own, s->run.nenemy = 0;
    free(with);
    pe_re_play_shutdown();
}

/* A fight won with another zombie outside it: as it ends, the room's picture (still up until she is back) shows
 * the one left as the room has it, with no fight's mark over it, and not the one beaten; then the room is back. */
static void test_battle_won_picture(const char *store) {
    re_host_stub_reset(RE_STUB_MODE_FULL);
    ReHostStubState *st = re_host_stub_state();
    CHECK(pe_re_play_init(store) == 0);
    const PeRePlayApi *api = pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION);
    CHECK(api != NULL);
    if (!api) return;
    pe_re_play_controls()->start();
    pump_frames(st, 3, 0);
    PeReSession *s = pe_re_play_session_ptr();
    static uint8_t rdt[45];                                  /* two zombies (Sce_em_set), slots 0 and 1 */
    memset(rdt, 0, sizeof rdt);
    rdt[1 + 2] = 0, rdt[1 + 3] = 0x10, rdt[1 + 9] = 3;
    rdt[23 + 2] = 1, rdt[23 + 3] = 0x10, rdt[23 + 9] = 4;
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, s->stage, s->room, 0);
    CHECK(builder && !pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    if (!builder) return;
    PeImpRoomLogic *own = s->logic, *with = pe_imp_logic_finish(builder);
    s->logic = with;
    s->run.nenemy = 2, s->run.enemy[0] = 1, s->run.enemy[1] = 23;
    int16_t *e0 = s->run.works[2], *e1 = s->run.works[3];
    e0[0] = 1, e0[PE_RE_MEMBER_ID] = 0x10, e0[PE_RE_MEMBER_POS_X] = 500, e0[PE_RE_MEMBER_POS_Z] = 0;
    e1[0] = 1, e1[PE_RE_MEMBER_ID] = 0x10, e1[PE_RE_MEMBER_POS_X] = 30000, e1[PE_RE_MEMBER_POS_Z] = 30000;
    CHECK(api->pause_for_battle() == 1);
    uint8_t slots[4];
    PeReEnemyPlacement joins[4];
    CHECK(api->battle_begin(0, slots, 4) >= 1 && slots[0] == 0);
    api->battle_step(0, 0, 1, joins, 4);
    CHECK((st->bystanders & 2u) && !(st->bystanders & 1u));   /* the one outside waits to join, marked */
    api->battle_foe_died(0);
    api->battle_end(0);
    CHECK(st->bystanders == 0 && st->bystander_alerts == 0);  /* nobody waits to join a fight that is over */
    CHECK(st->onlookers == 2u);                               /* the one left, drawn with no mark; not the beaten one */
    CHECK(st->placements == 1);
    api->battle_end(0);                                       /* a second end: nothing left to end, the beaten stay out */
    CHECK(st->onlookers == 2u && st->placements == 1);
    api->resume_after_battle();
    CHECK(st->onlookers == 0 && st->bystanders == 0 && !st->backdrop_armed);
    s->logic = own, s->run.nenemy = 0;
    free(with);
    pe_re_play_shutdown();
}

/* A battle the host never closed (it failed to open, or it was cut off before its end): coming back ends it, so the
 * next fight can start. Left open, the director refused every fight for the rest of the session. */
static void test_battle_left_open(const char *store) {
    re_host_stub_reset(RE_STUB_MODE_FULL);
    ReHostStubState *st = re_host_stub_state();
    CHECK(pe_re_play_init(store) == 0);
    const PeRePlayApi *api = pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION);
    CHECK(api != NULL);
    if (!api) return;
    pe_re_play_controls()->start();
    pump_frames(st, 3, 0);
    PeReSession *s = pe_re_play_session_ptr();
    static uint8_t rdt[45];                                  /* two zombies (Sce_em_set), slots 0 and 1 */
    memset(rdt, 0, sizeof rdt);
    rdt[1 + 2] = 0, rdt[1 + 3] = 0x10, rdt[1 + 9] = 3;
    rdt[23 + 2] = 1, rdt[23 + 3] = 0x10, rdt[23 + 9] = 4;
    PeImpLogicBuilder *builder = pe_imp_logic_begin(PE_IMP_RE2, s->stage, s->room, 0);
    CHECK(builder && !pe_imp_logic_add(builder, PE_IMP_LOGIC_RDT0, 1, rdt, sizeof rdt));
    if (!builder) return;
    PeImpRoomLogic *own = s->logic, *with = pe_imp_logic_finish(builder);
    s->logic = with;
    s->run.nenemy = 2, s->run.enemy[0] = 1, s->run.enemy[1] = 23;
    int16_t *e0 = s->run.works[2], *e1 = s->run.works[3];
    e0[0] = 1, e0[PE_RE_MEMBER_ID] = 0x10, e0[PE_RE_MEMBER_POS_X] = 500, e0[PE_RE_MEMBER_POS_Z] = 0;
    e1[0] = 1, e1[PE_RE_MEMBER_ID] = 0x10, e1[PE_RE_MEMBER_POS_X] = 30000, e1[PE_RE_MEMBER_POS_Z] = 30000;
    uint8_t slots[4];
    PeReEnemyPlacement joins[4];
    CHECK(api->pause_for_battle() == 1);
    CHECK(api->battle_begin(0, slots, 4) >= 1 && slots[0] == 0);
    CHECK(!pe_re_battle_encounter_allowed(pe_re_play_battle_state()));
    CHECK(api->battle_begin(1, slots, 4) == -1);              /* one fight at a time */
    api->resume_after_battle();                               /* back with no battle_end: it never opened */
    CHECK(pe_re_battle_encounter_allowed(pe_re_play_battle_state()));
    CHECK(st->onlookers == 0 && st->bystanders == 0 && !st->backdrop_armed);
    CHECK(e0[0] == 1);                                        /* nobody was beaten in a fight that never ran */
    api->battle_end(0);                                       /* a late end for it changes nothing */
    CHECK(pe_re_battle_encounter_allowed(pe_re_play_battle_state()));

    CHECK(api->pause_for_battle() == 1);                      /* the next fight starts, and ends as any other */
    CHECK(api->battle_begin(0, slots, 4) >= 1 && slots[0] == 0);
    api->battle_step(0, 0, 1, joins, 4);
    api->battle_foe_died(0);
    api->battle_end(0);
    api->resume_after_battle();
    CHECK(pe_re_battle_encounter_allowed(pe_re_play_battle_state()));
    s->logic = own, s->run.nenemy = 0;
    free(with);
    pe_re_play_shutdown();
}

static void test_battle_stop_continue(const char *store) {
    re_host_stub_reset(RE_STUB_MODE_FULL);
    ReHostStubState *st = re_host_stub_state();
    CHECK(pe_re_play_init(store) == 0);
    const PeRePlayApi *api = pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION);
    CHECK(api && api->struct_size >= offsetof(PeRePlayApi, session_id) + sizeof api->session_id && api->session_id);
    if (!api || !api->session_id) return;
    const PeRePlayControls *ctl = pe_re_play_controls();
    PeReRoomEvent room;
    CHECK(api->session_id() == 0);
    ctl->start();
    pump_frames(st, 3, 0);
    const unsigned first = api->session_id();
    CHECK(st->active && first != 0 && api->room(&room) == 0);

    unsigned last = first;
    for (int round = 0; round < 3; round++) {
        /* the fight: the room held behind it, Aya in a clip of the game's own, the pad shaking */
        const int armed = st->arm_calls, released = st->release_calls;
        CHECK(api->pause_for_battle() == 1);
        CHECK(st->arm_calls == armed + 1 && st->backdrop_armed && api->room(&room) != 0);
        CHECK(died(api, 3) == 1 && st->clip_active && !strcmp(st->clip_asset, "re2:player/pl00/moves") &&
              st->clip_move == 2);
        PeTripResult trip = {.armed = 1, .count = 1, .defeated = 1, .stage = room.stage, .room = room.room,
                             .session = pe_trip_session(api), .slot = {0}};
        snprintf(trip.game, sizeof trip.game, "re2");
        CHECK(trip.session == last);

        /* Stop before the trip has put her back: nothing of the battle stays on the host */
        ctl->stop();
        CHECK(!st->active && api->session_id() == 0);
        CHECK(!st->clip_active && !st->backdrop_armed && st->release_calls > released);
        CHECK(st->rumble_small == 0 && st->rumble_large == 0);

        /* Continue waits while that trip is still out; the battle's late calls change nothing */
        ctl->resume();
        pump_frames(st, 5, 0);
        CHECK(!st->active && api->session_id() == 0);
        CHECK(died(api, 9) == 0 && !st->clip_active);
        PeReEnemyPlacement joins[4];
        uint8_t order[4];
        CHECK(api->battle_step(0, 0, 1, joins, 4) == 0 && api->battle_target_order(order, 4) == 0);
        api->battle_foe_moved(0, 1, 1);
        const int paid = st->points_calls, dropped = st->drop_calls;
        st->carried = 1;
        api->battle_foe_died(0);
        CHECK(st->points_calls == paid);   /* a stopped session's late kill pays no BP */
        CHECK(st->drop_calls == dropped);  /* and drops nothing */
        st->carried = 0;
        api->battle_end(0);
        CHECK(pe_trip_report(&trip, api) == 0 && trip.armed);   /* no session to report to yet */

        /* the trip ends (the encounter side puts her back): Continue goes on, as a new session */
        const int armed_before = st->backdrop_armed;
        api->resume_after_battle();
        CHECK(!armed_before && !st->backdrop_armed && !st->active);
        pump_frames(st, 3, 0);
        const unsigned now = api->session_id();
        CHECK(st->active && now != 0 && now != last && api->room(&room) == 0);
        /* the old fight's result belongs to the stopped session: dropped, not applied here */
        CHECK(pe_trip_report(&trip, api) == -1 && !trip.armed);
        CHECK(died(api, 1) == 0 && !st->clip_active);   /* no battle of this session's yet */
        last = now;

        /* and a fight in the new session works as the first did */
        CHECK(api->pause_for_battle() == 1 && st->backdrop_armed);
        CHECK(died(api, 2) == 1 && st->clip_active && st->clip_frame == 2);
        const int began = st->camera;
        CHECK(pe_re_play_session_ptr()->camera == began && api->room_camera(began, 0, 0) == began);
        st->camera = began + 3;                                 /* it moved on to another camera */
        api->battle_end(0);
        api->resume_after_battle();
        CHECK(pe_re_play_session_ptr()->camera == began + 3);   /* and the room goes on from there */
        CHECK(!st->clip_active && !st->backdrop_armed && st->bystanders == 0 && api->room(&room) == 0);
        pump_frames(st, 2, 0);
        CHECK(st->active && api->session_id() == now);
    }

    /* a line for the player (a boss fight that can't start yet): the game's own message, only while playing */
    CHECK(api->struct_size >= offsetof(PeRePlayApi, notice) + sizeof api->notice && api->notice);
    st->dialogue_busy = 0, st->title[0] = 0;
    api->notice("The boss fight can't start yet: the room is busy.");
    CHECK(st->dialogue_busy && !strcmp(st->title, "The boss fight can't start yet: the room is busy."));
    st->dialogue_busy = 0, st->title[0] = 0;
    api->notice("");                   /* an empty line says nothing */
    CHECK(!st->dialogue_busy);

    /* a foe she ran from keeps its wounds while she stays: RE-Play keeps the host's marks as given */
    CHECK(api->struct_size >= offsetof(PeRePlayApi, battle_foe_wounds) + sizeof api->battle_foe_wounds &&
          api->battle_foe_wounded && api->battle_foe_wounds);
    int life = 0, most = 0;
    uint32_t limbs = 0, parts = 0, ways = 0;
    api->battle_foe_wounded(2, 30, 60, 4, 0x100, 0x0C01);
    CHECK(api->battle_foe_wounds(2, &life, &most, &limbs, &parts, &ways) == 1 && life == 30 && most == 60 && limbs == 4 &&
          parts == 0x100 && ways == 0x0C01);
    CHECK(api->battle_foe_wounds(3, &life, &most, &limbs, &parts, &ways) == 0);
    api->battle_foe_wounded(3, 60, 60, 0, 0, 0);   /* unhurt: nothing kept */
    CHECK(api->battle_foe_wounds(3, NULL, NULL, NULL, NULL, NULL) == 0);

    /* a Stop with no battle out: Continue at once, a new session */
    ctl->stop();
    api->notice("Nobody is playing.");
    CHECK(!st->dialogue_busy && !st->title[0]);
    CHECK(api->battle_foe_wounds(2, NULL, NULL, NULL, NULL, NULL) == 0);   /* nobody is playing */
    ctl->resume();
    CHECK(st->active && api->session_id() != 0 && api->session_id() != last);
    CHECK(api->battle_foe_wounds(2, NULL, NULL, NULL, NULL, NULL) == 0);   /* a new session: the room starts again */
    pe_re_play_shutdown();
    CHECK(st->shutdown_calls == 1);
}

/* ---- T2-8: every optional tail member, present and cut off ----
 * An older host is a shorter ReHost: its struct_size stops early and whatever follows it in memory is not
 * a ReHost. The cut host (RE_STUB_MODE_CUT) puts the bytes after struct_size on a page nothing may read,
 * so any tail read that skips RE_HOST_HAS stops the program on that page, and the handler below names the
 * byte. The sweep cuts the full stub host at every pointer step, so a member added later is covered
 * without a new test. */
static size_t s_sweep_cut;   /* the cut being run, for the report */

/* Names for the members appended after the first Phase C member, so a report names the hook; any other
 * byte is reported by its offset. */
#define TAIL_MEMBER(m) {offsetof(ReHost, m), sizeof ((ReHost *)0)->m, #m}
static const struct { size_t at, size; const char *name; } k_tail[] = {
    TAIL_MEMBER(ui_present), TAIL_MEMBER(ui_poll), TAIL_MEMBER(ui_hide), TAIL_MEMBER(prompt_show),
    TAIL_MEMBER(weapon_store), TAIL_MEMBER(weapon_withdraw), TAIL_MEMBER(player_recover),
    TAIL_MEMBER(open_native_menu), TAIL_MEMBER(player_zone_hurt), TAIL_MEMBER(set_tank_walk),
    TAIL_MEMBER(set_player_height), TAIL_MEMBER(caption_show), TAIL_MEMBER(add_points),
    TAIL_MEMBER(player_level), TAIL_MEMBER(ammo_carried), TAIL_MEMBER(give_drop),
    TAIL_MEMBER(weapon_upgrade), TAIL_MEMBER(set_quick_turn), TAIL_MEMBER(set_steer),
};

static void put_text(const char *t) {
#if defined(_WIN32)
    fputs(t, stderr);
    fflush(stderr);
#else
    (void)!write(2, t, strlen(t));
#endif
}
static void put_number(unsigned long v) {   /* signal-safe */
    char b[24];
    int n = (int)sizeof b;
    b[--n] = 0;
    do { b[--n] = (char)('0' + v % 10); v /= 10; } while (v && n);
    put_text(b + n);
}
static void report_guard_read(const void *addr) {
    const long at = re_host_stub_guard_offset(addr);
    if (at < 0) return;                     /* not ours: let the crash be a crash */
    put_text("FAIL host stub sweep: ReHost byte ");
    put_number((unsigned long)at);
    for (size_t i = 0; i < sizeof k_tail / sizeof k_tail[0]; i++)
        if ((size_t)at >= k_tail[i].at && (size_t)at < k_tail[i].at + k_tail[i].size) {
            put_text(" (");
            put_text(k_tail[i].name);
            put_text(")");
        }
    put_text(" was read past a host cut at ");
    put_number((unsigned long)s_sweep_cut);
    put_text(" bytes without RE_HOST_HAS\n");
#if defined(_WIN32)
    ExitProcess(1);
#else
    _exit(1);
#endif
}
#if defined(_WIN32)
static LONG CALLBACK on_access_fault(EXCEPTION_POINTERS *e) {
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && e->ExceptionRecord->NumberParameters >= 2)
        report_guard_read((const void *)e->ExceptionRecord->ExceptionInformation[1]);
    return EXCEPTION_CONTINUE_SEARCH;
}
static void watch_guard(void) { AddVectoredExceptionHandler(1, on_access_fault); }
#else
static void on_access_fault(int sig, siginfo_t *info, void *ctx) {
    (void)ctx;
    report_guard_read(info->si_addr);
    signal(sig, SIG_DFL);
    raise(sig);
}
static void watch_guard(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_access_fault;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
}
#endif

static int has_member(size_t cut, size_t at, size_t size) { return cut >= at + size; }
#define CUT_HAS(cut, m) has_member(cut, offsetof(ReHost, m), sizeof ((ReHost *)0)->m)

/* One short run on a host cut at `cut` bytes: start the room, walk the field, open the pause menu, close it,
 * stop. A cut below the required members must be refused; above them every optional member is called only
 * when it lies inside the cut. */
static void sweep_one(const char *store, size_t cut) {
    s_sweep_cut = cut;
    re_host_stub_cut(cut);
    re_host_stub_reset(RE_STUB_MODE_CUT);
    ReHostStubState *st = re_host_stub_state();
    st->rich_ui = 1;
    const int required = CUT_HAS(cut, bind_lifecycle);
    const int ok = pe_re_play_init(store) == 0;
    if (!required) {
        if (ok) {
            fprintf(stderr, "FAIL host stub sweep: a host cut at %zu bytes (before bind_lifecycle) was taken\n", cut);
            failures++;
            pe_re_play_shutdown();
        }
        return;
    }
    if (!ok) {
        fprintf(stderr, "FAIL host stub sweep: a host cut at %zu bytes was refused\n", cut);
        failures++;
        return;
    }
    const PeRePlayControls *ctl = pe_re_play_controls();
    ctl->start();
    pump_frames(st, 4, 0);
    const int active = st->active;
    pump_frames(st, 1, RE_HOST_SELECT);
    const int rich = CUT_HAS(cut, ui_present) && CUT_HAS(cut, ui_poll);
    const int presented = st->ui_present_calls, shown = st->ui_shown, plain_pause = st->dialogue_busy;
    st->ui_inputs[0].input = PE_RE_UI_IN_CANCEL, st->ui_input_count = 1;
    pump_frames(st, 2, 0);
    const int hidden = !st->ui_shown;
    ctl->stop();
    pe_re_play_shutdown();

    int bad = !active;
    bad |= rich ? !(presented >= 1 && shown && !plain_pause) : !(presented == 0 && plain_pause);
    bad |= CUT_HAS(cut, ui_hide) && rich && !hidden;
    bad |= !CUT_HAS(cut, ui_present) && st->ui_present_calls;
    bad |= !CUT_HAS(cut, ui_poll) && st->ui_poll_calls;
    bad |= !CUT_HAS(cut, ui_hide) && st->ui_hide_calls;
    bad |= CUT_HAS(cut, prompt_show) ? st->prompt_calls == 0 : st->prompt_calls != 0;
    bad |= !CUT_HAS(cut, weapon_store) && st->weapon_store_calls;
    bad |= !CUT_HAS(cut, weapon_withdraw) && st->weapon_withdraw_calls;
    bad |= !CUT_HAS(cut, player_recover) && st->recover_calls;
    bad |= !CUT_HAS(cut, open_native_menu) && st->native_menu_calls;
    bad |= !CUT_HAS(cut, player_zone_hurt) && st->zone_hurt_calls;
    bad |= CUT_HAS(cut, set_tank_walk) ? st->tank_calls == 0 : st->tank_calls != 0;
    bad |= CUT_HAS(cut, set_quick_turn) ? st->quick_turn_calls == 0 : st->quick_turn_calls != 0;
    bad |= CUT_HAS(cut, set_steer) ? st->steer_calls == 0 : st->steer_calls != 0;
    bad |= CUT_HAS(cut, set_player_neck) ? st->neck_calls == 0 : st->neck_calls != 0;
    bad |= CUT_HAS(cut, set_stand_in) ? st->stand_in_calls == 0 : st->stand_in_calls != 0;
    bad |= CUT_HAS(cut, stand_in_look) ? st->look_calls == 0 : st->look_calls != 0;
    bad |= CUT_HAS(cut, stand_in_armor) ? st->armor_calls == 0 : st->armor_calls != 0;
    bad |= CUT_HAS(cut, stand_in_hands) ? st->hands_calls == 0 : st->hands_calls != 0;
    bad |= !CUT_HAS(cut, stand_in_gesture) && st->gesture_calls;
    bad |= CUT_HAS(cut, stand_in_throws) ? st->throws_calls == 0 : st->throws_calls != 0;
    bad |= CUT_HAS(cut, stand_in_slips) ? st->slips_calls == 0 : st->slips_calls != 0;
    bad |= !CUT_HAS(cut, player_limb) && st->limb_calls;
    bad |= !CUT_HAS(cut, set_player_height) && st->height_calls;
    if (bad) {
        fprintf(stderr, "FAIL host stub sweep: cut at %zu bytes: active %d, menu shown %d/%d hidden %d, text pause %d, "
                "prompt %d, poll %d, hide %d\n", cut, active, presented, shown, hidden, plain_pause,
                st->prompt_calls, st->ui_poll_calls, st->ui_hide_calls);
        failures++;
    }
}

static void test_tail_sweep(const char *store) {
    /* The full stub must fill every member from the first Phase C one to the end, so the present side of a
     * member appended later is tested too: a new hook needs a stub answer before this passes. */
    re_host_stub_reset(RE_STUB_MODE_FULL);
    const unsigned char *full = (const unsigned char *)re_host();
    for (size_t at = offsetof(ReHost, ui_present); at + sizeof(void *) <= sizeof(ReHost); at += sizeof(void *)) {
        int set = 0;
        for (size_t b = 0; b < sizeof(void *); b++) set |= full[at + b];
        if (!set) {
            fprintf(stderr, "FAIL host stub sweep: the stub host leaves ReHost byte %zu empty; give the new tail "
                    "member a stub answer\n", at);
            failures++;
        }
    }
    watch_guard();
    if (!re_host_stub_guard_ready())
        fprintf(stderr, "host stub sweep: no guard page here; cut hosts still checked, stray reads not caught\n");
    int runs = 0;
    for (size_t cut = sizeof(void *); cut <= sizeof(ReHost); cut += sizeof(void *), runs++) sweep_one(store, cut);
    if (sizeof(ReHost) % sizeof(void *)) sweep_one(store, sizeof(ReHost)), runs++;
    printf("host stub sweep: %d cuts of a %zu-byte host\n", runs, sizeof(ReHost));
}

/* The Phase C to F members with something to answer: the rich pause menu's native gear row, the field
 * prompt as Aya walks, and the menu closing on Cancel. */
static void test_rich_menu_native(const char *store) {
    re_host_stub_reset(RE_STUB_MODE_FULL);
    ReHostStubState *st = re_host_stub_state();
    st->rich_ui = 1;
    CHECK(pe_re_play_init(store) == 0);
    const PeRePlayControls *ctl = pe_re_play_controls();
    ctl->start();
    pump_frames(st, 4, 0);
    CHECK(st->prompt_calls > 0);
    st->prompt_active = 1, st->native_menu_up = 1;       /* a prompt up as the host's own menu opens: it goes */
    pump_frames(st, 1, 0);
    CHECK(!st->prompt_active);
    st->native_menu_up = 0;
    pump_frames(st, 1, 0);
    pump_frames(st, 1, RE_HOST_START);          /* status screen */
    pump_frames(st, 1, 0);
    int gear = -1;
    for (int tries = 0; tries < 4 && gear < 0; tries++) {
        for (int i = 0; i < st->ui.row_count; i++)
            if (st->ui.actions[i] == PE_RE_MENU_ACT_OPEN_NATIVE_MENU) { gear = i; break; }
        if (gear >= 0 || !st->ui_shown) break;
        st->ui_inputs[0].input = PE_RE_UI_IN_PANE, st->ui_inputs[0].pane = 1, st->ui_input_count = 1;
        pump_frames(st, 1, 0);
    }
    CHECK(st->ui_shown && gear >= 0);
    if (gear >= 0) {
        int n = 0;
        if (gear != st->ui.cursor)
            st->ui_inputs[n].input = PE_RE_UI_IN_MOVE, st->ui_inputs[n].delta = gear - st->ui.cursor, n++;
        st->ui_inputs[n++].input = PE_RE_UI_IN_CONFIRM;
        st->ui_input_count = n;
        pump_frames(st, 3, 0);
        CHECK(st->native_menu_calls == 1 && st->last_native_menu == 0);
        CHECK(!st->ui_shown && st->ui_hide_calls >= 1);
    }
    ctl->stop();
    pe_re_play_shutdown();
}

int main(void) {
    const char *store = PE_RE_STUB_DIR "/store";
    pe_imp_mkdirs(PE_RE_STUB_DIR);
    pe_mod_core_open(PE_RE_STUB_DIR "/prefs.ini", 0);
    pe_mod_core_start();
    CHECK(build_synthetic_store(store) == 0);
    test_invalid_host_rejected(store);
    test_minimal_host(store);
    test_full_stub_host(store);
    test_battle_stop_continue(store);
    test_battle_partner(store);
    test_battle_won_picture(store);
    test_battle_left_open(store);
    test_rich_menu_native(store);
    test_tail_sweep(store);
    if (failures) return 1;
    printf("re-host stub boundary passed\n");
    return 0;
}
