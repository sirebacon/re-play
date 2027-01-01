/* The "re_play" battle bridge service (re_play_api.h): connects room sessions to the encounter/battle host.
 * Split from pe_re_play.c so battle orchestration, tuning, feedback, and VFX stay modular. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_aside.h"
#include "pe_re_battle_call.h"
#include "pe_re_battle_pick.h"
#include "pe_re_play_internal.h"
#include "pe_imp_pictures.h"
#include "pe_re_assist.h"
#include "pe_re_battle.h"
#include "pe_re_clips.h"
#include "pe_re_diedemo.h"
#include "pe_re_door.h"
#include "pe_re_feedback.h"
#include "pe_re_game_pack.h"
#include "pe_re_wounds.h"
#include "pe_re_item_rules.h"
#include "pe_re_music.h"
#include "pe_re_reaction.h"
#include "pe_re_ride.h"
#include "pe_re_rules.h"
#include "pe_re_tuning.h"
#include "pe_re_walls.h"
#include "pe_re_drops.h"
#include "pe_re_owed.h"
#include "pe_re_shop.h"
#include "pe_mod_api.h"
#include "re_host.h"

#define MOD_ID "pe_re_play"
#define s_session (*pe_re_play_session_ptr())
#define s_playing pe_re_play_is_playing()
#define s_room_reported pe_re_play_is_room_reported()
#define s_battle_paused pe_re_play_is_battle_paused()
#define s_enemies pe_re_play_enemies_ptr()
#define s_nenemies (*pe_re_play_nenemies_ptr())
#define s_session_serial (*pe_re_play_session_serial_ptr())
#define s_clock (*pe_re_play_clock_ptr())
#define s_run_timer (*pe_re_play_run_timer_ptr())
#define s_settings (*pe_re_play_settings_ptr())
#define s_held_room (*pe_re_play_held_room_ptr())
#define api_room pe_re_play_api_room
#define api_defeated pe_re_play_api_defeated
#define api_defeated_slot pe_re_play_api_defeated_slot
#define pause_for_battle pe_re_play_pause_for_battle
#define resume_after_battle pe_re_play_resume_after_battle
#define encounter_position pe_re_play_encounter_position
#define encounter_reachable pe_re_play_encounter_reachable
#define encounter_boss pe_re_play_encounter_boss
#define prepare_boss pe_re_play_prepare_boss
#define report_effects pe_re_play_report_effects

static int s_shown_camera = -1;                            /* the room's camera the battle's picture is now */
static unsigned s_battle_serial;
static int battle_current(void) { return s_playing && s_battle_serial && s_battle_serial == s_session_serial; }
static void battle_owned(void) { s_battle_serial = s_session_serial; }

static int s_reaction_live;   /* a battle shows Aya in a clip of her own (api_battle_player_state) */
/* what a battle does to Aya besides her clip: where her state stands for its clip and its cues, the pad's
 * motors, and where she stands (the battle's host point) for her blood */
static PeReReactMemo s_react_memo;
static PeRePlayerClip s_react_clip;      /* the clip shown now, with its slide (battle_player_slide) */
static PeReCueMemo s_cue_memo;
static PeReRiders s_riders;      /* blood a blow started on her, moving with the part of her it is on */
static int her_part_room(void *ctx, unsigned part, int32_t out[3]);
static PeReRumble s_battle_rumble;
static int s_react_state = -1, s_battle_rumbling;
static unsigned s_react_frames;
static double s_aya_x, s_aya_z;

/* A battle's dead the room hasn't taken yet (slots, this session's): a player who stops the game before the
 * encounter side reports them keeps them beaten (pe_re_play_battle_owed_settle) */
static PeReOwed s_owed;
void pe_re_play_battle_owed_paid(uint8_t slot) { pe_re_owed_paid(&s_owed, slot); }

/* The foes she ran from in this room, with their wounds (this visit's): RE2 keeps an enemy's work until she leaves */
static PeReWounds s_wounds;
void pe_re_play_battle_room_left(void) { pe_re_wounds_forget(&s_wounds); }

/* The player stops (to the title, or out): the dead still owed go into the room's record before it is kept
 * for Continue. Not on a Game Over, where the room starts again as she came into it. */
void pe_re_play_battle_owed_settle(void) {
    const uint32_t owed = pe_re_owed_take(&s_owed, s_session.stage, s_session.room);
    if (!s_playing || !s_session.game) return;
    for (int i = 0; i < s_nenemies; i++)
        if (s_enemies[i].slot < 32 && (owed & (1u << s_enemies[i].slot)) &&
            !pe_re_session_beaten(&s_session, s_enemies[i].slot, s_enemies[i].killed_flag))
            pe_mod_log(MOD_ID, "stop: slot %u's defeat kept before the battle reported it", (unsigned)s_enemies[i].slot);
}

static int api_canister_defeat(uint8_t slot) {
    if (!s_playing || !s_room_reported || s_battle_paused || !re_host()->room_active() || pe_re_door_busy()) return -1;
    for (int i = 0; i < s_nenemies; i++) {
        if (s_enemies[i].slot == slot) {
            const int r = pe_re_session_canister_win(&s_session, slot, s_enemies[i].killed_flag);
            if (!r) pe_re_play_battle_owed_paid(slot);
            return r;
        }
    }
    return -1;
}
static const char *api_enemy_archive(void) {
    const PeReGamePack *pack = s_playing ? pe_re_session_pack(&s_session) : NULL;
    /* the game's own archive by player (RE2: Leon and HUNK, or Claire); Sce_em_set's Model_type
     * controls animation handling */
    return pack && pack->enemy_archive ? pack->enemy_archive(s_session.player) : NULL;
}
static int api_enemy_room_move(unsigned slot, char *asset, size_t size) {
    return s_playing ? pe_re_session_enemy_room_move(&s_session, slot, asset, size) : -1;
}
static int api_battle_result(const PeReBattleResult *result)
{
    if (!result || !result->game || !result->defeated_slots) return -1;
    PeReRoomEvent room;
    if (api_room(&room)) return 0;
    if (strcmp(result->game, room.game) || result->stage != room.stage || result->room != room.room) return -1;
    int applied = 0;
    for (unsigned slot = 0; slot < PE_RE_ENEMIES_MAX; ++slot) {
        const unsigned bit = 1u << slot;
        if (!(result->defeated_slots & bit)) continue;
        if ((result->canister_slots & bit) && !api_canister_defeat((uint8_t)slot)) {
            ++applied;
            continue;
        }
        applied += !api_defeated_slot((uint8_t)slot);
    }
    return applied ? applied : -1;
}

static double api_units_per_pe_unit(void) {
    const ReHost *host = re_host();
    return s_playing && host->player_scale ? host->player_scale() : 0;
}

static int api_in_view(const PeReEnemyPlacement *e) {
    const ReHost *host = re_host();
    if (!s_playing || host->struct_size < offsetof(ReHost, in_view) + sizeof host->in_view || !host->in_view) return -1;
    return host->in_view(e->x, e->y, e->z);
}

static int api_room_extent(double *x0, double *z0, double *x1, double *z1) {
    const ReHost *host = re_host();
    const PeRe2RoomCollision *c = s_playing && RE_HOST_HAS(host, room_collision) ? host->room_collision() : NULL;
    if (!c || !c->count) return -1;
    *x0 = *z0 = 1e9, *x1 = *z1 = -1e9;
    for (unsigned i = 0; i < c->count; i++) {
        const PeRe2Collider *e = &c->entries[i];
        const double a = e->x0 < e->x1 ? e->x0 : e->x1, b = e->x0 < e->x1 ? e->x1 : e->x0;
        const double p = e->z0 < e->z1 ? e->z0 : e->z1, q = e->z0 < e->z1 ? e->z1 : e->z0;
        if (a < *x0) *x0 = a;
        if (b > *x1) *x1 = b;
        if (p < *z0) *z0 = p;
        if (q > *z1) *z1 = q;
    }
    return 0;
}

static int api_vram_reserved(int *out, int max) {
    const ReHost *host = re_host();
    if (!s_playing || host->struct_size < offsetof(ReHost, vram_reserved) + sizeof host->vram_reserved ||
        !host->vram_reserved) return 0;
    return host->vram_reserved(out, max);
}

/* The battle director (docs/RE_PLAY_BATTLES.md, layer 2): one battle at a time, with the room's
 * grace periods after it. The PE adapter drives it through the API below; RE play steps its grace
 * on field frames. */
static PeReBattle s_battle;
static int s_battle_ready;

static PeReBattle *battle(void) {
    if (!s_battle_ready) pe_re_battle_init(&s_battle), s_battle_ready = 1;
    return &s_battle;
}

/* A session begins: its own serial, no battle yet, and a director with nothing of the last one's
 * (rooms, grace, joined foes; the F1 settings stay). */
void pe_re_play_battle_session_begins(void) {
    if (!++s_session_serial) ++s_session_serial;
    s_battle_serial = 0;
    s_owed = (PeReOwed){0};
    pe_re_wounds_forget(&s_wounds);
    s_nenemies = 0;
    pe_re_run_restart(&s_run_timer);
    s_held_room = 0;
    pe_re_battle_reset(battle());
}

static int battle_in_view(const PeReEnemyPlacement *e) {
    const ReHost *host = re_host();
    if (host->struct_size < offsetof(ReHost, in_view) + sizeof host->in_view || !host->in_view) return -1;
    return host->in_view(e->x, e->y, e->z);
}

static void report_bystanders(const PeReBattle *b, const PeReEnemyPlacement *enemies, int n) {
    const ReHost *host = re_host();
    if (!RE_HOST_HAS(host, battle_bystanders)) return;
    uint32_t mask = 0, alerts = 0, onlookers = 0;
    for (int i = 0; i < n; ++i) {
        const PeReEnemyPlacement *e = &enemies[i];
        if (e->slot == 0xFF) onlookers |= RE_HOST_PARTNER;  /* she waits it out beside her */
        if (e->slot >= PE_RE_ENEMIES_MAX || e->slot >= 32) continue;
        const PeReBattleFoeState state = b->foe[e->slot].state;
        if ((state == PE_RE_BATTLE_FOE_NONE || state == PE_RE_BATTLE_FOE_DEAD) && b->rules->onlooker && b->rules->onlooker(&s_session, e))
            onlookers |= 1u << e->slot;
        if (((b->pending_actors & (1u << e->slot)) || state == PE_RE_BATTLE_FOE_NONE ||
             state == PE_RE_BATTLE_FOE_QUEUED || state == PE_RE_BATTLE_FOE_LEFT) &&
            b->rules->combatant(&s_session, e)) {
            mask |= 1u << e->slot;
            if (state == PE_RE_BATTLE_FOE_QUEUED || b->alert[e->slot] || b->investigating[e->slot])
                alerts |= 1u << e->slot;
        }
    }
    if (mask | onlookers) host->set_placements(enemies, n);
    host->battle_bystanders(mask, alerts);
    if (RE_HOST_HAS(host, battle_onlookers)) host->battle_onlookers(onlookers);
}

void pe_re_play_battle_cues_off(void);
#define battle_cues_off pe_re_play_battle_cues_off
static struct { int on, facing, clear; unsigned loads; } s_door_out;     /* api_battle_door */
static int api_battle_begin(uint8_t lead_slot, uint8_t *slots, int max) {
    s_door_out.on = s_door_out.clear = 0;
    PeReEnemyPlacement enemies[PE_RE_ENEMIES_MAX];
    if (!s_playing || !s_session.game) return -1;
    const PeReBattleRules *rules = pe_re_battle_rules(s_session.game->game);
    const int n = pe_re_session_enemies(&s_session, enemies, PE_RE_ENEMIES_MAX);
    for (int i = 0; i < n; i++)
        if (enemies[i].slot == lead_slot) {
            PeReBattle *b = battle();
            b->reachable = encounter_reachable;
            if (pe_re_battle_begin(b, &s_session, rules, &enemies[i], battle_in_view)) return -1;
            battle_owned();
            s_session.strikes.epoch++;
            s_shown_camera = -1;
            s_session.run.em_spit_may = s_session.run.em_spat = 0;
            battle_cues_off();
            pe_re_play_battle_call_drop();
            report_bystanders(b, enemies, n);
            int count = 0;
            for (int k = 0; k < b->initial_count && count < max; k++) slots[count++] = b->initial_slots[k];
            return count;
        }
    return -1;
}


/* One frame of the pad's motors for what the battle does to Aya; off with the option screen's
 * VIBRATION OFF */
static void battle_rumble(void) {
    const ReHost *host = re_host();
    int small = 0, large = 0;
    const int running = pe_re_rumble_step(&s_battle_rumble, &small, &large);
    if (s_settings.vibration_off) small = large = 0;
    if (RE_HOST_HAS(host, rumble) && (running || s_battle_rumbling)) host->rumble(small, large);
    s_battle_rumbling = running;
}

/* The room's own models in the battle's picture: by the camera the battle shows, and the water parting about everyone
 * where the battle has them */
static void report_objects(double aya_x, double aya_z) {
    int16_t was[1 + PE_RE_ENEMIES_MAX][2];
    PeReScdRun *run = &s_session.run;
    const int camera = s_session.camera, held = s_session.picture_held;
    for (int i = 0; i <= PE_RE_ENEMIES_MAX; i++) {
        int16_t *w = run->works[i ? 1 + i : 0];
        const PeReBattleFoe *f = i ? &battle()->foe[i - 1] : NULL;
        was[i][0] = w[PE_RE_MEMBER_POS_X], was[i][1] = w[PE_RE_MEMBER_POS_Z];
        if (f && f->state != PE_RE_BATTLE_FOE_JOINED) continue;
        w[PE_RE_MEMBER_POS_X] = (int16_t)lround(f ? f->x : aya_x), w[PE_RE_MEMBER_POS_Z] = (int16_t)lround(f ? f->z : aya_z);
    }
    if (s_shown_camera >= 0) s_session.camera = s_shown_camera, s_session.picture_held = 0;
    pe_re_play_report_objects(0);
    s_session.camera = camera, s_session.picture_held = held;
    for (int i = 0; i <= PE_RE_ENEMIES_MAX; i++) {
        int16_t *w = run->works[i ? 1 + i : 0];
        w[PE_RE_MEMBER_POS_X] = was[i][0], w[PE_RE_MEMBER_POS_Z] = was[i][1];
    }
}

/* What the partner goes by of the player in a fight: whether she stands, walks or runs (RE2's steps are of 100 and over
 * at a run) */
static void partner_moves(double aya_x, double aya_z) {
    enum { STEPS = 10, RUNS = 100 };
    static double was[2];
    static unsigned serial;
    const double went = serial == s_battle_serial ? hypot(aya_x - was[0], aya_z - was[1]) : 0;
    serial = s_battle_serial, was[0] = aya_x, was[1] = aya_z;
    s_session.partner.player_moves = went >= RUNS ? 2 : went >= STEPS ? 1 : 0;
    s_session.partner.fight = 1;
    for (int i = 0; i < PE_RE_ENEMIES_MAX; i++)
        if (battle()->foe[i].state == PE_RE_BATTLE_FOE_DEAD) s_session.partner.in |= 1u << i, s_session.partner.foe[i].dead = 1;
        else if (battle()->foe[i].state != PE_RE_BATTLE_FOE_JOINED) s_session.partner.in &= ~(1u << i);
}

static int api_battle_point(int to_room, double x, double z, double *out_x, double *out_z);
static int api_battle_step(double aya_x, double aya_z, int time_runs, PeReEnemyPlacement *joins, int max) {
    PeReBattleEvent ev[PE_RE_ENEMIES_MAX];
    PeReEnemyPlacement enemies[PE_RE_ENEMIES_MAX];
    if (!battle_current()) return 0;
    s_aya_x = aya_x, s_aya_z = aya_z;
    battle_rumble();
    if (s_battle_paused && time_runs) {   /* the room's effects (an enemy's blood) run with the battle's clock */
        s_session.run.em_spit_her.on = 1;
        s_session.run.em_spit_her.x = (int16_t)lround(aya_x), s_session.run.em_spit_her.z = (int16_t)lround(aya_z);
        pe_re_riders_step(&s_riders, &s_session.run.esp, her_part_room, NULL);   /* her blood goes where she went */
        pe_re_session_effects_step(&s_session);
        s_session.run.em_spit_her.on = 0;
        report_effects();
        const ReHost *host = re_host();
        const int lit = pe_re_scd_glowing(&s_session.run);
        PeReRoomLight light;
        const int cut = pe_re_scd_room_light(s_session.logic, &s_session.run, s_session.camera, &light);
        if (lit >= 0 && cut)   /* it moves about in the battle, and its light with it */
            light.light[2].pos[0] = (int16_t)lround(battle()->foe[lit].x), light.light[2].pos[2] = (int16_t)lround(battle()->foe[lit].z);
        /* a shot's flash (pe_re_gun_light.h), ahead of her in the room the way she faces in the battle */
        static int flashed;
        double rx = aya_x, rz = aya_z;
        api_battle_point(1, aya_x, aya_z, &rx, &rz);
        const int facing = RE_HOST_HAS(host, battle_facing) ? host->battle_facing() : -1;
        const PeReGamePack *pack = pe_re_session_pack(&s_session);
        const int flash = pe_re_gun_light_frame(&s_session.run.gun_light, pack ? pack->gun_light : NULL,
                                                cut ? &light : NULL, rx, rz,
                                                facing < 0 ? s_session.cdir_y : (facing + 1024) & 4095);
        pe_re_gun_light_take(&s_session.run.gun_light, &s_session.run.esp);
        if (cut && (lit >= 0 || flash || flashed) && RE_HOST_HAS(host, set_room_light)) host->set_room_light(&light);
        flashed = flash;
        pe_re_music_battle_effects(&s_session);
    }
    if (s_battle_paused && time_runs) {   /* the partner goes on following her */
        const ReHost *host = re_host();
        const int facing = RE_HOST_HAS(host, battle_facing) ? host->battle_facing() : -1;
        const int dir = facing < 0 ? s_session.cdir_y : (facing + 1024) & 4095;    /* pe_re_facing_of's other way */
        partner_moves(aya_x, aya_z);
        if (pe_re_session_partner_step(&s_session, aya_x, aya_z, dir)) pe_re_play_report_partner();
        s_session.partner.fires = 0;
    }
    if (s_battle_paused) report_objects(aya_x, aya_z);
    const int n = pe_re_battle_step(battle(), &s_session, aya_x, aya_z, time_runs, battle_in_view, ev,
                                    max < PE_RE_ENEMIES_MAX ? max : PE_RE_ENEMIES_MAX);
    const int placed = pe_re_session_enemies(&s_session, enemies, PE_RE_ENEMIES_MAX);
    report_bystanders(battle(), enemies, placed);
    int count = 0;
    for (int i = 0; i < n; i++) {
        if (ev[i].kind != PE_RE_BATTLE_EV_JOIN || count >= max) continue;
        for (int k = 0; k < placed; k++)
            if (enemies[k].slot == ev[i].slot) { joins[count++] = enemies[k]; break; }
    }
    return count;
}

static int api_battle_point(int to_room, double x, double z, double *out_x, double *out_z);

/* The room's effects as they stand, to the host to draw. TRANS.C draws none whose place is outside the
 * area of the camera in use (Hit_ck_point4 on Cccut), as hide_outside_camera does the enemies; in a
 * battle the camera is the host's, which hides them itself (pe_re_stage_battle_hides). */
void pe_re_play_report_effects(void) {
    const ReHost *host = re_host();
    if (host->struct_size < offsetof(ReHost, set_effects) + sizeof host->set_effects || !host->set_effects) return;
    PeReEffect effects[PE_RE_EFFECT_MAX];
    const int count = pe_re_scd_effects(&s_session.run, effects);
    const int camera = pe_re_session_picture_camera(&s_session);
    for (int i = 0; i < count && !battle_current(); i++) {
        double x = effects[i].x, z = effects[i].z;
        if ((effects[i].attachment & 0xe0) == 0xc0) {       /* x, y, z are in the enemy part's space */
            const int16_t *work = s_session.run.works[2 + effects[i].target];
            x = work[PE_RE_MEMBER_POS_X], z = work[PE_RE_MEMBER_POS_Z];
        }
        effects[i].hidden = !pe_re_in_camera_area(s_session.logic, &s_session.run, camera, x, z);
    }
    host->set_effects(s_session.logic, effects, count);
}

/* PeRePlayApi.battle_effect: an enemy's effect (its blood) started in the held room's pool, at the
 * battle's host point taken to the room, `up` above the player's floor (y grows downward) */
static int effect_place(double x, double z, double up, int16_t pos[3]) {
    double rx, rz;
    if (!battle_current() || !s_battle_paused || api_battle_point(1, x, z, &rx, &rz)) return -1;
    const double y = s_session.run.works[0][PE_RE_MEMBER_POS_Y] - up;
    const double at[3] = {rx, y, rz};
    for (int k = 0; k < 3; k++) pos[k] = (int16_t)fmax(-32768, fmin(32767, lround(at[k])));
    return 0;
}
static int api_battle_effect(double x, double z, double up, uint32_t bit, int dir) {
    int16_t pos[3];
    if (effect_place(x, z, up, pos)) return -1;
    return pe_re_session_effect_start(&s_session, bit, (uint32_t)dir & 4095u, pos);
}

/* Where part `part` of the game's player is on the host's player now, in the held room (pe_re_ride.h's PeReRideAt):
 * the host's battle_player_part taken to the room as effect_place takes a point */
static int her_part_room(void *ctx, unsigned part, int32_t out[3]) {
    (void)ctx;
    const ReHost *host = re_host();
    double x, z, up, rx, rz;
    if (!RE_HOST_HAS(host, battle_player_part) || !host->battle_player_part(part, &x, &z, &up) ||
        api_battle_point(1, x, z, &rx, &rz))
        return 0;
    out[0] = (int32_t)lround(rx), out[1] = (int32_t)lround(s_session.run.works[0][PE_RE_MEMBER_POS_Y] - up),
    out[2] = (int32_t)lround(rz);
    return 1;
}
/* A game's blood on her: on part `part` of her body (-1 none) when the host knows where that is, carried with it
 * from then on; else at `up` over her feet, where she stands */
static int her_blood(const PeReCue *c, int behind) {
    const int part = (int)c->c - 1;
    const uint32_t bit = (uint32_t)c->a;
    const ReHost *host = re_host();
    const int yaw = RE_HOST_HAS(host, battle_facing) ? host->battle_facing() : -1;
    const int faces = yaw < 0 ? s_session.cdir_y : yaw + 1024, way = faces + (c->about && behind ? 2048 : 0);
    const double a = way * 3.14159265358979323846 / 2048;
    const int off[3] = {(int)lround(cos(a) * c->off[0] + sin(a) * c->off[2]), c->off[1], (int)lround(cos(a) * c->off[2] - sin(a) * c->off[0])};
    int32_t at[3];
    if (part >= 0 && battle_current() && s_battle_paused && her_part_room(NULL, (unsigned)part, at)) {
        int16_t pos[3];
        for (int k = 0; k < 3; k++) pos[k] = (int16_t)fmax(-32768, fmin(32767, at[k] + off[k]));
        const int slot = pe_re_session_effect_slot(&s_session, bit, (uint32_t)c->dir & 4095u, pos);
        if (slot < 0) return -1;
        pe_re_riders_add(&s_riders, &s_session.run.esp, (unsigned)slot, (unsigned)part, at);
        return 0;
    }
    return api_battle_effect(s_aya_x, s_aya_z, c->b, bit, 0);
}

static int api_battle_effect_on(uint8_t slot, unsigned part, uint32_t bit, int dir) {
    if (!battle_current() || slot >= PE_RE_ENEMIES_MAX || part >= 32) return -1;
    pe_re_scd_enemy_blood(&s_session.run, slot, (int)part, bit, dir);
    return 0;
}

/* The held room's walls in a battle, and the classes the game's rules name for shots and rounds. */
static const PeRe2RoomCollision *battle_walls(unsigned *shot, unsigned *round) {
    const ReHost *host = re_host();
    const PeReBattleRules *rules = s_session.game ? pe_re_battle_rules(s_session.game->game) : NULL;
    if (!rules || !RE_HOST_HAS(host, room_collision)) return NULL;
    if (shot) *shot = rules->shot_walls;
    if (round) *round = rules->round_walls;
    return host->room_collision();
}
static int api_battle_shot_blocked(double x0, double z0, double up0, double x1, double z1, double up1) {
    int16_t a[3], b[3];
    unsigned att = 0;
    const PeRe2RoomCollision *walls = battle_walls(&att, NULL);
    if (!walls || effect_place(x0, z0, up0, a) || effect_place(x1, z1, up1, b)) return -1;
    const int pa[3] = {a[0], a[1], a[2]}, pb[3] = {b[0], b[1], b[2]};
    return att && pe_re_walls_between(walls, pa, pb, att, 1);
}
static int api_battle_round_inside(double x, double z, double up, int radius) {
    int16_t at[3];
    unsigned att = 0;
    const PeRe2RoomCollision *walls = battle_walls(NULL, &att);
    if (!walls || effect_place(x, z, up, at)) return -1;
    const int p[3] = {at[0], at[1], at[2]};
    return att && pe_re_walls_inside(walls, p, radius, att);
}

static int (*s_burns)(double x, double z, double up, int dir, int reach);
static int flame_burns(const int32_t pos[3], int dir, int reach) {
    double x, z;
    if (!s_burns || !battle_current() || api_battle_point(0, pos[0], pos[2], &x, &z)) return 0;
    return s_burns(x, z, s_session.run.works[0][PE_RE_MEMBER_POS_Y] - pos[1], dir, reach);
}
static int api_battle_fire(double x, double z, double up, int dir,
                           int (*burns)(double x, double z, double up, int dir, int reach)) {
    int16_t pos[3];
    if (effect_place(x, z, up, pos)) return -1;
    s_burns = burns;
    pe_re_esp_on_fire(flame_burns);
    return pe_re_session_flame_burst(&s_session, pos, dir & 4095);
}

static int (*s_flame_burns)(double x, double z, double up, int dir);
static int thrown_burns(const int32_t pos[3], int dir) {
    double x, z;
    if (!s_flame_burns || !battle_current() || api_battle_point(0, pos[0], pos[2], &x, &z)) return 0;
    return s_flame_burns(x, z, s_session.run.works[0][PE_RE_MEMBER_POS_Y] - pos[1], dir);
}
static int api_battle_flames(int frame, double x, double z, double up, int dir, int rise,
                             int (*burns)(double x, double z, double up, int dir)) {
    int16_t pos[3];
    if (effect_place(x, z, up, pos)) return -1;
    s_flame_burns = burns;
    pe_re_esp_on_flame(thrown_burns);
    return pe_re_session_flamethrower(&s_session, frame, pos, dir & 4095, rise);
}

static void api_battle_foe_moved(uint8_t slot, double x, double z) {
    if (battle_current()) pe_re_battle_foe_moved(battle(), slot, x, z);
}
static void api_battle_foe_stands(uint8_t slot, int y, int dir, unsigned type, int goes_on) {
    if (battle_current()) pe_re_battle_foe_stands(battle(), slot, y, dir, type, goes_on);
}
static int api_battle_spit(uint8_t slot, double x, double z, double up, uint32_t effect, int dir) {
    int16_t pos[3];
    if (effect_place(x, z, up, pos)) return -1;
    return pe_re_session_spit_start(&s_session, slot, effect, (uint32_t)dir & 4095u, pos);
}
static int api_battle_spat(uint8_t slot, int may, int *life, int *poison) {
    PeReScdRun *run = &s_session.run;
    if (!battle_current() || slot >= 16) return 0;
    const uint16_t bit = (uint16_t)(1u << slot);
    const int hit = may && run->em_spat & bit;
    run->em_spat &= (uint16_t)~bit, run->em_spit_may &= (uint16_t)~bit;
    if (!hit) {
        if (may) run->em_spit_may |= bit;
        return 0;
    }
    *life = run->em_spat_life[slot], *poison = (run->em_spat_poison & bit) != 0;
    return 1;
}
static int api_battle_foe_kind(uint8_t slot);
static double s_target[2];                    /* the player's chosen target, in the room */
static int s_target_on;
static int api_battle_partner(uint8_t slot, const PeRePartnerFoe *me, double player_dist, PeRePartner *out) {
    PeReScdRun *run = &s_session.run;
    const int16_t *w = run->works[1];
    if (!me || !out || !battle_current() || slot >= PE_RE_ENEMIES_MAX || !s_session.game) return 0;
    if (!pe_re_scd_partner_following(run, &s_session.progress.flags) || run->em_dead[slot]) return 0;
    PeRePartnerFoe *foe = &s_session.partner.foe[slot];
    *foe = *me, foe->x = battle()->foe[slot].x, foe->z = battle()->foe[slot].z;
    foe->y = w[PE_RE_MEMBER_POS_Y] + me->y;              /* (told as over her floor: up is less) */
    foe->players = s_target_on && hypot(foe->x - s_target[0], foe->z - s_target[1]) < 100;
    s_session.partner.in |= 1u << slot;
    const double x = w[PE_RE_MEMBER_POS_X], z = w[PE_RE_MEMBER_POS_Z];
    const PeReGamePack *pack = pe_re_session_pack(&s_session);
    *out = (PeRePartner){.facing = w[PE_RE_MEMBER_CDIR_Y] & 4095, .life = pe_re_scd_partner_life(&s_session.progress.flags),
                         .open = pe_re_session_partner_open(&s_session)};
    if (api_battle_point(0, x, z, &out->x, &out->z)) return 0;
    out->wanted = pack && pack->partner_wanted && w[PE_RE_MEMBER_ROUTINE0] < 6 &&
                  pack->partner_wanted(&s_session, slot, (unsigned)api_battle_foe_kind(slot), hypot(x - foe->x, z - foe->z), player_dist);
    out->hit = s_session.partner.hit[slot].damage, out->column = s_session.partner.hit[slot].column;
    s_session.partner.hit[slot].damage = 0;
    return 1;
}
static int api_battle_partner_hurt(uint8_t slot, int damage, int how) {
    if (!battle_current() || !pe_re_session_partner_struck(&s_session, slot, damage, how)) return 0;
    pe_mod_log(MOD_ID, "battle: the partner is hit for %d of 200 by slot %u, %d left", damage, (unsigned)slot,
               pe_re_scd_partner_life(&s_session.progress.flags));
    return 1;
}
static int partner_died(void) {
    const PeReScdRun *run = &s_session.run;
    return s_playing && run->works[1][0] && run->works[1][PE_RE_MEMBER_ROUTINE0] == 7 &&
           pe_re_flag(&s_session.progress.flags, PE_RE_FG_SYSTEM, PE_RE_SYS_GAME_OVER);
}
int pe_re_play_partner_died(void) { return partner_died(); }
static int api_battle_partner_lost(void) { return battle_current() && partner_died(); }
/* A foe's kill counts once: it pays the preset's BP for its kind (pe_re_shop.h) */
/* The rare drop's generator: seeded once, moved on by every kill and by each session's number, so a
 * reload doesn't replay the same luck */
static uint32_t s_drop_rng;
static int drop_carried(uint16_t item, void *user) {
    const ReHost *host = user;
    return RE_HOST_HAS(host, ammo_carried) && host->ammo_carried(item) > 0;
}
/* A body that stays is the room's from here on, so it lies there through the victory too */
static void lay_body(uint8_t slot) {
    if (!pe_re_battle_leaves_body(battle(), &s_session, slot)) return;
    PeReEnemyPlacement enemies[PE_RE_ENEMIES_MAX];
    int n = pe_re_session_enemies(&s_session, enemies, PE_RE_ENEMIES_MAX);
    for (int i = 0; i < n; i++)
        if (enemies[i].slot == slot) pe_re_session_beaten(&s_session, slot, enemies[i].killed_flag);
    pe_re_play_report_partner();                           /* (the bodies' poses with hers) */
    n = pe_re_session_enemies(&s_session, enemies, PE_RE_ENEMIES_MAX);
    report_bystanders(battle(), enemies, n);
}

static void api_battle_foe_died(uint8_t slot) {
    if (!battle_current() || !pe_re_battle_foe_died(battle(), slot) || !s_session.game) return;
    pe_re_wounds_drop(&s_wounds, slot);
    lay_body(slot);
    const ReHost *host = re_host();
    const char *game = s_session.game->game;
    PeReBossPart part;
    if (pe_re_session_boss_part(&s_session, slot, &part) && !part.last) return;   /* not dead: it changes */
    pe_re_owed_add(&s_owed, slot, s_session.stage, s_session.room);
    const int points = pe_re_kill_points(game, api_battle_foe_kind(slot));
    if (points > 0 && RE_HOST_HAS(host, add_points)) host->add_points((unsigned)points);
    PeReDrop drop;
    if (!RE_HOST_HAS(host, ammo_carried) || !RE_HOST_HAS(host, give_drop)) return;
    s_drop_rng ^= s_session_serial * 0x9E3779B9u;
    if (!pe_re_drop_roll_game(game, &s_drop_rng, drop_carried, (void *)host, &drop)) return;
    const int given = host->give_drop(drop.item, drop.rounds);
    pe_mod_log("pe_re_play", "drop: kill in slot %u dropped %u of item 0x%02X%s", (unsigned)slot,
               (unsigned)drop.rounds, (unsigned)drop.item, given > 0 ? "" : " (refused: full or no gun for it)");
}
/* The pad's motors off and the memo of Aya's state and its cues cleared: a battle's start and end */
void pe_re_play_battle_cues_off(void) {
    const ReHost *host = re_host();
    if (s_battle_rumbling && RE_HOST_HAS(host, rumble)) host->rumble(0, 0);
    pe_re_rumble_clear(&s_battle_rumble);
    s_battle_rumbling = 0, s_react_state = -1, s_react_frames = 0;
    memset(&s_cue_memo, 0, sizeof s_cue_memo);
    pe_re_riders_clear(&s_riders);
    memset(&s_react_memo, 0, sizeof s_react_memo);
    s_react_memo.lie_step = -1;
}
/* The room's picture is back a moment before the room itself (the encounter side puts her back once the game's
 * field is free again), which is when its beaten enemies count as beaten: until then it shows without them.
 * The fight is over, so whoever is left stands as the room has them, with no fight's mark over them: none
 * waits to join a fight that has ended, nor watches it (RE2 has no battle, and no such marks). */
static uint32_t beaten_in(const PeReBattle *b) {
    uint32_t beaten = 0;
    for (unsigned k = 0; k < PE_RE_ENEMIES_MAX; k++)
        if (b->foe[k].state == PE_RE_BATTLE_FOE_DEAD && !(s_session.run.em_prone >> k & 1)) beaten |= 1u << k;
    return beaten;
}
static void show_without_beaten(const PeReBattle *b, uint32_t beaten) {
    const ReHost *host = re_host();
    PeReEnemyPlacement enemies[PE_RE_ENEMIES_MAX];
    const int n = pe_re_session_enemies(&s_session, enemies, PE_RE_ENEMIES_MAX);
    int left = 0;
    uint32_t shown = 0;                                     /* those the room shows */
    for (int i = 0; i < n; i++) {
        const PeReEnemyPlacement *e = &enemies[i];
        if (e->slot < PE_RE_ENEMIES_MAX && (beaten >> e->slot & 1)) continue;
        if (e->slot == 0xFF) shown |= RE_HOST_PARTNER;
        else if (e->slot < 32 && b->rules && (b->rules->combatant(&s_session, e) ||
                                               (b->rules->onlooker && b->rules->onlooker(&s_session, e))))
            shown |= 1u << e->slot;
        enemies[left++] = *e;
    }
    host->set_placements(enemies, left);
    if (!RE_HOST_HAS(host, battle_bystanders)) return;
    if (RE_HOST_HAS(host, battle_onlookers)) host->battle_bystanders(0, 0), host->battle_onlookers(shown);
    else host->battle_bystanders(shown & ~RE_HOST_PARTNER, 0);
}

/* (after the battle's end, so that those who got away stand where it left them: pe_re_battle_end) */
static void api_battle_end(int escaped) {
    battle_cues_off();
    /* once only: a second end has no fight left, and would show the beaten back in the held room */
    if (!battle_current() || pe_re_battle_encounter_allowed(battle())) return;
    const uint32_t beaten = beaten_in(battle());
    pe_re_battle_end(battle(), &s_session, escaped);
    if (s_battle_paused) show_without_beaten(battle(), beaten);
    memset(&s_session.partner, 0, sizeof s_session.partner);
}
/* The host came back from a battle it never closed (it failed to open, or it was cut off): the fight ends
 * here, as nobody's escape, so the next one can start. Left open, the director refuses every fight after it
 * (pe_re_battle_field and pe_re_battle_begin wait for IDLE or GRACE). Those it reported beaten stay beaten. */
void pe_re_play_battle_close_open(void) {
    if (!battle_current() || pe_re_battle_encounter_allowed(battle())) return;
    pe_mod_log(MOD_ID, "battle: the host came back without closing the fight; it ends here");
    api_battle_end(0);
}

static int api_battle_target_order(uint8_t *slots, int max) {
    return battle_current() ? pe_re_battle_target_order(battle(), slots, max) : 0;
}
static int api_battle_encounter_allowed_for(uint8_t slot) {
    return s_playing ? pe_re_battle_encounter_allowed_for(battle(), &s_session, slot) : 1;
}
static void api_battle_settings(double seconds, double distance, int halve) {
    PeReBattle *b = battle();
    b->settings.seconds = seconds, b->settings.distance = distance, b->settings.halve_on_repeat = halve;
}
static void api_battle_outside_pace(int percent) {
    battle()->settings.outside_pace = percent - 100;
}
static int api_battle_point(int to_room, double x, double z, double *out_x, double *out_z) {
    const ReHost *host = re_host();
    if (host->struct_size < offsetof(ReHost, battle_point) + sizeof host->battle_point || !host->battle_point) return -1;
    return host->battle_point(to_room, x, z, out_x, out_z);
}

static void api_battle_mark(int id, int kind, double x, double z) {
    if (!id) s_target_on = kind == PE_RE_MARK_TARGET && !api_battle_point(1, x, z, &s_target[0], &s_target[1]);
    const ReHost *host = re_host();
    if (host->struct_size >= offsetof(ReHost, battle_mark) + sizeof host->battle_mark && host->battle_mark)
        host->battle_mark(id, kind, x, z);
}

static double api_enemy_walk_speed(uint8_t slot) {
    if (!s_playing) return 0;
    for (int i = 0; i < s_nenemies; i++)
        if (s_enemies[i].slot == slot) return pe_re_session_walk_speed(&s_session, &s_enemies[i]);
    return 0;
}

static unsigned s_games_started;
static unsigned api_games_started(void) { return s_games_started; }
static const char *api_playing_game(void) { return s_playing && s_session.game ? s_session.game->game : NULL; }
static int api_weapon_role(const void *weapon) {
    const ReHost *host = re_host();
    return s_playing && RE_HOST_HAS(host, weapon_role) ? host->weapon_role(weapon) : PE_RE_WEAPON_DEFAULT;
}
static int api_weapon_item(const void *weapon) {
    const ReHost *host = re_host();
    return s_playing && RE_HOST_HAS(host, weapon_item) ? host->weapon_item(weapon) : 0;
}
static void api_battle_bolt(double x0, double z0, double x1, double z1, int frames) {
    const ReHost *host = re_host();
    if (s_playing && RE_HOST_HAS(host, battle_bolt) && host->battle_bolt) host->battle_bolt(x0, z0, x1, z1, frames);
}
static int api_battle_foe_kind(uint8_t slot) {
    for (int i = 0; s_playing && i < s_nenemies; i++)
        if (s_enemies[i].slot == slot) return s_enemies[i].kind;
    return -1;
}

static int reaction_length(void *ctx, const char *asset, unsigned move) {
    (void)ctx;
    return pe_re_session_asset_frames(&s_session, asset, move);
}
void pe_re_play_battle_end_reaction(void) {
#define end_reaction pe_re_play_battle_end_reaction
    if (!s_reaction_live) return;
    s_reaction_live = 0;
    const ReHost *host = re_host();
    if (RE_HOST_HAS(host, set_player_clip)) host->set_player_clip(NULL, 0, 0, 0, 0, 0);
}
/* The sounds, shakes and blood the game starts for Aya's state now (pe_re_feedback.c) */
typedef struct { int sounds, silent, shakes, blood; } CueCount;
static CueCount battle_cues(const PeRePlayerState *st, int kind) {
    const PeReCue *due[32];                 /* RE2's longest kill starts 16 at once */
    CueCount count = {0};
    const int n = pe_re_cues_due(s_session.game->game, st, kind, &s_cue_memo, due, 32);
    for (int i = 0; i < n; i++) {
        const PeReCue *c = due[i];
        if (c->what == PE_RE_CUE_SOUND) {
            char ids[8][48];
            PeReSeTone tones[8];
            const unsigned waves = pe_re_session_enemy_sound(&s_session, (unsigned)c->bank, (unsigned)c->a, ids, tones);
            for (unsigned k = 0; k < waves; k++)
                pe_re_music_sfx_tone(ids[k], (float)tones[k].vol / 127.0f, tones[k].semis);
            ++*(waves ? &count.sounds : &count.silent);
        } else if (c->what == PE_RE_CUE_SHAKE) {
            pe_re_rumble_start(&s_battle_rumble, c->a, c->b, c->c, c->d, c->e);
            ++count.shakes;
        } else if (c->what == PE_RE_CUE_ROOM_SOUND) {
            int16_t at[3];
            ++*(effect_place(s_aya_x, s_aya_z, 0, at) || pe_re_session_room_sound(&s_session, (uint32_t)c->a, at) ? &count.silent : &count.sounds);
        } else if (c->what == PE_RE_CUE_BLOOD) {
            her_blood(c, st->behind);
            ++count.blood;
        }
    }
    return count;
}

/* One line each time an enemy takes hold of Aya, strikes her or kills her: what she plays and what goes
 * with it, so a missing clip or sound shows in the log (tests/re2_aya_hits.py reads these). */
static void log_reaction(const PeRePlayerState *st, int kind, const PeRePlayerClip *clip, CueCount c) {
    static const char *const names[] = {"free", "held", "let go", "killed while held", "killed", "struck"};
    char shown[PE_IMP_ID_MAX + 16] = "no clip";
    if (clip) snprintf(shown, sizeof shown, "%s move %u", clip->asset, clip->move);
    pe_mod_log(MOD_ID, "player %s by 0x%02X (move %d, %s): %s; sounds %d, silent %d, shakes %d, blood %d",
               st->state >= 0 && st->state < (int)(sizeof names / sizeof *names) ? names[st->state] : "?",
               kind < 0 ? 0u : (unsigned)kind,
               st->struct_size >= offsetof(PeRePlayerState, blow) + sizeof st->blow ? st->blow : -1,
               st->behind ? "behind" : "front", shown, c.sounds, c.silent, c.shakes, c.blood);
}

/* The battle tells how Aya stands (held, let go, struck, killed); the game's own rules pick her clip
 * (pe_re_reaction.c), which the host plays on her, and the sounds, shakes and blood that go with it
 * (pe_re_feedback.c). 1 while a clip shows. */
static int api_battle_player_state(const PeRePlayerState *st) {
    const ReHost *host = re_host();
    if (!st || !battle_current() || !s_session.game ||
        st->struct_size < offsetof(PeRePlayerState, frames) + sizeof st->frames) {
        end_reaction();
        return 0;
    }
    PeReReactFoe foe = {-1, 0, 0, NULL};
    char room_moves[PE_IMP_ID_MAX];         /* the room's own moves for the player, where it has them */
    if (!pe_re_session_player_room_move(&s_session, room_moves, sizeof room_moves)) foe.room_moves = room_moves;
    for (int i = 0; st->foe_slot >= 0 && i < s_nenemies; i++)
        if (s_enemies[i].slot == st->foe_slot) {
            foe.kind = s_enemies[i].kind, foe.type = s_enemies[i].behaviour;
            if (s_enemies[i].slot < 16 && s_session.run.works[2 + s_enemies[i].slot][PE_RE_MEMBER_ID])
                foe.model = pe_re_scd_clip_model(&s_session.run, s_enemies[i].slot, PE_RE_CLIP_SUB1);
            break;
        }
    if (st->state != s_react_state || st->frames < s_react_frames) {   /* a state begins */
        memset(&s_react_memo, 0, sizeof s_react_memo);
        s_react_memo.lie_step = -1;
    }
    const int begins = st->state != PE_RE_PLAYER_FREE && st->frames == 0;
    s_react_state = st->state, s_react_frames = st->frames;
    const unsigned player = s_session.player_id ? (unsigned)s_session.player_id : s_session.player;
    PeRePlayerClip clip;
    memset(&s_react_clip, 0, sizeof s_react_clip);
    /* (first: it is what tells whether a wall stopped her) */
    const int shows = pe_re_player_reaction_ex(s_session.game->game, st, &foe, player, reaction_length, NULL, &s_react_memo, &clip);
    const unsigned walled = s_cue_memo.wall;
    s_cue_memo.wall = s_react_memo.wall_at;
    const CueCount cues = battle_cues(st, foe.kind);
    if (s_cue_memo.wall && s_cue_memo.wall != walled)
        pe_mod_log(MOD_ID, "player knocked into a wall: sounds %d, silent %d, shakes %d", cues.sounds, cues.silent, cues.shakes);
    if (!RE_HOST_HAS(host, set_player_clip)) return 0;
    if (!shows) {
        if (begins) log_reaction(st, foe.kind, NULL, cues);
        end_reaction();
        return 0;
    }
    if (begins) log_reaction(st, foe.kind, &clip, cues);
    host->set_player_clip(clip.asset, clip.move, player, clip.frame, clip.loop, 0);
    s_reaction_live = 1;
    s_react_clip = clip;
    return 1;
}

/* How far the clip shown moves her this frame (the game's knocked-back slides), in field units */
static double api_battle_player_slide(int *by_foe) {
    const double per = api_units_per_pe_unit();
    if (by_foe) *by_foe = 0;
    if (!s_reaction_live || !s_react_clip.slide || per <= 0) return 0;
    if (by_foe) *by_foe = s_react_clip.slide_by_foe;
    return s_react_clip.slide / per;
}

static int api_battle_foe_life_percent(uint8_t slot) {
    const int kind = api_battle_foe_kind(slot);
    PeReBossPart part;
    if (kind >= 0 && pe_re_session_boss_part(&s_session, slot, &part)) return pe_re_assist_foe_life(100);   /* its tuning has it */
    return pe_re_assist_foe_life(kind < 0 ? 100 : pe_re_session_life_percent(&s_session, (unsigned)kind));
}

static void refresh_battle_actors(void) {
    PeReEnemyPlacement enemies[PE_RE_ENEMIES_MAX];
    const int count = pe_re_session_enemies(&s_session, enemies, PE_RE_ENEMIES_MAX);
    report_bystanders(battle(), enemies, count);
}

static void api_battle_reject(uint8_t slot) {
    if (battle_current() && pe_re_battle_reject(battle(), slot)) refresh_battle_actors();
}

static void api_battle_handoff(uint8_t slot, int ready) {
    if (battle_current() && pe_re_battle_handoff(battle(), slot, ready)) refresh_battle_actors();
}

static void api_battle_noise(double x, double z) {
    if (battle_current() && s_battle_paused) pe_re_battle_noise(battle(), x, z), s_session.partner.fires = 1;
}

static unsigned api_attack_gap(void) {
    const PeReBattle *b = battle();
    if (!b->rules || b->boss_fight) return 0;
    return pe_re_assist_gap(pe_re_tuning_attack_gap(pe_re_tuning_active(b->rules->game), b->rules->attack_gap, b->joined));
}

static void api_battle_shake(int large, int frames, int from, int to, int delay) {
    if (!battle_current()) return;
    if (large < 0) {
        if (s_session.game) pe_re_rumble_weapon(s_session.game->game, &s_battle_rumble, frames);
        pe_re_gun_light_fire(&s_session.run.gun_light);   /* each round lights the room (pe_re_gun_light.h) */
        /* PL_WEP.C Pl_water: firing in water spawns the 4 quarter-turn rings around Aya's feet. */
        const PeReGamePack *pack = pe_re_session_pack(&s_session);
        if (pack && pack->player_splash && s_session.logic) {
            double rx, rz;
            if (!api_battle_point(1, s_aya_x, s_aya_z, &rx, &rz)) {
                const int surface = pe_re_zone_water(s_session.logic, &s_session.run, rx, rz);
                if (surface && surface < pe_re_session_height(&s_session))
                    pack->player_splash(&s_session, rx, rz, surface);
            }
        }
        return;
    }
    pe_re_rumble_start(&s_battle_rumble, large ? PE_RE_MOTOR_LARGE : PE_RE_MOTOR_SMALL, frames, from, to, delay);
}
static int api_battle_sound(unsigned kind, unsigned n) {
    const PeReBattleRules *rules = battle_current() && s_session.game ? pe_re_battle_rules(s_session.game->game) : NULL;
    unsigned first = 0;
    const int bank = rules && rules->battle_sounds ? rules->battle_sounds(kind, &first) : -1;
    char ids[8][48];
    PeReSeTone tones[8];
    const unsigned waves = bank < 0 ? 0 : pe_re_session_enemy_sound(&s_session, (unsigned)bank, first + n, ids, tones);
    for (unsigned k = 0; k < waves; k++)
        pe_re_music_sfx_tone(ids[k], (float)tones[k].vol / 127.0f, tones[k].semis);
    return waves ? 0 : -1;
}
/* ---- her death (pe_re_diedemo.h) ---- */

static int api_player_number(void) { return s_session.player_id ? s_session.player_id : (int)s_session.player; }
static PeReDieDemo s_death;
static char s_death_wave[8][48];             /* what the words' sound plays */
static PeReSeTone s_death_tone[8];
static unsigned s_death_waves;

/* The words' picture of the player, "<game>:died/00": 1 when the store has it; its sound's waves with it */
int pe_re_play_death_picture(char *out, size_t size) {
    const PeReGamePack *pack = pe_re_session_pack(&s_session);
    const PeReDeathRules *rules = pack ? pack->deaths : NULL;
    const char *name = rules && rules->picture ? rules->picture((unsigned)api_player_number()) : NULL;
    if (!name || !s_session.store || snprintf(out, size, "%s:%s", pack->game, name) >= (int)size) return 0;
    PeImpRoomLogic *l = NULL;
    const int there = !pe_imp_catalog_pictures(s_session.store, out, &l, NULL, 0) && l;
    free(l);
    s_death_waves = 0;
    if (!there) return 0;
    char bank[24], id[48];
    const char *slash = strchr(name, '/');
    snprintf(bank, sizeof bank, "%.*s%s", slash ? (int)(slash - name) : 0, name, slash ? slash + 1 : name);
    snprintf(id, sizeof id, "%s:soundtable/%s", pack->game, bank);
    l = NULL;
    if (!pe_imp_catalog_roomlogic(s_session.store, id, &l, NULL, 0) && l) {
        uint32_t el = 0, vl = 0;
        const uint8_t *edt = pe_imp_logic_section(l, PE_IMP_SOUND_EDT0, NULL, &el);
        const uint8_t *vh = pe_imp_logic_section(l, PE_IMP_SOUND_VAB0, NULL, &vl);
        s_death_waves = pe_re_se_tones(edt, el, 0, vh, vl, s_death_tone);
        for (unsigned k = 0; k < s_death_waves; k++)
            snprintf(s_death_wave[k], sizeof s_death_wave[k], "%s:sound/%s/wave%02u", pack->game, bank, s_death_tone[k].wave);
    }
    free(l);
    return 1;
}

static int api_battle_death(const PeRePlayerState *st, int *of_foe, int *part, char *picture, size_t size) {
    const PeReGamePack *pack = pe_re_session_pack(&s_session);
    const PeReDeathRules *rules = pack ? pack->deaths : NULL;
    if (!st || !battle_current() || !rules || !rules->cut || !pe_re_play_death_picture(picture, size)) return -1;
    PeReDeath death = {st->state, -1, 0, st->blow, (unsigned)api_player_number()};
    for (int i = 0; st->foe_slot >= 0 && i < s_nenemies; i++)
        if (s_enemies[i].slot == st->foe_slot) death.kind = s_enemies[i].kind, death.type = s_enemies[i].behaviour;
    PeReDieCut cut;
    int delay = 0;
    const int own = rules->cut(&death, &cut, &delay);
    delay -= (int)st->frames;                 /* the killing blow has played this long */
    pe_re_diedemo_start(&s_death, rules, &cut, own, delay);
    *of_foe = cut.r_obj, *part = cut.r_ptr;
    pe_re_music_stop();
    pe_mod_log(MOD_ID, "death: by kind %02x type %04x blow %d%s: %s camera, %u sounds", (unsigned)(death.kind & 0xFF), death.type,
               death.blow, death.state == PE_RE_PLAYER_DIED_HELD ? " held" : "", own ? "the killer's" : "the plain", s_death_waves);
    return 0;
}

static int api_battle_death_step(const PeReDieWorld *world, PeReDieStep *out) {
    if (s_death.state == PE_DIEDEMO_IDLE) return -1;
    if (!battle_current()) {
        pe_re_diedemo_end(&s_death);
        return -1;
    }
    pe_re_diedemo_tick(&s_death, world, out);
    if (out->clear_esp) pe_re_esp_die(&s_session.run.esp);
    for (unsigned k = 0; out->sound && k < s_death_waves; k++)
        pe_re_music_sfx_tone(s_death_wave[k], (float)s_death_tone[k].vol / 127.0f, s_death_tone[k].semis);
    return out->done;
}

static int api_battle_death_hides(uint8_t slot, double dist) {
    const PeReDeathRules *rules = s_death.rules;
    if (!rules || !rules->hides) return 0;
    for (int i = 0; i < s_nenemies; i++)
        if (s_enemies[i].slot == slot) return rules->hides(s_enemies[i].kind, s_enemies[i].behaviour, dist);
    return 0;
}

static int api_battle_player_loss(int loss) { return battle_current() ? pe_re_assist_hurt(loss) : loss; }

/* What the escape clock counts of a frame: Assist slows it, but never one that counts up (a race against it) */
int pe_re_play_battle_clock_takes(int half_frames, int fight) {
#define clock_takes pe_re_play_battle_clock_takes
    return pe_re_flag(&s_session.progress.flags, PE_RE_FG_SYSTEM, PE_RE_SYS_TIMER) ? half_frames
                                                                                 : pe_re_assist_clock(half_frames, fight);
}

static int foe_is_boss_kind(const char *game, int kind) {
    const PeReGamePack *pack = pe_re_game_pack(game);
    return kind >= 0 && pack && pack->boss_kind && pack->boss_kind(kind);
}

static int foe_is_decap_kind(const char *game, int kind) {
    const PeReGamePack *pack = pe_re_game_pack(game);
    return kind >= 0 && pack && pack->decap_kind && pack->decap_kind(kind);
}

static void api_battle_foe_tuning(uint8_t slot, int base_hp, int base_exp, int *out_hp, int *out_exp) {
    if (!s_playing || !s_session.game) {
        if (out_hp) *out_hp = base_hp;
        if (out_exp) *out_exp = base_exp;
        return;
    }
    const char *game = s_session.game->game;
    const int kind = api_battle_foe_kind(slot);
    const int boss = battle()->boss_fight || foe_is_boss_kind(game, kind);
    PeReBossPart part;
    if (kind >= 0 && pe_re_session_boss_part(&s_session, slot, &part)) {   /* this fight's share of the boss */
        base_hp = (int)((long long)base_hp * part.life / part.listed);
        base_exp = (int)((long long)base_exp * part.life / part.all);
    }
    const PeReCombatTuning *t = pe_re_tuning_active(game);
    const ReHost *host = re_host();
    const int level = RE_HOST_HAS(host, player_level) ? host->player_level() : 0;
    pe_re_tuning_enemy_stats_at(t, s_session.stage, boss, level, base_hp, base_exp, out_hp, out_exp);
    const float band = pe_re_tuning_band_scale(t, s_session.stage, level);
    if (band < 1.0f)   /* the disc rows for the level band read this */
        pe_mod_log("pe_re_play", "band: level %d in stage %u, under the band: enemy HP x%.2f", level,
                   s_session.stage + 1, (double)band);
}

static uint32_t s_hs_rng = 0x5EED1234u;
static unsigned hs_next_100(void) {
    uint32_t x = s_hs_rng ? s_hs_rng : 0x5EED1234u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s_hs_rng = x;
    return x % 100u;
}

static int api_battle_headshot(uint8_t slot, int weapon_class, int cur_hp, int max_hp,
                               int base_damage, int *out_headshot, int *out_decap) {
    if (!s_playing || !s_session.game || base_damage <= 0) {
        if (out_headshot) *out_headshot = 0;
        if (out_decap) *out_decap = 0;
        return base_damage;
    }
    const char *game = s_session.game->game;
    const int kind = api_battle_foe_kind(slot);
    const int boss = battle()->boss_fight || foe_is_boss_kind(game, kind);
    const int decap_ok = foe_is_decap_kind(game, kind);
    const PeReCombatTuning *t = pe_re_tuning_active(game);
    return pe_re_tuning_eval_headshot(t, weapon_class, boss, decap_ok, cur_hp, max_hp,
                                      hs_next_100(), hs_next_100(), base_damage, out_headshot, out_decap);
}

static int api_battle_shot(uint8_t slot, int weapon, int column, int damage) {
    if (!s_playing || !s_session.game || damage <= 0) return damage;
    const PeReCombatTuning *t = pe_re_tuning_active(s_session.game->game);
    const int own = t->shot_damage ? t->shot_damage((unsigned)api_battle_foe_kind(slot), weapon, column) : 0;
    return own > 0 ? own : damage;
}

/* The escape clock on the picture as it stands, or off it. The host keeps it off its own menus. */
void pe_re_play_battle_show_clock(int on) {
    const ReHost *h = re_host();
    char text[16];
    int colour = 0;
    if (!RE_HOST_HAS(h, show_clock)) return;
    if (on && s_playing && pe_re_clock_text(&s_clock, &s_session.progress.flags, text, &colour)) h->show_clock(text, colour);
    else h->show_clock(NULL, 0);
}

static void api_battle_clock(int half_frames) {
    if (!battle_current() || !s_battle_paused) return;
    pe_re_run_add(&s_session.progress, (unsigned)half_frames);
    pe_re_clock_step(&s_clock, &s_session.progress.flags, clock_takes(half_frames, 1), 1);
    pe_re_play_battle_show_clock(1);
}

static unsigned api_session_id(void) { return s_playing ? s_session_serial : 0; }

static uint32_t api_field_ready(void) {
    return s_playing && s_room_reported && !s_battle_paused ? battle()->field_ready : 0;
}

static int api_battle_walk_area(unsigned pick, double *x, double *z) {
    int at[2];
    if (!x || !z || !battle_current() || !s_session.game || !s_session.logic || pe_re_scd_walk_area(s_session.logic, pick, at)) return -1;
    return api_battle_point(0, at[0], at[1], x, z);
}
static int api_in_camera_area(int camera, double x, double z) {
    return !s_playing || pe_re_in_camera_area(s_session.logic, &s_session.run, camera, x, z);
}
static int api_room_camera(int shown, double x, double z) {
    s_shown_camera = shown;
    return s_playing ? pe_re_session_camera_for(&s_session, shown, x, z) : shown;
}
/* The fight the player calls (pe_re_battle_call.h) */
static PeReCall s_call;
static int s_call_on;
static int s_call_choose;
static PeRePick s_pick;
static int s_pick_adds;                          /* it is over a fight, and for that one */
static uint8_t s_pick_kind[PE_RE_ENEMIES_MAX];   /* by room slot */
static int s_add_marked;
static int s_met;                                /* the fight called for is one that is on her as she comes in */
static int api_battle_called(int on) {
    s_call_on = on != 0;
    return s_playing && (on || s_met) ? pe_re_battle_called(battle()) : 0;
}
static void api_battle_call_rules(int choose, int only) {
    s_call_choose = choose != 0;
    battle()->settings.called_only = only != 0;
}
static void api_battle_starts(int (*caught_reach)(unsigned kind, int behaviour, int *cone)) {
    battle()->settings.caught_reach = caught_reach;
}
static void api_field_strikes(int on, int life, int most) {
    PeReStrikes *k = &s_session.strikes;
    k->on = on != 0 && life > 0 && most > 0, k->life = life, k->most = most;
}
static int api_field_blow(uint8_t slot, PeReFieldBlow *out) {
    const PeReStrikes *k = &s_session.strikes;
    if (!s_playing || !out || slot >= 16 || !(k->struck >> slot & 1)) return 0;
    *out = k->blow[slot];
    return 1;
}
static int call_seen(const PeReEnemyPlacement *e) {   /* drawn, and in the picture */
    if (e->slot < 16 && (s_session.run.em_hidden & (1u << e->slot))) return 0;
    return battle_in_view(e) == 1 &&
           pe_re_in_camera_area(s_session.logic, &s_session.run, pe_re_session_picture_camera(&s_session), e->x, e->z);
}
static int add_seen(const PeReEnemyPlacement *e) {    /* the same in a fight, whose picture is the host's */
    if (e->slot < 16 && (s_session.run.em_hidden & (1u << e->slot))) return 0;
    return battle_in_view(e) == 1 &&
           pe_re_in_camera_area(s_session.logic, &s_session.run, s_shown_camera >= 0 ? s_shown_camera : pe_re_session_picture_camera(&s_session), e->x, e->z);
}
static void pick_over(void);
static int call_shot_clear(double x, double z, const PeReEnemyPlacement *e) {
    unsigned att = 0;
    const PeRe2RoomCollision *walls = battle_walls(&att, NULL);
    return pe_re_call_shot_clear(walls, att, x, pe_re_session_height(&s_session), z, e);
}
/* A door, a menu or a fight took the room's frames: a press under way was cut off, and letting go isn't a tap */
void pe_re_play_battle_call_drop(void) {
    s_call = (PeReCall){.spent = 1};
    if (s_pick.open) pick_over();
    if (s_add_marked && RE_HOST_HAS(re_host(), pick_marks)) re_host()->pick_marks(0, 0, -1);
    s_add_marked = 0;
}
int pe_re_play_battle_picking(void) { return s_pick.open; }
static unsigned pick_buttons(uint16_t b) {
    return (b & RE_HOST_R1 ? PE_RE_PICK_READY : 0) | (b & RE_HOST_LEFT ? PE_RE_PICK_LEFT : 0) |
           (b & RE_HOST_RIGHT ? PE_RE_PICK_RIGHT : 0) | (b & RE_HOST_CROSS ? PE_RE_PICK_SWITCH : 0) |
           (b & RE_HOST_SQUARE ? PE_RE_PICK_EVERY : 0) | (b & RE_HOST_CIRCLE ? PE_RE_PICK_BACK : 0);
}
static const char *pick_name(uint8_t slot) {
    const PeReBattleRules *rules = pe_re_battle_rules(s_session.game->game);
    return rules && rules->foe_name && slot < PE_RE_ENEMIES_MAX ? rules->foe_name(s_pick_kind[slot]) : NULL;
}
static void pick_show(void) {
    const ReHost *h = re_host();
    uint32_t on, off;
    const int at = pe_re_pick_marks(&s_pick, &on, &off);
    if (RE_HOST_HAS(h, pick_marks)) h->pick_marks(on, off, at);
    if (!s_pick_adds && RE_HOST_HAS(h, scene_controls)) h->scene_controls(1, 0);     /* she stands, and the buttons are the picker's */
    PeRePickView view;
    const int cards = pe_re_pick_view(&s_pick, pick_name, &view);
    view.adding = s_pick_adds;
    if (cards && RE_HOST_HAS(h, pick_show) && h->pick_show(&view)) return;
    if (!RE_HOST_HAS(h, caption_show)) return;
    char text[160];
    snprintf(text, sizeof text, "%s %d of %d.  [Left/Right] Move  [X] On/off  [Square] All/none  [Circle] Back.  Let go of R1 to %s.",
             s_pick_adds ? "Adding" : "Fighting", __builtin_popcount(s_pick.on), s_pick.count, !s_pick.on ? "go back" : s_pick_adds ? "add" : "fight");
    h->caption_show(text);
}
static void pick_over(void) {
    const ReHost *h = re_host();
    s_pick.open = 0;
    if (RE_HOST_HAS(h, pick_marks)) h->pick_marks(0, 0, -1);
    if (RE_HOST_HAS(h, pick_show)) h->pick_show(NULL);
    if (RE_HOST_HAS(h, caption_show)) h->caption_show(NULL);         /* the room's next frame gives her back her controls */
}
static int pick_open(uint16_t buttons, const PeReEnemyPlacement *enemies, int count, const uint8_t *slots, int n, int most, int adds) {
    double across[PE_RE_ENEMIES_MAX] = {0}, eye[3], target[3];
    const ReHost *h = re_host();
    if (!n) return 0;
    const int view = RE_HOST_HAS(h, camera_view) && h->camera_view(eye, target);
    for (int i = 0; i < n; i++)
        for (int k = 0; k < count; k++) {
            if (enemies[k].slot != slots[i]) continue;
            s_pick_kind[slots[i]] = enemies[k].kind;
            if (view) across[i] = pe_re_pick_across(eye, target, enemies[k].x, enemies[k].z);
        }
    pe_re_pick_open(&s_pick, slots, across, n, most, pick_buttons(buttons));
    if (!s_pick.open) return 0;
    s_pick_adds = adds;
    pe_mod_log(MOD_ID, adds ? "battle: choosing among %d to add, room for %d" : "battle: choosing among %d in view", n, most);
    pick_show();
    return 1;
}
static int pick_begin(uint16_t buttons, double x, double z, int floor, const PeReCallSight *sight) {
    const PeReBattleRules *rules = pe_re_battle_rules(s_session.game->game);
    uint8_t slots[PE_RE_ENEMIES_MAX];
    const int n = pe_re_battle_in_sight(battle(), &s_session, rules, s_enemies, s_nenemies, x, z, floor, sight, slots, PE_RE_ENEMIES_MAX);
    return n && pick_open(buttons, s_enemies, s_nenemies, slots, n, rules->max_foes, 0);
}
/* The frame's choice: PE_RE_PICK_ON with what it shows brought up to date, or how it ended with the picker gone and those chosen */
static PeRePickStep pick_goes(uint16_t buttons, uint8_t *slots, int *n) {
    const ReHost *h = re_host();
    const PeRePickStep step = pe_re_pick_step(&s_pick, pick_buttons(buttons));
    if (step == PE_RE_PICK_ON) {
        if (s_pick.did && RE_HOST_HAS(h, title_sfx))
            h->title_sfx(s_pick.did == PE_RE_PICK_MOVED ? RE_TITLE_SFX_MOVE : s_pick.did == PE_RE_PICK_SWITCHED ? RE_TITLE_SFX_CONFIRM
                                                                                                             : RE_TITLE_SFX_CANCEL);
        pick_show();
        return step;
    }
    *n = step == PE_RE_PICK_FIGHT ? pe_re_pick_chosen(&s_pick, slots, PE_RE_ENEMIES_MAX) : 0;
    if (!*n && RE_HOST_HAS(h, title_sfx)) h->title_sfx(RE_TITLE_SFX_CANCEL);
    pick_over();
    return step;
}
int pe_re_play_battle_pick_frame(uint16_t buttons, int ours) {
    if (!s_pick.open) return 0;
    const ReHost *h = re_host();
    if (!ours || !s_call_on || !s_call_choose || h->dialogue_busy() || !h->field_free()) {
        pe_re_play_battle_call_drop();
        return 0;
    }
    uint8_t slots[PE_RE_ENEMIES_MAX];
    int n = 0;
    if (pick_goes(buttons, slots, &n) == PE_RE_PICK_ON) return 1;
    if (n) pe_re_battle_call(battle(), slots, n);
    pe_mod_log(MOD_ID, n ? "battle: called by the player, %d chosen of %d" : "battle: backed out of choosing", n, s_pick.count);
    return 1;
}
/* The ready button while a fight is on: a tap brings in the one marked, the nearest she can see; held, she chooses whom.
 * 1 while she does: the fight waits. */
static int api_battle_adds(int on, int free) {
    enum { SHOULDERS = RE_HOST_L1 | RE_HOST_L2 | RE_HOST_R1 | RE_HOST_R2, BLANKS = 2 };
    static const PeReCallSight sight = {add_seen, call_shot_clear};
    const ReHost *h = re_host();
    PeReBattle *b = battle();
    if (!on || !free || !battle_current() || !s_battle_paused || b->phase != PE_RE_BATTLE_RUNNING) {
        pe_re_play_battle_call_drop();
        return 0;
    }
    const uint16_t buttons = h->held_buttons();
    uint8_t slots[PE_RE_ENEMIES_MAX];
    int n = 0;
    if (s_pick.open) {
        if (pick_goes(buttons, slots, &n) == PE_RE_PICK_ON) return 1;
        pe_re_battle_add(b, slots, n);
        pe_mod_log(MOD_ID, n ? "battle: %d of %d brought in by the player" : "battle: backed out of adding", n, s_pick.count);
        s_call = (PeReCall){.spent = 1};
        return 0;
    }
    PeReEnemyPlacement enemies[PE_RE_ENEMIES_MAX];
    const int count = pe_re_session_enemies(&s_session, enemies, PE_RE_ENEMIES_MAX), spare = pe_re_battle_spare(b);
    n = pe_re_battle_addable(b, &s_session, enemies, count, s_aya_x, s_aya_z, &sight, slots, PE_RE_ENEMIES_MAX);
    const PeReCallWish wish = pe_re_call_step(&s_call, (buttons & SHOULDERS) == RE_HOST_R1, 1, BLANKS);
    if (n && spare && s_call_choose && pe_re_call_picks(&s_call) && pick_open(buttons, enemies, count, slots, n, spare, 1)) return 1;
    if (wish != PE_RE_CALL_NONE && !spare) {
        char text[80];
        if (b->boss_fight) snprintf(text, sizeof text, "Nobody can be brought into a boss fight.");
        else snprintf(text, sizeof text, "The fight is full: %d enemies at most.", b->rules->max_foes);
        pe_toast(text);
    }
    if (n > spare) n = spare;
    if (n && wish != PE_RE_CALL_NONE) {
        if (wish == PE_RE_CALL_NEAREST) n = 1;
        pe_re_battle_add(b, slots, n);
        pe_mod_log(MOD_ID, "battle: %d brought in by the player%s", n, wish == PE_RE_CALL_NEAREST ? " (the nearest)" : "");
        n = 0;
    }
    uint32_t marks = 0;
    for (int i = 0; i < n && (!i || pe_re_call_shows(&s_call)); i++) marks |= 1u << slots[i];
    const int all = n > 1 && pe_re_call_shows(&s_call);      /* a hold's are lit, the one of a tap has its arrow */
    if ((marks || s_add_marked) && RE_HOST_HAS(h, pick_marks)) h->pick_marks(all ? marks : 0, all ? 0 : marks, n ? slots[0] : -1);
    s_add_marked = marks != 0;
    return 0;
}
uint32_t pe_re_play_battle_call_step(uint16_t buttons, int free, int blanks) {
    enum { SHOULDERS = RE_HOST_L1 | RE_HOST_L2 | RE_HOST_R1 | RE_HOST_R2 };
    double x, z;
    int floor;
    /* (the host's soft reset holds every shoulder button) */
    const int can = free && s_call_on && !encounter_position(&x, &z, &floor);
    const PeReCallWish wish = pe_re_call_step(&s_call, (buttons & SHOULDERS) == RE_HOST_R1, can, blanks);
    static const PeReCallSight sight = {call_seen, call_shot_clear};
    if (can && s_call_choose && pe_re_call_picks(&s_call) && pick_begin(buttons, x, z, floor, &sight)) return 0;
    if (!can || (wish == PE_RE_CALL_NONE && !pe_re_call_shows(&s_call))) return 0;
    uint8_t slots[PE_RE_ENEMIES_MAX];
    int n = pe_re_battle_callable(battle(), &s_session, pe_re_battle_rules(s_session.game->game), s_enemies, s_nenemies,
                                  x, z, floor, &sight, slots, PE_RE_ENEMIES_MAX);
    if (wish == PE_RE_CALL_NEAREST && n > 1) n = 1;
    if (wish != PE_RE_CALL_NONE && n) {
        pe_re_battle_call(battle(), slots, n);
        pe_mod_log(MOD_ID, "battle: called by the player, %d in view%s", n, wish == PE_RE_CALL_NEAREST ? " (the nearest)" : "");
    } else if (wish != PE_RE_CALL_NONE) {                  /* nobody to fight: something of the room's to shoot at, maybe */
        const PeReGamePack *pack = pe_re_session_pack(&s_session);
        if (pack && pack->room_fire) pack->room_fire(&s_session);
    }
    uint32_t marks = 0;
    for (int i = 0; i < n; i++) marks |= 1u << slots[i];
    return marks;
}
/* Some rooms' enemies are on whoever is played as she comes in (PeReSubPlayer.met_in): once a visit, as if she had called
 * for it. All of them, the nearest first: one left out would stand before her, and be no target. */
void pe_re_play_battle_met(void) {
    static unsigned seen_to;
    static unsigned serial;
    const PeReSubPlayer *sub = pe_re_sub_player(pe_re_session_pack(&s_session), (unsigned)s_session.player_id);
    double x, z;
    int floor;
    s_met = s_met && pe_re_battle_called(battle()) > 0;
    if (!sub || !sub->met_in || (seen_to == s_session.room_loads + 1 && serial == s_session_serial)) return;
    const uint16_t *room = sub->met_in;
    while (*room != 0xFFFF && *room != (s_session.stage << 8 | s_session.room)) room++;
    if (*room == 0xFFFF || encounter_position(&x, &z, &floor)) return;
    const PeReBattleRules *rules = pe_re_battle_rules(s_session.game->game);
    uint8_t slots[PE_RE_ENEMIES_MAX];
    double away[PE_RE_ENEMIES_MAX];
    int n = 0;
    for (int i = 0; rules && i < s_nenemies && n < PE_RE_ENEMIES_MAX; i++) {
        const PeReEnemyPlacement *e = &s_enemies[i];
        const double far = hypot(e->x - x, e->z - z);
        if (e->floor != floor || !rules->combatant(&s_session, e)) continue;
        int at = n++;
        for (; at && away[at - 1] > far; at--) away[at] = away[at - 1], slots[at] = slots[at - 1];
        away[at] = far, slots[at] = e->slot;
    }
    if (rules && n > rules->max_foes) n = rules->max_foes;
    if (!n) return;                              /* nobody yet: the room may still bring them in */
    seen_to = s_session.room_loads + 1, serial = s_session_serial, s_met = 1;
    pe_re_battle_call(battle(), slots, n);
    pe_mod_log(MOD_ID, "battle: %d of the room's are on her as she comes in", n);
}

/* The door she leaves a fight by: hers to go through once the room is back */
static int api_battle_door(int can, double hx, double hz, int yaw) {
    static int held;
    const ReHost *h = re_host();
    const int cross = (h->held_buttons() & RE_HOST_CROSS) != 0, pressed = cross && !held;
    double x, z;
    held = cross;
    if (!battle_current() || !s_battle_paused || battle()->phase != PE_RE_BATTLE_RUNNING || battle()->boss_fight ||
        api_battle_point(1, hx, hz, &x, &z)) return 0;
    const int was = s_session.facing;
    s_session.facing = yaw & 4095;
    const int opens = pe_re_session_door_opens(&s_session, x, z);
    s_session.facing = was;
    if (!opens) s_door_out.clear = 1;            /* one she stood at as it began is no way out till she has left it: she means to act */
    if (!opens || !pressed || !can || !s_door_out.clear) return 0;
    s_door_out.on = 1, s_door_out.facing = yaw & 4095, s_door_out.loads = s_session.room_loads;
    pe_mod_log(MOD_ID, "battle: she makes for the door");
    return 1;
}
int pe_re_play_battle_door_out(int *facing) {
    const int on = s_door_out.on && s_door_out.loads == s_session.room_loads;
    s_door_out.on = 0;
    if (on) *facing = s_door_out.facing;
    return on;
}
static int api_battle_route(int look, double x, double z, double gx, double gz, int area, double *ox, double *oz) {
    double ax, az, bx, bz;
    int at[2];
    if (!ox || !oz || !battle_current() || !s_session.game || !s_session.logic || api_battle_point(1, x, z, &ax, &az) ||
        api_battle_point(1, gx, gz, &bx, &bz)) return -1;
    const int way = pe_re_scd_route(s_session.logic, look, (int)lround(ax), (int)lround(az), (int)lround(bx), (int)lround(bz),
                                    area, at);
    return way == 1 && api_battle_point(0, at[0], at[1], ox, oz) ? -1 : way;
}
/* SCE_AT.C Water_ck at a place in the battle, over the floor she stands on */
static int api_battle_water(double x, double z) {
    double rx, rz;
    if (!battle_current() || !s_session.game || !s_session.logic || api_battle_point(1, x, z, &rx, &rz)) return 0;
    const int surface = pe_re_zone_water(s_session.logic, &s_session.run, rx, rz), floor = pe_re_session_height(&s_session);
    return surface && surface < floor ? floor - surface : 0;
}
static void api_notice(const char *text) { if (s_playing && text && text[0]) pe_re_play_say(text); }

static void api_battle_foe_wounded(uint8_t slot, int life, int most, uint32_t limbs, uint32_t parts, uint32_t ways) {
    if (!s_playing || !s_session.game) return;
    const PeReWound w = {life, most, limbs, parts, ways};
    pe_re_wounds_keep(&s_wounds, slot, s_session.stage, s_session.room, &w);
    if (pe_re_wounds_get(&s_wounds, slot, s_session.stage, s_session.room, NULL))
        pe_mod_log(MOD_ID, "battle: slot %u got away with %d of %d life, limbs 0x%x, kept until she leaves the room",
                   (unsigned)slot, life, most, (unsigned)limbs);
}
static int api_battle_foe_wounds(uint8_t slot, int *life, int *most, uint32_t *limbs, uint32_t *parts, uint32_t *ways) {
    PeReWound w;
    if (!s_playing || !s_session.game || !pe_re_wounds_get(&s_wounds, slot, s_session.stage, s_session.room, &w)) return 0;
    if (life) *life = w.life;
    if (most) *most = w.most;
    if (limbs) *limbs = w.limbs;
    if (parts) *parts = w.parts;
    if (ways) *ways = w.ways;
    return 1;
}

static const PeRePlayApi s_api = {
    sizeof s_api, api_room, api_defeated, pause_for_battle, resume_after_battle, api_defeated_slot, api_enemy_archive,
    api_enemy_room_move, encounter_position, encounter_reachable, encounter_boss, prepare_boss, api_canister_defeat,
    NULL, /* field movement is driven by the room, independently of encounter selection */
    api_battle_result, api_units_per_pe_unit, api_in_view, api_room_extent, api_vram_reserved,
    api_battle_begin, api_battle_step, api_battle_foe_moved, api_battle_foe_died, api_battle_end,
    api_battle_target_order, api_battle_encounter_allowed_for, api_battle_settings, api_battle_point,
    api_battle_mark, api_enemy_walk_speed, api_games_started, api_playing_game, api_weapon_role, api_battle_foe_kind,
    api_battle_bolt, api_battle_foe_life_percent, api_battle_effect, api_weapon_item, api_battle_player_state, api_battle_reject, api_battle_noise, api_field_ready, api_attack_gap, api_battle_handoff,
    api_battle_foe_tuning, api_battle_headshot, api_session_id, api_battle_fire, api_battle_flames,
    api_battle_clock, api_battle_outside_pace, api_battle_shot_blocked, api_battle_round_inside,
    api_battle_player_slide, api_battle_player_loss, api_battle_shake, api_battle_sound, api_battle_walk_area, api_in_camera_area,
    api_player_number, api_battle_route, api_battle_water, api_battle_death, api_battle_death_step, api_battle_death_hides,
    api_room_camera, api_battle_called, api_battle_call_rules, api_battle_starts,
    api_field_strikes, api_field_blow, api_battle_foe_stands, api_battle_spit, api_battle_spat,
    api_battle_partner, api_battle_partner_hurt, api_battle_partner_lost, api_battle_shot,
    api_battle_effect_on, api_battle_adds, api_notice,
    api_battle_foe_wounded, api_battle_foe_wounds, api_battle_door
};

const PeRePlayApi *pe_re_play_battle_api(void) { return &s_api; }
PeReBattle *pe_re_play_battle_state(void) { return battle(); }
int pe_re_play_battle_is_ready(void) { return s_battle_ready; }
int pe_re_play_battle_is_current(void) { return battle_current(); }
void pe_re_play_battle_mark_owned(void) { battle_owned(); }
void pe_re_play_battle_clear_serial(void) { s_battle_serial = 0; }
int pe_re_play_battle_reaction_live(void) { return s_reaction_live; }
void pe_re_play_battle_clear_reaction(void) { s_reaction_live = 0; }
void pe_re_play_battle_note_game_started(void) { s_games_started++; }
