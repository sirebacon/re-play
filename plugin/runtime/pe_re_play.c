/* Play imported games: the room runtime (design doc "RE rooms in Parasite Eve", phase 4, the
 * playable slice). Only games imported through F1 > Import are offered; with none, the mod does
 * nothing. It reads only the import store, never a disc.
 *
 *   pe_re_session.c  the session: room, camera, position; camera switch zones and doors (no PE code)
 *   pe_re_stage.c    the room on the field screen: picture, masks, camera, walking with collision
 *   pe_re_box.c      messages in the game's dialogue band
 *   pe_re_door.c     going through a door: fade, the door's sounds, the next room
 *   pe_re_save.c     the progress, kept with the Parasite Eve save
 *   pe_re_play.c     the mod: F1 > Play imported games, and each frame's step
 *
 * The room is played inside whatever PE room Aya stands in (a shell room): she walks the imported
 * room's floor, cameras switch where its zones say, and Cross in a door's zone takes her through
 * to the next room and camera (pe_re_rules.c: locked doors need their key, or say why; Cross picks
 * up items into the session's pocket and reads message zones, shown in the game's dialogue band (pe_re_box.c); RE keys
 * can't go into PE's key pocket, which holds PE items only). The room's own scripts run on entry
 * (pe_re_scd.c, RE2): only the doors, items and messages they set up are there, and they set the
 * game's flags. Not yet: waits and loops in scripts (events), door animations, enemies
 * (reported to the encounter host later), saving. RE2 only for now: RE1 and RE3 rooms need their
 * cameras and collision drawn. The PE room underneath is only a shell: it never hears Cross, and when
 * Parasite Eve loads a room of its own (an event, a warp) the imported room comes back over it once
 * the field is free. */
#include <ctype.h>
#include "pe_re_play_persist.h"
#include "pe_re_play_report.h"
#include "pe_re_play_debug.h"
#include "pe_re_play_internal.h"
#define battle pe_re_play_battle_state
#define battle_current pe_re_play_battle_is_current
#define battle_owned pe_re_play_battle_mark_owned
#define session_begins pe_re_play_battle_session_begins
#define end_reaction pe_re_play_battle_end_reaction
#define battle_cues_off pe_re_play_battle_cues_off
#define clock_takes pe_re_play_battle_clock_takes
#define report_effects pe_re_play_report_effects
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <math.h>
#include <string.h>

#include "pe_mod_api.h"
#include "pe_re_assist.h"
#include "pe_re_play_runtime.h"
#include "pe_re_diedemo.h"
#include "pe_re_door.h"
#include "pe_re_pad.h"
#include "pe_re_tank.h"
#include "pe_re_quick_turn.h"
#include "pe_re_steer.h"
#include "pe_re_music.h"
#include "pe_re_movie.h"
#include "pe_re_save.h"
#include "pe_re_tuning.h"
#include "pe_re_shop.h"
#include "pe_re_drops.h"
#include "pe_re_inv.h"
#include "pe_re_menu.h"
#include "pe_re_objects.h"
#include "pe_re_reaction.h"
#include "pe_re_feedback.h"
#include "pe_re_battle.h"
#include "pe_re_walls.h"
#include "pe_re_clock.h"
#include "pe_re_check.h"
#include "pe_re_aside.h"
#include "pe_re_beside.h"
#include "pe_re_plus.h"
#include "pe_re_run.h"
#include "pe_re_results.h"
#include "pe_re_skin.h"
#include "pe_re_session.h"
#include "pe_re_story.h"
#include "pe_re_title.h"
#include "pe_re_game_pack.h"
#include "re_host.h"
#include "re_encounter_rooms.h"

#define MOD_ID "pe_re_play"

static char s_store[1100];
static const PeReGame *s_offer[PE_RE_GAMES];
static int s_offers, s_game_pick, s_player, s_listed, s_masks = 1, s_size = 100, s_jump_stage = 1, s_jump_room;
static PeReSession s_session;
/* The progress, in the save's companion (pe_re_save.h). Enabled before the first change; kept
 * encoded while playing, and on Stop (so Continue picks it up). Loading a save that was in a game
 * resumes there once the field is free. */
static uint8_t s_saved[PE_RE_SAVE_SIZE];
static PeReBeside s_beside;                    /* and what its section has no room for (pe_re_beside.h) */
static PeReRunTimer s_run_timer;
static unsigned s_held_room;                   /* the room load whose weapon in hand was looked at */
static void encode_saved(int playing) {
    pe_re_save_encode(&s_session, playing, s_saved);
    pe_re_beside_encode(&s_session.progress, &s_beside);
}
/* Each frame's: not in the middle of a scene (pe_re_save_keep) */
static PeReSaveKeep s_keep;
static void keep_saved(void) {
    int entry;
    if (!pe_re_save_keep(&s_keep, &s_session, s_saved, &entry)) return;
    const PeReProgress *p = entry ? &s_session.entry : &s_session.progress;
    pe_re_beside_encode(p, &s_beside);
    if (entry) {                               /* the points are paid for already: hers now, not the entry's */
        uint8_t now[PE_RE_PLUS_SIZE];
        pe_re_plus_encode(&s_session.progress, now);
        pe_re_plus_merge(s_beside.plus, now);
    }
}
static uint32_t vblanks(void) { return RE_HOST_HAS(re_host(), vblanks) ? re_host()->vblanks() : 0; }
/* Room checkpoints, for testers: the progress as it was when she came into the room, kept beside the
 * import store (one file, overwritten each room), for the title and pause menus' "last room". */
static void checkpoint_path(char *out, size_t n) { pe_re_play_checkpoint_path(s_store, out, n); }
static PeReConfigSettings s_settings;
static void load_settings(void) { pe_re_play_load_settings(s_store, &s_settings); }
static void save_settings(void) { pe_re_play_save_settings(s_store, &s_settings); }
static PeReRewards load_rewards(const char *game) { return pe_re_play_load_rewards(s_store, game); }
static void save_rewards(const char *game, const PeReRewards *kept) { pe_re_play_save_rewards(s_store, game, kept); }
static const ReHostProgress s_beside_progress = {.key = PE_RE_BESIDE_KEY, .version = PE_RE_BESIDE_VERSION,
    .min_reader = PE_RE_BESIDE_READER, .size = sizeof s_beside, .bytes = &s_beside, .upgrade = pe_re_beside_upgrade};
static const ReHostProgress s_progress = {PE_RE_SAVE_KEY, PE_RE_SAVE_VERSION, PE_RE_SAVE_READER,
                                          sizeof s_saved, s_saved, pe_re_save_upgrade, &s_beside_progress};
static int s_registered, s_enabled, s_resume;
static int s_checkpoint_key = -1;              /* the room last written (below), so a room is written once a visit */
static int s_playing, s_cross_held, s_square_held, s_reshown, s_start_pending;
static int s_start_held, s_select_held;          /* Start: the status screen; Select: the pause menu */
static const unsigned *s_opening_movies;
static int s_climbing;
static PeRePadGate s_pad_gate;                   /* whose a held button is (pe_re_pad.h) */
static uint16_t s_room_buttons;                  /* the ones the room has this frame */
enum { TITLE_CLOSED, TITLE_WAIT_FIELD, TITLE_CHOOSING, TITLE_STARTING };
static int s_title, s_title_choice, s_title_wait;
static PeReTitle s_title_ui;
static int s_title_ui_synced;
static void sync_title_ui_info(void);
static char s_status[200] = "Not playing.";

/* The imported games that can be played: one that can't yet isn't offered, so a player with several
 * discs doesn't start on it. */
static void list_games(void) {
    if (s_listed) return;
    s_listed = 1, s_offers = 0;
    for (int i = 0; i < PE_RE_GAMES; i++)
        if (pe_re_game(i)->playable && pe_re_imported(s_store, pe_re_game(i))) s_offer[s_offers++] = pe_re_game(i);
    if (s_game_pick >= s_offers) s_game_pick = 0;      /* saved when the list was longer */
}

static unsigned game_count(void) { list_games(); return s_offers ? (unsigned)s_offers : 1; }
static const char *game_name(unsigned i) {
    if (i >= (unsigned)s_offers) return "Resident Evil 2 not found: add its disc in F1 > Import";
    return s_offer[i]->title;
}

/* In the game's dialogue band; a toast if no box can be had (the font not loaded yet). */
static void say(const char *text) {
    if (!re_host()->say(text == s_session.said ? pe_re_session_told(&s_session) : text)) pe_toast(text);
}
void pe_re_play_say(const char *text) { say(text); }

/* ---- enemies: reported, not fought here ("re_play", re_play_api.h) ----
 * Each room's placements go out as "re_play.room" when she comes in and "re_play.enemies" when
 * the placement list changes; an encounter mod decides what to do with it. */
static PeReEnemyPlacement s_enemies[PE_RE_ENEMIES_MAX];
static int s_nenemies, s_room_reported;
static int s_enemy_debug_slot = -1;
static int s_battle_paused;
static int s_movie_playing, s_movie_cross;
static PeReMovieState s_movie_rules;          /* MOVIE.C: skip and end rules, kept across movies */
static unsigned s_black_room;                 /* the room (stage << 8 | room, + 1) a movie left black */
enum { ENDING_NONE, ENDING_MOVIE, ENDING_RESULTS };
static int s_ending;
static PeReClock s_clock;                     /* RE2's escape clock */
static int s_time_up;                         /* frames since it ran out, 0: it hasn't */
static const char *s_lost = "";               /* what the run was lost to: the clock, or the partner's death */
static int s_placement_markers;
static int s_placement_meshes;
static int s_placement_idle = 1;
static int s_room_event = -1, s_enemies_event = -1;

static int api_room(PeReRoomEvent *out) {
    if (!out || !s_playing || !s_room_reported || s_battle_paused || !re_host()->room_active() || pe_re_door_busy()) return -1;
    memset(out, 0, sizeof *out);
    out->struct_size = sizeof *out;
    out->game = s_session.game->game, out->stage = s_session.stage, out->room = s_session.room;
    out->count = s_nenemies, out->enemies = s_enemies;
    return 0;
}
static int api_defeated(uint8_t killed_flag) {
    if (!s_playing || !s_room_reported || s_battle_paused || !re_host()->room_active() || pe_re_door_busy()) return -1;
    for (int i = 0; i < s_nenemies; i++) {
        if (s_enemies[i].killed_flag == killed_flag)
            return pe_re_session_defeated(&s_session, killed_flag);
    }
    return -1;
}
static int api_defeated_slot(uint8_t slot) {
    if (!s_playing || !s_room_reported || s_battle_paused || !re_host()->room_active() || pe_re_door_busy()) return -1;
    for (int i = 0; i < s_nenemies; i++)
        if (s_enemies[i].slot == slot) {
            const int r = pe_re_session_beaten(&s_session, slot, s_enemies[i].killed_flag);
            if (!r) pe_re_play_battle_owed_paid(slot);
            return r;
        }
    return -1;
}
static int pause_for_battle(void);
static void resume_after_battle(void);
static int encounter_position(double *x, double *z, int *floor);
static int encounter_reachable(double x, double z, double target_x, double target_z);
static void advance_enemies(double x, double z, int floor);
static void show_placements(const ReHost *host);


/* ---- one battle's life (T0-3) ----
 * A battle belongs to the session it began in. Each session that starts (a new game, Continue, the
 * last room) gets a new serial and a fresh director; the encounter side's calls about a battle are
 * answered only while that battle's serial is the session's own, so a battle still out when the
 * player stopped can't reach into the game that came after it. A trip that paused the room is "out"
 * until its resume_after_battle, whichever session it began in: no session starts while one is
 * (it would show a room while the encounter side is still putting the player back). Every way a
 * battle or a session ends takes the battle's feedback off the host the same way (battle_leave). */
static unsigned s_session_serial;
static int s_trip_out;
static unsigned s_trip_out_frames;
#define TRIP_OUT_FRAMES_MAX 3600u   /* an encounter side that never ends its trip doesn't hold a start forever */
/* She stops pushing at once: something else has her. */
static void let_go(void) {
    const ReHost *host = re_host();
    s_session.run.push.step = 0;
    if (RE_HOST_HAS(host, hold_walk)) host->hold_walk(0);
}


static int scene_locked(void) { return s_ending || s_time_up || s_movie_playing || s_session.run.movie_request || pe_re_session_controls_locked(&s_session); }

/* Aya's pose while a scene has her: a scripted walk's mode, else a scripted clip from her sub bank 0,
 * which holds the walk (move 0), run (1) and idle (2) as Spl_sce04-06 play them (SPL_SCE.C); other
 * clips (the room's, her own) are laid on her below (set_player_clip), and she stands where one can't be. */
static int scene_move_mode(void) {
    const PeReScdRun *r = &s_session.run;
    if (r->actor_stopped[0]) return 0;
    if (s_session.stairs.step) return s_session.stairs.step == 1 ? 4 : 0;   /* she turns to stairs in her walk, then climbs */
    if (r->player_dest.moving)
        return r->player_dest.mode == PE_RE_DEST_TURN ? 0 : r->player_dest.mode == PE_RE_DEST_STAIRS ? 4 : r->player_dest.mode;
    const PeReSceneMotion *m = &r->pl_motion[0];
    if (m->active && m->bank == PE_RE_CLIP_SUB0) return m->move == 0 ? 4 : m->move == 1 ? 5 : 0;
    return 0;
}
static void hand_empty(void);
static void show_stand_in(const ReHost *host) {
    if (!RE_HOST_HAS(host, set_stand_in)) return;
    const PeReSubPlayer *sub = pe_re_sub_player(pe_re_session_pack(&s_session), (unsigned)s_session.player_id);
    const unsigned wears = sub && pe_re_session_wears(&s_session, sub->body, -1) ? RE_STAND_IN_WEARS : 0;
    host->set_stand_in(sub ? sub->body : 0, sub ? sub->id : 0, s_session.player, sub ? sub->traits | wears : 0);
    if (RE_HOST_HAS(host, stand_in_armor)) host->stand_in_armor(sub ? sub->armor : NULL, sub ? sub->armor_about : NULL);
    if (RE_HOST_HAS(host, stand_in_hands)) host->stand_in_hands(sub ? sub->hands : NULL, sub ? sub->hands_about : NULL);
    if (RE_HOST_HAS(host, stand_in_throws)) host->stand_in_throws(sub ? sub->throws : NULL);
    if (RE_HOST_HAS(host, stand_in_slips)) host->stand_in_slips(sub ? sub->slips : NULL);
    if (!RE_HOST_HAS(host, stand_in_look)) return;
    char picture[PE_RE_PICS_ID] = "";
    if (sub && sub->face) snprintf(picture, sizeof picture, "%s:%s", s_session.game->game, sub->face);
    host->stand_in_look(picture[0] ? sub->name : NULL, picture[0] ? picture : NULL, picture[0] ? sub->face_at : NULL);
}
static void sync_scene_controls(void) {
    const ReHost *host = re_host();
    show_stand_in(host);
    if (host->struct_size >= offsetof(ReHost, scene_controls) + sizeof host->scene_controls && host->scene_controls)
        host->scene_controls(scene_locked(), scene_move_mode());
    if (RE_HOST_HAS(host, hide_player)) host->hide_player(s_session.run.player_hidden);
    hand_empty();
    if (RE_HOST_HAS(host, set_player_neck)) {
        int16_t yaw, pitch;
        pe_re_scd_neck_turn(&s_session.run, 0, &yaw, &pitch);
        host->set_player_neck(yaw, pitch);
    }
    if (RE_HOST_HAS(host, set_player_clip) && !pe_re_play_battle_reaction_live()) {
        const PeReScdRun *r = &s_session.run;
        const PeReSceneMotion *m = &r->pl_motion[0];
        if (!r->player_dest.moving && m->active && m->direct) {   /* (stopped, she holds the clip's frame) */
            char asset[PE_IMP_ID_MAX] = "";
            const PeReGamePack *pack = pe_re_session_pack(&s_session);
            const unsigned player = s_session.player_id ? (unsigned)s_session.player_id : s_session.player;
            if (m->bank == PE_RE_CLIP_ROOM) {
                pe_re_session_player_room_move(&s_session, asset, sizeof asset);
            } else if (m->bank == PE_RE_CLIP_OWN && pack && pack->player_moves) {   /* Spl_sce01's Kan: her own file */
                pack->player_moves(player, asset, sizeof asset);
            } else if (m->bank == PE_RE_CLIP_SUB0 && m->move > 2 && pack) {
                pe_re_game_pack_hand_moves(pack, player, s_session.progress.equipped_weapon, asset, sizeof asset);
            } else if (m->bank == PE_RE_CLIP_WEAPON && pack && pack->weapon_moves) {
                pack->weapon_moves(player, r->scene_weapon ? r->scene_weapon : r->shooting, asset, sizeof asset);
            }
            if (asset[0]) {
                const int reverse = (r->works[0][PE_RE_MEMBER_SCE_FLAGS] & 0x80) != 0;
                host->set_player_clip(asset, m->move, player, m->start_frame + m->elapsed, m->loop, reverse);
                return;
            }
        }
        char asset[PE_IMP_ID_MAX] = "";
        unsigned move, frame;
        int reverse;
        if (pe_re_session_stairs_clip(&s_session, asset, sizeof asset, &move, &frame)) {
            host->set_player_clip(asset, move, s_session.player_id ? (unsigned)s_session.player_id : s_session.player, frame, 0, 0);
            return;
        }
        if (pe_re_session_kneel_clip(&s_session, asset, sizeof asset, &move, &frame, &reverse) ||
            pe_re_session_push_clip(&s_session, asset, sizeof asset, &move, &frame, &reverse)) {
            host->set_player_clip(asset, move, s_session.player_id ? (unsigned)s_session.player_id : s_session.player,
                                  frame, 0, reverse);
            return;
        }
        int loop;
        if (pe_re_session_hit_clip(&s_session, asset, sizeof asset, &move, &frame, &loop) ||
            pe_re_session_held_clip(&s_session, asset, sizeof asset, &move, &frame, &loop)) {
            host->set_player_clip(asset, move, s_session.player_id ? (unsigned)s_session.player_id : s_session.player, frame, loop, 0);
            return;
        }
        host->set_player_clip(NULL, 0, 0, 0, 0, 0);
    }
}
static int encounter_boss(void) { return s_playing ? pe_re_session_ready_boss(&s_session) : -1; }
static int prepare_boss(uint8_t slot);

/* RE2 draws a character only in the shown camera's own area (Joint_trans2): the rest wait out of view. */
static void hide_outside_camera(const ReHost *host, const PeReEnemyPlacement *placements, int n) {
    PeReSceneActor actors[17];                             /* the partner's comes after the enemies' */
    const int count = pe_re_scd_scene_actors(&s_session.run, actors, 17);
    const int camera = pe_re_session_picture_camera(&s_session);
    uint32_t hidden = 0;
    for (int i = 0; i < n; i++) {
        double x = placements[i].x, z = placements[i].z;
        for (int a = 0; a < count; a++)                    /* a script moving it: where it stands now */
            if (actors[a].slot == placements[i].slot && actors[a].kind == placements[i].kind)
                x = actors[a].x, z = actors[a].z;
        const uint32_t bit = placements[i].slot == 0xFF ? RE_HOST_PARTNER : placements[i].slot < 31 ? 1u << placements[i].slot : 0;
        if (bit && !pe_re_in_camera_area(s_session.logic, &s_session.run, camera, x, z)) hidden |= bit;
        /* and those whose own code has them out of sight (an arm still in its wall) */
        if (placements[i].slot < 16 && (s_session.run.em_hidden & (1u << placements[i].slot)))
            hidden |= 1u << placements[i].slot;
    }
    host->set_hidden_actors(hidden);      /* host: set_hidden_actors checked by the caller */
}

static void report_scene_actors(const ReHost *host) {
    if (!RE_HOST_HAS(host, set_scene_actors)) return;
    PeReSceneActor actors[PE_RE_BODIES_MAX + 1];           /* the enemies', the partner's, a swarm's */
    int count = pe_re_scd_scene_actors(&s_session.run, actors, 17);
    const PeReGamePack *pack = pe_re_session_pack(&s_session);
    for (int i = 0; i < count; i++) {
        if (actors[i].direct) pe_re_session_actor_clip(&s_session, &actors[i]);
        actors[i].wears = (uint8_t)pe_re_session_wears(&s_session, actors[i].kind, actors[i].slot < 16 ? actors[i].slot : -1);
        if (actors[i].slot < 16 && pack && pack->enemy_parts) pack->enemy_parts(&s_session.run, actors[i].slot, &actors[i]);
    }
    PeReEnemyPlacement placed[PE_RE_SWARM_MAX];
    if (pack && pack->swarm) count += pack->swarm(&s_session, actors, count, placed, actors + count, PE_RE_BODIES_MAX + 1 - count);
    host->set_scene_actors(actors, count);
}

/* Every body's shadow this frame: a script's where it set one, else the body's own by its game's rules */
static int body_shadows(PeReActorShadow *out) {
    const unsigned player = s_session.player_id ? (unsigned)s_session.player_id : (unsigned)s_session.player;
    return pe_re_scd_body_shadows(&s_session.run, pe_re_session_pack(&s_session), player, out, PE_RE_LOOK_ACTORS);
}

/* The partner as she now stands in a battle in the room: her pose, and of the room's shadows hers alone */
void pe_re_play_report_partner(void) {
    const ReHost *host = re_host();
    report_scene_actors(host);
    if (!RE_HOST_HAS(host, set_shadows)) return;
    PeReActorShadow shadows[PE_RE_LOOK_ACTORS];
    const int n = body_shadows(shadows);
    for (int i = 0; i < n; i++)
        if (shadows[i].work == 1) { host->set_shadows(&shadows[i], 1); return; }
    host->set_shadows(NULL, 0);
}

/* The room's own models, by its game's rules; none when `off` */
void pe_re_play_report_objects(int off) {
    const ReHost *host = re_host();
    static PeReObjectFrame frame;
    if (!RE_HOST_HAS(host, set_scene_objects)) return;
    if (off || !pe_re_objects_build(&s_session, &frame)) frame.count = frame.pieces = 0;
    host->set_scene_objects(frame.count ? frame.object : NULL, frame.count, frame.pieces ? frame.piece : NULL, frame.pieces);
}

/* The room's enemies as the host shows them, and what swarms with them */
static void show_placements(const ReHost *host) {
    PeReEnemyPlacement all[PE_RE_BODIES_MAX];
    PeReSceneActor actors[17], more[PE_RE_SWARM_MAX];
    const PeReGamePack *pack = pe_re_session_pack(&s_session);
    int n = s_nenemies;
    memcpy(all, s_enemies, (size_t)n * sizeof *all);
    if (pack && pack->swarm) {
        const int count = pe_re_scd_scene_actors(&s_session.run, actors, 17);
        const int left = PE_RE_BODIES_MAX - n;
        n += pack->swarm(&s_session, actors, count, all + n, more, left < PE_RE_SWARM_MAX ? left : PE_RE_SWARM_MAX);
    }
    host->set_placements(all, n);                          /* host: set_placements required */
}

static void report_enemies(void) {
    PeReEnemyPlacement placements[PE_RE_ENEMIES_MAX];
    const int fresh = !s_room_reported;
    if (fresh) {
        pe_re_battle_init(battle());
        if (RE_HOST_HAS(re_host(), battle_bystanders)) re_host()->battle_bystanders(0, 0);
    }
    const int n = pe_re_session_enemies(&s_session, placements, PE_RE_ENEMIES_MAX);
    const ReHost *host = re_host();
    if (host->struct_size >= offsetof(ReHost, set_mask_groups) + sizeof host->set_mask_groups &&
        host->set_mask_groups && (unsigned)pe_re_session_picture_camera(&s_session) < PE_RE_PRI_CAMERAS)
        host->set_mask_groups(s_session.progress.flags.bits[PE_RE_FG_PRI + pe_re_session_picture_camera(&s_session)]);
    report_scene_actors(host);
    if (RE_HOST_HAS(host, set_actor_shapes)) host->set_actor_shapes(s_session.run.em_shape, 16);
    if (RE_HOST_HAS(host, set_hidden_actors)) hide_outside_camera(host, placements, n);
    report_effects();
    if (!fresh && n == s_nenemies && pe_re_enemy_lists_equal(s_enemies, placements, n)) return;
    int roster_changed = fresh || n != s_nenemies;
    for (int i = 0; !roster_changed && i < n; i++)
        if (s_enemies[i].slot != placements[i].slot || s_enemies[i].kind != placements[i].kind) roster_changed = 1;
    memcpy(s_enemies, placements, (size_t)n * sizeof *placements);
    s_nenemies = n, s_room_reported = 1;
    show_placements(host);
    PeReRoomEvent e;
    if (api_room(&e)) return;
    e.fresh = fresh;
    pe_event_emit(fresh ? s_room_event : s_enemies_event, &e);
    if (fresh)                                              /* tools/audit/re_play_rooms.py reads this one */
        pe_mod_log(MOD_ID, "in room %x-%02X, player %u", (unsigned)s_session.stage + 1, (unsigned)s_session.room,
                   (unsigned)s_session.player);
    if (n && roster_changed)
        pe_mod_log(MOD_ID, "%s %x-%02X: %d enemies placed (first: kind 0x%02X at %d,%d)", fresh ? "room" : "updated",
                   (unsigned)s_session.stage + 1, (unsigned)s_session.room, n, s_enemies[0].kind, s_enemies[0].x,
                   s_enemies[0].z);
}

static void text_enemies(char *out, unsigned size) {
    PeReRoomEvent room;
    if (api_room(&room)) { snprintf(out, size, "-"); return; }
    if (!s_nenemies) { snprintf(out, size, "None placed here."); return; }
    int at = snprintf(out, size, "%d placed (reported for fights):", s_nenemies);
    for (int i = 0; i < s_nenemies && at > 0 && (unsigned)at < size; i++)
        at += snprintf(out + at, size - (unsigned)at, " 0x%02X", s_enemies[i].kind);
}

static void text_enemy_movement(char *out, unsigned size) {
    PeReRoomEvent room;
    if (api_room(&room) || !room.count) { snprintf(out, size, "-"); return; }
    static const char *const states[] = {
        "waiting", "scripted", "family unsupported", "inactive", "different floor",
        "out of range", "within attack range", "blocked", "moving",
        "variant unsupported", "prone or rising", "corpse", "feeding"
    };
    int at = snprintf(out, size, "%d placed.", s_nenemies);
    for (int i = 0; i < s_nenemies && at > 0 && (unsigned)at < size; i++) {
        const PeReEnemyPlacement *enemy = &s_enemies[i];
        const unsigned slot = enemy->slot;
        if (s_enemy_debug_slot >= 0 && slot != (unsigned)s_enemy_debug_slot) continue;
        const unsigned state = slot < 16 ? s_session.enemy_state[slot] : PE_RE_ENEMY_UNCHECKED;
        const int routine = slot < 16 ? s_session.run.works[2 + slot][PE_RE_MEMBER_ROUTINE0] : -1;
        const int command = slot < 16 ? s_session.run.works[2 + slot][PE_RE_MEMBER_ROUTINE1] : -1;
        at += snprintf(out + at, size - (unsigned)at, " Slot %u EM%02X type %04X routine %d/%d at %d,%d: %s.",
                       slot, enemy->kind, enemy->behaviour, routine, command, enemy->x, enemy->z, states[state]);
        if (s_enemy_debug_slot >= 0 && slot < 16 && s_session.run.scene[slot].active &&
            at > 0 && (unsigned)at < size)
            at += snprintf(out + at, size - (unsigned)at, " Script clip %u, frame %u.",
                           s_session.run.scene[slot].move, s_session.run.scene[slot].elapsed);
        if (s_enemy_debug_slot >= 0 && slot < PE_RE_ENEMIES_MAX && at > 0 && (unsigned)at < size) {
            const PeReActorDestination *dest = &s_session.run.enemy_dest[slot];
            if (dest->moving) at += snprintf(out + at, size - (unsigned)at, " Script destination %d,%d.",
                                             dest->x, dest->z);
            if (s_session.run.actor_stopped[2 + slot] && at > 0 && (unsigned)at < size)
                snprintf(out + at, size - (unsigned)at, " Script paused.");
        }
    }
}

/* ---- the pocket and the item box ---- */
static const char *const k_yes_no[2] = {"Yes", "No"};
enum { PICK_NONE, PICK_MENU, PICK_SAVE, PICK_COMPUTER, PICK_ALLIGATOR, PICK_QUESTION, PICK_WORD, PICK_PICKUP };
/* A typewriter save: the ribbon is used when she says yes; PE's own save screen opens on the next
 * free frame (as its save phones' script opcode opens it); backing out without a save gives the
 * ribbon back once the room is up again. */
enum { TYPE_NONE, TYPE_OPEN, TYPE_SCREEN };
static int s_typing, s_typed;
static int s_pick;

/* What a room's scripts put up: said, or asked with the game's answers (the scripts wait on the answer).
 * With no box to ask in, the first answer is taken, as the game's cursor starts there. */
static void say_or_ask(void);
/* A pickup, a drawer's lock, or throwing a used-up key away: asked first. A host that can't ask: a yes at once. */
static void ask_offered(void) {
    if (re_host()->choose(s_session.said, k_yes_no, 2, 0)) s_pick = PICK_PICKUP;
    else if (pe_re_session_take_offered(&s_session) == PE_RE_SAID) say_or_ask();
}
static void say_or_ask(void) {
    const PeReQuestion *q = &s_session.question;
    if (!q->asks || !s_session.run.asking) { say(s_session.said); return; }
    if (re_host()->choose(s_session.said, q->answer, q->count, 0)) { s_pick = PICK_QUESTION; return; }
    pe_toast(s_session.said);
    pe_re_session_answer(&s_session, 0);
}

/* A word a computer asks for (PE_RE_COMPUTER_TYPE), typed on a keyboard drawn with the host's chooser:
 * a letter or digit at a time, Delete takes one back, Enter gives it to the computer; backing out
 * leaves the computer as it was. */
enum { WORD_KEYS_TYPED = 36, WORD_KEY_DELETE = 36, WORD_KEY_ENTER = 37, WORD_KEYS = 38 };
static char s_word[24];
static int s_word_key;
static void ask_word(void) {
    static char keys[WORD_KEYS_TYPED][2];
    static const char *labels[WORD_KEYS];
    for (int i = 0; i < WORD_KEYS_TYPED; i++)
        keys[i][0] = (char)(i < 26 ? 'A' + i : '0' + i - 26), keys[i][1] = 0, labels[i] = keys[i];
    labels[WORD_KEY_DELETE] = "Delete", labels[WORD_KEY_ENTER] = "Enter";
    char title[sizeof s_session.said + sizeof s_word + 4];
    snprintf(title, sizeof title, "%s\n> %s", s_session.said, s_word);
    if (re_host()->choose(title, labels, WORD_KEYS, s_word_key)) { s_pick = PICK_WORD; return; }
    say(s_session.said);                                    /* no box to type in: it only says so */
}
/* What a computer did: said, asks to use an item, or asks for a word. */
static void computer_said(PeReComputer c) {
    if (c == PE_RE_COMPUTER_TYPE) { s_word[0] = 0, s_word_key = 0; ask_word(); }
    else if (c == PE_RE_COMPUTER_ASK) { if (re_host()->choose(s_session.said, k_yes_no, 2, 0)) s_pick = PICK_COMPUTER; }
    else say(s_session.said);
}

static int prepare_boss(uint8_t slot) {
    const PeReBattleRules *rules = pe_re_battle_rules(s_session.game ? s_session.game->game : NULL);
    PeReBossFight fight;
    if (!rules || !rules->boss || !rules->boss(&s_session, &fight) || fight.lead.slot != slot)
        return PE_RE_BOSS_STANDARD;
    if (!fight.needs_choice) return fight.effect;
    static const char *const choices[] = {"Fight directly", "Release the gas canister"};
    if (!re_host()->choose("The Alligator is coming.", choices, 2, 0)) return PE_RE_BOSS_STANDARD;
    s_pick = PICK_ALLIGATOR;
    pe_mod_log("pe_re_play", "Alligator: approach choice opened");
    return PE_RE_BOSS_WAIT;
}

static int encounter_position(double *x, double *z, int *floor) {
    const ReHost *host = re_host();
    if (!s_playing || s_battle_paused || !host->room_active() || !host->field_free() ||
        pe_re_door_busy() || host->dialogue_busy() || host->native_menu_active() ||
        s_typing != TYPE_NONE || s_climbing || scene_locked() || s_pick != PICK_NONE || pe_re_play_battle_picking()) return -1;
    int facing;
    host->player_pose(x, z, &facing);
    *floor = host->player_floor();
    return 0;
}

static int encounter_reachable(double x, double z, double target_x, double target_z) {
    const ReHost *host = re_host();
    const double dx = target_x - x, dz = target_z - z;
    const int steps = (int)(fmax(fabs(dx), fabs(dz)) / 220) + 2;
    for (int i = 1; i < steps; i++)
        if (host->position_blocked(x + dx * i / steps, z + dz * i / steps)) return 0;
    return 1;
}

static uint32_t s_call_marks;     /* those the held ready button would call for a fight, by slot */
static void advance_enemies(double x, double z, int floor) {
    const ReHost *host = re_host();
    if (!s_room_reported || host->struct_size < offsetof(ReHost, room_collision) + sizeof host->room_collision ||
        !host->room_collision) return;
    /* Update the live snapshot for the renderer and encounter selector without treating
     * locomotion as an authored placement event. */
    PeReBattle *b = battle();
    const PeReBattleRules *rules = pe_re_battle_rules(s_session.game->game);
    b->reachable = encounter_reachable;
    b->strikers = pe_re_session_strikers(&s_session, s_enemies, s_nenemies);
    b->struck = s_session.strikes.struck;
    b->waits = pe_re_session_waiters(&s_session, s_enemies, s_nenemies) & ~b->strikers;
    const uint32_t alerts = pe_re_battle_field(b, &s_session, rules, s_enemies, s_nenemies, x, z, floor);
    s_session.strikes.may = b->may_strike;
    if (RE_HOST_HAS(host, battle_bystanders)) host->battle_bystanders(0, alerts | s_call_marks);
    if (pe_re_session_chase_field(&s_session, host->room_collision(), s_enemies, s_nenemies,
                                  x, z, floor, b->investigating, b->sound_x, b->sound_z,
                                  rules ? rules->alert_radius : 0))
        show_placements(host);
}

static void log_clock(const char *when) {
    if (pe_re_flag(&s_session.progress.flags, PE_RE_FG_STATUS, PE_RE_STAT_TIMER))
        pe_mod_log(MOD_ID, "clock: %d s left, %s", s_session.progress.flags.work[PE_RE_WORK_COUNT_DOWN], when);
}

static void show_caption(int on);
static void log_run(const char *when) {
    const PeReRun *r = &s_session.progress.run;
    if (r->known) pe_mod_log(MOD_ID, "run: %.2f s, %u recoveries%s, %s", r->time / 60.0, r->recoveries,
                             pe_re_flag(&s_session.progress.flags, PE_RE_FG_STATUS, PE_RE_STAT_INF_AMMO) ? ", an endless weapon" : "", when);
}

static int pause_for_battle(void) {
    if (!s_playing) return 0;
    if (s_battle_paused || s_movie_playing || s_session.run.movie_request || !re_host()->room_active() || !re_host()->field_free() ||
        pe_re_door_busy() || re_host()->dialogue_busy() || s_typing != TYPE_NONE) return -1;
    re_host()->player_pose(&s_session.x, &s_session.z, &s_session.facing);
    s_session.floor = re_host()->player_floor();
    log_clock("a battle starts");
    log_run("a battle starts");
    s_battle_paused = 1;
    pe_re_session_stand(&s_session);
    let_go();
    show_caption(0);
    battle_owned();
    s_trip_out = 1, s_trip_out_frames = 0;
    pe_re_music_suspend();
    /* the battle plays in front of this room: with a backdrop the room stays up until the battle has
     * it (a battle started in place never leaves it); a PE room's load hides it anyway */
    if (!re_host()->arm_backdrop || !re_host()->release_backdrop || !re_host()->arm_backdrop()) re_host()->hide_room();
    snprintf(s_status, sizeof s_status, "Paused for battle.");
    return 1;
}

static PeReInvState s_inv = {.session_generation = 1, .revision = 1};

/* Somebody else is played, or the player is back (pe_re_aside.h) */
static void guns_down(void) { if (RE_HOST_HAS(re_host(), weapon_unload)) re_host()->weapon_unload(0); }
static void sub_player_host(void) {
    PeReProgress *p = &s_session.progress;
    s_session.let_go = guns_down;
    const int due = p->aside.due;
    if (due && pe_re_aside_host(p, s_session.game->game, re_host())) {
        if (s_session.entry.aside.due == due) s_session.entry.aside = p->aside;    /* she came in so */
        pe_re_inv_touch(&s_inv);
        s_checkpoint_key = -1;
        const PeReSubPlayer *sub = pe_re_sub_player(pe_re_session_pack(&s_session), (unsigned)s_session.player_id);
        pe_mod_log(MOD_ID, "player: %s", sub ? sub->name : "herself again");
    }
}

static PeReMenu s_menu;
static PeReMenuPage s_menu_page;
static PeReUiFrame s_ui_frame;
static int s_ui_rich;
static int s_native_menu_was_up;
static void hide_rich_ui(void);

/* Whatever a battle left on the host taken off: Aya's clip, the pad's motors, the battle recovery
 * menu, the held room (its bystanders and backdrop). One way for every end: the battle's own, a Stop,
 * a loaded save, a session's end. */
static void battle_leave(void) {
    end_reaction();
    battle_cues_off();
    if (s_ui_rich && pe_re_menu_screen(&s_menu) == PE_RE_SCREEN_BATTLE_RECOVERY) {
        pe_re_menu_close_all(&s_menu);
        hide_rich_ui();
        s_pick = PICK_NONE;
    }
    if (!s_battle_paused) return;
    s_battle_paused = 0;
    pe_re_play_battle_call_drop();
    if (RE_HOST_HAS(re_host(), battle_bystanders)) re_host()->battle_bystanders(0, 0);
    if (re_host()->release_backdrop) re_host()->release_backdrop();
}

static void resume_after_battle(void) {
    s_trip_out = 0;                    /* the trip is over, whichever session it began in */
    if (!battle_current()) return;     /* one from before a Stop: nothing of this session's to resume */
    const int paused = s_battle_paused;
    pe_re_play_battle_close_open();    /* one the host never closed doesn't hold back every fight after it */
    battle_leave();
    if (!paused) return;
    /* it may have ended in another camera than it began in: the room goes on from the one that is up */
    if (RE_HOST_HAS(re_host(), shown_camera)) pe_re_session_take_camera(&s_session, re_host()->shown_camera());
    log_clock("back from the battle");
    log_run("back from the battle");
    pe_re_run_restart(&s_run_timer);            /* its own frames were counted as they passed */
    snprintf(s_status, sizeof s_status, "Room %x-%02X, camera %d.", (unsigned)s_session.stage + 1,
             (unsigned)s_session.room, s_session.camera);
    s_cross_held = s_square_held = 1;
    s_session.key = s_session.key_trg = 0;
}
static int on_committed(void *ctx, void *user) {   /* a card save was written: a typewriter's counts */
    (void)ctx, (void)user;
    if (s_typing == TYPE_SCREEN) s_typed = 1;
    return 0;
}
static uint16_t s_use_here;                       /* testing: the item the last place to use one takes */
static int s_map_hint_pending;
static unsigned s_map_hint;                       /* the game's number for the page and room to show (RE2's St.dm00) */

static const PeReItemRules *active_item_rules(void) {
    return s_session.game ? pe_re_item_rules(s_session.game->game) : NULL;
}

/* what a typewriter save takes (RE2's Ink Ribbon), 0: saves take nothing, and its name */
static uint16_t save_token(void) {
    const PeReItemRules *rules = active_item_rules();
    return rules ? rules->save_token_item : 0;
}
static const char *save_token_name(void) {
    const PeReItemRules *rules = active_item_rules();
    return rules && rules->save_token_name ? rules->save_token_name : "save item";
}
static unsigned save_tokens_held(void) {
    unsigned n = 0;
    for (int i = 0; i < s_session.progress.held; ++i)
        if (s_session.progress.pocket[i].item == save_token()) n += s_session.progress.pocket[i].count;
    return n;
}

static void on_map_hint(unsigned hint) {
    s_map_hint_pending = 1;
    s_map_hint = hint;
}

static void open_title(void);
static void stop(void);
/* Stop, by the player (F1 > Stop, the pause menu's title or quit): a battle's dead the room hasn't taken yet
 * are kept first. Not a Game Over's, where the room starts again as she came into it. */
static void player_stop(void) {
    pe_re_play_battle_owed_settle();
    stop();
}
static void update_crash_note(int force);
static void bug_report(void);
static int s_report_pending;
static void request_bug_report(void) { if (s_playing) s_report_pending = 4; else bug_report(); }
static void unstick_scene(void) {
    char report[600];
    const int ended = pe_re_session_unstick(&s_session, report, sizeof report);
    pe_mod_log("pe_re_play", "unstick: %s", report);
    snprintf(s_status, sizeof s_status, ended ? "Scene ended (%d tasks); see pe_mods.log for where it stuck." :
             "No scene was running; controls released.", ended);
    pe_toast(s_status);
}
static void resume(void);
static int load_checkpoint(void);

static const char *host_game_name(void) {
    const ReHost *h = re_host();
    return RE_HOST_HAS(h, game) && h->game->name ? h->game->name : "the host game";
}

static int menu_rounds(PeReMenuRound *out, int max) {
    const ReHost *host = re_host();
    if (!s_session.game || !RE_HOST_HAS(host, round_entries) || !host->round_entries) return 0;
    ReRoundEntry raw[8];
    const int cap = max > 8 ? 8 : max;
    const int n = host->round_entries(s_session.game->game, raw, cap);
    const int k = n < 0 ? 0 : n > cap ? cap : n;
    for (int i = 0; i < k; i++)
        out[i] = (PeReMenuRound){raw[i].item, raw[i].count, (uint8_t)raw[i].loaded};
    return k;
}

static void hide_rich_ui(void) {
    if (s_ui_rich) {
        const ReHost *h = re_host();
        if (RE_HOST_HAS(h, ui_hide)) h->ui_hide();
        s_ui_rich = 0;
    }
}

/* The voice line's subtitle; a message box, a menu or a fight has the screen to itself. */
static void show_caption(int on) {
    const ReHost *h = re_host();
    if (!RE_HOST_HAS(h, caption_show)) return;
    const int up = on && s_playing && s_session.caption.text[0] && !s_battle_paused && !s_ui_rich && !h->dialogue_busy();
    h->caption_show(up ? s_session.caption.text : NULL);
}

static void hide_field_prompt(void) {
    const ReHost *h = re_host();
    if (RE_HOST_HAS(h, prompt_show)) h->prompt_show(NULL);
}

static int s_items_left;     /* the menu's "Items left": say when a room still has some */
static int s_confirm_pickups; /* the menu's "Ask before taking" */
static int s_prompts = 1;     /* the menu's "Button prompts" */
static int s_map_keys = 1;   /* the menu's "Keys on the map": name the key a tried door needs */
static int s_map_pictures;                        /* the maps are imported: looked up as a menu opens */
static int s_box_grid;                            /* so is what the game's item box is drawn with, and its look is the one chosen */

static PeReDocs s_docs;                           /* the readable files, looked up as a menu opens */

/* As a menu opens: the files, whether the maps are imported, and the tables that put their rooms in place, which
 * nothing else may have read yet. */
static void look_for_map(void) {
    if (RE_HOST_HAS(re_host(), ui_present)) pe_re_docs_read(&s_docs, s_session.store, s_session.game ? s_session.game->game : NULL);
    s_map_pictures = pe_re_map_art_there(s_session.store);
    pe_re_session_exe_tables(&s_session);
}

int pe_re_play_item_name(const char *game, unsigned item, char *out, unsigned n) {
    if (!game || !out || !n || item > 0xFFFFu || !s_session.game || strcmp(s_session.game->game, game)) return -1;
    if (!pe_re_check_name(&s_session, (uint16_t)item, out, n)) return 0;
    return pe_re_item_find_name(s_session.items, (uint16_t)item, out, n);
}

static PeReInvRef carried_ref(uint16_t item) {
    PeReInvRef ref = {s_inv.session_generation, s_inv.revision, PE_RE_INV_POCKET, UINT32_MAX};
    for (int i = 0; i < s_session.progress.held && ref.entry_key == UINT32_MAX; i++)
        if (s_session.progress.pocket[i].item == item) ref.entry_key = (uint32_t)i;
    return ref;
}

static int plays(const char *game) { return s_playing && game && s_session.game && !strcmp(s_session.game->game, game); }

int pe_re_play_fit_part(const char *game, uint16_t part, uint16_t weapon, char *say_out, size_t n) {
    if (!plays(game)) return 0;
    pe_re_inv_touch(&s_inv);
    PeReInvRef gun = {s_inv.session_generation, s_inv.revision, PE_RE_INV_GUEST_WEAPON, UINT32_MAX};
    for (unsigned i = 0; i < PE_RE_OWNED_WEAPONS; i++)
        if (s_session.progress.weapons[i].item == weapon && !s_session.progress.weapons[i].stored) gun.entry_key = i;
    return pe_re_inv_upgrade(&s_inv, &s_session, active_item_rules(), carried_ref(part), gun, NULL, say_out, n) == PE_RE_INV_OK;
}

int pe_re_play_use_here(const char *game, uint16_t item, char *say_out, size_t n) {
    if (!plays(game) || !pe_re_flag(&s_session.progress.flags, PE_RE_FG_USE, item)) return 0;
    pe_re_inv_touch(&s_inv);
    return pe_re_inv_use(&s_inv, &s_session, active_item_rules(), carried_ref(item), say_out, n) == PE_RE_INV_OK;
}

int pe_re_play_check_words(const char *game, uint16_t item, char *out, size_t n) {
    return plays(game) ? pe_re_check_words(&s_session, item, out, n) : -1;
}

void pe_re_play_check_done(const char *game, uint16_t item) { if (plays(game)) pe_re_check_done(&s_session, item); }

static int renamed_item(uint16_t item, char *out, size_t n) {
    if (!s_session.game) return -1;
    return pe_re_story_note_title(s_session.game->game, item, out, n) ? pe_re_check_name(&s_session, item, out, n) : 0;
}

static int menu_ammo_boxes(PeReMenuRound *out, int max) {
    if (!s_session.game || !RE_HOST_HAS(re_host(), ammo_entries) || max <= 0) return 0;
    ReRoundEntry raw[16];
    const int cap = max < 16 ? max : 16;
    const int n = re_host()->ammo_entries(s_session.game->game, raw, cap);
    for (int i = 0; i < n; i++) out[i] = (PeReMenuRound){raw[i].item, raw[i].count, raw[i].loaded};
    return n;
}

static PeReMenuHostInfo make_menu_host_info(PeReMenuRound rounds[8], PeReMenuRound ammo[16]) {
    const ReHost *h = re_host();
    return (PeReMenuHostInfo){
        rounds, menu_rounds(rounds, 8), host_game_name(),
        (uint8_t)(RE_HOST_HAS(h, open_native_menu) != 0),
        (uint8_t)(RE_HOST_HAS(h, ui_present) && s_map_pictures),
        (uint8_t)(s_items_left != 0),
        s_docs.count ? &s_docs : NULL,
        (uint8_t)(s_map_keys != 0),
        pe_re_story_note,
        ammo, menu_ammo_boxes(ammo, 16),
        (uint8_t)(s_box_grid != 0),
        (uint8_t)(RE_HOST_HAS(h, items_in_bag) && h->items_in_bag())
    };
}

static void present_menu(void) {
    PeReMenuRound rounds[8], ammo[16];
    const PeReMenuHostInfo hinfo = make_menu_host_info(rounds, ammo);
    pe_re_menu_build_frame(&s_menu, &s_inv, &s_session, active_item_rules(), &hinfo, &s_ui_frame);
    if (s_ui_frame.row_count <= 0) {
        const PeReScreenKind empty_kind = pe_re_menu_screen(&s_menu);
        pe_re_menu_close_all(&s_menu);
        hide_rich_ui();
        s_pick = PICK_NONE;
        if (empty_kind == PE_RE_SCREEN_BATTLE_RECOVERY) pe_toast("No recovery items carried.");
        else if (empty_kind == PE_RE_SCREEN_ITEM_BOX) say("The item box is empty, and so are your pockets.");
        else if (empty_kind == PE_RE_SCREEN_KEY_PICKER) say("You aren't carrying anything.");
        else say("Status: nothing carried.");
        return;
    }
    /* Prefer rich GPU overlay when the host supports it; fall back seamlessly to text dialogue. */
    const ReHost *h = re_host();
    if (RE_HOST_HAS(h, ui_present) && RE_HOST_HAS(h, ui_poll) && h->ui_present(&s_ui_frame)) {
        hide_field_prompt();
        s_ui_rich = 1;
        s_pick = PICK_MENU;
        return;
    }
    hide_rich_ui();
    if (pe_re_menu_screen(&s_menu) == PE_RE_SCREEN_BATTLE_RECOVERY) {   /* no fight to stop now: Select does nothing */
        pe_re_menu_close_all(&s_menu);
        s_pick = PICK_NONE;
        return;
    }
    if (!pe_re_menu_page_build(&s_menu, &s_ui_frame, RE_HOST_DIALOGUE_CHOICES, &s_menu_page)) {
        pe_re_menu_close_all(&s_menu);
        s_pick = PICK_NONE;
        return;
    }
    s_pick = re_host()->choose(s_menu_page.title, s_menu_page.label_ptrs, s_menu_page.count, s_menu_page.initial_at)
             ? PICK_MENU : PICK_NONE;
    if (s_pick == PICK_NONE) pe_re_menu_close_all(&s_menu);
}

static void look_for_box(void);
static void open_pocket(void) {
    pe_re_inv_touch(&s_inv);
    pe_re_menu_open_key_picker(&s_menu);
    look_for_box();
    present_menu();
}

static void open_status(int at) {
    pe_re_inv_touch(&s_inv);
    look_for_map();
    pe_re_menu_open_status(&s_menu, at);
    present_menu();
}

static void open_map(uint32_t stage, int from_status) {
    (void)from_status;
    pe_re_inv_touch(&s_inv);
    look_for_map();
    pe_re_menu_open_map(&s_menu, stage);
    present_menu();
}

/* A room script's map (St_map_hint): the page its hint names with the story's room blinking; a game with no such
 * hint, the player's own. */
static void open_map_hint(unsigned hint) {
    PeReMapHint h;
    if (pe_re_map_hint(&s_session, hint, &h)) {
        open_map(s_session.stage, 0);
        return;
    }
    pe_re_inv_touch(&s_inv);
    look_for_map();
    pe_re_menu_open_map_hint(&s_menu, hint);
    present_menu();
}

static void open_pause(void) {
    pe_re_menu_open_pause(&s_menu);
    present_menu();
}

/* What the game's own item box is drawn with, if all it takes is there (the key picker takes the same); and the
 * side the box starts on. */
static void look_for_box(void) {
    PeReMenuRound rounds[8], ammo[16];
    const PeReGamePack *pack = pe_re_session_pack(&s_session);
    const PeReSkin *skin = pe_re_skin_chosen(pack ? pack->skin : NULL);
    s_box_grid = 0;
    const PeReMenuHostInfo hinfo = make_menu_host_info(rounds, ammo);
    pe_re_menu_build_frame(&s_menu, &s_inv, &s_session, active_item_rules(), &hinfo, &s_ui_frame);
    pe_re_menu_start_side(&s_menu, &s_ui_frame);
    s_box_grid = RE_HOST_HAS(re_host(), ui_present) && skin && skin->window && skin->window->box && skin->window->box(s_session.store, &s_ui_frame);
}

static void open_item_box(int at) {
    (void)at;
    pe_re_inv_touch(&s_inv);
    pe_re_menu_open_item_box(&s_menu);
    look_for_box();
    present_menu();
}

/* a zone the session hands over: the pocket, an item box, a typewriter */
static void zone_handed(void) {
    switch (s_session.zone.sce) {
    case PE_RE_ZONE_STATUS: open_pocket(); break;
    case PE_RE_ZONE_WINDOWS:                         /* a computer: says, asks to use a card or for a word */
        computer_said(pe_re_session_computer(&s_session, 0));
        break;
    case PE_RE_ZONE_ITEMBOX:                         /* its lid first; the tick hands it over again once it's up */
        if (!pe_re_session_box_lid(&s_session)) open_item_box(0);
        break;
    case PE_RE_ZONE_SAVE: {
        if (!s_registered) say("Saving imported progress is unavailable in this host.");
        else if (save_token() && !pe_re_has(&s_session.progress, save_token())) {
            char line[96];
            snprintf(line, sizeof line, "There's a typewriter. With an %s you could record your progress.", save_token_name());
            say(line);
        } else {
            char prompt[80];
            if (save_token()) snprintf(prompt, sizeof prompt, "Use an %s to save? (%u left)", save_token_name(), save_tokens_held());
            else snprintf(prompt, sizeof prompt, "Save your progress?");
            if (re_host()->choose(prompt, k_yes_no, 2, 0))
                s_pick = PICK_SAVE;
        }
        break;
    }
    default: break;
    }
    pe_mod_log("pe_re_play", "zone %u kind %u", (unsigned)s_session.zone.id, (unsigned)s_session.zone.sce);
}

/* a choice made in the band */
static int keep_progress(void);

static void handle_menu_event(const PeReMenuEvent *ev) {
    switch (ev->kind) {
    case PE_RE_MENU_EV_SAY:
        if (ev->text[0]) say(ev->text);
        break;
    case PE_RE_MENU_EV_STATUS:
        if (ev->text[0]) snprintf(s_status, sizeof s_status, "%s", ev->text);
        break;
    case PE_RE_MENU_EV_LOAD_ROUND: {
        char text[160] = "", name[48];
        const ReHost *host = re_host();
        pe_re_item_name(s_session.items, (uint16_t)ev->param, name, sizeof name);
        if (RE_HOST_HAS(host, load_round) && host->load_round &&
            host->load_round(s_session.game->game, (uint16_t)ev->param, text, sizeof text))
            snprintf(text, sizeof text, "Loaded the %s.", name);
        say(text[0] ? text : "Those can't be loaded.");
        break;
    }
    case PE_RE_MENU_EV_PAUSE_UNSTICK:   unstick_scene(); break;
    case PE_RE_MENU_EV_PAUSE_REPORT:    request_bug_report(); break;
    case PE_RE_MENU_EV_PAUSE_LAST_ROOM:
        if (load_checkpoint()) say("There's no checkpoint for the last room yet.");
        else resume();
        break;
    case PE_RE_MENU_EV_PAUSE_TITLE:
        player_stop();
        s_resume = 0;
        s_title = TITLE_WAIT_FIELD;
        snprintf(s_status, sizeof s_status, "Opening the title menu...");
        break;
    case PE_RE_MENU_EV_PAUSE_QUIT:
        player_stop();
        snprintf(s_status, sizeof s_status, "Back in %s. Continue picks the RE game up again.", host_game_name());
        break;
    case PE_RE_MENU_EV_OPEN_NATIVE_MENU: {
        const ReHost *h = re_host();
        if (RE_HOST_HAS(h, open_native_menu) && h->open_native_menu((int)ev->param))
            s_native_menu_was_up = 1;
        break;
    }
    default: break;
    }
}

/* One of RE-Play's menus is open over the room and the game's menus stop it (RE2's status screen,
 * map, files and item box): no scripts, enemies, partner, zones or fades run under it. */
static int room_held(void) {
    const PeReGamePack *pack = pe_re_session_pack(&s_session);
    return s_pick == PICK_MENU && pack && pe_re_menu_holds_room(&s_menu, pack->menus_hold_room);
}

static void picked(void) {
    if (s_pick == PICK_MENU && s_ui_rich) {
        const ReHost *h = re_host();
        if (!RE_HOST_HAS(h, ui_poll)) { hide_rich_ui(); s_pick = PICK_NONE; pe_re_menu_close_all(&s_menu); return; }
        int delta = 0, pane = 0;
        const int input = h->ui_poll(&delta, &pane);
        if (input == PE_RE_UI_IN_NONE) return;
        PeReMenuRound rounds[8], ammo[16];
        const PeReMenuHostInfo hinfo = make_menu_host_info(rounds, ammo);
        PeReMenuEvent ev = {0};
        if (input == PE_RE_UI_IN_MOVE) {
            pe_re_menu_move_in_frame(&s_menu, &s_ui_frame, delta);
            present_menu();
            return;
        }
        if (input == PE_RE_UI_IN_PANE) {
            pe_re_menu_pane_in_frame(&s_menu, &s_ui_frame, pane);
            present_menu();
            return;
        }
        if (input == PE_RE_UI_IN_CONFIRM && pe_re_menu_confirm_in_frame(&s_menu, &s_ui_frame)) {
            present_menu();
            return;
        }
        const uint32_t rev_before = s_inv.revision;
        if (input == PE_RE_UI_IN_CONFIRM) {
            pe_re_menu_select(&s_menu, &s_inv, &s_session, active_item_rules(), &hinfo, s_ui_frame.cursor, &ev);
        } else if (input == PE_RE_UI_IN_CANCEL) {
            pe_re_menu_cancel(&s_menu, &ev);
        } else if (input == PE_RE_UI_IN_CLOSE) {
            pe_re_menu_close(&s_menu, &ev);
        }
        if (s_inv.revision != rev_before && s_session.game && RE_HOST_HAS(h, weapon_loadout))
            h->weapon_loadout(s_session.game->game, &s_session.progress);
        if (pe_re_menu_active(&s_menu)) {
            present_menu();
        } else {
            hide_rich_ui();
            s_pick = PICK_NONE;
            handle_menu_event(&ev);
        }
        return;
    }
    const int c = re_host()->dialogue_choice();
    if (c == -1 || s_pick == PICK_NONE) return;
    const int mode = s_pick;
    s_pick = PICK_NONE;
    if (mode != PICK_MENU) pe_re_menu_close_all(&s_menu);
    if (mode == PICK_ALLIGATOR) {
        s_session.run.alligator_chosen = 1;
        if (c == 1) pe_re_session_release_canister(&s_session);
        return;
    }
    if (mode == PICK_MENU) {
        PeReMenuRound rounds[8], ammo[16];
        const PeReMenuHostInfo hinfo = make_menu_host_info(rounds, ammo);
        PeReMenuEvent ev = {0};
        const uint32_t rev_before = s_inv.revision;
        const int keep_open = pe_re_menu_page_pick(&s_menu, &s_menu_page, c, &s_inv, &s_session,
                                                   active_item_rules(), &hinfo, &ev);
        if (s_inv.revision != rev_before && s_session.game && RE_HOST_HAS(re_host(), weapon_loadout))
            re_host()->weapon_loadout(s_session.game->game, &s_session.progress);
        if (keep_open) {
            present_menu();
            return;
        }
        handle_menu_event(&ev);
        return;
    }
    if (mode == PICK_QUESTION) {                            /* the game takes no cancel: ask again */
        if (c >= 0 && !pe_re_session_answer(&s_session, c)) return;
        say_or_ask();
        return;
    }
    if (mode == PICK_WORD) {
        if (c < 0) return;                                  /* backed out: the computer is left */
        const size_t n = strlen(s_word);
        if (c == WORD_KEY_ENTER) { s_word_key = 0; computer_said(pe_re_session_computer_typed(&s_session, s_word)); return; }
        if (c == WORD_KEY_DELETE) { if (n) s_word[n - 1] = 0; }
        else if (c < WORD_KEYS_TYPED && n + 1 < sizeof s_word && (int)n < s_session.type_max)
            s_word[n] = (char)(c < 26 ? 'A' + c : '0' + c - 26), s_word[n + 1] = 0;
        s_word_key = c;
        ask_word();
        return;
    }
    if (c < 0) return;                                      /* backed out */
    if (mode == PICK_PICKUP) {
        if (c == 0 && pe_re_session_take_offered(&s_session) == PE_RE_SAID) {
            say_or_ask();
            snprintf(s_status, sizeof s_status, "%s", s_session.said);
        }
        s_session.offered = 0;
        return;
    }
    if (mode == PICK_COMPUTER) {
        if (c == 0 && pe_re_session_computer(&s_session, 1) == PE_RE_COMPUTER_DONE) say(s_session.said);
        return;
    }
    if (mode == PICK_SAVE) {
        if (c == 0) {
            if (!keep_progress()) say("Imported progress cannot be saved in this slot.");
            else if (!save_token() || !pe_re_lose(&s_session.progress, save_token(), 1)) s_typing = TYPE_OPEN, s_typed = 0;
        }
        return;
    }
}

/* The scripts' wall switches (sca_id_set) to the walker: after a tick, and again once a room's shown */
/* The weapon RE2 shows in the player's hand (STATUS.C St.Equip_item_id): what the player equips, or
 * what a script's Weapon_chg puts there even when it isn't carried, until the player picks another. */
static uint16_t s_hand_item, s_hand_seen = 0xFFFF;
static char s_hand_look[48];
static int s_door_skip;      /* the menu's door skip: doors cut straight to the next room */
static int s_tank;           /* the menu's tank controls: the source game's own walk (pe_re_tank.h) */
static int s_quick_turn = 1; /* the menu's quick turn, with tank controls (pe_re_quick_turn.h) */
static int s_examine_near = 1; /* the menu's "Examine nearby": look a little to each side (pe_re_zone.h) */
static int s_steer_corners = 1; /* the menu's "Steer round corners", walking by the screen (pe_re_steer.h) */
static int s_smooth_turn = 1;   /* the menu's "Smooth turning", walking by the screen (pe_re_steer.h) */

/* The steering sent to the host: the shared numbers with the parts the menu has off taken out, NULL for none
 * (and with tank controls, which walk by the source game's own rules). */
static const PeReSteerRule *steer_rule(void) {
    static PeReSteerRule rule;
    if (s_tank || (!s_steer_corners && !s_smooth_turn)) return NULL;
    rule = *pe_re_steer_rule();
    if (!s_steer_corners) rule.nudge_tries = 0;
    if (!s_smooth_turn) rule.turn = 0;
    return &rule;
}
static int s_melee_look = 1;   /* the source game's melee weapon shown too (menu); off keeps the host's */
static int s_hand_hidden;   /* the host draws no weapon: a script's Weapon_chg 0 emptied the hand */

/* A script's Weapon_chg, for the playing game's weapons (re_host equip_weapon). */
static void equip_weapon(uint16_t item) {
    if (!s_session.game) return;
    re_host()->equip_weapon(s_session.game->game, item);   /* host: equip_weapon checked where it is handed on */
    s_hand_item = item, s_hand_seen = s_session.progress.equipped_weapon;
}

/* The source game's own model of the weapon in hand, drawn by the host (re_host hold_weapon_look). */
static void hand_look(void) {
    const ReHost *h = re_host();
    if (!RE_HOST_HAS(h, hold_weapon_look) || !s_session.game) return;
    const uint16_t equipped = s_session.progress.equipped_weapon;
    if (equipped != s_hand_seen) s_hand_item = equipped, s_hand_seen = equipped;
    uint16_t ammo = 0;
    for (unsigned k = 0; k < PE_RE_OWNED_WEAPONS; k++)
        if (s_hand_item && s_session.progress.weapons[k].item == s_hand_item) ammo = s_session.progress.weapons[k].ammo_item;
    char id[sizeof s_hand_look];
    const unsigned player = s_session.player_id > 0 ? (unsigned)s_session.player_id : s_session.player;
    const uint16_t shown = s_session.run.scene_weapon ? s_session.run.scene_weapon : s_hand_item;   /* a scene's own */
    pe_re_weapon_look_id(s_session.game->game, player, shown, ammo, id, sizeof id);
    if (!s_melee_look && pe_re_weapon_melee(s_session.game->game, shown)) id[0] = 0;   /* the host's own stays */
    if (!strcmp(id, s_hand_look)) return;
    snprintf(s_hand_look, sizeof s_hand_look, "%s", id);
    if (h->hold_weapon_look(id[0] ? id : NULL) && id[0])
        pe_mod_log("pe_re_play", "hand: %s isn't imported or no weapon looks are drawn; the host's own weapon stays", id);
}

/* RE2's empty hand (Weapon_chg 0) until the player picks a weapon: the host draws none in the field. */
static void hand_empty(void) {
    const ReHost *h = re_host();
    if (!RE_HOST_HAS(h, hand_empty) || !RE_HOST_HAS(h, hide_weapon)) return;
    const int empty = h->hand_empty() != 0 || s_session.run.player_hidden;   /* or a scene leaves her out */
    if (empty == s_hand_hidden) return;
    s_hand_hidden = empty;
    if (h->hide_weapon(empty) && empty)
        pe_mod_log("pe_re_play", "hand: emptied by the script, but the host can't hide its weapon");
}

static void hand_look_release(void) {
    const ReHost *h = re_host();
    if (s_hand_look[0] && RE_HOST_HAS(h, hold_weapon_look)) h->hold_weapon_look(NULL);
    if (s_hand_hidden && RE_HOST_HAS(h, hide_weapon)) h->hide_weapon(0);
    s_hand_look[0] = 0, s_hand_item = 0, s_hand_seen = 0xFFFF, s_hand_hidden = 0;
}

static int movie_black(void);
/* The scripts' screen fades and shake this frame, for the host to draw (or none). */
static void show_fades(int off) {
    const ReHost *h = re_host();
    for (unsigned i = 0; RE_HOST_HAS(h, screen_fade) && i < PE_RE_FADES; i++) {
        int blend;
        uint8_t rgb[3];
        if (!off && pe_re_scd_fade(&s_session.run, i, &blend, rgb)) h->screen_fade(i, blend, rgb[0], rgb[1], rgb[2]);
        else h->screen_fade(i, -1, 0, 0, 0);
    }
    if (RE_HOST_HAS(h, screen_shake)) {
        int dx = 0, dy = 0;
        if (off || !pe_re_scd_shake(&s_session.run, &dx, &dy)) dx = dy = 0;
        h->screen_shake(dx, dy);
    }
    if (RE_HOST_HAS(h, screen_scroll)) {                  /* Sce_scr_move: the picture down, pScrl above it */
        const uint8_t *above = NULL;
        int rows = off ? 0 : pe_re_scd_scroll(s_session.logic, &s_session.run, &above);
        if (!off && movie_black()) rows = 240, above = NULL;   /* Bg_mode 2: the whole picture black */
        h->screen_scroll(rows, rows ? above : NULL);
    }
    if (RE_HOST_HAS(h, screen_lines)) {
        static int16_t dx[PE_RE_LINES], dy[PE_RE_LINES];
        int any = 0;
        for (unsigned n = 0; !off && n < PE_RE_LINES; n++) {
            int x = 0, y = 0;
            if (pe_re_scd_screen_line(&s_session.run, n, &x, &y)) any = 1;
            dx[n] = (int16_t)x, dy[n] = (int16_t)y;
        }
        if (any) h->screen_lines(dx, dy);
        else h->screen_lines(NULL, NULL);
    }
    if (RE_HOST_HAS(h, rumble)) {
        int small = 0, large = 0;
        if (off || s_settings.vibration_off || !pe_re_scd_rumble(&s_session.run, &small, &large)) small = large = 0;
        h->rumble(small, large);
    }
    if (RE_HOST_HAS(h, set_shadows)) {
        if (off) {
            h->set_shadows(NULL, 0);
        } else {
            PeReActorShadow shadows[PE_RE_LOOK_ACTORS];
            int n = body_shadows(shadows);
            const int camera = pe_re_session_picture_camera(&s_session);
            int kept = 0;                                  /* a character out of the camera's area: */
            for (int i = 0; i < n; i++)                    /* no shadow either, as it isn't drawn */
                if (shadows[i].work == 0 ||
                    pe_re_in_camera_area(s_session.logic, &s_session.run, camera, shadows[i].x, shadows[i].z))
                    shadows[kept++] = shadows[i];
            n = kept;
            for (int i = 0; i < n; i++) {
                if (shadows[i].work == 0 && !s_session.run.looks.super[0]) {
                    const double yaw = s_session.cdir_y * (acos(-1.0) / 2048.0);
                    shadows[i].x = s_session.x + shadows[i].off_x * cos(yaw) + shadows[i].off_z * sin(yaw);
                    shadows[i].y = pe_re_session_height(&s_session);
                    shadows[i].z = s_session.z - shadows[i].off_x * sin(yaw) + shadows[i].off_z * cos(yaw);
                    shadows[i].dir = s_session.cdir_y;
                }
            }
            h->set_shadows(shadows, n);
        }
    }
    {   /* the cut's light, and a shot's flash in it (pe_re_gun_light.h): the game lights this frame's bodies with a flash its
         * effects asked for as they moved last frame, so the pool's ask is taken after the frame's light */
        PeReRoomLight light;
        const int lit = !off && pe_re_scd_room_light(s_session.logic, &s_session.run, s_session.camera, &light);
        const PeReGamePack *pack = off ? NULL : pe_re_session_pack(&s_session);
        pe_re_gun_light_frame(&s_session.run.gun_light, pack ? pack->gun_light : NULL,
                              lit ? &light : NULL, s_session.x, s_session.z, s_session.cdir_y);
        if (!off) pe_re_gun_light_take(&s_session.run.gun_light, &s_session.run.esp);
        if (RE_HOST_HAS(h, set_room_light)) h->set_room_light(lit ? &light : NULL);
    }
    if (RE_HOST_HAS(h, set_door_models)) {
        /* None in a room. In RE2 Door_model_set is a door file's command: its models are the door file's
         * own and are drawn only in the door's scene (DOOR.C Door_Trans), which pe_re_door plays. A room
         * script that ran one used to put a room object up as a stand-in, at the wrong place. */
        h->set_door_models(NULL, 0);
    }
    if (RE_HOST_HAS(h, set_part_fx)) {
        PeRePartFx fx[PE_RE_PART_FX_MAX];
        const int n = off ? 0 : pe_re_scd_part_fx(&s_session.run, fx, PE_RE_PART_FX_MAX);
        h->set_part_fx(n ? fx : NULL, n);
    }
    if (RE_HOST_HAS(h, set_mirror)) {
        const PeReMirror *m = (!off && s_session.run.looks.mirror.on) ? &s_session.run.looks.mirror : NULL;
        h->set_mirror(m);
    }
    pe_re_play_report_objects(off);
}

static void apply_collision(int all) {
    if (!re_host()->set_collision_id || (!all && !s_session.run.sca_changed)) return;
    for (unsigned k = 0; k < 256; k++)
        if (s_session.run.sca_id[k]) re_host()->set_collision_id(k, s_session.run.sca_id[k] & 0xFF80u);
    s_session.run.sca_changed = 0;
}

static void room_shown(void);

static void show_room(int place) {
    char room[PE_IMP_ID_MAX], why[200] = "";
    pe_re_room_id(s_session.game->game, s_session.stage, s_session.room, room, sizeof room);
    if (re_host()->show_room(room, s_session.logic, pe_re_session_picture_camera(&s_session), s_session.floor, place,
                             s_session.x, s_session.z, s_session.facing, why, sizeof why)) {
        pe_mod_log(MOD_ID, "show_room(%s, cam %d): %s", room, pe_re_session_picture_camera(&s_session), why);
        snprintf(s_status, sizeof s_status, "Stopped: %s.", why);
        pe_re_door_cancel();
        re_host()->hide_room();
        if (RE_HOST_HAS(re_host(), weapon_unload)) re_host()->weapon_unload(0);
        pe_re_session_end(&s_session);
        s_playing = 0, pe_re_play_battle_clear_reaction();
        pe_re_music_stop();
        return;
    }
    room_shown();
}

static void room_shown(void) {
    re_host()->player_pose(&s_session.x, &s_session.z, &s_session.facing);
    apply_collision(1);
    sync_scene_controls();
    pe_re_music_update(&s_session);
    snprintf(s_status, sizeof s_status, "Room %x-%02X, camera %d.", (unsigned)s_session.stage + 1,
             (unsigned)s_session.room, s_session.camera);
}

enum { ROOM_KINDS = 16 };
/* The session's room is up next: its people are read while a door or a movie plays. Its scripts can bring in
 * others later on; they're read too, after those she'll see first. */
static void read_room_ahead(void) {
    if (!RE_HOST_HAS(re_host(), room_ahead)) return;
    PeReEnemyPlacement placements[PE_RE_ENEMIES_MAX];
    PeReSceneActor actors[16];
    uint8_t kinds[ROOM_KINDS];
    const int n = pe_re_session_enemies(&s_session, placements, PE_RE_ENEMIES_MAX);
    const int scenes = pe_re_scd_scene_actors(&s_session.run, actors, 16);
    for (int i = 0; i < scenes; i++) {
        actors[i].bank[0] = 0;
        if (actors[i].direct) pe_re_session_actor_clip(&s_session, &actors[i]);
        else pe_re_session_enemy_room_move(&s_session, actors[i].slot, actors[i].bank, sizeof actors[i].bank);
    }
    re_host()->room_ahead(s_session.game->game, placements, n, actors, scenes, kinds,
                          pe_re_room_kinds(s_session.logic, kinds, ROOM_KINDS));
}

/* The same for the room a loaded save is in, while the game brings its own field up. Its scripts haven't
 * run, so it's everyone they can place. */
static void read_saved_room_ahead(const PeReSaved *saved) {
    char id[PE_IMP_ID_MAX], why[160];
    uint8_t kinds[ROOM_KINDS];
    PeImpRoomLogic *logic = NULL;
    if (!RE_HOST_HAS(re_host(), room_ahead)) return;
    pe_re_logic_id(saved->game->game, saved->stage, saved->room, saved->player, id, sizeof id);
    if (pe_imp_catalog_roomlogic(s_store, id, &logic, why, sizeof why)) return;     /* resume says why */
    re_host()->room_ahead(saved->game->game, NULL, 0, NULL, 0, kinds, pe_re_room_kinds(logic, kinds, ROOM_KINDS));
    free(logic);
}

/* The session is in the next room: the door plays, and its transition puts that room up at black. */
static void through_door(void) {
    s_room_reported = 0;
    pe_re_play_battle_room_left();
    re_host()->set_placements(NULL, 0);
    pe_re_door_skip(s_door_skip);
    show_caption(0);
    pe_re_door_begin(s_session.game->game, s_store, &s_session.door, &s_session.progress.flags);
    read_room_ahead();
    snprintf(s_status, sizeof s_status, "Through the door to %x-%02X.%s%s", (unsigned)s_session.stage + 1,
             (unsigned)s_session.room, s_session.said[0] ? " " : "", s_session.said);
}

/* A script's cut to a camera: one the room's pictures don't have is let go (logged), not a stop. */
static void show_cut(void) {
    char room[PE_IMP_ID_MAX], why[200] = "";
    pe_re_room_id(s_session.game->game, s_session.stage, s_session.room, room, sizeof room);
    if (re_host()->show_room(room, s_session.logic, s_session.camera, s_session.floor, 1, s_session.x, s_session.z,
                         s_session.facing, why, sizeof why)) {
        pe_mod_log(MOD_ID, "cut to camera %d: %s", s_session.camera, why);
        s_session.camera = s_session.run.camera = s_session.run.camera_old;
        s_session.run.camera_lock = 0;
        show_room(1);
        return;
    }
    re_host()->player_pose(&s_session.x, &s_session.z, &s_session.facing);
    apply_collision(1);
}

static int keep_progress(void) {
    /* host: enable_progress checked, s_registered needs it */
    if (!s_enabled && s_registered) s_enabled = re_host()->enable_progress() == 0;
    return s_enabled;
}

static void stop_movie(void) {
    if (!s_movie_playing) return;
    const ReHost *host = re_host();
    host->movie_stop();   /* host: movie_stop checked, a movie plays only with all three */
    if (RE_HOST_HAS(host, set_native_music_muted)) host->set_native_music_muted(0);
    s_movie_playing = 0;
    sync_scene_controls();
}

static void movie_input(unsigned buttons) {
    re_host()->consume_native_interact();
    s_cross_held = s_movie_cross = (buttons & RE_HOST_CROSS) != 0;
    s_square_held = (buttons & RE_HOST_SQUARE) != 0;
    s_start_held = (buttons & RE_HOST_START) != 0;
    s_select_held = (buttons & RE_HOST_SELECT) != 0;
    s_session.key = pe_re_scd_keys(buttons);
    s_session.key_trg = 0;
    sync_scene_controls();
}

static unsigned room_key(void) { return ((unsigned)s_session.stage << 8 | (unsigned)s_session.room) + 1; }

/* Movie_end: a movie that leaves the background black keeps the room's picture off until the next
 * room load or a movie that puts the picture back (pe_re_movie.h). */
static void movie_done(void) {
    if (pe_re_movie_leaves_black(&s_movie_rules)) s_black_room = room_key();
    else if (pe_re_movie_restores_picture(&s_movie_rules)) s_black_room = 0;
}

/* 1 while a movie has left this room's picture black; a room change ends it. */
static int movie_black(void) {
    if (s_black_room && s_black_room != room_key()) s_black_room = 0;
    return s_black_room != 0;
}

/* the session's game's movies (pe_re_movie.h), or NULL */
static const PeReMovieList *game_movies(const PeReGame *game) {
    const PeReGamePack *pack = game ? pe_re_game_pack(game->game) : NULL;
    return pack ? pack->movies : NULL;
}

static int start_movie(unsigned id) {
    const ReHost *host = re_host();
    const PeReMovieList *list = game_movies(s_session.game);
    const PeReMovie *movie = list && id < list->count ? &list->movies[id] : NULL;
    const char *asset = movie ? movie->asset : NULL;
    unsigned last_frame = movie ? movie->last_frame : 0;
    if (movie && s_session.player == 1 && movie->second_asset) {
        asset = movie->second_asset;
        if (movie->second_last_frame) last_frame = movie->second_last_frame;
    }
    if (s_movie_playing) return 0;
    if (asset && pe_re_movie_begin(&s_movie_rules, movie->attr, movie->cancel)) {
        pe_mod_log(MOD_ID, "Movie %u skipped with the one before it", id);
        movie_done();
        return 0;
    }
    if (!asset || !RE_HOST_HAS(host, movie_start) || !RE_HOST_HAS(host, movie_tick) || !RE_HOST_HAS(host, movie_stop) ||
        !host->movie_start(asset, movie->start_sector, last_frame, movie->silent)) {
        pe_mod_log(MOD_ID, "Movie %u unavailable for player %u", id, (unsigned)s_session.player);
        if (asset) pe_re_movie_ended(&s_movie_rules);
        return 0;
    }
    pe_re_music_stop();
    if (RE_HOST_HAS(host, set_native_music_muted)) host->set_native_music_muted(1);
    pe_mod_log(MOD_ID, "Movie %u: playing %s", id, asset);
    host->forget_dialogue();
    s_movie_playing = 1;
    show_caption(0);
    movie_input(host->held_buttons());
    return 1;
}

/* Consume the whole frame, including the press that skips the movie. The
 * caller continues its own sequence on the following frame. */
static int tick_movie(void) {
    if (!s_movie_playing) return 0;
    const ReHost *host = re_host();
    const unsigned buttons = host->held_buttons();
    /* Movie_main: START skips (Cross too, as RE-Play always had it) where the movie allows */
    const int pressed = ((buttons & RE_HOST_CROSS) && !s_movie_cross) || ((buttons & RE_HOST_START) && !s_start_held);
    const int skip = pe_re_movie_frame(&s_movie_rules, pressed);
    movie_input(buttons);
    if (!skip && host->movie_tick()) return 1;   /* host: movie_tick checked when it started */
    if (!skip) pe_re_movie_ended(&s_movie_rules);
    stop_movie();
    movie_done();
    return 1;
}

static int movie_frame(void) {
    if (tick_movie()) return 1;
    const unsigned request = s_session.run.movie_request;
    s_session.run.movie_request = 0;
    return request && start_movie(request - 1);
}

static void close_results(void);
static void stop(void) {
    close_results();
    show_caption(0);
    show_fades(1);
    pe_re_play_battle_show_clock(0);
    s_clock = (PeReClock){0}, s_time_up = 0;
    s_ending = ENDING_NONE;
    stop_movie();
    s_black_room = 0;
    s_movie_rules = (PeReMovieState){0};
    pe_re_music_stop();
    s_start_pending = 0;
    s_opening_movies = NULL;
    s_title = TITLE_CLOSED;
    s_climbing = 0;
    let_go();
    pe_re_door_cancel();
    re_host()->forget_dialogue();
    s_pick = PICK_NONE;
    pe_re_menu_close_all(&s_menu);
    hide_rich_ui();
    hide_field_prompt();
    s_map_hint_pending = 0;
    s_typing = TYPE_NONE;
    hand_look_release();
    pe_re_objects_reset();
    pe_re_inv_reset(&s_inv);
    if (RE_HOST_HAS(re_host(), weapon_unload)) re_host()->weapon_unload(0);
    if (s_session.game && (!s_registered || keep_progress())) {                  /* for Continue */
        if (s_playing) keep_saved(), pe_re_save_stopped(s_saved);
        else encode_saved(0);
    }
    battle_leave();                    /* a battle still out keeps nothing of this session's on the host */
    if (RE_HOST_HAS(re_host(), set_player_clip)) re_host()->set_player_clip(NULL, 0, 0, 0, 0, 0);
    if (RE_HOST_HAS(re_host(), hide_player)) re_host()->hide_player(0);
    if (s_playing) re_host()->hide_room();
    pe_re_session_end(&s_session);
    s_keep = (PeReSaveKeep){0};
    s_playing = 0, pe_re_play_battle_clear_reaction();
    pe_re_play_battle_clear_serial();
    s_room_reported = 0, s_nenemies = 0;
    re_host()->set_placements(NULL, 0);
    if (re_host()->release_backdrop) re_host()->release_backdrop();
    snprintf(s_status, sizeof s_status, "Not playing.");
    pe_mod_crash_note("pe_re_play", "");
}

/* A checkpoint file: the progress, the run, the weapons' points, what is put aside. Older ones end sooner. */
enum { CHECKPOINT_PLUS = PE_RE_SAVE_SIZE + PE_RE_RUN_SIZE, CHECKPOINT_ASIDE = CHECKPOINT_PLUS + PE_RE_PLUS_SIZE,
       CHECKPOINT_SIZE = CHECKPOINT_ASIDE + PE_RE_ASIDE_SIZE };
/* at_entry: made on the way into a room, with the progress she came in with (a typewriter's: as it is) */
static void write_checkpoint(int at_entry) {
    char path[1200];
    static uint8_t bytes[CHECKPOINT_SIZE];
    if (!s_playing || !s_session.game) return;
    if (at_entry) pe_re_save_encode_entry(&s_session, 1, bytes);
    else pe_re_save_encode(&s_session, 1, bytes);
    pe_re_run_encode(at_entry ? &s_session.entry : &s_session.progress, bytes + PE_RE_SAVE_SIZE);
    pe_re_plus_encode(at_entry ? &s_session.entry : &s_session.progress, bytes + CHECKPOINT_PLUS);
    pe_re_aside_encode(at_entry ? &s_session.entry : &s_session.progress, bytes + CHECKPOINT_ASIDE);
    checkpoint_path(path, sizeof path);
    FILE *f = fopen(path, "wb");
    if (!f) { pe_mod_log("pe_re_play", "checkpoint: can't write %s", path); return; }
    const int ok = fwrite(bytes, 1, sizeof bytes, f) == sizeof bytes;
    if (fclose(f) || !ok) { pe_mod_log("pe_re_play", "checkpoint: write failed"); return; }
    s_checkpoint_key = s_session.stage << 8 | s_session.room;
    update_crash_note(1);                      /* a new room: the crash note says so at once */
}
/* The last room's checkpoint into s_saved, for resume(). 0, or -1 (none, or not a game in progress). */
static const char *scenario_name(void);
/* The game the title menu opens: the first game pack's (pe_re_game_pack.h). */
static const PeReGame *title_game(void) {
    const PeReGamePack *pack = pe_re_game_pack_first();
    return pack ? pe_re_game_named(pack->game) : NULL;
}

static int load_checkpoint(void) {
    char path[1200];
    static uint8_t bytes[CHECKPOINT_SIZE];
    PeReSaved saved;
    checkpoint_path(path, sizeof path);
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    size_t got = fread(bytes, 1, sizeof bytes, f);
    const int complete = fgetc(f) == EOF && !ferror(f);
    fclose(f);
    memset(bytes + got, 0, sizeof bytes - got);                  /* an older one: no points, or no run either */
    if (got == sizeof bytes || got == CHECKPOINT_ASIDE || got == CHECKPOINT_PLUS) got = PE_RE_SAVE_SIZE;
    if (!complete || pe_re_save_decode_checkpoint(bytes, got, &saved) || saved.game != title_game() || !saved.playing) return -1;
    memcpy(s_saved, bytes, sizeof s_saved);
    memcpy(s_beside.run, bytes + PE_RE_SAVE_SIZE, sizeof s_beside.run);
    pe_re_plus_merge(bytes + CHECKPOINT_PLUS, s_beside.plus);     /* and those bought since */
    memcpy(s_beside.plus, bytes + CHECKPOINT_PLUS, sizeof s_beside.plus);
    memcpy(s_beside.aside, bytes + CHECKPOINT_ASIDE, sizeof s_beside.aside);
    s_beside.whole = 1;
    return 0;
}

static void start_room(void) {
    pe_re_play_battle_note_game_started();
    s_start_pending = 0;
    s_opening_movies = NULL;
    s_black_room = 0;
    s_playing = 1, s_cross_held = 1;           /* the Cross that chose Start isn't a door press */
    session_begins();
    if (s_registered && !keep_progress()) pe_toast("Progress in this game won't be saved: the save's companion has no room.");
    re_host()->set_masks(s_masks);
    re_host()->set_player_size(s_size);
    show_room(0);
    write_checkpoint(1);
}

static void advance_start(void) {
    while (s_opening_movies && *s_opening_movies) {
        const unsigned id = *s_opening_movies++;
        if (start_movie(id)) {
            snprintf(s_status, sizeof s_status, "Playing the opening cinematic.");
            return;
        }
    }
    start_room();
}

static int s_all_weapons;                       /* the menu's cheat: a new game starts with every weapon */
static int s_carry_weapons;                     /* take them out of the box once the host's inventory is there */

static unsigned s_new_game_mode;                /* PE_RE_MODE_*: the title's choice, for the next start_game */
static int s_new_game_extra;                    /* it is the game's extra scenario (RE2's 4th Survivor) */

/* The extra scenario's name once a run has opened it, or NULL. */
static const char *extra_open(const PeReGame *game) {
    const PeReGamePack *pack = game ? pe_re_game_pack(game->game) : NULL;
    if (!pack || !pack->rewards || !pack->extra_scenario || !pack->rewards->extra_scenario) return NULL;
    return load_rewards(game->game).unlocked & pack->rewards->extra_scenario ? pack->rewards->extra_label : NULL;
}

/* A new game: its kit by the title's difficulty (the extra scenario has only its own) and what was won before. */
static void give_kit(unsigned mode, int extra) {
    if (extra) {
        pe_mod_log(MOD_ID, "new game: the extra scenario");
        return;
    }
    pe_re_session_new_game_mode(&s_session, mode);         /* Normal too: the pack's kit for every new game */
    pe_mod_log(MOD_ID, "new game: %s", (mode & PE_RE_MODE_ARRANGE) ? "Arrange" : mode ? "Easy" : "Normal");
    const PeReGamePack *pack = pe_re_session_pack(&s_session);
    if (!pack || !pack->rewards) return;
    const PeReRewards kept = load_rewards(pack->game);
    const int boxed = s_session.progress.boxed;
    pack->rewards->new_game(&s_session.progress, &kept);
    if (s_session.progress.boxed > boxed) pe_mod_log(MOD_ID, "rewards: %d in the item box", s_session.progress.boxed - boxed);
}

static void start_game(const PeReGame *game, unsigned player, int scenario_b, const unsigned *opening_movies)
{
    char why[200] = "";
    if (s_battle_paused) { s_new_game_extra = 0; return; }
    stop();
    const ReHost *host = re_host();
    const int extra = s_new_game_extra;
    s_new_game_extra = 0;
    const int error = extra ? pe_re_session_start_hunk(&s_session, s_store, game, why, sizeof why) : scenario_b ?
        pe_re_session_start_b(&s_session, s_store, game, player, why, sizeof why) :
        pe_re_session_start(&s_session, s_store, game, player, why, sizeof why);
    const unsigned mode = s_new_game_mode;
    s_new_game_mode = 0;
    s_carry_weapons = 0;
    if (error) {
        snprintf(s_status, sizeof s_status, "Couldn't start: %s.", why);
        pe_toast(s_status);
        return;
    }
    give_kit(mode, extra);
    if (!extra && s_all_weapons && pe_re_session_all_weapons(&s_session) >= 0) {   /* the extra scenario keeps its own kit */
        s_carry_weapons = 1;
        pe_mod_log(MOD_ID, "cheat: all weapons");
    }
    s_start_pending = 1;
    s_opening_movies = opening_movies;
    if (s_session.game) {
        if (!s_title_ui_synced) sync_title_ui_info();
        pe_re_title_remember_game_id(&s_title_ui, s_session.game->game);
    }
    if (RE_HOST_HAS(host, start_from_title) && host->start_from_title()) {
        snprintf(s_status, sizeof s_status, "Starting %s...", s_session.game->title);
        read_room_ahead();                     /* while New Game loads */
    } else if (!RE_HOST_HAS(host, start_ready) || host->start_ready()) {
        advance_start();
        if (s_movie_playing) read_room_ahead();     /* with no movie she's in the room already */
    } else {
        s_start_pending = 0;
        s_opening_movies = NULL;
        pe_re_session_end(&s_session);
        snprintf(s_status, sizeof s_status, "Start is available at the title or in the free field.");
    }
}

static void start(void)
{
    if (s_battle_paused) return;
    list_games();
    if (s_game_pick >= s_offers) { snprintf(s_status, sizeof s_status, "Add your Resident Evil 2 disc first (F1 > Import)."); return; }
    start_game(s_offer[s_game_pick], (unsigned)s_player, 0, NULL);
}

/* Where the save (or the last Stop) left off. */
static void resume(void) {
    PeReSaved saved;
    char why[200] = "";
    if (s_battle_paused) return;
    if (s_trip_out) {                  /* a battle from before the Stop is still putting her back */
        s_resume = 1;
        snprintf(s_status, sizeof s_status, "Continuing once the battle is over.");
        return;
    }
    s_resume = 0;
    if (pe_re_save_decode(s_saved, &saved) || !saved.game) {
        snprintf(s_status, sizeof s_status, "Nothing to continue in this save.");
        return;
    }
    pe_re_beside_decode(&s_beside, &saved.progress);
    if (!pe_re_imported(s_store, saved.game)) {
        snprintf(s_status, sizeof s_status, "This save is in %s, which isn't imported here.", saved.game->title);
        return;
    }
    stop();
    s_carry_weapons = 0;
    if (pe_re_session_resume(&s_session, s_store, &saved, why, sizeof why)) {
        snprintf(s_status, sizeof s_status, "Couldn't continue: %s.", why);
        return;
    }
    s_playing = 1, s_cross_held = 1;
    session_begins();
    if (s_session.game) {
        if (!s_title_ui_synced) sync_title_ui_info();
        pe_re_title_remember_game_id(&s_title_ui, s_session.game->game);
    }
    keep_progress();
    re_host()->set_masks(s_masks);
    re_host()->set_player_size(s_size);
    show_room(1);
    write_checkpoint(1);
}

enum { TITLE_NEW_0, TITLE_NEW_1, TITLE_NEW_2, TITLE_NEW_3, TITLE_CONTINUE, TITLE_LAST_ROOM, TITLE_LOAD_CARD, TITLE_BACK, TITLE_EXTRA };

static void open_title(void)
{
    const ReHost *host = re_host();
    if (s_battle_paused || pe_re_door_busy() || host->dialogue_busy() || s_typing != TYPE_NONE) return;
    if (!pe_re_imported(s_store, title_game())) {
        char toast[96];
        snprintf(toast, sizeof toast, "Import %s first.", title_game() ? title_game()->title : "the game");
        pe_toast(toast);
        return;
    }
    stop();
    s_resume = 0;
    if ((!RE_HOST_HAS(host, start_from_title) || !host->start_from_title()) &&
        RE_HOST_HAS(host, start_ready) && !host->start_ready()) {
        pe_toast("Open the title menu from the title or the free field.");
        return;
    }
    s_title = TITLE_WAIT_FIELD;
    snprintf(s_status, sizeof s_status, "Opening the title menu...");
}

static void tick_title(void)
{
    const ReHost *host = re_host();
    if (s_title == TITLE_WAIT_FIELD) {
        if (host->native_menu_active() || (RE_HOST_HAS(host, start_ready) ? !host->start_ready() : !host->field_free())) return;
        const PeReGame *game = title_game();
        const PeReGamePack *pack = game ? pe_re_game_pack(game->game) : NULL;
        static char starts[4][48];                     /* New Game: each player, A then B */
        for (unsigned i = 0; i < 4; i++)
            snprintf(starts[i], sizeof starts[i], "New Game: %s %c", pe_re_player_name(pack, i % 2), i < 2 ? 'A' : 'B');
        static char extra[48];
        const char *const open = extra_open(game);
        if (open) snprintf(extra, sizeof extra, "New Game: %s", open);
        const char *const options[] = {
            starts[0], starts[1], starts[2], starts[3],
            "Continue current save", "Continue from last room", "Load saved game", "Back", extra
        };
        const char *title = game ? game->title : "RE-Play";
        if (host->choose(title, options, TITLE_BACK + 1 + (open != NULL), TITLE_NEW_0)) {
            s_title = TITLE_CHOOSING;
            snprintf(s_status, sizeof s_status, "%s title menu.", title);
        } else {
            s_title = TITLE_CLOSED;
            pe_toast("The title menu could not open.");
        }
        return;
    }

    if (s_title == TITLE_STARTING) {
        /* the choice box closes over the next frames: start once the field is free again (a few seconds at most) */
        const int ready = !host->dialogue_busy() && !host->native_menu_active() &&
                          (RE_HOST_HAS(host, start_ready) ? host->start_ready() : host->field_free());
        if (!ready && ++s_title_wait < 300) return;
        s_title = TITLE_CLOSED;
        if (s_title_choice == TITLE_CONTINUE) resume();
        else if (s_title_choice == TITLE_LOAD_CARD) {
            if (RE_HOST_HAS(host, open_load_screen)) host->open_load_screen();
        } else if (s_title_choice == TITLE_LAST_ROOM) {
            if (load_checkpoint()) pe_toast("There's no checkpoint for the last room yet.");
            else resume();
        } else {
            s_new_game_extra = s_title_choice == TITLE_EXTRA;
            const int scenario_b = !s_new_game_extra && s_title_choice >= TITLE_NEW_2;
            const PeReMovieList *movies = s_new_game_extra ? NULL : game_movies(title_game());
            start_game(title_game(), (unsigned)s_title_choice % 2, scenario_b, movies ? movies->opening[scenario_b] : NULL);
        }
        return;
    }
    const int choice = host->dialogue_choice();
    if (choice == -1 && host->dialogue_busy()) return;
    if ((choice >= TITLE_NEW_0 && choice <= TITLE_NEW_3) || choice == TITLE_EXTRA) {
        s_title = TITLE_STARTING, s_title_choice = choice, s_title_wait = 0;
        return;
    }
    if (choice == TITLE_CONTINUE) {
        PeReSaved saved;
        if (!pe_re_save_decode(s_saved, &saved) && saved.game == title_game()) {
            s_title = TITLE_STARTING, s_title_choice = choice, s_title_wait = 0;
            return;
        }
        pe_toast("No imported progress in the current save. Choose Load saved game.");
        s_title = TITLE_WAIT_FIELD;
        return;
    }
    if (choice == TITLE_LAST_ROOM || choice == TITLE_LOAD_CARD) {
        s_title = TITLE_STARTING, s_title_choice = choice, s_title_wait = 0;
        return;
    }
    s_title = TITLE_CLOSED;
    snprintf(s_status, sizeof s_status, "Not playing.");
}

/* The title's Continue line: the saved player (in capitals), A or B, and the room's name. */
static void format_continue_hint(const PeReSaved *saved, char *out, size_t n) {
    const PeReGame *g = saved->game;
    const PeReGamePack *pack = g ? pe_re_game_pack(g->game) : NULL;
    char who[24];
    snprintf(who, sizeof who, "%s", pe_re_player_name(pack, saved->player ? 1 : 0));
    for (char *c = who; *c; c++) *c = (char)toupper((unsigned char)*c);
    const char scen = pe_re_flag(&saved->progress.flags, PE_RE_FG_STATUS, 1) ? 'B' : 'A';
    const int extra = pack && pack->is_extra_run && pack->is_extra_run(&saved->progress.flags);
    const PeReItemRules *rules = g ? pe_re_item_rules(g->game) : NULL;
    const char *room_name = rules && rules->room_name ? rules->room_name(saved->stage, saved->room) : NULL;
    if (room_name && room_name[0]) {
        if (extra) snprintf(out, n, "%s - %s", pack->extra_player_name, room_name);
        else snprintf(out, n, "%s %c - %s", who, scen, room_name);
    } else if (extra) {
        snprintf(out, n, "%s - ROOM %u-%02X", pack->extra_player_name, (unsigned)saved->stage + 1, (unsigned)saved->room);
    } else {
        snprintf(out, n, "%s %c - ROOM %u-%02X", who, scen, (unsigned)saved->stage + 1, (unsigned)saved->room);
    }
}

static void sync_title_ui_info(void) {
    if (!s_title_ui_synced) {
        s_title_ui_synced = 1;
        pe_re_title_set_host_game(&s_title_ui, RE_HOST_HAS(re_host(), game) ? re_host()->game : NULL);
        pe_re_title_set_store(&s_title_ui, s_store);
        pe_re_title_clear_games(&s_title_ui);
        /* Register only imported playable games (RE1/RE3 appear automatically once playable). */
        for (int i = 0; i < PE_RE_GAMES; ++i) {
            const PeReGame *g = pe_re_game(i);
            if (!g || !g->playable) continue;
            if (pe_re_imported(s_store, g)) {
                pe_re_title_add_known(&s_title_ui, g->game, g->playable);
                pe_re_title_add_scenario(&s_title_ui, g->game, extra_open(g));
            }
        }
        pe_re_title_games_ready(&s_title_ui, re_host());
    }
    ReTitleResumeInfo info;
    memset(&info, 0, sizeof info);
    PeReSaved saved;
    if (!pe_re_save_decode(s_saved, &saved) && saved.game == title_game()) {
        info.has_continue = 1;
        format_continue_hint(&saved, info.continue_hint, sizeof info.continue_hint);
    }
    pe_re_title_set_resume(&s_title_ui, &info);
}

static void on_title_ui_event(ReHostTitleEvent *ev, void *user) {
    (void)user;
    if (!ev) return;
    if (ev->stage == 0) s_title_ui_synced = 0;
    if (ev->stage == 1 && !s_title_ui_synced) sync_title_ui_info();
    pe_re_title_event(&s_title_ui, re_host(), ev);
    if (s_title_ui.settings_changed) {
        s_title_ui.settings_changed = 0;
        save_settings();
    }
    if (ev->stage != 1) return;

    const char *game_id = NULL;
    int scenario = 0;
    const ReTitleAction act = pe_re_title_take_action(&s_title_ui, &game_id, &scenario);
    if (act == RE_TITLE_ACT_NONE) return;

    const ReHost *host = re_host();
    if (act == RE_TITLE_ACT_NEW_GAME) {
        const PeReGame *game = game_id ? pe_re_game_named(game_id) : title_game();
        if (game && game->playable) {
            const unsigned idx = scenario >= 0 ? (unsigned)scenario : 0u;
            s_new_game_mode = 0;                              /* the title's Easy and Arrange */
            if (pe_re_title_mode(&s_title_ui) & RE_TITLE_MODE_EASY) s_new_game_mode |= PE_RE_MODE_EASY;
            if (pe_re_title_mode(&s_title_ui) & RE_TITLE_MODE_ARRANGE) s_new_game_mode |= PE_RE_MODE_ARRANGE;
            const PeReGamePack *pack = pe_re_game_pack(game->game);
            s_new_game_extra = pack && pack->title && (int)idx >= pack->title->scenario_count;   /* after its own */
            const int scenario_b = !s_new_game_extra && idx >= 2;
            const PeReMovieList *movies = s_new_game_extra ? NULL : game_movies(game);
            start_game(game, idx % 2, scenario_b, movies ? movies->opening[scenario_b] : NULL);
        }
    } else if (act == RE_TITLE_ACT_CONTINUE) {
        if (RE_HOST_HAS(host, start_from_title) && host->start_from_title()) {
            s_title = TITLE_STARTING, s_title_choice = TITLE_CONTINUE, s_title_wait = 0;
        }
    } else if (act == RE_TITLE_ACT_LOAD_CARD && RE_HOST_HAS(host, open_load_screen)) {
        host->open_load_screen();
    }
}

/* The host has put this save's bytes (or zeros) in s_saved. */
static int on_save_read(void *ctx, void *user) {
    PeReSaved saved;
    (void)ctx, (void)user;
    if (RE_HOST_HAS(re_host(), weapon_unload)) re_host()->weapon_unload(1);
    close_results();
    s_ending = ENDING_NONE;
    stop_movie();
    if (s_title != TITLE_CLOSED) re_host()->forget_dialogue();
    s_title = TITLE_CLOSED;
    pe_re_door_cancel();
    pe_re_music_stop();
    battle_leave();
    pe_re_play_battle_clear_serial();
    if (re_host()->release_backdrop) re_host()->release_backdrop();
    s_typing = TYPE_NONE;
    re_host()->set_placements(NULL, 0);
    if (s_playing) {                            /* the loaded save replaces what was being played */
        re_host()->forget_dialogue();
        re_host()->hide_room();
        pe_re_session_end(&s_session);
        s_playing = 0, pe_re_play_battle_clear_reaction();
    }
    if (s_start_pending) {
        pe_re_session_end(&s_session);
        s_start_pending = 0;
        s_opening_movies = NULL;
    }
    s_enabled = 0;                              /* the host's section is as the loaded save has it */
    s_resume = !pe_re_save_decode(s_saved, &saved) && saved.game && saved.playing;
    if (s_resume && saved.game) {
        if (!s_title_ui_synced) sync_title_ui_info();
        pe_re_title_remember_game_id(&s_title_ui, saved.game->game);
        read_saved_room_ahead(&saved);
    }
    snprintf(s_status, sizeof s_status, s_resume ? "Back to %s when the field is free." : "Not playing.",
             saved.game ? saved.game->title : "");
    return 0;
}

static int on_new_game(void *ctx, void *user) {    /* the host has cleared the section */
    (void)ctx, (void)user;
    if (RE_HOST_HAS(re_host(), weapon_unload)) re_host()->weapon_unload(1);
    if (!s_start_pending && s_title != TITLE_WAIT_FIELD) stop();
    memset(s_saved, 0, sizeof s_saved);
    memset(&s_beside, 0, sizeof s_beside);
    s_resume = 0;
    s_enabled = 0;
    return 0;
}

/* ENDING.C selects the full B movie or the silent A excerpt. Both go to
 * the results after playback. Keep the field scripts parked from SYS_ENDING. */
/* The escape clock ran out (DIEDEMO.C, SYS_TIMER_EXPIRED), or the partner died (SPL_AUTO.C Spl_die00, SYS_GAME_OVER): the picture turns white by RE2's own steps, slower than
 * for a kill, then the words come over black with nobody there, and the title menu follows as after the host's own
 * Game Over. Continue there is the last room as she came into it: the save beside it stands at the clock's last
 * second. Without the words' picture (not scanned) the white is followed by a box that says so. */
static void tick_time_up(void) {
    static PeReDieDemo demo;
    static char picture[PE_IMP_ID_MAX];
    const ReHost *host = re_host();
    if (s_time_up == 1) {
        const PeReGamePack *pack = pe_re_session_pack(&s_session);
        const PeReDeathRules *rules = pack ? pack->deaths : NULL;
        const PeReDeath nobody = {PE_RE_PLAYER_DIED, -1, 0, -1, 0};
        PeReDieCut cut = {0};
        int delay = 0;
        if (!rules || !rules->cut || !RE_HOST_HAS(host, death_scene) || !pe_re_play_death_picture(picture, sizeof picture)) rules = NULL;
        if (rules) rules->cut(&nobody, &cut, &delay);
        pe_re_diedemo_start(&demo, rules, &cut, 0, 0);
        s_time_up = 2;
        const int died = (pe_re_session_held(&s_session) && s_session.held.died) || pe_re_session_dead(&s_session), by_clock = !died && !pe_re_play_partner_died();
        if (by_clock && RE_HOST_HAS(host, show_clock)) host->show_clock(" 0'00\"00", 2);   /* as GAME.C leaves it */
        show_caption(0);
        pe_re_music_stop();
        pe_re_menu_close_all(&s_menu);
        hide_rich_ui();
        hide_field_prompt();
        host->forget_dialogue();
        s_pick = PICK_NONE;
        sync_scene_controls();
        pe_mod_log(MOD_ID, "%s in room %u-%02X", by_clock ? "clock: time ran out" : pe_re_session_dead(&s_session) ? "the player: dead of a damage zone" : died ? "the player: dead of what held her" : "partner: dead", (unsigned)s_session.stage + 1, (unsigned)s_session.room);
        snprintf(s_status, sizeof s_status, "%s", s_lost);
    }
    if (pe_re_session_held(&s_session)) {                  /* what killed her goes on */
        advance_enemies(s_session.x, s_session.z, s_session.floor);
        sync_scene_controls();
    }
    PeReDieStep step;
    pe_re_diedemo_tick(&demo, NULL, &step);
    if (step.clear_esp) {
        pe_re_esp_die(&s_session.run.esp);
        pe_re_play_battle_show_clock(0);
    }
    if (demo.rules) host->death_scene(&step, picture);
    else if (RE_HOST_HAS(host, screen_fade)) host->screen_fade(0, 1, (uint8_t)step.white, (uint8_t)step.white, (uint8_t)step.white);
    if (!step.done) return;
    if (!demo.rules) {
        if (s_time_up == 2) {
            s_time_up = 3;
            static const char *const choices[] = {"Return to title"};
            if (host->choose(s_lost, choices, 1, 0)) return;
        } else if (host->dialogue_choice() == -1 && host->dialogue_busy()) {
            return;
        }
    } else host->death_scene(NULL, NULL);
    pe_re_diedemo_end(&demo);
    stop();
    if (load_checkpoint()) pe_mod_log(MOD_ID, "clock: no checkpoint for the last room");
    s_title = TITLE_WAIT_FIELD;
}

/* The run is over: how it did, by the game's own rules (RE2: Ending_score_set, before the movie). */
static int s_run_rank = -1;                    /* 0 A to 4 E, -1: not ranked */
static PeReRunScore s_run_score;
static PeReRewards s_run_won;                  /* what is new with it */

/* What the run won, kept at once: the rest of the ending is only shown. */
static void reward_run(const PeReGamePack *pack) {
    s_run_won = (PeReRewards){0};
    if (!pack || !pack->rewards) return;
    PeReRewards kept = load_rewards(pack->game);
    const PeReRewards before = kept;
    pack->rewards->finish(&s_session.progress, &s_run_score, s_run_rank >= 0, &kept, &s_run_won);
    if (kept.items == before.items && kept.unlocked == before.unlocked) return;
    save_rewards(pack->game, &kept);
    s_title_ui_synced = 0;                     /* the title may have a scenario more */
    pe_mod_log(MOD_ID, "rewards: items %x (new %x), scenarios %x (new %x)", kept.items, s_run_won.items, kept.unlocked, s_run_won.unlocked);
}

/* In RE-Play's words: the open scenario's place, and the prizes when RE2's page for them wasn't there. */
static void tell_rewards(int shown) {
    char text[96];
    const PeReGamePack *pack = pe_re_session_pack(&s_session);
    if (s_run_won.items && !shown) pe_toast("You won new weapons: they'll be in the item box of your next new game.");
    if (!s_run_won.unlocked || !pack || !pack->rewards) return;
    snprintf(text, sizeof text, "%s can be played: it's with New Game on the title.", pack->rewards->extra_label);
    pe_toast(text);
}

static void rank_run(void) {
    const PeReGamePack *pack = pe_re_session_pack(&s_session);
    const PeReProgress *p = &s_session.progress;
    s_run_rank = -1;
    s_run_score = (PeReRunScore){0};
    if (!pack || !pack->score_run) return;
    pack->score_run(p, &s_run_score);
    const PeReRunScore r = s_run_score;
    if (!p->run.known && !r.timed_only) {
        pe_mod_log(MOD_ID, "run: not ranked, it began before RE-Play counted");
        return;
    }
    s_run_rank = r.rank;
    log_run("at the end");
    pe_mod_log(MOD_ID, "run: %u:%02u:%02u, %u saves, points %d + %d + %d, total %d: rank %c", (unsigned)(r.seconds / 3600),
               (unsigned)(r.seconds / 60 % 60), (unsigned)(r.seconds % 60), p->save_count, r.time_points, r.save_points,
               r.recovery_points, r.total, 'A' + r.rank);
}

/* The game's results screen (pe_re_results.h), while it is up. */
static struct {
    PeReResults view, drawn;                   /* now, and as last shown */
    const PeReResultsRules *rules;
    PeReResultsArt art;
    const char *behind;                        /* art.backdrop's, NULL none */
    uint32_t last;                             /* the blanks at the last step */
    uint8_t rgb[PE_RE_RESULTS_W * PE_RE_RESULTS_H * 3];
    uint8_t *pack;                             /* a story pack's picture, whole; NULL: the game's own shows */
    unsigned pack_w, pack_h;
    uint8_t *bare, *window, *shown;            /* it in the window's size: alone, with the words, darkened */
    unsigned window_w, window_h;
    PeReResults worded;                        /* whose words `window` has */
} *s_screen;

static void close_window(void);                /* below, with the rest of it */
static void close_results(void) {
    if (!s_screen) return;
    pe_re_music_results_volume(255);
    if (RE_HOST_HAS(re_host(), show_picture)) re_host()->show_picture(NULL);
    close_window();
    free(s_screen->pack);
    free((void *)s_screen->art.backdrop);
    for (int i = 0; i < PE_RE_RESULTS_SHEETS; i++) free((void *)s_screen->art.sheet[i]);
    free(s_screen);
    s_screen = NULL;
}

static uint8_t *results_picture(const char *name, unsigned palette, unsigned *w, unsigned *h) {
    char id[64];
    uint8_t *rgba = NULL;
    snprintf(id, sizeof id, "%s:%s", s_session.game->game, name);
    return re_host()->title_picture(id, palette, &rgba, w, h) ? rgba : NULL;   /* host: title_picture checked in open_results */
}

/* A story pack's picture in place of the one that shows who played: the screen's own size of it, or NULL. */
static uint8_t *pack_portrait(const char *want) {
    const ReHost *host = re_host();
    const char *const *p = s_screen->rules->portraits;
    if (s_screen->pack) close_window();
    free(s_screen->pack);
    s_screen->pack = NULL;
    while (want && p && *p && strcmp(*p, want)) p++;
    const char *path = want && p && *p && RE_HOST_HAS(host, picture_file) ? pe_re_story_ending(&s_session) : NULL;
    if (!path) return NULL;
    uint8_t *fit = NULL;
    if (host->picture_file(path, &s_screen->pack, &s_screen->pack_w, &s_screen->pack_h))
        fit = pe_re_results_fit(s_screen->pack, s_screen->pack_w, s_screen->pack_h, PE_RE_RESULTS_W, PE_RE_RESULTS_H);
    pe_mod_log(MOD_ID, "results: %s %s", path, fit ? "shows, from a story pack" : "can't be read, so the original shows");
    if (!fit) free(s_screen->pack), s_screen->pack = NULL;
    return fit;
}

static void close_window(void) {
    const ReHost *host = re_host();
    if (s_screen->window && RE_HOST_HAS(host, show_window)) host->show_window(NULL, 0, 0);
    free(s_screen->bare), free(s_screen->window), free(s_screen->shown);
    s_screen->bare = s_screen->window = s_screen->shown = NULL;
    s_screen->window_w = s_screen->window_h = 0;
}

/* A pack's picture over the whole window, as sharp as that is, with the page's words. The 320 x 240 screen stays
 * under it, for a host that can't. */
static void show_in_window(void) {
    const ReHost *host = re_host();
    unsigned w = 0, h = 0;
    if (!s_screen->pack || !RE_HOST_HAS(host, window_size) || !RE_HOST_HAS(host, show_window) || !host->window_size(&w, &h)) {
        close_window();
        return;
    }
    const PeReResults *v = &s_screen->view;
    const size_t size = (size_t)w * h * 4;
    int words = !s_screen->bare || v->part != s_screen->worded.part || v->text != s_screen->worded.text ||
                v->text_blend != s_screen->worded.text_blend;
    if (w != s_screen->window_w || h != s_screen->window_h) {
        close_window();
        s_screen->bare = pe_re_results_fit(s_screen->pack, s_screen->pack_w, s_screen->pack_h, w, h);
        s_screen->window = malloc(size), s_screen->shown = malloc(size);
        if (!s_screen->bare || !s_screen->window || !s_screen->shown) { close_window(); return; }
        s_screen->window_w = w, s_screen->window_h = h;
        words = 1;
    }
    if (words) {                               /* the page without its fade, which then darkens the whole window */
        PeReResults lit = *v;
        lit.dark = 0;
        s_screen->rules->draw(&lit, &s_screen->art, s_screen->rgb);
        memcpy(s_screen->window, s_screen->bare, size);
        pe_re_results_words(s_screen->window, w, h, s_screen->rgb, s_screen->art.backdrop);
        s_screen->worded = *v;
    }
    const uint8_t *shown = s_screen->window;
    if (v->dark > 0) {
        const uint8_t dark = (uint8_t)(v->dark > 255 ? 255 : v->dark);
        for (size_t i = 0; i < size; i++) s_screen->shown[i] = shown[i] > dark ? (uint8_t)(shown[i] - dark) : 0;
        for (size_t i = 3; i < size; i += 4) s_screen->shown[i] = 255;
        shown = s_screen->shown;
    }
    if (host->show_window(shown, w, h)) close_window();
}

/* 1 when the window is another size than the picture in it was made for. */
static int window_changed(void) {
    const ReHost *host = re_host();
    unsigned w, h;
    return s_screen->window && RE_HOST_HAS(host, window_size) && host->window_size(&w, &h) &&
           (w != s_screen->window_w || h != s_screen->window_h);
}

/* The picture behind the page now: black when the import has none (the 1998 discs have no HUNK's). */
static void results_backdrop(void) {
    const char *want = s_screen->view.backdrop;
    if (want == s_screen->behind) return;
    s_screen->behind = want;
    free((void *)s_screen->art.backdrop);
    if ((s_screen->art.backdrop = pack_portrait(want))) return;
    unsigned w = 0, h = 0;
    uint8_t *rgba = want ? results_picture(want, 0, &w, &h) : NULL;
    if (rgba && (w != PE_RE_RESULTS_W || h != PE_RE_RESULTS_H)) free(rgba), rgba = NULL;
    if (want && !rgba) pe_mod_log(MOD_ID, "results: %s isn't imported, black instead", want);
    s_screen->art.backdrop = rgba;
}

static int show_results(void) {
    results_backdrop();
    show_in_window();
    s_screen->rules->draw(&s_screen->view, &s_screen->art, s_screen->rgb);
    s_screen->drawn = s_screen->view;
    return re_host()->show_picture(s_screen->rgb);   /* host: show_picture checked in open_results */
}

static void play_results_song(void) {
    const PeReResults *v = &s_screen->view;
    if (!v->room_song) pe_re_music_results(&s_session, v->song, v->song_pair);
    pe_re_music_results_volume(v->music);
}

/* 1 when it is up: the game has one, its pictures are imported and the host can show it. */
static int open_results(void) {
    const ReHost *host = re_host();
    const PeReGamePack *pack = pe_re_session_pack(&s_session);
    const PeReResultsRules *rules = pack ? pack->results : NULL;
    if (!rules || !RE_HOST_HAS(host, show_picture) || !RE_HOST_HAS(host, title_picture) || !RE_HOST_HAS(host, vblanks)) return 0;
    if (!(s_screen = calloc(1, sizeof *s_screen))) return 0;
    PeReResults *v = &s_screen->view;
    v->score = s_run_score, v->ranked = s_run_rank >= 0, v->won = s_run_won;
    v->player = s_session.player, v->saves = s_session.progress.save_count;
    v->scenario_b = pe_re_flag(&s_session.progress.flags, PE_RE_FG_STATUS, 1) != 0;
    s_screen->rules = rules;
    PeReResultsArt *art = &s_screen->art;
    int ready = 1;
    for (unsigned i = 0; ready && i < rules->npalettes; i++)
        ready = (art->sheet[i] = results_picture(rules->sheet, rules->palettes[i], &art->sheet_w, &art->sheet_h)) != NULL;
    if (ready) {
        rules->start(v);
        s_screen->last = host->vblanks();
        if (!show_results()) {
            play_results_song();
            return 1;
        }
    }
    pe_mod_log(MOD_ID, "results: no screen (%s), a text box instead", ready ? "the host can't show it" : "scan the disc again for its pictures");
    close_results();
    return 0;
}

/* 1 while it goes on. */
static int tick_results(void) {
    enum { MOST = 8 };                         /* after a stall it doesn't run ahead */
    const ReHost *host = re_host();
    PeReResults *v = &s_screen->view;
    const int skip = (host->held_buttons() & (RE_HOST_START | RE_HOST_CROSS)) != 0;
    const uint32_t now = host->vblanks(), since = now - s_screen->last;   /* host: vblanks checked in open_results */
    if (RE_HOST_HAS(host, scene_controls)) host->scene_controls(1, 0);      /* the buttons are this screen's */
    s_screen->last = now;
    for (uint32_t i = 0; i < (since > MOST ? MOST : since); i++)
        if (s_screen->rules->step(v, skip)) return 0;
    const PeReResults *d = &s_screen->drawn;
    if (v->dark != d->dark || v->text != d->text || v->text_blend != d->text_blend || v->part != d->part ||
        v->backdrop != d->backdrop || window_changed()) show_results();
    play_results_song();
    return 1;
}

/* The results song under the text box that stands in for the screen. */
static void plain_results_song(void) {
    const PeReGamePack *pack = pe_re_session_pack(&s_session);
    pe_re_music_results(&s_session, pack && pack->music ? pack->music->results_song : NULL, 0);
}

static int tick_ending(void)
{
    if (!s_ending && !pe_re_flag(&s_session.progress.flags, 0, 0x0A)) return 0;
    const ReHost *host = re_host();
    if (!s_ending) {
        const int scenario_b = pe_re_flag(&s_session.progress.flags, PE_RE_FG_STATUS, 1);
        s_ending = ENDING_MOVIE;
        rank_run();
        reward_run(pe_re_session_pack(&s_session));
        if (s_enabled) encode_saved(1);
        const PeReMovieList *movies = game_movies(s_session.game);
        if (!s_run_score.timed_only && movies && movies->ending[scenario_b != 0] && start_movie(movies->ending[scenario_b != 0])) {
            snprintf(s_status, sizeof s_status, "Playing the ending.");
            pe_mod_log(MOD_ID, "ending movie started for player %u scenario %c",
                       (unsigned)s_session.player, scenario_b ? 'B' : 'A');
            return 1;
        }
    }
    if (s_ending == ENDING_MOVIE) {
        if (tick_movie()) return 1;
        s_ending = ENDING_RESULTS;
        host->forget_dialogue();
        sync_scene_controls();
        char title[48];
        snprintf(title, sizeof title, "%s complete", scenario_name());
        if (s_run_rank < 0) snprintf(s_status, sizeof s_status, "Results: %s.", title);
        else snprintf(s_status, sizeof s_status, "Results: %s, rank %c.", title, 'A' + s_run_rank);
        pe_mod_log(MOD_ID, "%s", s_status);
        if (open_results()) return 1;
        plain_results_song();
        static const char *const choices[] = {"Return to title"};
        if (!host->choose(title, choices, 1, 0)) {
            stop();
            s_title = TITLE_WAIT_FIELD;
        }
        return 1;
    }
    if (s_screen ? !tick_results() : host->dialogue_choice() != -1 || !host->dialogue_busy()) {
        tell_rewards(s_screen != NULL);
        stop();
        s_title = TITLE_WAIT_FIELD;
    } else if (!s_screen) {
        plain_results_song();
    }
    return 1;
}

/* Each frame the host gives, whatever it is doing: the run's time goes on in menus, doors and movies. */
static void tick_run(void) {
    if (!s_playing) return;
    pe_re_run_time(&s_run_timer, &s_session.progress, vblanks(), !s_battle_paused && !s_ending && !s_time_up);
    if (s_held_room != s_session.room_loads && !s_battle_paused) {
        s_held_room = s_session.room_loads;
        pe_re_run_held(&s_session.progress, active_item_rules());
    }
    if (s_typing == TYPE_SCREEN && s_enabled) pe_re_run_encode(&s_session.progress, s_beside.run);   /* as it's written */
}

/* Climbing, a frame: onto a thing of the room's or a ledge, or down off either. 1 while she's at it, 2 the
 * frame she is there, 0 none. */
static int climb_frame(const ReHost *host, int pressed) {
    if (!RE_HOST_HAS(host, climb)) return 0;
    char asset[PE_IMP_ID_MAX] = "";
    const unsigned player = s_session.player_id ? (unsigned)s_session.player_id : s_session.player;
    const int may = pressed && !s_climbing && host->field_free(), things = may && RE_HOST_HAS(host, climb_to);
    double x, z;
    int floor, facing;
    if (may) pe_re_session_player_room_move(&s_session, asset, sizeof asset);
    if (things) {
        host->player_pose(&s_session.x, &s_session.z, &s_session.facing), s_session.floor = host->player_floor();
        if (pe_re_session_climb(&s_session, 0, &x, &z, &floor, &facing) &&
            host->climb_to(asset, player, facing, x, z, floor)) return 1;
    }
    const int climb = host->climb(pressed, asset, player);
    if (!climb && things && pe_re_session_climb(&s_session, 1, &x, &z, &floor, &facing) &&
        host->climb_to(asset, player, facing, x, z, floor)) return 1;
    return climb;
}

/* The pad's say over pushing, a frame: how it walks her, for pe_re_session_step; and while she pushes, the game
 * moves her (pe_re_session_push), not the pad. */
static void push_frame(const ReHost *host, int locked, double *x, double *z) {
    int heading = s_session.facing;
    if (!RE_HOST_HAS(host, climb_to)) {                     /* a host that can't say: a step is a walk forward */
        const int moved = fabs(*x - s_session.x) > 0.5 || fabs(*z - s_session.z) > 0.5;
        s_session.walk = moved && !(RE_HOST_HAS(host, player_running) && host->player_running()) ? PE_RE_TANK_WALK : PE_RE_TANK_STAND;
        return;
    }
    /* climb_to is the last of the four: host: walk_asked checked
     * host: hold_walk checked, host: walk_by checked */
    s_session.walk = host->walk_asked(&heading);
    if (!locked && (!host->field_free() || host->dialogue_busy())) return;   /* a box: she stays as she is */
    const int off = (heading - s_session.facing + 2048) & 4095;              /* 2048: the same way */
    const int asked = (s_session.walk == PE_RE_TANK_WALK || s_session.walk == PE_RE_TANK_RUN) && abs(off - 2048) <= 512;
    double dx, dz;
    const double was_x = s_session.x, was_z = s_session.z;
    s_session.x = *x, s_session.z = *z;
    const int pushes = pe_re_session_push(&s_session, asked, &dx, &dz);
    s_session.x = was_x, s_session.z = was_z;
    host->hold_walk(pushes);
    if (!pushes) return;
    host->face_player(s_session.facing);
    if (dx || dz) {
        int facing;
        host->walk_by(dx, dz);
        host->player_pose(x, z, &facing);
    }
    sync_scene_controls();
}

/* The field's frame; one in which the room doesn't ask for the pad leaves its held buttons to whoever had it. */
static int room_frame(void);
static int on_frame(void *ctx, void *user) {
    (void)ctx, (void)user;
    pe_re_pad_frame(&s_pad_gate);
    return room_frame();
}
static int room_frame(void) {
    tick_run();
    if (!s_playing && s_trip_out && ++s_trip_out_frames > TRIP_OUT_FRAMES_MAX) {
        pe_mod_log(MOD_ID, "a battle trip never ended; starting anyway");
        s_trip_out = 0;
    }
    if (RE_HOST_HAS(re_host(), set_host_blackout)) {   /* not over a battle that is still on */
        re_host()->set_host_blackout(s_playing || ((s_start_pending || s_resume) && !s_trip_out) ||
                                     s_title != TITLE_CLOSED);
    }
    if (s_title != TITLE_CLOSED) {
        tick_title();
        return 0;
    }
    if (s_start_pending) {
        if (tick_movie()) return 0;
        const ReHost *host = re_host();
        if (s_trip_out || host->native_menu_active() || (RE_HOST_HAS(host, start_ready) && !host->start_ready())) return 0;
        advance_start();
        if (s_movie_playing) return 0;
    }
    if (s_resume && !s_playing && !s_trip_out && re_host()->field_free()) resume();
    if (!s_playing) return 0;
    hand_look();
    hand_empty();
    const ReHost *music_host = re_host();
    if (s_battle_paused ||
        (music_host->struct_size >= offsetof(ReHost, native_battle_active) + sizeof music_host->native_battle_active &&
         music_host->native_battle_active && music_host->native_battle_active())) {
        pe_re_music_suspend();
        /* Phase E: non-owning battle recovery overlay on Select during live RE-Play battles. */
        s_session.recover = RE_HOST_HAS(music_host, player_recover) ? music_host->player_recover : NULL;
        if (s_pick == PICK_MENU && s_ui_rich && pe_re_menu_screen(&s_menu) == PE_RE_SCREEN_BATTLE_RECOVERY) {
            picked();
        } else if (!s_ui_rich && s_pick == PICK_NONE && RE_HOST_HAS(music_host, ui_present) &&
                   RE_HOST_HAS(music_host, player_recover)) {
            const uint16_t held = music_host->held_buttons();
            const int select = (held & RE_HOST_SELECT) != 0;
            if (select && !s_select_held && !pe_re_play_battle_picking()) {
                pe_re_inv_touch(&s_inv);
                pe_re_menu_open_battle_recovery(&s_menu);
                present_menu();
            }
            s_select_held = select;
        }
        return 0;
    }
    if (s_native_menu_was_up && !music_host->native_menu_active()) {
        s_native_menu_was_up = 0;
        pe_re_inv_touch(&s_inv); /* invalidate any stale refs after returning from native menu */
    }
    if (music_host->room_active() && music_host->field_free()) sub_player_host();   /* before the guns are handed over */
    if (RE_HOST_HAS(music_host, weapon_loadout) && music_host->field_free())
        music_host->weapon_loadout(s_session.game->game, &s_session.progress);
    if (s_carry_weapons && s_session.pickup_weapon && RE_HOST_HAS(music_host, weapon_loadout) && music_host->field_free()) {
        s_carry_weapons = 0;
        const int carried = pe_re_session_carry_weapons(&s_session);
        pe_re_inv_touch(&s_inv);
        pe_mod_log(MOD_ID, "cheat: %d weapons in the bag, %d things in the item box", carried, pe_re_box_total_used(&s_session.progress));
        pe_toast("All weapons: what the bag can't hold is in the item box.");
    }
    if (s_typing == TYPE_OPEN && re_host()->room_active() && !re_host()->dialogue_busy() && re_host()->field_free()) {
        /* Sync Aya's exact position/facing at the typewriter before encoding the card save. */
        re_host()->player_pose(&s_session.x, &s_session.z, &s_session.facing);
        s_session.floor = re_host()->player_floor();
        s_session.progress.save_count++;                         /* MEM_CARD.C: Save_cnt++ before the write */
        if (s_enabled) encode_saved(1);   /* the ribbon already used */
        pe_re_music_suspend();
        /* Cardaccess_init: Ident_sel 1 ("Arrange") with SYS_EX_BATTLE or SYS_ARRANGE */
        re_host()->open_save_screen(pe_re_flag(&s_session.progress.flags, PE_RE_FG_SYSTEM, PE_RE_SYS_ARRANGE) ||
                                    pe_re_flag(&s_session.progress.flags, PE_RE_FG_SYSTEM, PE_RE_SYS_EX_BATTLE));
        s_typing = TYPE_SCREEN;
        pe_mod_log("pe_re_play", "typewriter: save screen");
        return 0;
    }
    if (s_typing == TYPE_SCREEN && re_host()->room_active() && re_host()->field_free() && !re_host()->native_menu_active()) {
        if (!s_typed) {
            if (save_token()) pe_re_give(&s_session.progress, save_token(), 1);   /* backed out: not used */
            s_session.progress.save_count--;                     /* and not counted, as a failed write */
            if (s_enabled) encode_saved(1);
            snprintf(s_status, sizeof s_status, "Not saved.");
        } else {
            if (s_enabled) encode_saved(1);
            write_checkpoint(0);
            const unsigned ribbons = save_tokens_held();
            if (save_token())
                snprintf(s_status, sizeof s_status, "Saved at the typewriter. (%u %s%s left)", ribbons, save_token_name(),
                         ribbons == 1 ? "" : "s");
            else snprintf(s_status, sizeof s_status, "Saved at the typewriter.");
            pe_toast(s_status);
        }
        s_typing = TYPE_NONE;
    }
    if (re_host()->native_menu_active()) {            /* the host's own menu (the bag, the save screen) has the pad */
        hide_field_prompt();
        pe_re_music_suspend();
        return 0;
    }
    if (!re_host()->room_active()) {                /* PE loaded a room of its own: it's only the shell */
        hide_field_prompt();
        stop_movie();
        re_host()->forget_dialogue();
        if (!re_host()->field_free()) return 0;         /* once it has settled, the imported room again */
        s_reshown++;
        show_room(1);
        return 0;
    }
    /* The room underneath never hears Cross (no talk, no examine). While a message box is up it's the
     * box's: it takes the pad itself (pe_re_box.c) and turns its pages with that Cross. */
    if (!re_host()->dialogue_busy()) re_host()->consume_native_interact();
    re_host()->set_masks(s_masks);
    re_host()->set_player_size(s_size);
    re_host()->set_placement_markers(s_placement_markers);
    const PeReGamePack *pack = pe_re_session_pack(&s_session);
    const int encounters = pack && pack->field_encounters;
    re_host()->set_placement_meshes(s_placement_meshes ||
                                    (encounters && s_session.stage == 0 && s_session.room <= 1) ? PE_RE_MESH_ALL :
                                    encounters ? PE_RE_MESH_ENCOUNTERS : PE_RE_MESH_OFF);
    re_host()->set_placement_idle(s_placement_idle);
    if (pe_re_door_busy()) {                     /* a door: nothing else happens until it's through */
        const unsigned buttons = re_host()->held_buttons();
        s_cross_held = (buttons & RE_HOST_CROSS) != 0;
        s_square_held = (buttons & RE_HOST_SQUARE) != 0;
        s_start_held = (buttons & RE_HOST_START) != 0, s_select_held = (buttons & RE_HOST_SELECT) != 0;
        const PeReDoorStep door_step = pe_re_door_step();
        if (s_playing && door_step != PE_RE_DOOR_SWAP) pe_re_music_door(&s_session);
        if (door_step == PE_RE_DOOR_SWAP) {
            show_room(1);
            if (s_playing && (s_session.stage << 8 | s_session.room) != s_checkpoint_key) write_checkpoint(1);
            if (s_playing && s_session.said[0]) say(s_session.said);
        }
        if (s_playing && door_step == PE_RE_DOOR_IDLE) report_enemies();
        if (s_playing && s_enabled) keep_saved();
        return 0;
    }
    if (s_ending) {
        tick_ending();
        return 0;
    }
    if (s_time_up) {
        tick_time_up();
        return 0;
    }
    if (movie_frame() || tick_ending()) return 0;
    s_session.talking = re_host()->dialogue_busy;
    s_session.retell = pe_re_story_text;
    pe_re_item_renamer(renamed_item);
    s_session.collision = RE_HOST_HAS(re_host(), room_collision) ? re_host()->room_collision : NULL;
    s_session.part_matrix = RE_HOST_HAS(re_host(), part_matrix) ? re_host()->part_matrix : NULL;
    s_session.part_angles = RE_HOST_HAS(re_host(), part_angles) ? re_host()->part_angles : NULL;
    s_session.equip_weapon = RE_HOST_HAS(re_host(), equip_weapon) ? equip_weapon : NULL;
    s_session.heal = RE_HOST_HAS(re_host(), player_heal) ? re_host()->player_heal : NULL;
    s_session.poisoned = RE_HOST_HAS(re_host(), player_poisoned) ? re_host()->player_poisoned : NULL;
    s_session.held_rounds = RE_HOST_HAS(re_host(), held_rounds) ? re_host()->held_rounds : NULL;
    s_session.fire_round = RE_HOST_HAS(re_host(), fire_round) ? re_host()->fire_round : NULL;
    s_session.cure_poison = RE_HOST_HAS(re_host(), player_cure_poison) ? re_host()->player_cure_poison : NULL;
    s_session.lose_life = RE_HOST_HAS(re_host(), player_lose_life) ? re_host()->player_lose_life : NULL;
    s_session.zone_hurt = RE_HOST_HAS(re_host(), player_zone_hurt) ? re_host()->player_zone_hurt : NULL;
    s_session.map_hint = on_map_hint;
    s_session.pickup_ammo = RE_HOST_HAS(re_host(), pickup_ammo) ? re_host()->pickup_ammo : NULL;
    s_session.pickup_weapon = RE_HOST_HAS(re_host(), pickup_weapon) ? re_host()->pickup_weapon : NULL;
    s_session.weapon_store = RE_HOST_HAS(re_host(), weapon_store) ? re_host()->weapon_store : NULL;
    s_session.weapon_withdraw = RE_HOST_HAS(re_host(), weapon_withdraw) ? re_host()->weapon_withdraw : NULL;
    s_session.ammo_store = RE_HOST_HAS(re_host(), ammo_store) ? re_host()->ammo_store : NULL;
    s_session.ammo_withdraw = RE_HOST_HAS(re_host(), ammo_withdraw) ? re_host()->ammo_withdraw : NULL;
    s_session.bag_free_slots = RE_HOST_HAS(re_host(), bag_free_slots) ? re_host()->bag_free_slots : NULL;
    s_session.weapon_upgrade = RE_HOST_HAS(re_host(), weapon_upgrade) ? re_host()->weapon_upgrade : NULL;
    s_session.recover = RE_HOST_HAS(re_host(), player_recover) ? re_host()->player_recover : NULL;
    /* ammo already in the pocket (picked up before typed reserves, or taken from the item box) joins
     * the combat reserves; what doesn't fit waits */
    if (s_playing && !s_battle_paused && s_session.game && re_host()->room_active())
        pe_re_move_ammo(&s_session.progress, s_session.game->game, s_session.pickup_ammo);
    {   /* the scripts' key checks: the pad in the game's key bits (none while a box or rich menu has it) */
        const int up = re_host()->dialogue_busy() || s_ui_rich;
        const uint16_t held = re_host()->held_buttons();
        const uint16_t pad = s_room_buttons = pe_re_pad_ours(&s_pad_gate, held, up, RE_HOST_STEER);
        static uint16_t was_pad;
        s_session.pressed = (pad & ~was_pad) != 0, was_pad = pad;
        const uint32_t key = pe_re_scd_keys(pad) & (scene_locked() ? 0x3C00u : 0xFFFFu);
        s_session.key_trg = key & ~s_session.key;
        s_session.key = key;
    }
    picked();
    if (s_pick != PICK_PICKUP) s_session.offered = 0;       /* the question was backed out of */
    if (!s_playing) return 0;                    /* the pause menu ended play (Back to Parasite Eve, the title menu) */
    if (room_held()) {                           /* the game's menus stop the room: its music and the save go on */
        hide_field_prompt();
        pe_re_music_update(&s_session);
        pe_re_play_battle_show_clock(0);
        pe_re_play_battle_call_drop(), s_call_marks = 0;
        if (s_enabled) keep_saved();
        return 0;
    }
    if (pe_re_play_battle_picking()) {           /* choosing whom to fight stops it the same way */
        hide_field_prompt();
        s_call_marks = 0;
        if (RE_HOST_HAS(re_host(), battle_bystanders)) re_host()->battle_bystanders(0, 0);
        if (pe_re_play_battle_pick_frame(s_room_buttons, s_pad_gate.had)) {
            s_cross_held = (s_room_buttons & RE_HOST_CROSS) != 0;       /* its buttons are not the room's after it */
            s_square_held = (s_room_buttons & RE_HOST_SQUARE) != 0;
            s_start_held = (s_room_buttons & RE_HOST_START) != 0, s_select_held = (s_room_buttons & RE_HOST_SELECT) != 0;
            pe_re_music_update(&s_session);
            pe_re_play_battle_show_clock(1);
            return 0;
        }
    }
    /* MAIN.C Vloop: a scene in slow motion holds each frame for more than the usual 2 of the screen's */
    static unsigned waited;
    const unsigned lasts = s_session.run.frame_vblanks > 2 ? s_session.run.frame_vblanks : 2;
    waited += 2;
    if (waited < lasts) { pe_re_music_update(&s_session); return 0; }
    waited -= lasts;
    if (lasts == 2) waited = 0;
    const PeReChange script_change = pe_re_session_tick(&s_session);
    pe_re_play_trace_places(&s_session, s_enemies, s_nenemies);
    if (script_change == PE_RE_ROOM) {           /* a script opened a door: as one she opens herself */
        s_session.moved = 0;
        through_door();
        return 0;
    }
    show_fades(0);
    pe_re_music_update(&s_session);
    show_caption(1);
    {   /* the escape clock: it waits for a fade, as RE2's does, and for a menu or a movie */
        const int waits = pe_re_scd_fade(&s_session.run, 0, NULL, NULL) || s_ui_rich || s_pick != PICK_NONE ||
                          s_movie_playing || s_session.run.movie_request;
        const int was_on = s_clock.was_on;
        const int clock = pe_re_clock_step(&s_clock, &s_session.progress.flags, waits ? 0 : clock_takes(2, 0), 0);
        const int died = (pe_re_session_held(&s_session) && s_session.held.died) || pe_re_session_dead(&s_session);
        if (clock == PE_RE_CLOCK_OUT || pe_re_play_partner_died() || died) {
            s_lost = clock == PE_RE_CLOCK_OUT ? "Time ran out." : died ? "You died." : "Your partner is dead.";
            s_time_up = 1;
            tick_time_up();
            return 0;
        }
        if (s_clock.was_on != was_on)
            pe_mod_log(MOD_ID, "clock: %s, %d s left", was_on ? "off" : "on",
                       s_session.progress.flags.work[PE_RE_WORK_COUNT_DOWN]);
        pe_re_play_battle_show_clock(!s_ui_rich && !s_movie_playing);   /* RE2's own menus don't show it either */
    }
    switch (script_change) {
    case PE_RE_SAID: say_or_ask(); break;
    case PE_RE_OFFER: ask_offered(); break;      /* what was in a drawer */
    case PE_RE_ZONE: zone_handed(); break;
    case PE_RE_CAMERA: break;
    default: break;
    }
    if (s_map_hint_pending && s_playing && !re_host()->dialogue_busy() && s_pick == PICK_NONE) {
        s_map_hint_pending = 0;
        open_map_hint(s_map_hint);
    }
    if (!s_session.run.movie_request && tick_ending()) return 0;   /* a movie asked for this frame plays first */
    if (s_session.moved) {                       /* a cutscene walked her somewhere: she's there */
        if (s_session.floor != re_host()->player_floor()) show_room(1);   /* on another floor: the room again there */
        else {
            re_host()->place_player(s_session.x, s_session.z);
            re_host()->face_player(s_session.facing);
        }
        if ((s_session.raised || s_session.stairs.step) && RE_HOST_HAS(re_host(), set_player_height))
            re_host()->set_player_height(pe_re_session_height(&s_session));   /* a lift, or stairs she climbs */
        s_session.moved = 0;
    }
    if (s_playing && script_change == PE_RE_CAMERA) show_cut();
    if (!s_playing || movie_frame()) return 0;
    /* a room entered some other way (a test jump): its checkpoint once she's placed */
    if (re_host()->room_active() && (s_session.stage << 8 | s_session.room) != s_checkpoint_key) write_checkpoint(1);
    update_crash_note(0);
    if (s_report_pending && !re_host()->dialogue_busy() && !--s_report_pending) bug_report();
    sync_scene_controls();
    const int locked = scene_locked();
    apply_collision(0);
    {   /* a scene that holds her and never moves on (30 s): point the tester at Unstick, once */
        static uint32_t mark;
        static int still, hinted;
        if (locked && !s_movie_playing && !re_host()->dialogue_busy()) {
            const uint32_t now = pe_re_session_scene_mark(&s_session);
            if (now != mark) mark = now, still = 0, hinted = 0;
            else if (++still >= 30 * 60 && !hinted) {
                hinted = 1;
                pe_mod_log("pe_re_play", "a scene has held the player for 30 s without moving on (room %d-%02X)",
                           s_session.stage + 1, (unsigned)s_session.room);
                pe_toast("This scene seems stuck. Select > Help > Unstick scene.");
            }
        } else {
            still = 0;
        }
    }
    {   /* Square: the pocket, to use something here; Start: the status screen; Select: the pause menu */
        const int square = (s_room_buttons & RE_HOST_SQUARE) != 0, start = (s_room_buttons & RE_HOST_START) != 0,
                  select = (s_room_buttons & RE_HOST_SELECT) != 0;
        const int free = !locked && !s_climbing && !re_host()->dialogue_busy() && s_pick == PICK_NONE;
        /* Select works while a scene holds her too (Unstick scene), but not over a box or a movie */
        const int pausable = !s_climbing && !re_host()->dialogue_busy() && s_pick == PICK_NONE && !s_movie_playing &&
                             !s_session.run.movie_request;
        if (square && !s_square_held && free) open_pocket();
        else if (start && !s_start_held && free) open_status(1);
        else if (select && !s_select_held && pausable) open_pause();
        s_square_held = square, s_start_held = start, s_select_held = select;
    }
    const int cross = (s_room_buttons & RE_HOST_CROSS) != 0;
    int pressed = cross && !s_cross_held && !locked && !re_host()->dialogue_busy() && !pe_re_session_pushing(&s_session);
    s_cross_held = cross;
    const ReHost *host = re_host();
    const int climb = climb_frame(host, pressed);
    s_climbing = climb == 1;
    PeReClimbFrame at;
    if (s_climbing && RE_HOST_HAS(host, climb_frame) && host->climb_frame(&at)) {
        double at_x, at_z;
        int at_facing;
        host->player_pose(&at_x, &at_z, &at_facing);
        s_session.floor = host->player_floor();
        pe_re_session_climb_frame(&s_session, &at, at_x, at_z);
    }
    if (s_climbing) return 0;
    if (climb == 2) pressed = 0;                            /* consume Cross on finish frame, still refresh camera */
    double x, z;
    int facing;
    char why[200] = "";
    re_host()->player_pose(&x, &z, &facing);
    if (pe_re_play_battle_door_out(&facing)) pressed = 1;   /* the fight she left by a door is over: through it */
    s_session.facing = facing, s_session.floor = re_host()->player_floor();
    if (climb == 2) {                                       /* on a crate, perhaps: well onto it */
        pe_re_session_climbed(&s_session, x, z, s_session.floor);
        if (s_session.moved) host->place_player(x = s_session.x, z = s_session.z);
        s_session.moved = 0;
    }
    push_frame(host, locked, &x, &z);
    if (RE_HOST_HAS(host, prompt_show)) {
        const int show_prompt = !locked && !s_climbing && !s_ui_rich && s_pick == PICK_NONE &&
                                !host->dialogue_busy() && !s_movie_playing && !s_battle_paused &&
                                !host->native_menu_active();
        if (show_prompt) {
            PeReFieldPrompt prompt;
            if ((s_prompts && pe_re_session_peek_prompt(&s_session, x, z, &prompt)) ||
                (s_items_left && pe_re_session_items_prompt(&s_session, &prompt))) host->prompt_show(&prompt);
            else host->prompt_show(NULL);
        } else {
            host->prompt_show(NULL);
        }
    }
    s_session.confirm_pickups = s_confirm_pickups != 0;
    s_session.examine_near = s_examine_near != 0;
    const PeReChange step = pe_re_session_step(&s_session, s_store, x, z, pressed, why, sizeof why);
    if (s_session.moved && step != PE_RE_ROOM) {
        re_host()->place_player(s_session.x, s_session.z);
        if (s_session.run.shooting) re_host()->face_player(s_session.facing);
        x = s_session.x, z = s_session.z;
        s_session.moved = 0;
    }
    if (s_session.turned) {                      /* an examine turned her to what she looked at */
        if (step != PE_RE_ROOM) re_host()->face_player(s_session.facing);
        s_session.turned = 0;
    }
    if (RE_HOST_HAS(re_host(), set_player_water)) re_host()->set_player_water(s_session.run.player_water);
    if (RE_HOST_HAS(re_host(), set_tank_walk))
        re_host()->set_tank_walk(s_tank ? pe_re_tank_rule(s_session.game->game) : NULL);
    if (RE_HOST_HAS(re_host(), set_quick_turn))
        re_host()->set_quick_turn(s_tank && s_quick_turn ? pe_re_quick_turn_rule() : NULL);
    if (RE_HOST_HAS(re_host(), set_steer)) re_host()->set_steer(steer_rule());
    switch (step) {
    case PE_RE_CAMERA: show_room(1); break;
    case PE_RE_ROOM: through_door(); break;
    case PE_RE_SAID:
        say_or_ask();
        snprintf(s_status, sizeof s_status, "%s", s_session.said);
        break;
    case PE_RE_OFFER: ask_offered(); break;
    case PE_RE_ZONE: zone_handed(); break;          /* the pocket, an item box, a typewriter */
    case PE_RE_STAY:
        if (*why) snprintf(s_status, sizeof s_status, "That door: %s.", why);
        break;
    }
    if (!s_playing || pe_re_door_busy()) pe_re_play_battle_call_drop(), s_call_marks = 0;
    else {
        report_enemies();
        const int hers = !locked && re_host()->field_free() && !re_host()->dialogue_busy();
        s_call_marks = pe_re_play_battle_call_step(s_room_buttons, hers, (int)lasts);
        if (!hers && pe_re_session_held(&s_session) && !re_host()->dialogue_busy()) advance_enemies(x, z, s_session.floor);
        if (hers) {
            advance_enemies(x, z, s_session.floor);
            pe_re_play_battle_met();            /* (once the room's fights know the room) */
            static double foot_x, foot_z, foot_dist;
            static int foot_valid;
            static unsigned foot_room_loads, foot_cd;
            if (foot_cd > lasts) foot_cd -= lasts;
            else foot_cd = 0;
            if (!foot_valid || foot_room_loads != s_session.room_loads) {
                foot_x = x; foot_z = z; foot_dist = 0.0; foot_cd = 0;
                foot_valid = 1; foot_room_loads = s_session.room_loads;
            } else {
                const double moved = hypot(x - foot_x, z - foot_z);
                foot_x = x; foot_z = z;
                if (moved <= 1.0) {
                    foot_dist = 0.0;
                } else if (moved < 2000.0 && !pe_re_session_pushing(&s_session)) {
                    const int running = RE_HOST_HAS(re_host(), player_running) && re_host()->player_running();
                    const double stride = running ? 1750.0 : 950.0;
                    foot_dist += moved;
                    if (foot_dist >= stride && !foot_cd) {
                        foot_dist = 0.0;
                        foot_cd = running ? 20u : 26u;   /* ~3.0 steps/s run, ~2.3 steps/s walk (60 Hz vblanks) */
                        pe_re_session_walk_sound(&s_session, x, z, running);
                    }
                }
            }
        }
    }
    /* the survivors' grace after an escape runs in the field (D18) */
    if (s_playing && pe_re_play_battle_is_ready() && pe_re_play_battle_state()->phase == PE_RE_BATTLE_GRACE)
        pe_re_battle_step(pe_re_play_battle_state(), &s_session, x, z, 1, NULL, NULL, 0);
    if (s_playing && s_enabled) keep_saved();
    return 0;
}

/* Testing: stand in the middle of the room's next doorway, pickup or message zone (those its scripts
 * set up), one after another each time (the camera stays as it is). */
static int s_door_pick;
static PeRePlayDebugCtx debug_ctx(void) {
    PeRePlayDebugCtx c = {&s_session, s_store, &s_playing, s_battle_paused, s_movie_playing, s_climbing,
                          scene_locked(), &s_room_reported, &s_carry_weapons, &s_use_here, s_jump_stage,
                          s_jump_room, s_door_pick, s_status, sizeof s_status, show_room, room_shown,
                          save_token, save_token_name};
    return c;
}
static void to_zone(uint32_t tag, int kind, const char *what, int pick_door) {
    const PeRePlayDebugCtx c = debug_ctx();
    pe_re_play_debug_to_zone(&c, tag, kind, what, pick_door);
}
static void to_door(void) { to_zone(PE_IMP_LOGIC_DOOR, 0, "door", -1); }
/* Testing: whoever is played throws, if she can */
static void throw_now(void) {
    const ReHost *host = re_host();
    const PeReSubPlayer *sub = s_playing ? pe_re_sub_player(pe_re_session_pack(&s_session), (unsigned)s_session.player_id) : NULL;
    const int done = sub && sub->throws && RE_HOST_HAS(host, stand_in_gesture) && host->stand_in_gesture(sub->throws);
    pe_mod_log(MOD_ID, "throw: %s", done ? "she throws" : "nobody here can");
}
static void to_that_door(void) { to_zone(PE_IMP_LOGIC_DOOR, 0, "door", s_door_pick); }
static void next_round(void) {
    PeReMenuRound rounds[8];
    const int n = menu_rounds(rounds, 8);
    int at = 0;
    char text[160];
    const ReHost *host = re_host();
    if (!n || !RE_HOST_HAS(host, load_round) || !host->load_round) return;
    for (int k = 0; k < n; k++) if (rounds[k].loaded) at = k;
    for (int step = 1; step < n; step++) {
        const PeReMenuRound *e = &rounds[(at + step) % n];
        if (e->loaded || !e->count) continue;
        if (host->load_round(s_session.game->game, e->item, text, sizeof text)) return;
    }
}
static void to_pickup(void) { to_zone(PE_IMP_LOGIC_PICK, 0, "pickup", -1); }
static void to_message(void) { to_zone(PE_IMP_LOGIC_TRIG, PE_RE_SCE_MESSAGE, "message", -1); }
static void to_event(void) { to_zone(PE_IMP_LOGIC_TRIG, PE_RE_ZONE_EVENT, "event zone", -1); }
static void to_item_spot(void) { to_zone(PE_IMP_LOGIC_TRIG, PE_RE_ZONE_FLAG, "place to use an item", -1); }
static void to_item_box(void) { to_zone(PE_IMP_LOGIC_TRIG, PE_RE_ZONE_ITEMBOX, "item box", -1); }
static void to_typewriter(void) { to_zone(PE_IMP_LOGIC_TRIG, PE_RE_ZONE_SAVE, "typewriter", -1); }
static void give_ribbon(void) { const PeRePlayDebugCtx c = debug_ctx(); pe_re_play_debug_give_ribbon(&c); }
static void give_weapons(void) { const PeRePlayDebugCtx c = debug_ctx(); pe_re_play_debug_give_weapons(&c); }
static void give_use_here(void) { const PeRePlayDebugCtx c = debug_ctx(); pe_re_play_debug_give_use_here(&c); }
static void to_ledge(void) { const PeRePlayDebugCtx c = debug_ctx(); pe_re_play_debug_to_ledge(&c); }
static void to_ramp(void) { const PeRePlayDebugCtx c = debug_ctx(); pe_re_play_debug_to_ramp(&c); }
static void to_room(void) { const PeRePlayDebugCtx c = debug_ctx(); pe_re_play_debug_to_room(&c); }

static void refresh(void) { s_listed = 0, s_title_ui_synced = 0; list_games(); }
static void text_scripts(char *out, unsigned size) { pe_re_play_text_scripts(&s_session, s_playing, out, size); }
static void text_pocket(char *out, unsigned size) { pe_re_play_text_pocket(&s_session, s_playing, out, size); }
static void text_scene(char *out, unsigned size) { pe_re_play_text_scene(&s_session, s_playing, scene_locked(), out, size); }
static void text_status(char *out, unsigned size) { pe_re_play_text_status(&s_session, s_playing, s_status, out, size); }

static const char *scenario_name(void) { return pe_re_play_scenario_name(&s_session); }
static PeRePlayReportView report_view(void) {
    PeRePlayReportView v = {&s_session, s_playing, scene_locked(), s_movie_playing, s_status,
                            s_saved, sizeof s_saved, text_enemies};
    return v;
}
static void update_crash_note(int force) {
    const PeRePlayReportView v = report_view();
    pe_re_play_update_crash_note(&v, force);
}
static void bug_report(void) {
    char where[1200] = "";
    const PeRePlayReportView v = report_view();
    if (pe_re_play_write_bug_report(&v, where, sizeof where)) return;
    snprintf(s_status, sizeof s_status, "Bug report written: %s", where);
    say("Bug report saved. Add what happened to report.txt in its folder (F1 > Play imported games shows where).");
}

static int valid_host(const ReHost *host)
{
    return host && RE_HOST_HAS(host, bind_lifecycle) &&
        host->init && host->shutdown && host->show_room && host->hide_room &&
        host->room_active && host->room_fade && host->player_pose && host->player_floor &&
        host->place_player && host->face_player && host->position_blocked &&
        host->set_masks && host->set_player_size && host->player_scale &&
        host->set_placement_markers && host->set_placement_meshes && host->set_placement_idle &&
        host->set_placements && host->say && host->choose && host->dialogue_choice &&
        host->dialogue_busy && host->forget_dialogue && host->field_free && host->held_buttons &&
        host->consume_native_interact && host->native_menu_active;
}

int pe_re_play_init(const char *store) {
    const ReHost *host = re_host();
    if (!valid_host(host)) {
        pe_mod_log(MOD_ID, "missing required RE host callbacks");
        return 1;
    }
    if (!store || strlen(store) >= sizeof s_store) return 1;
    strcpy(s_store, store);
    re_host()->init(MOD_ID, s_store);
    re_host()->bind_lifecycle(MOD_ID, on_frame, on_save_read, on_new_game);
    pe_re_title_init(&s_title_ui);
    load_settings();
    pe_re_title_set_settings(&s_title_ui, &s_settings);
    s_title_ui_synced = 0;
    if (RE_HOST_HAS(host, bind_title)) host->bind_title(MOD_ID, on_title_ui_event, NULL);
    s_enabled = 0;
    s_registered = host->open_save_screen && RE_HOST_HAS(host, register_progress) &&
                   RE_HOST_HAS(host, enable_progress) && !host->register_progress(&s_progress, on_committed);
    s_room_event = pe_event_id(RE_PLAY_EVENT_ROOM), s_enemies_event = pe_event_id(RE_PLAY_EVENT_ENEMIES);
    pe_service_publish(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION, pe_re_play_battle_api(), MOD_ID);
    if (!s_registered) pe_mod_log(MOD_ID, "progress section not registered: imported games won't be saved");
    return 0;
}

void pe_re_play_shutdown(void) {
    pe_re_title_shutdown(&s_title_ui);
    stop();
    re_host()->shutdown();
}

static unsigned tuning_preset_count(void) { return (unsigned)pe_re_tuning_preset_count(); }
static const char *tuning_preset_name(unsigned i) { return pe_re_tuning_preset_name((int)i); }

const PeRePlayControls *pe_re_play_controls(void)
{
    static PeRePlayControls controls = {
        .pick = &s_game_pick,
        .game_count = game_count,
        .game_name = game_name,
        .player = &s_player,
        .masks = &s_masks,
        .size = &s_size,
        .start = start,
        .open_title = open_title,
        .resume = resume,
        .stop = player_stop,
        .placement_markers = &s_placement_markers,
        .placement_meshes = &s_placement_meshes,
        .placement_idle = &s_placement_idle,
        .to_door = to_door,
        .throw_now = throw_now,
        .to_pickup = to_pickup,
        .to_ramp = to_ramp,
        .to_ledge = to_ledge,
        .to_message = to_message,
        .to_item_spot = to_item_spot,
        .give_use_here = give_use_here,
        .to_typewriter = to_typewriter,
        .give_ribbon = give_ribbon,
        .all_weapons = &s_all_weapons,
        .give_weapons = give_weapons,
        .to_item_box = to_item_box,
        .to_event = to_event,
        .jump_stage = &s_jump_stage,
        .jump_room = &s_jump_room,
        .to_room = to_room,
        .door_pick = &s_door_pick,
        .to_that_door = to_that_door,
        .next_round = next_round,
        .refresh = refresh,
        .text_scene = text_scene,
        .text_status = text_status,
        .text_pocket = text_pocket,
        .text_scripts = text_scripts,
        .text_enemies = text_enemies,
        .enemy_debug_slot = &s_enemy_debug_slot,
        .text_enemy_movement = text_enemy_movement,
        .bug_report = request_bug_report,
        .melee_look = &s_melee_look,
        .door_skip = &s_door_skip,
        .tank = &s_tank,
        .items_left = &s_items_left,
        .map_keys = &s_map_keys,
        .confirm_pickups = &s_confirm_pickups,
        .prompts = &s_prompts,
        .tuning_preset = NULL, /* populated dynamically via pe_re_tuning_preset_ptr() */
        .tuning_preset_count = tuning_preset_count,
        .tuning_preset_name = tuning_preset_name,
    };
    controls.tuning_preset = pe_re_tuning_preset_ptr();
    controls.assist = pe_re_assist_level();
    controls.quick_turn = &s_quick_turn;
    controls.examine_near = &s_examine_near;
    controls.steer_corners = &s_steer_corners;
    controls.smooth_turn = &s_smooth_turn;
    controls.story = pe_re_story_switch();
    return &controls;
}

/* Accessors exported to pe_re_play_battle.c (pe_re_play_internal.h) */
PeReSession *pe_re_play_session_ptr(void) { return &s_session; }
int pe_re_play_is_playing(void) { return s_playing; }
int pe_re_play_is_room_reported(void) { return s_room_reported; }
int pe_re_play_is_battle_paused(void) { return s_battle_paused; }
PeReEnemyPlacement *pe_re_play_enemies_ptr(void) { return s_enemies; }
int *pe_re_play_nenemies_ptr(void) { return &s_nenemies; }
unsigned *pe_re_play_session_serial_ptr(void) { return &s_session_serial; }
PeReClock *pe_re_play_clock_ptr(void) { return &s_clock; }
PeReRunTimer *pe_re_play_run_timer_ptr(void) { return &s_run_timer; }
const PeReConfigSettings *pe_re_play_settings_ptr(void) { return &s_settings; }
unsigned *pe_re_play_held_room_ptr(void) { return &s_held_room; }
int pe_re_play_api_room(PeReRoomEvent *out) { return api_room(out); }
int pe_re_play_api_defeated(uint8_t killed_flag) { return api_defeated(killed_flag); }
int pe_re_play_api_defeated_slot(uint8_t slot) { return api_defeated_slot(slot); }
int pe_re_play_pause_for_battle(void) { return pause_for_battle(); }
void pe_re_play_resume_after_battle(void) { resume_after_battle(); }
int pe_re_play_encounter_position(double *x, double *z, int *floor) { return encounter_position(x, z, floor); }
int pe_re_play_encounter_reachable(double x, double z, double target_x, double target_z) { return encounter_reachable(x, z, target_x, target_z); }
int pe_re_play_encounter_boss(void) { return encounter_boss(); }
int pe_re_play_prepare_boss(uint8_t slot) { return prepare_boss(slot); }
