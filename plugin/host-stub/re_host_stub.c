/* Standalone stub ReHost adapter: proves the ReHost boundary without any PE1 engine code. */
#include "re_host_stub.h"
#include "pe_re_steer.h"
#include "pe_re_scd.h"

#include "pe_re_menu.h"
#include "pe_re_session.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/mman.h>
#include <unistd.h>
#endif

static ReHostStubState s;
static int s_mode = RE_STUB_MODE_FULL;
static size_t s_cut = sizeof(ReHost);

static const ReHostGame k_stub_game = {
    .id = "stub",
    .label = "STUB HOST",
    .name = "Stub Host",
    .crossover = "STUB HOST CROSSOVER",
    .accent = {80, 180, 120}
};

void re_host_stub_reset(int mode) {
    static int serial;
    memset(&s, 0, sizeof s);
    s.reset_serial = ++serial;
    s.next_choice = -1;
    s.zone_hurt_life = -1;                  /* -1: the host takes no life, so the session's own loss is used */
    for (int i = 0; i < 4; i++) s.fades[i].blend = -1;
    s_mode = mode;
}

ReHostStubState *re_host_stub_state(void) { return &s; }

/* ---- Required callbacks ---- */
static void stub_init(const char *mod_id, const char *store) {
    s.init_calls++;
    snprintf(s.mod_id, sizeof s.mod_id, "%s", mod_id ? mod_id : "");
    snprintf(s.store, sizeof s.store, "%s", store ? store : "");
}

static void stub_shutdown(void) {
    s.shutdown_calls++;
    s.active = 0;
}

static int stub_show_room(const char *room_id, const PeImpRoomLogic *logic, int camera, int floor,
                          int place, double x, double z, int facing, char *why, size_t n) {
    if (!logic) {
        snprintf(why, n, "missing room logic");
        return -1;
    }
    snprintf(s.room, sizeof s.room, "%s", room_id ? room_id : "");
    s.active = 1;
    s.camera = camera;
    s.floor = floor;
    s.x = place ? x : 0;
    s.z = place ? z : 0;
    s.facing = place ? facing : 0;
    return 0;
}

static void stub_hide_room(void) { s.active = 0; }
static int stub_room_active(void) { return s.active; }
static void stub_room_fade(int shade, int curtain, int hold) { s.shade = shade; s.curtain = curtain; s.hold = hold; }
static void stub_player_pose(double *x, double *z, int *facing) { *x = s.x; *z = s.z; *facing = s.facing; }
static int stub_player_floor(void) { return s.floor; }
static void stub_place_player(double x, double z) { s.x = x; s.z = z; }
static void stub_face_player(int facing) { s.facing = facing; }
static int stub_position_blocked(double x, double z) { (void)x; (void)z; return 0; }
static void stub_set_masks(int on) { s.masks = on; }
static void stub_set_player_size(int percent) { s.player_size = percent; }
static double stub_player_scale(void) { return 5.73; }
static void stub_set_flag(int on) { (void)on; }
static void stub_set_placements(const struct PeReEnemyPlacement *placements, int count) {
    (void)placements;
    s.placements = count;
}
static int stub_say(const char *text) {
    if (s.dialogue_busy) return 0;
    snprintf(s.title, sizeof s.title, "%s", text ? text : "");
    s.choice_count = 0;
    s.dialogue_busy = 1;
    return 1;
}
static int stub_choose(const char *title, const char *const labels[], int count, int at) {
    if (s.dialogue_busy || count <= 0 || at < 0 || at >= count) return 0;
    snprintf(s.title, sizeof s.title, "%s", title ? title : "");
    s.choice_count = count > 16 ? 16 : count;
    s.choice_at = at;
    for (int i = 0; i < s.choice_count; i++) {
        snprintf(s.choices[i], sizeof s.choices[i], "%s", labels[i] ? labels[i] : "");
    }
    s.dialogue_busy = 1;
    return 1;
}
static int stub_dialogue_choice(void) { const int c = s.next_choice; s.next_choice = -1; return c; }
static int stub_dialogue_busy(void) { return s.dialogue_busy; }
static void stub_forget_dialogue(void) { s.dialogue_busy = 0; s.next_choice = -1; }
static int stub_field_free(void) { return !s.dialogue_busy; }
static uint16_t stub_held_buttons(void) { return s.buttons; }
static void stub_consume_interact(void) {}
static int stub_native_menu_active(void) { return s.native_menu_up; }
static void stub_bind_lifecycle(const char *mod_id, ReHostCallback frame, ReHostCallback save_read,
                                ReHostCallback new_game) {
    (void)mod_id;
    s.frame = frame;
    s.save_read = save_read;
    s.new_game = new_game;
}

/* ---- Optional callbacks ---- */
static void stub_open_save_screen(int arrange) { (void)arrange; s.save_screen_calls++; }
static void stub_open_load_screen(void) { s.load_screen_calls++; }
static void stub_set_scene_actors(const struct PeReSceneActor *actors, int count) { (void)actors; s.scene_actors = count; }
static void stub_set_effects(const PeImpRoomLogic *logic, const struct PeReEffect *effects, int count) {
    (void)logic; (void)effects;
    s.effects = count;
}
static void stub_scene_controls(int locked, int move_mode) { s.scene_locked = locked; s.scene_move_mode = move_mode; }
static void stub_set_mask_groups(const uint8_t groups[16]) { memcpy(s.mask_groups, groups, 16); }
static int stub_register_progress(const ReHostProgress *progress, ReHostCallback committed) {
    s.progress_registered = 1;
    s.progress = progress;
    s.save_committed = committed;
    return 0;
}
static int stub_enable_progress(void) { s.progress_enabled = 1; return 0; }
static void stub_bind_title(const char *mod_id, ReHostTitleCallback cb, void *user) {
    (void)mod_id;
    s.title_cb = cb;
    s.title_user = user;
}
static void stub_title_draw_rgb24(const uint8_t *rgb24, int y_start, int height) {
    (void)rgb24; (void)y_start; (void)height;
}
static void stub_set_host_blackout(int on) { s.host_blackout = on; }
static void stub_equip_weapon(const char *game, uint16_t item) {
    s.equip_calls++;
    snprintf(s.equipped_game, sizeof s.equipped_game, "%s", game ? game : "");
    s.equipped_item = item;
}
static void stub_screen_fade(unsigned layer, int blend, uint8_t r, uint8_t g, uint8_t b) {
    if (layer >= 4) return;
    s.fades[layer] = (ReHostStubFade){blend, r, g, b};
    if (blend >= 0) s.saw_fade = 1;
}
static void stub_screen_shake(int dx, int dy) {
    s.shake_dx = dx;
    s.shake_dy = dy;
    if (dx || dy) {
        s.saw_shake = 1;
        s.last_shake_dx = dx;
        s.last_shake_dy = dy;
    }
}
static void stub_rumble(int small, int large) {
    s.rumble_small = small;
    s.rumble_large = large;
    if (small || large) s.saw_rumble = 1;
}
static void stub_player_heal(void) { s.heal_calls++; s.is_poisoned = 0; }
static int stub_player_poisoned(void) { s.poisoned_queries++; return s.is_poisoned; }
static void stub_player_cure_poison(void) { s.cure_poison_calls++; s.is_poisoned = 0; }
static void stub_screen_lines(const int16_t *dx, const int16_t *dy) {
    if (!dx || !dy) return;
    s.saw_lines = 1;
    for (int i = 0; i < 240; i++) {
        if (dx[i] || dy[i]) {
            s.lines_nonzero = 1;
            break;
        }
    }
}
static void stub_screen_scroll(int rows, const uint8_t *above) { s.scroll_rows = rows, s.scroll_above = above; }
static void stub_set_shadows(const PeReActorShadow *shadows, int count) {
    s.shadow_count = shadows && count > 0 ? count : 0;
    if (s.shadow_count > 0) {
        s.saw_shadows = 1;
        s.last_shadow_work = shadows[0].work;
        s.last_shadow_rgb[0] = shadows[0].r;
        s.last_shadow_rgb[1] = shadows[0].g;
        s.last_shadow_rgb[2] = shadows[0].b;
        s.last_shadow_half_x = shadows[0].half_x;
        s.last_shadow_half_z = shadows[0].half_z;
    }
}
static void stub_set_room_light(const PeReRoomLight *light) {
    s.room_light_active = light && light->active ? 1 : 0;
    if (s.room_light_active) {
        s.saw_room_light = 1;
        memcpy(s.last_light_ambient, light->ambient, 3);
        memcpy(s.last_light0_rgb, light->light[0].rgb, 3);
        s.last_light0_kido = light->light[0].kido;
        memcpy(s.last_light0_pos, light->light[0].pos, sizeof s.last_light0_pos);
    }
}
static void stub_set_door_models(const PeReDoorModelDraw *doors, int count) {
    s.door_count = doors && count > 0 ? count : 0;
    if (s.door_count > 0) {
        s.saw_doors = 1;
        snprintf(s.last_door_asset, sizeof s.last_door_asset, "%s", doors[0].asset);
        s.last_door_pos[0] = doors[0].x, s.last_door_pos[1] = doors[0].y, s.last_door_pos[2] = doors[0].z;
        s.last_door_dir_y = doors[0].dir_y;
    }
}

static void stub_door_scene(int on, const PeReDoorModelDraw *doors, int count) {
    s.door_scene_on = on;
    s.door_scene_count = on && doors && count > 0 ? count : 0;
    if (on) s.saw_door_scene = 1;
    if (s.door_scene_count) snprintf(s.last_door_scene_asset, sizeof s.last_door_scene_asset, "%s", doors[0].asset);
}

static int stub_arm_backdrop(void) {
    s.arm_calls++;
    if (!s.active) return 0;
    s.backdrop_armed = 1;
    return 1;
}
static void stub_release_backdrop(void) { s.release_calls++; s.backdrop_armed = 0; }
static void stub_battle_bystanders(uint32_t slots, uint32_t alerts) {
    s.bystander_calls++;
    s.bystanders = slots, s.bystander_alerts = alerts, s.onlookers = 0;
}
static void stub_battle_onlookers(uint32_t slots) { s.onlookers = slots; }
static int stub_battle_facing(void) { return s.facing; }
static void stub_set_player_clip(const char *asset, unsigned move, unsigned player, unsigned frame, int loop,
                                 int reverse) {
    (void)player, (void)loop, (void)reverse;
    s.clip_calls++;
    s.clip_active = asset && *asset;
    snprintf(s.clip_asset, sizeof s.clip_asset, "%s", s.clip_active ? asset : "");
    s.clip_move = s.clip_active ? move : 0, s.clip_frame = s.clip_active ? frame : 0;
}

/* ---- Phase C to F: the rich overlay, field prompt, weapon box, recovery, host menus ---- */
static int stub_ui_present(const struct PeReUiFrame *frame) {
    s.ui_present_calls++;
    if (!s.rich_ui || !frame) return 0;
    s.ui_shown = 1;
    ReHostStubUi *u = &s.ui;
    memset(u, 0, sizeof *u);
    u->screen = (int)frame->screen, u->cursor = frame->cursor;
    u->row_count = frame->row_count < RE_STUB_UI_ROWS ? frame->row_count : RE_STUB_UI_ROWS;
    snprintf(u->title, sizeof u->title, "%s", frame->title);
    for (int i = 0; i < u->row_count; i++) {
        snprintf(u->rows[i], sizeof u->rows[i], "%s", frame->rows[i].label);
        u->actions[i] = (int)frame->rows[i].action;
    }
    return 1;
}
static int stub_ui_poll(int *out_delta, int *out_pane) {
    s.ui_poll_calls++;
    if (!s.ui_input_count) return PE_RE_UI_IN_NONE;
    const int input = s.ui_inputs[0].input;
    if (out_delta) *out_delta = s.ui_inputs[0].delta;
    if (out_pane) *out_pane = s.ui_inputs[0].pane;
    memmove(&s.ui_inputs[0], &s.ui_inputs[1], sizeof s.ui_inputs[0] * (size_t)(--s.ui_input_count));
    return input;
}
static void stub_ui_hide(void) { s.ui_hide_calls++; s.ui_shown = 0; }
static void stub_prompt_show(const struct PeReFieldPrompt *prompt) {
    s.prompt_calls++;
    s.prompt_active = prompt && prompt->active;
    snprintf(s.prompt_label, sizeof s.prompt_label, "%s", s.prompt_active ? prompt->label : "");
}
static void stub_caption_show(const char *text) { s.caption_calls++, snprintf(s.caption, sizeof s.caption, "%s", text ? text : ""); }
static int stub_weapon_store(const char *game, uint16_t item, char *say, size_t n) {
    (void)game;
    s.weapon_store_calls++, s.last_stored = item;
    if (say && n) snprintf(say, n, "Stored.");
    return 1;
}
static int stub_weapon_withdraw(const char *game, uint16_t item, char *say, size_t n) {
    (void)game;
    s.weapon_withdraw_calls++, s.last_withdrawn = item;
    if (say && n) snprintf(say, n, "Taken out.");
    return 1;
}
static int stub_ammo_entries(const char *game, ReRoundEntry *out, int max) {
    (void)game, (void)out, (void)max;
    return 0;
}
static int stub_ammo_store(const char *game, uint16_t item, unsigned *out_count, char *say, size_t n) {
    (void)game, (void)item;
    if (out_count) *out_count = 0;
    if (say && n) snprintf(say, n, "Stored.");
    return 0;
}
static int stub_ammo_withdraw(const char *game, uint16_t item, unsigned count, char *say, size_t n) {
    (void)game, (void)item;
    if (say && n) snprintf(say, n, "Taken out.");
    return (int)count;
}
static int stub_bag_free_slots(void) { return -1; }
static int stub_items_in_bag(void) { return 0; }
static int stub_player_recover(int heal_pct, int cure_poison, int in_battle, char *say, size_t n) {
    (void)say, (void)n;
    s.recover_calls++;
    s.last_recover_pct = heal_pct, s.last_recover_cure = cure_poison, s.last_recover_battle = in_battle;
    return 1;
}
static int stub_open_native_menu(int kind) { s.native_menu_calls++, s.last_native_menu = kind; return 1; }
static int stub_player_zone_hurt(int amount, int kind, int heading) {
    s.zone_hurt_calls++;
    s.last_zone_hurt_amount = amount, s.last_zone_hurt_kind = kind, s.last_zone_hurt_heading = heading;
    return s.zone_hurt_life;
}
static void stub_set_tank_walk(const struct PeReTankRule *rule) { s.tank_calls++, s.tank_on = rule != NULL; }
static void stub_set_quick_turn(const struct PeReQuickTurnRule *rule) { s.quick_turn_calls++, s.quick_turn_on = rule != NULL; }
/* A standing person's: nothing turned by the clip. */
static int stub_part_angles(unsigned work, unsigned part, int16_t out[3]) {
    (void)work, (void)part;
    out[0] = out[1] = out[2] = 0;
    return 1;
}
static int stub_player_life(void) { return s.life; }
static void stub_set_player_life(int life, int poisoned) { s.life = life, s.is_poisoned = poisoned; }
static void stub_set_stand_in(unsigned body, unsigned id, unsigned main, unsigned traits) {
    s.stand_in_calls++, s.stand_in_body = body, s.stand_in_id = id, s.stand_in_main = main, s.stand_in_traits = traits;
}
static void stub_stand_in_armor(const char *name, const char *about) {
    (void)about;
    s.armor_calls++;
    snprintf(s.armor_name, sizeof s.armor_name, "%s", name ? name : "");
}
static void stub_stand_in_hands(const char *name, const char *about) {
    (void)about;
    s.hands_calls++;
    snprintf(s.hands_name, sizeof s.hands_name, "%s", name ? name : "");
}
static void stub_stand_in_throws(const struct PeReGesture *gesture) { s.throws_calls++, s.throws = gesture; }
static void stub_stand_in_slips(const struct PeReGesture *gesture) { s.slips_calls++, s.slips = gesture; }
static int stub_player_limb(unsigned part, double r[3][3], double t[3]) {
    (void)part;
    s.limb_calls++;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r[i][j] = i == j;
    t[0] = t[1] = t[2] = 0;
    return 1;
}
static int stub_stand_in_gesture(const struct PeReGesture *gesture) {
    s.gesture_calls++;
    return gesture != NULL;
}
static void stub_stand_in_look(const char *name, const char *picture, const uint8_t at[5]) {
    (void)at;
    s.look_calls++;
    snprintf(s.look_name, sizeof s.look_name, "%s", name ? name : "");
    snprintf(s.look_picture, sizeof s.look_picture, "%s", picture ? picture : "");
}
static int stub_battle_player_part(unsigned part, double *x, double *z, double *up) {
    (void)part;
    s.part_calls++;
    if (!s.part_known) return 0;
    *x = s.part_x, *z = s.part_z, *up = s.part_up;
    return 1;
}
static void stub_set_player_neck(int yaw, int pitch) { s.neck_calls++, s.neck_yaw = yaw, s.neck_pitch = pitch; }
static void stub_set_steer(const struct PeReSteerRule *rule) {
    s.steer_calls++, s.steer_on = rule != NULL;
    s.steer_nudge = rule ? rule->nudge_tries : 0, s.steer_turn = rule ? rule->turn : 0;
}
static void stub_add_points(unsigned points) { s.points_calls++, s.points += points; }
static int stub_player_level(void) { return s.level; }
static int stub_ammo_carried(uint16_t item) { (void)item; return s.carried; }
static int stub_weapon_upgrade(const char *game, uint16_t from, uint16_t to, char *say, size_t n) {
    (void)game, (void)say, (void)n;
    s.upgrade_calls++, s.upgrade_from = from, s.upgrade_to = to;
    return 1;
}
static int stub_give_drop(uint16_t item, unsigned rounds) {
    s.drop_calls++, s.drop_item = item, s.drop_rounds = rounds;
    return 1;
}
static void stub_set_player_height(double y) { s.height_calls++, s.last_height = y; }
static void stub_room_ahead(const char *game, const struct PeReEnemyPlacement *placements, int count,
                            const struct PeReSceneActor *actors, int scenes, const uint8_t *kinds, int others) {
    (void)game, (void)placements, (void)count, (void)actors, (void)scenes, (void)kinds;
    s.ahead_calls++, s.ahead_kinds = others;
}
static void stub_show_clock(const char *text, int colour) {
    (void)colour;
    s.clock_calls++, snprintf(s.clock, sizeof s.clock, "%s", text ? text : "");
}
static uint32_t stub_vblanks(void) { return s.vblanks; }
static int stub_picture_file(const char *path, uint8_t **rgba, unsigned *w, unsigned *h) {
    (void)path;
    *w = *h = 1;
    return (*rgba = calloc(1, 4)) != NULL;
}
static int stub_window_size(unsigned *w, unsigned *h) { *w = 640, *h = 360; return 1; }
static int stub_show_window(const uint8_t *rgba, unsigned w, unsigned h) { (void)w, (void)h; s.window_on = rgba != NULL; return 0; }
static void stub_set_actor_shapes(const struct PeReShape *shapes, int count) { (void)shapes; s.shapes = count; }
static void stub_hide_player(int hide) { s.player_hidden = hide; }
static int stub_fire_round(void) { return s.gun_rounds > 0 && s.gun_rounds--; }
static int stub_walk_asked(int *heading) { if (heading) *heading = s.facing; return s.walk; }
static void stub_hold_walk(int hold) { s.walk_held = hold; }
static void stub_walk_by(double dx, double dz) { s.x += dx, s.z += dz; }
static void stub_death_scene(const struct PeReDieStep *step, const char *picture) { (void)step, (void)picture; }
static int stub_climb_frame(struct PeReClimbFrame *out) { (void)out; return 0; }
static int stub_shown_camera(void) { return s.active ? s.camera : -1; }
static void pick_marks(uint32_t on, uint32_t off, int at) { (void)on, (void)off, (void)at; }
static int pick_show(const struct PeRePickView *view) { s.pick_up = view != NULL; return 1; }
static int stub_climb_to(const char *asset, unsigned player, int facing, double x, double z, int floor) {
    (void)asset, (void)player, (void)facing, (void)x, (void)z, (void)floor;
    return 0;
}
static int stub_show_picture(const uint8_t *rgb24) { s.picture_calls++, s.picture_on = rgb24 != NULL; return 0; }

/* ---- a cut host on a guard page ---- */
static unsigned char *s_guard_page;     /* the page after a cut host, which nothing may read */
static ReHost *s_cut_host;              /* where the cut host starts: s_guard_page - cut */
static int s_guard_tried;
static unsigned char s_fallback[sizeof(ReHost) + 16];

static void guard_setup(void) {
    if (s_guard_tried) return;
    s_guard_tried = 1;
#if defined(_WIN32)
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    const size_t page = si.dwPageSize;
    if (page < sizeof(ReHost)) return;
    unsigned char *p = VirtualAlloc(NULL, 2 * page, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    DWORD old;
    if (!p || !VirtualProtect(p + page, page, PAGE_NOACCESS, &old)) return;
    s_guard_page = p + page;
#else
    const long page = sysconf(_SC_PAGESIZE);
    if (page <= 0 || (size_t)page < sizeof(ReHost)) return;
    unsigned char *p = mmap(NULL, 2 * (size_t)page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return;
    if (mprotect(p + page, (size_t)page, PROT_NONE)) return;
    s_guard_page = p + page;
#endif
}

void re_host_stub_cut(size_t bytes) { s_cut = bytes > sizeof(ReHost) ? sizeof(ReHost) : bytes; }

int re_host_stub_guard_ready(void) {
    guard_setup();
    return s_guard_page != NULL;
}

long re_host_stub_guard_offset(const void *addr) {
    const unsigned char *a = addr;
    if (!s_guard_page || !s_cut_host || a < s_guard_page || a >= s_guard_page + sizeof(ReHost)) return -1;
    return (long)(a - (const unsigned char *)s_cut_host);
}

static const ReHost *cut_host(const ReHost *full) {
    guard_setup();
    const size_t cut = s_cut & ~(size_t)(sizeof(void *) - 1);   /* members stay aligned */
    unsigned char *at = s_guard_page ? s_guard_page - cut : s_fallback;
    if (!s_guard_page) memset(s_fallback, 0, sizeof s_fallback);   /* no bytes left from a longer cut */
    memcpy(at, full, cut);
    if (cut >= sizeof(uint32_t)) {
        const uint32_t size = (uint32_t)cut;
        memcpy(at + offsetof(ReHost, struct_size), &size, sizeof size);
    }
    s_cut_host = (ReHost *)(void *)at;
    return s_cut_host;
}

const ReHost *re_host(void) {
    static const ReHost k_full = {
        .struct_size = sizeof(ReHost),
        .init = stub_init,
        .shutdown = stub_shutdown,
        .show_room = stub_show_room,
        .hide_room = stub_hide_room,
        .room_active = stub_room_active,
        .room_fade = stub_room_fade,
        .player_pose = stub_player_pose,
        .player_floor = stub_player_floor,
        .place_player = stub_place_player,
        .face_player = stub_face_player,
        .position_blocked = stub_position_blocked,
        .set_masks = stub_set_masks,
        .set_player_size = stub_set_player_size,
        .player_scale = stub_player_scale,
        .set_placement_markers = stub_set_flag,
        .set_placement_meshes = stub_set_flag,
        .set_placement_idle = stub_set_flag,
        .set_placements = stub_set_placements,
        .say = stub_say,
        .choose = stub_choose,
        .dialogue_choice = stub_dialogue_choice,
        .dialogue_busy = stub_dialogue_busy,
        .forget_dialogue = stub_forget_dialogue,
        .field_free = stub_field_free,
        .held_buttons = stub_held_buttons,
        .consume_native_interact = stub_consume_interact,
        .open_save_screen = stub_open_save_screen,
        .native_menu_active = stub_native_menu_active,
        .arm_backdrop = stub_arm_backdrop,
        .release_backdrop = stub_release_backdrop,
        .bind_lifecycle = stub_bind_lifecycle,
        .set_scene_actors = stub_set_scene_actors,
        .set_effects = stub_set_effects,
        .scene_controls = stub_scene_controls,
        .set_mask_groups = stub_set_mask_groups,
        .register_progress = stub_register_progress,
        .enable_progress = stub_enable_progress,
        .bind_title = stub_bind_title,
        .title_draw_rgb24 = stub_title_draw_rgb24,
        .open_load_screen = stub_open_load_screen,
        .set_host_blackout = stub_set_host_blackout,
        .game = &k_stub_game,
        .equip_weapon = stub_equip_weapon,
        .screen_fade = stub_screen_fade,
        .screen_shake = stub_screen_shake,
        .rumble = stub_rumble,
        .player_heal = stub_player_heal,
        .player_poisoned = stub_player_poisoned,
        .player_cure_poison = stub_player_cure_poison,
        .screen_lines = stub_screen_lines,
        .screen_scroll = stub_screen_scroll,
        .set_shadows = stub_set_shadows,
        .set_room_light = stub_set_room_light,
        .set_door_models = stub_set_door_models,
        .door_scene = stub_door_scene,
        .set_player_clip = stub_set_player_clip,
        .battle_bystanders = stub_battle_bystanders,
        .battle_onlookers = stub_battle_onlookers,
        .battle_facing = stub_battle_facing,
        .ui_present = stub_ui_present,
        .ui_poll = stub_ui_poll,
        .ui_hide = stub_ui_hide,
        .prompt_show = stub_prompt_show,
        .weapon_store = stub_weapon_store,
        .weapon_withdraw = stub_weapon_withdraw,
        .player_recover = stub_player_recover,
        .open_native_menu = stub_open_native_menu,
        .player_zone_hurt = stub_player_zone_hurt,
        .set_tank_walk = stub_set_tank_walk,
        .set_player_height = stub_set_player_height,
        .caption_show = stub_caption_show,
        .add_points = stub_add_points,
        .player_level = stub_player_level,
        .ammo_carried = stub_ammo_carried,
        .give_drop = stub_give_drop,
        .weapon_upgrade = stub_weapon_upgrade,
        .room_ahead = stub_room_ahead,
        .show_clock = stub_show_clock,
        .vblanks = stub_vblanks,
        .show_picture = stub_show_picture,
        .picture_file = stub_picture_file,
        .window_size = stub_window_size,
        .show_window = stub_show_window,
        .set_actor_shapes = stub_set_actor_shapes,
        .hide_player = stub_hide_player,
        .fire_round = stub_fire_round,
        .walk_asked = stub_walk_asked,
        .hold_walk = stub_hold_walk,
        .walk_by = stub_walk_by,
        .climb_to = stub_climb_to,
        .death_scene = stub_death_scene,
        .climb_frame = stub_climb_frame,
        .shown_camera = stub_shown_camera,
        .pick_marks = pick_marks,
        .pick_show = pick_show,
        .ammo_entries = stub_ammo_entries,
        .ammo_store = stub_ammo_store,
        .ammo_withdraw = stub_ammo_withdraw,
        .bag_free_slots = stub_bag_free_slots,
        .items_in_bag = stub_items_in_bag,
        .set_quick_turn = stub_set_quick_turn,
        .set_steer = stub_set_steer,
        .part_angles = stub_part_angles,
        .set_player_neck = stub_set_player_neck,
        .player_life = stub_player_life,
        .set_player_life = stub_set_player_life,
        .set_stand_in = stub_set_stand_in,
        .battle_player_part = stub_battle_player_part,
        .stand_in_look = stub_stand_in_look,
        .stand_in_armor = stub_stand_in_armor,
        .stand_in_hands = stub_stand_in_hands,
        .stand_in_gesture = stub_stand_in_gesture,
        .stand_in_throws = stub_stand_in_throws,
        .stand_in_slips = stub_stand_in_slips,
        .player_limb = stub_player_limb,
    };

    /* Minimal host: only required callbacks up through bind_lifecycle; struct_size truncated
     * right after bind_lifecycle so every optional tail field must be skipped by RE_HOST_HAS. */
    static const ReHost k_minimal = {
        .struct_size = (uint32_t)(offsetof(ReHost, bind_lifecycle) + sizeof k_full.bind_lifecycle),
        .init = stub_init,
        .shutdown = stub_shutdown,
        .show_room = stub_show_room,
        .hide_room = stub_hide_room,
        .room_active = stub_room_active,
        .room_fade = stub_room_fade,
        .player_pose = stub_player_pose,
        .player_floor = stub_player_floor,
        .place_player = stub_place_player,
        .face_player = stub_face_player,
        .position_blocked = stub_position_blocked,
        .set_masks = stub_set_masks,
        .set_player_size = stub_set_player_size,
        .player_scale = stub_player_scale,
        .set_placement_markers = stub_set_flag,
        .set_placement_meshes = stub_set_flag,
        .set_placement_idle = stub_set_flag,
        .set_placements = stub_set_placements,
        .say = stub_say,
        .choose = stub_choose,
        .dialogue_choice = stub_dialogue_choice,
        .dialogue_busy = stub_dialogue_busy,
        .forget_dialogue = stub_forget_dialogue,
        .field_free = stub_field_free,
        .held_buttons = stub_held_buttons,
        .consume_native_interact = stub_consume_interact,
        .native_menu_active = stub_native_menu_active,
        .bind_lifecycle = stub_bind_lifecycle,
    };

    static const ReHost k_invalid = {
        .struct_size = sizeof(ReHost),
        .init = stub_init,
        /* missing required callbacks */
    };

    if (s_mode == RE_STUB_MODE_MINIMAL) return &k_minimal;
    if (s_mode == RE_STUB_MODE_INVALID) return &k_invalid;
    if (s_mode == RE_STUB_MODE_CUT) {     /* the same bytes for a whole cut run: copied once per reset */
        static int copied_for = -1;
        static size_t copied_cut;
        if (copied_for != s.reset_serial || copied_cut != s_cut || !s_cut_host) {
            copied_for = s.reset_serial, copied_cut = s_cut;
            return cut_host(&k_full);
        }
        return s_cut_host;
    }
    return &k_full;
}
