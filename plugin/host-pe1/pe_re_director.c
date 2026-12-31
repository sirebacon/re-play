/* RE-Play's room battles on the game's enemy_battle service (pe_enemy_battle_api.h).
 *
 * The imported room runs on the field. Each free field frame it asks RE-Play whether one of the room's
 * enemies has reached Aya (or a scripted boss is ready); when one has, RE-Play's director picks who is in
 * the battle (the one that reached her and the threats near her), the room pauses, and the battle starts
 * right where she stands, off the host room's map so its scripts can't see her (D14). Each battle frame
 * the foes' places and deaths go back to RE-Play, which keeps the paused room's other enemies walking:
 * those that reach the fight join it (D10). After it the beaten stay dead in the room and the survivors
 * get a grace before they can start another (D18). Ported from the game's old director
 * (mods/pe_enemy_import/hosts/pe1/pe_enemy_import.c, RE-Play's branch); its Fights page stays the game's. */
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "pe_re_director.h"
#include "pe_re_battle_tally.h"
#include "pe_re_enemy_rules.h"
#include "pe_re_ahead.h"
#include "pe_re_slip_pe1.h"
#include "pe_re_throw_pe1.h"
#include "pe_re_stand_in_pe1.h"
#include "pe_re_enemy_packs.h"
#include "pe_re_recovery_pe1.h"
#include "pe_battle_space.h"
#include "pe_trip_result.h"
#include "pe_re_battle_rules.h"
#include "pe_re_game_pack.h"
#include "re_play_api.h"
#include "pe_enemy_battle_api.h"
#include "pe_hooks.h"
#include "pe_mod_api.h"
#include "pe_mod_menu.h"
#include "pe_shared_services.h"
#include "pe_imp.h"
#include "pe_imp_enemy.h"

#define MOD_ID "pe_re_play"
#define VAR_COUNT 512
#define VAR_BATTLE_FLAGS 10
#define SKIP_BATTLES 0x80000000u    /* the game's own "no random battles" bit */
#define SETTLE_FRAMES 30            /* free field frames after the battle before Aya goes back */
#define START_FRAMES 600            /* a battle that hasn't started by then won't */
#define HERE_MODE 2                 /* the battle-entry opcode's argument in the field's random battles */
#define TOKEN_TITLE 0xA9400048u     /* the title screens */
#define FOES PE_TRIP_FOES_MAX

enum { D_IDLE, D_LEAVE, D_HERE, D_FIGHT, D_AFTER };
enum { PROXIMITY = 1, SCRIPTED };

static const PeEnemyBattleApi *s_eb;

/* Options (RE-Play's page) */
/* battles on or off by part of the game (the first pack's battle zones: RE2's streets, police station, the rest) */
enum { ZONES_MAX = 8 };
static int s_zone_on[ZONES_MAX] = {1, 1, 1, 1, 1, 1, 1, 1};
static int s_grace_seconds = 3, s_grace_distance = 4000, s_grace_halve = 1;
static int s_outside_pace = 100;    /* percent of their field pace, for the enemies outside a fight */
static int s_join_sound;
/* when a fight starts: as she comes near, once one could take her, or with her taken */
enum { STARTS_NEAR, STARTS_CAUGHT, STARTS_HIT };
static int s_starts = STARTS_HIT;                 /* RE2's own way: nothing happens until one lands on her */
static int s_call_ready = 1;                     /* she begins a fight of her own with a full AT bar */
static int s_call_pick = 1;                      /* holding it chooses whom (pe_re_battle_pick.h) */
static int s_call_only;                          /* and nobody else joins that fight */
static int s_call_button = 1;                    /* the ready button starts a fight (pe_re_battle_call.h) */
static int s_call_add = 1;                       /* and brings more into one that is on (battle_adds) */
static int s_clock_fight;                       /* the escape clock in a battle: CLOCK_* */
enum { CLOCK_HALF, CLOCK_FULL, CLOCK_STOPPED };

static struct {
    int state, kind, frames;
    unsigned boss_rules;            /* a scripted boss's: what it keeps whatever the menus say (PE_RE_BOSS_RULE_*) */
    PeReBattleTally tally;
    int paused;                     /* the imported room paused for the battle */
    int readied;                    /* Aya's AT bar has been full once: she could act */
    int called, primed;             /* she called for this one, and has been given her full bar */
    int directed;                   /* RE-Play's director runs it */
    int confirmed;                  /* its first foes handed over from the room */
    int entering;                   /* the game's steps into the battle aren't done, though it may be on */
    int choosing;                   /* held still while she chooses whom to bring in */
    int move_lock;                  /* the field's movement lock bit 1 before it */
    int anchored, floorless;        /* Aya moved off the host room's map (D14) */
    unsigned dead, reported;        /* room slots whose foes died in it; and those told to RE-Play */
    unsigned host_token;            /* the host room when it started: it must not change (I5) */
    int room_pos_known;
    double room_x, room_z;          /* her room position at the encounter */
    int x, z, yaw;                  /* where she stood in the host room */
    uint32_t vars[VAR_COUNT];
} s;

static struct {
    int latched, floor, won, slot, retry, effect;
    uint32_t stage, room;
    int16_t x, z;
} s_ap;

static PeTripResult s_trip;         /* the placements the battle stands in for */
static int s_trip_wait;             /* frames until the wait to see that room again is logged as long */
static int s_boss_tries;            /* a boss fight's starts in a row that didn't happen */
#define BOSS_TRIES_TOLD 5           /* the start that tells the player why it waits */

/* The packs the battle began with, by asset: a joiner of the same kind fights with the same one */
static struct { char asset[PE_IMP_ID_MAX], pack[64]; } s_packs[2 * FOES];
static int s_pack_count;

static const PeRePlayApi *api_of(void) {
    const PeRePlayApi *api = pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION);
    return api && api->struct_size >= offsetof(PeRePlayApi, defeated_slot) && api->pause_for_battle &&
           api->resume_after_battle ? api : NULL;
}
#define HAS(api, f) ((api)->struct_size >= offsetof(PeRePlayApi, f) + sizeof (api)->f && (api)->f)

static int director(const PeRePlayApi *api) { return api && HAS(api, battle_point) && api->battle_begin && api->battle_step; }

/* The field is free and settled in a loaded room (not a battle, an event, a movie or a transfer) */
static int field_ready(void) {
    const unsigned token = (unsigned)g_SceneDispatchToken;
    return pe_game_loaded() && token && (unsigned)g_SceneDispatchCur == token && pe_free_field() &&
           !g_GameState.scene_audio.tracks.movie_active && g_PlayerEntity;
}

static void place(int x, int z, int yaw) {
    FieldActor *p = g_PlayerEntity;
    p->pos_x = p->base_x = x;
    p->pos_z = p->base_z = z;
    p->rot_y = p->saved_rot_y = (short)(yaw & 0xFFF);
    p->collision_face = p->collision_face_mirror = NULL;
    Entity_FindFloor((struct BattleEntity *)p);
}

/* The pack folder an asset builds into ("re2:enemy/em31" -> "re2-em31"), as the game's builder names it */
static int pack_name(const char *asset, char *out, size_t n) {
    const char *colon = asset ? strchr(asset, ':') : NULL, *last = asset ? strrchr(asset, '/') : NULL;
    if (!colon || !n) return -1;
    snprintf(out, n, "%.*s-%.40s", (int)(colon - asset), asset, last ? last + 1 : colon + 1);
    for (char *c = out; *c; c++)
        if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '-' || *c == '_')) *c = '_';
    return 0;
}

static void handoff(const PeRePlayApi *api, uint8_t slot, int ready) {
    if (HAS(api, battle_handoff)) api->battle_handoff(slot, ready);
}
static void reject(const PeRePlayApi *api, uint8_t slot) {
    if (HAS(api, battle_reject)) api->battle_reject(slot);
}

/* ---- off the host room's map (D14) ---- */

/* The host room's floor, from its collision triangles, in host units */
static int host_extent(PeBattleBox *b) {
    const CollisionDatabase *db = g_CollisionDb;
    if (!db || !db->triangleCount || !db->vertices.pointer || !db->triangles.pointer) return -1;
    const int sloped = g_CollisionPlaneTable != 0;            /* as Entity_FindFloor reads them */
    b->x0 = b->z0 = 1e9, b->x1 = b->z1 = -1e9;
    for (unsigned t = 0; t < db->triangleCount; t++) {
        const u16 *v = sloped ? db->triangles.xyz[t].layout.links.vertices : db->triangles.xz[t].layout.links.vertices;
        for (int i = 0; i < 3; i++) {
            const double x = (s16)(sloped ? db->vertices.xyz[v[i]].x : db->vertices.xz[v[i]].x);
            const double z = (s16)(sloped ? db->vertices.xyz[v[i]].z : db->vertices.xz[v[i]].z);
            if (x < b->x0) b->x0 = x;
            if (x > b->x1) b->x1 = x;
            if (z < b->z0) b->z0 = z;
            if (z > b->z1) b->z1 = z;
        }
    }
    return b->x0 <= b->x1 ? 0 : -1;
}

/* The imported room, mapped around her, goes beside the host room's floor; she goes back afterwards.
 * Without the facts to place it, she fights where she stands. */
static void anchor(const PeRePlayApi *api) {
    PeBattleBox host, room;
    PeBattleSpace space;
    double k;
    s.anchored = 0;
    s.host_token = (unsigned)g_SceneDispatchToken;
    if (!api || !HAS(api, room_extent) || !api->units_per_pe_unit || !api->encounter_position) return;
    if (!s.room_pos_known || host_extent(&host) || api->room_extent(&room.x0, &room.z0, &room.x1, &room.z1) ||
        (k = api->units_per_pe_unit()) <= 0 || pe_battle_space_choose(&host, &room, s.room_x, s.room_z, k, &space)) {
        pe_mod_log(MOD_ID, "battle: no room off the host room's map for it; fought in place");
        return;
    }
    FieldActor *aya = g_PlayerEntity;
    aya->pos_x = aya->base_x = (int)lround(space.anchor_x * 65536.0);
    aya->pos_z = aya->base_z = (int)lround(space.anchor_z * 65536.0);
    aya->collision_face = aya->collision_face_mirror = NULL;
    /* no floor of the game's out here: she stays out of its floor checks (a move would read the null
     * face) until the stage walks her on the room's own colliders, and after it */
    s.floorless = !(aya->flags & 0x80);
    aya->flags |= 0x80;
    s.anchored = 1;
    pe_mod_log(MOD_ID, "battle: fought off the host room at %d,%d (host floor %d..%d, %d..%d)", (int)space.anchor_x,
               (int)space.anchor_z, (int)host.x0, (int)host.x1, (int)host.z0, (int)host.z1);
}

static void unanchor(void) {
    if (!s.anchored) return;
    s.anchored = 0;
    if (s.floorless && g_PlayerEntity) g_PlayerEntity->flags &= ~0x80u;
    s.floorless = 0;
    if ((unsigned)g_SceneDispatchToken != s.host_token)
        pe_mod_log(MOD_ID, "battle: INVARIANT I5 broken: the host room changed (%08X -> %08X)", s.host_token,
                   (unsigned)g_SceneDispatchToken);
    place(s.x, s.z, s.yaw);
}

/* ---- the trip ---- */

static void choose(int on) {
    if (on == s.choosing) return;
    if (on) {
        s.choosing = pe_re_fight_hold();
        return;
    }
    s.choosing = 0;
    pe_re_fight_let_go();
    g_FieldPadPressed = 0;          /* the button that ended it is not the fight's */
}

static void end_trip(void) {
    choose(0);
    pe_re_throw_over(), pe_re_slip_over();
    /* a trip that ends without going home (a failed start): Aya back from off the map, unless the game
     * has gone to its title or a Game Over */
    if (s.anchored && pe_save_loaded() && (unsigned)g_SceneDispatchToken != TOKEN_TITLE) unanchor();
    s.anchored = 0;
    if (s.paused) {
        const PeRePlayApi *api = api_of();
        if (api) api->resume_after_battle();
        s.paused = 0;
    }
    s.state = D_IDLE;
}

/* The fight is over (or never started): the room's script variables back, Aya back where she stood */
/* The escape fades her out for the room it then loads (Battle_StepEscapeOrDeath). This room stays, so she
 * fades back in here, as the game brings her back after a Revive (Anim_SetInterpRate 30, flags_9C 4). */
static void show_her(void) {
    enum { FADE_IN = 4, FRAMES = 30 };
    RenderObjectEntity *her = g_PlayerEntity ? &g_PlayerEntity->render_object : NULL;
    if (!her || her->variant_visible) return;
    her->variant_visible = 1;
    her->fade_duration = FRAMES;
    her->fade_red_step = her->fade_green_step = her->fade_blue_step = 0x80 / FRAMES;
    her->flags_9C |= FADE_IN;
}

static void go_home(void) {
    memcpy(g_ScriptVariableBank, s.vars, sizeof s.vars);
    unanchor();
    /* a battle started in place has no room script to unlock her movement after it */
    g_FieldMoveLock = (g_FieldMoveLock & ~1) | s.move_lock;
    place(s.x, s.z, s.yaw);
    if (s.tally.fled) show_her();
    end_trip();
}

typedef struct {
    const PeEnemyBuildApi *build;
    const PeRePlayApi *play;
    const char *archive;
    char assets[FOES][PE_IMP_ID_MAX];
    char packs[FOES][64];
    int count;
    double units, x, z;             /* the room's units per field unit, and Aya's room position: starts */
    int added;                      /* the roster number of the enemy added last */
    const PeReEnemyPlacement *foe;  /* everyone in the fight */
    int foes;
} RoomPacks;

/* The archives an enemy's model is looked for in: the player's own, then the other set's */
static const char *archive_name(const char *own, int i) {
    return !i ? own : !strcmp(own, "cdemd1") ? "cdemd3" : "cdemd2";
}

/* The game an asset is from: what comes before its ":" ("re2:enemy/em10" is RE2's) */
static const char *asset_game(const char *asset, char out[PE_IMP_ID_MAX]) {
    const char *colon = asset ? strchr(asset, ':') : NULL;
    if (!colon || colon == asset || colon - asset >= PE_IMP_ID_MAX) return NULL;
    memcpy(out, asset, (size_t)(colon - asset));
    out[colon - asset] = 0;
    return out;
}

/* While the importer works the packs and the catalog are its own: it refuses any enemy, and says so */
static int importer_free(const PeEnemyBuildApi *b, const char *game) {
    char why[200] = "", store[PE_IMP_ID_MAX];
    if (!game || snprintf(store, sizeof store, "%s:", game) >= (int)sizeof store) return 0;
    return b && b->struct_size >= sizeof *b && b->ensure(store, why, sizeof why) && !strstr(why, "busy");
}

/* The packs these enemies would fight with, made in the background as she comes in rather than as a battle
 * starts (the first of each kind takes a moment). add_room_pack picks among the same names. */
void pe_re_director_room_ahead(const char *game, const PeReEnemyPlacement *enemies, int count) {
    static uint64_t asked;             /* the kinds seen to, one bit each */
    static const char *asked_archive;  /* for this player's archive */
    const PeRePlayApi *api = pe_service_get(RE_PLAY_SERVICE, RE_PLAY_SERVICE_VERSION);
    const char *archive = api && HAS(api, enemy_archive) ? api->enemy_archive() : NULL;
    int free_now = -1;
    if (archive != asked_archive) asked = 0, asked_archive = archive;
    const PeReBattleRules *rules = pe_re_battle_rules(game);
    for (int i = 0; i < 2 * count; i++) {          /* them, then what they give birth to */
        const unsigned placed = enemies[i % count].kind;
        const unsigned kind = i < count ? placed : rules && rules->gives_birth_to ? rules->gives_birth_to(placed) : 0;
        if (i >= count && !kind) continue;
        char name[3][PE_IMP_ID_MAX], asset[PE_IMP_ID_MAX];
        const char *names[3] = {name[0], name[1], name[2]};
        int n = 0;
        if (kind >= 0x40 || (asked >> kind & 1)) continue;
        if (free_now < 0)
            free_now = importer_free(pe_service_get(PE_ENEMY_BUILD_SERVICE, PE_ENEMY_BUILD_SERVICE_VERSION), game);
        if (!free_now) return;
        asked |= 1ull << kind;
        if (pe_imp_enemy_kind_asset(game, kind, asset, sizeof asset) || pe_imp_enemy_body(asset) == PE_IMP_ENEMY_SCENE) continue;
        for (int a = 0; archive && a < 2; a++)
            if (snprintf(name[n], sizeof name[n], "%s-%s", asset, archive_name(archive, a)) < (int)sizeof name[n]) n++;
        snprintf(name[n++], sizeof name[0], "%s", asset);
        if (pe_re_ahead_want_pack(names, n)) asked &= ~(1ull << kind);
    }
}

/* A zombie busy at something in the room (behaviour 10) goes on with it in the battle: RE-Play names the
 * move's animation, loaded into its pack as "feeding_<name>" for the enemy rules to play. 1, or 0: it isn't */
static int room_clip(const RoomPacks *p, const PeReEnemyPlacement *e, PeReRoomClip *out) {
    char game[PE_IMP_ID_MAX], asset[PE_IMP_ID_MAX];
    if (!s_trip.game[0] || pe_imp_enemy_kind_asset(s_trip.game, e->kind, asset, sizeof asset)) return 0;
    const PeReBattleRules *rules = pe_re_battle_rules(asset_game(asset, game));
    if (!rules || !rules->keeps_room_move || !rules->keeps_room_move(e) || !HAS(p->play, enemy_room_move) ||
        p->play->enemy_room_move(e->slot, out->asset, sizeof out->asset) || !strrchr(out->asset, '/'))
        return 0;
    return snprintf(out->name, sizeof out->name, "feeding_%s", strrchr(out->asset, '/') + 1) < (int)sizeof out->name;
}

static void room_move(const RoomPacks *p, const PeReEnemyPlacement *e) {
    PeReRoomClip clip;
    if (room_clip(p, e, &clip) && s_eb->add_clip(p->added, clip.asset, 0, clip.name) < 0)
        pe_mod_log(MOD_ID, "the room's slot %u: its room move %s couldn't be loaded", e->slot, clip.asset);
}

/* Those of everyone of this kind in the fight, put in the pack first: add_clip then has them there, and
 * doesn't read them through the add-on's sandbox with the game stopped */
static void room_moves_ahead(const RoomPacks *p, const char *asset, const PeReEnemyPlacement *e) {
    PeReRoomClip clip[FOES];
    unsigned n = 0;
    char said[256] = "";
    for (int i = 0; i < p->foes && n < FOES; i++) {
        if (p->foe[i].kind != e->kind || !room_clip(p, &p->foe[i], &clip[n])) continue;
        unsigned k = 0;
        while (k < n && strcmp(clip[k].name, clip[n].name)) k++;
        n += k == n;
    }
    pe_re_enemy_pack_room(asset, clip, n, said, sizeof said);
    if (said[0]) pe_mod_log(MOD_ID, "%s", said);
}

/* The pack `asset` builds into, built first when it isn't current. 1, or 0 */
static int ready_pack(const PeEnemyBuildApi *b, const char *asset, int quiet, const PeReEnemyPlacement *e,
                      RoomPacks *p, char pack[64]) {
    char why[200] = "";
    if (pack_name(asset, pack, 64)) return 0;
    if (quiet && (!b || b->struct_size < sizeof *b)) return 0;
    pe_re_ahead_packs(1);                  /* the room's, made since she came in: never two makers of one pack */
    char game[PE_IMP_ID_MAX];
    if (importer_free(b, asset_game(asset, game))) {
        char said[256] = "";
        pe_re_enemy_pack_prepare(asset, said, sizeof said);
        if (said[0]) pe_mod_log(MOD_ID, "%s", said);
        room_moves_ahead(p, asset, e);
    }
    if (b && b->struct_size >= sizeof *b && b->ensure(asset, why, sizeof why)) {
        if (quiet) return 0;
        pe_mod_log(MOD_ID, "the room's %s: no fresh build (%s); an older pack is used if there is one", asset, why);
    }
    return 1;
}

/* The roster's next enemy, from that pack. 1, or 0 */
static int try_pack(const PeEnemyBuildApi *b, const char *asset, int quiet, const PeReEnemyPlacement *e,
                    RoomPacks *p, char pack[64]) {
    if (!ready_pack(b, asset, quiet, e, p, pack)) return 0;
    /* it opens where it stood beside Aya in the room, as the battle's backdrop draws the room around her */
    const int placed = p->units > 0;
    /* without its later forms: in a room each is an enemy of its own, fought where the story puts it */
    p->added = s_eb->add(pack, e->slot, placed, placed ? (e->x - p->x) / p->units : 0, placed ? (e->z - p->z) / p->units : 0, 0);
    return p->added >= 0;
}

/* The moves its kind fights with that a pack doesn't have (PeReBattleRules.battle_clips) */
static void battle_moves(const RoomPacks *p, const char *asset, const PeReEnemyPlacement *e) {
    char game[PE_IMP_ID_MAX], moves[PE_IMP_ID_MAX];
    const PeReBattleRules *rules = pe_re_battle_rules(asset_game(asset, game));
    unsigned n = 0;
    const PeReBattleClip *clip = rules && rules->battle_clips ? rules->battle_clips(e->kind, e->behaviour, &n) : NULL;
    for (unsigned i = 0; clip && i < n; i++)
        if (!clip[i].nthen &&   /* (several moves in one are the pack's own only) */
            (snprintf(moves, sizeof moves, "%s/%s", asset, clip[i].set ? clip[i].set : "own") >= (int)sizeof moves ||
            s_eb->add_clip(p->added, moves, clip[i].move, clip[i].name) < 0))
            pe_mod_log(MOD_ID, "battle: %s's move %u couldn't be loaded", asset, clip[i].move);
}

/* `takes` the pack of this player's archive for it, or the one all have. Which asset it was, NULL none */
static const char *pick_pack(int (*takes)(const PeEnemyBuildApi *, const char *, int, const PeReEnemyPlacement *, RoomPacks *, char *),
                             RoomPacks *p, const char *asset, const PeReEnemyPlacement *e, char variant[PE_IMP_ID_MAX], char pack[64]) {
    for (int i = 0; p->archive && i < 2; ++i)
        if (snprintf(variant, PE_IMP_ID_MAX, "%s-%s", asset, archive_name(p->archive, i)) < PE_IMP_ID_MAX && takes(p->build, variant, 1, e, p, pack))
            return variant;
    return takes(p->build, asset, 0, e, p, pack) ? asset : NULL;
}

/* What the room's foes give birth to is no foe of the room's: its pack is seen to as theirs are (a birth builds none) */
static void young_packs(RoomPacks *p) {
    const PeReBattleRules *rules = pe_re_battle_rules(s_trip.game);
    for (int i = 0; rules && rules->gives_birth_to && i < p->foes; i++) {
        PeReEnemyPlacement young = p->foe[i];
        char asset[PE_IMP_ID_MAX], variant[PE_IMP_ID_MAX];
        if (!(young.kind = (uint8_t)rules->gives_birth_to(young.kind)) || pe_imp_enemy_kind_asset(s_trip.game, young.kind, asset, sizeof asset))
            continue;
        int k = 0;
        while (k < s_pack_count && strcmp(s_packs[k].asset, asset)) k++;
        if (k < s_pack_count || k == (int)(sizeof s_packs / sizeof *s_packs) || !pick_pack(ready_pack, p, asset, &young, variant, s_packs[k].pack))
            continue;
        snprintf(s_packs[k].asset, sizeof s_packs[k].asset, "%s", asset);
        s_pack_count++;
    }
}

static int add_room_pack(const char *asset, int already_selected, const char *entrance, const PeReEnemyPlacement *e,
                         void *ctx) {
    RoomPacks *p = ctx;
    (void)entrance;   /* the enemy rules play it (pe_re_enemy_rules.c) */
    if (already_selected)
        for (int i = 0; i < p->count; i++)
            if (!strcmp(p->assets[i], asset)) {
                char pack[64];
                snprintf(pack, sizeof pack, "%s", p->packs[i]);
                p->added = s_eb->add(pack, e->slot, p->units > 0, p->units > 0 ? (e->x - p->x) / p->units : 0,
                                     p->units > 0 ? (e->z - p->z) / p->units : 0, 0);
                if (p->added < 0) return 0;
                room_move(p, e), battle_moves(p, asset, e);
                return 1;
            }
    if (p->count >= FOES) return 0;
    char variant[PE_IMP_ID_MAX], *pack = p->packs[p->count];
    const char *selected = pick_pack(try_pack, p, asset, e, variant, pack);
    if (!selected) return 0;
    room_move(p, e), battle_moves(p, asset, e);
    snprintf(p->assets[p->count++], PE_IMP_ID_MAX, "%s", asset);
    pe_mod_log(MOD_ID, "battle: room slot %u fights as %s (pack %s)", e->slot, selected, pack);
    return 1;
}

/* The pack a joining room enemy fights with: its kind's pack from the battle's start, else the one its
 * asset names (the room's archive variant first). No build mid-battle: a pack that isn't there refuses it. */
static int pack_for(const PeRePlayApi *api, const PeReEnemyPlacement *e, char pack[64]) {
    char asset[PE_IMP_ID_MAX], variant[PE_IMP_ID_MAX];
    if (!s_trip.game[0] || pe_imp_enemy_kind_asset(s_trip.game, e->kind, asset, sizeof asset)) return 0;
    for (int i = 0; i < s_pack_count; i++)
        if (!strcmp(s_packs[i].asset, asset)) {
            snprintf(pack, 64, "%s", s_packs[i].pack);
            return 1;
        }
    const char *archive = HAS(api, enemy_archive) ? api->enemy_archive() : NULL;
    if (archive && snprintf(variant, sizeof variant, "%s-%s", asset, archive) < (int)sizeof variant &&
        !pack_name(variant, pack, 64))
        return 1;
    return !pack_name(asset, pack, 64);
}

int pe_re_director_pack(unsigned kind, char pack[64]) {
    const PeRePlayApi *api = api_of();
    const PeReEnemyPlacement e = {.kind = (uint8_t)kind};
    return api && pack_for(api, &e, pack) ? 0 : -1;
}

/* The room's approach: the nearest enemy RE-Play lets start one (its grace over, placed and ready) */
static int available_approach(const PeRePlayApi *api, const PeReRoomEvent *room, double x, double z, int floor,
                              PeReEnemyPlacement *close) {
    if (!director(api) || !api->battle_encounter_allowed_for) return pe_trip_select_approach(api, room, x, z, floor, close);
    PeReEnemyPlacement eligible[16];
    PeReRoomEvent available = *room;
    available.enemies = eligible;
    available.count = 0;
    for (int i = 0; i < room->count && available.count < (int)(sizeof eligible / sizeof *eligible); ++i)
        if (api->battle_encounter_allowed_for(room->enemies[i].slot)) eligible[available.count++] = room->enemies[i];
    if (HAS(api, field_ready)) {
        const uint32_t ready = api->field_ready();
        const PeReEnemyPlacement *lead = NULL;
        double best = 0;
        for (int i = 0; i < available.count; ++i) {
            const PeReEnemyPlacement *e = &eligible[i];
            if (e->slot >= 32 || !(ready & (1u << e->slot)) || e->floor != floor) continue;
            const double distance = hypot(e->x - x, e->z - z);
            if (!lead || distance < best || (distance == best && e->slot < lead->slot)) lead = e, best = distance;
        }
        if (!lead) return 0;
        close[0] = *lead;
        return 1;
    }
    return pe_trip_select_approach(api, &available, x, z, floor, close);
}

/* Every room enemy walks in battle at its own pace from the field, so a zombie closes in as fast in a
 * fight as out of one */
static void paces(const PeRePlayApi *api) {
    PeReRoomEvent room = {sizeof room};
    const double k = api->units_per_pe_unit ? api->units_per_pe_unit() : 0;
    for (int slot = 0; slot < PE_ENEMY_BATTLE_SLOTS; slot++) s_eb->set_pace(slot, 0);
    if (!HAS(api, enemy_walk_speed) || k <= 0 || api->room(&room)) return;
    for (int i = 0; i < room.count; i++) {
        const double pace = api->enemy_walk_speed(room.enemies[i].slot) / k;
        s_eb->set_pace(room.enemies[i].slot, pace);
        if (pace > 0) pe_mod_log(MOD_ID, "battle: room slot %u walks %.1f a frame, as in the field", room.enemies[i].slot, pace);
    }
}

/* The roster: who RE-Play's director picks, each where it stood beside Aya. How many are in it. */
static int roster(const PeRePlayApi *api) {
    PeReRoomEvent room = {sizeof room};
    PeReEnemyPlacement close[FOES];
    double x = 0, z = 0;
    int floor;
    if (api->room(&room) || !api->encounter_position || room.stage != s_ap.stage || room.room != s_ap.room ||
        api->encounter_position(&x, &z, &floor))
        return 0;
    const PeReEnemyPlacement *all = room.enemies;
    const int all_count = room.count;
    room.count = s.kind == SCRIPTED ? pe_trip_select_boss(api, &room, close) : available_approach(api, &room, x, z, floor, close);
    room.enemies = close;
    if (!room.count) return 0;
    int lead = -1;
    s.directed = 0, s.called = s.primed = 0, s.dead = 0, s.reported = 0, s.confirmed = 0;
    if (director(api)) {
        uint8_t slots[FOES];
        s.called = HAS(api, battle_called) && api->battle_called(s_call_button) > 0;
        if (api->battle_settings) api->battle_settings(s_grace_seconds, s_grace_distance, s_grace_halve);
        lead = close[0].slot;
        const int n = api->battle_begin(close[0].slot, slots, FOES);
        for (int i = 0; i < n; ++i) handoff(api, slots[i], 0);
        int kept = 0;
        for (int i = 0; i < n; i++)
            for (int k = 0; k < all_count; k++)
                if (all[k].slot == slots[i]) {
                    close[kept++] = all[k];
                    break;
                }
        if (kept) room.count = kept, s.directed = 1;
    }
    s.room_x = x, s.room_z = z, s.room_pos_known = 1;
    if (s_eb->begin_roster(1)) {
        pe_mod_log(MOD_ID, "battle: the game is still in another battle");
        if (s.directed && api->battle_end) api->battle_end(0);
        return 0;
    }
    RoomPacks packs = {.build = pe_service_get(PE_ENEMY_BUILD_SERVICE, PE_ENEMY_BUILD_SERVICE_VERSION), .play = api,
                       .x = x, .z = z, .foe = close, .foes = room.count};
    packs.archive = HAS(api, enemy_archive) ? api->enemy_archive() : NULL;
    packs.units = api->units_per_pe_unit ? api->units_per_pe_unit() : 0;
    const int count = pe_trip_arm(&s_trip, &room, add_room_pack, &packs);
    s_trip.session = pe_trip_session(api);
    if (s.directed) {
        for (int i = 0; i < room.count; ++i) {
            int k = 0;
            while (k < count && s_trip.slot[k] != room.enemies[i].slot) ++k;
            if (k == count) reject(api, room.enemies[i].slot);
        }
        if (!count && api->battle_end) api->battle_end(0);
    }
    paces(api);
    s_pack_count = 0;
    for (int i = 0; i < packs.count && i < FOES; i++, s_pack_count++) {
        snprintf(s_packs[i].asset, sizeof s_packs[i].asset, "%s", packs.assets[i]);
        snprintf(s_packs[i].pack, sizeof s_packs[i].pack, "%s", packs.packs[i]);
    }
    young_packs(&packs);
    pe_re_enemy_rules_battle(&room, s_ap.effect);
    if (s_starts == STARTS_HIT && s.kind == PROXIMITY && s.directed && !s.called) {
        PeReFieldBlow blow;
        pe_re_enemy_rules_taken(lead, HAS(api, field_blow) && api->field_blow((uint8_t)lead, &blow) ? &blow : NULL);
    }
    return count;
}

/* A boss fight that didn't start, and why: logged each time, told the player once when it has failed
 * BOSS_TRIES_TOLD times in a row (it tries again every 3 seconds, and the story waits for it). */
static void boss_waits(const PeRePlayApi *api, const char *why) {
    if (s.kind != SCRIPTED) return;
    ++s_boss_tries;
    pe_mod_log(MOD_ID, "battle: the boss fight didn't start (try %d): %s", s_boss_tries, why);
    if (s_boss_tries != BOSS_TRIES_TOLD || !HAS(api, notice)) return;
    char line[160];
    snprintf(line, sizeof line, "The boss fight can't start yet: %s. It tries again every few seconds.", why);
    api->notice(line);
}

/* A battle that didn't start: whoever reached her may try again in a second. Left latched, she could walk
 * through everyone near that spot. */
static void try_again(void) {
    s_ap.latched = 0;
    s_ap.retry = s.kind == SCRIPTED ? 180 : 60;
}

static void leave(void) {
    if (!field_ready()) return;
    if ((g_ScriptVariableBank[VAR_BATTLE_FLAGS] & SKIP_BATTLES) && !(s.boss_rules & PE_RE_BOSS_RULE_ALWAYS_FIGHTS)) {
        end_trip();   /* Combat > No random battles */
        return;
    }
    const PeRePlayApi *api = api_of();
    if (!api || !roster(api)) {
        boss_waits(api, "the boss isn't in the room yet");
        try_again();
        end_trip();
        return;
    }
    const int paused = api->pause_for_battle();
    if (paused < 0) {
        pe_mod_log(MOD_ID, "battle: the imported room is busy");
        if (s.directed && api->battle_end) api->battle_end(0);
        boss_waits(api, "the room is busy");
        try_again();
        end_trip();
        return;
    }
    s.paused = paused > 0;
    memcpy(s.vars, g_ScriptVariableBank, sizeof s.vars);
    s.x = g_PlayerEntity->pos_x, s.z = g_PlayerEntity->pos_z, s.yaw = g_PlayerEntity->rot_y;
    s.frames = 0, s.tally = (PeReBattleTally){0}, s.readied = 0;
    s.move_lock = g_FieldMoveLock & 1;
    anchor(api);
    if (s_eb->start_here(HERE_MODE)) {
        pe_mod_log(MOD_ID, "battle: it couldn't start here");
        if (s.directed && api->battle_end) api->battle_end(0);
        boss_waits(api, "the game couldn't open the battle here");
        try_again();
        go_home();
        return;
    }
    s.entering = 1;
    s.state = D_HERE;
    pe_mod_log(MOD_ID, "battle: starts where Aya stands");
}

static int live_foes(void) {
    PeEnemyBattleFoe foes[PE_ENEMY_BATTLE_FOES];
    const int n = s_eb->foes(foes, PE_ENEMY_BATTLE_FOES);
    int live = 0;
    for (int i = 0; i < n; i++) live += foes[i].alive > 0;
    return live;
}

/* The battle's own time runs: not while it is starting (Aya can't move yet), in its menus, or once it is
 * won or lost. */
enum { RUNNING_AWAY = 4 };   /* g_BattleModeState while the escape plays (Battle_StepEscapeOrDeath) */
static int clock_runs(void) { return g_BattleModeState == 0 && !(g_GameStateFlags & (4 | 0x100)); }

/* The roster's bodies are up (the host spawns them all at once): from here the battle draws each one, and
 * RE-Play counts it, instead of the room's copy. One that didn't make it goes back to the room. */
static void confirm_roster(const PeRePlayApi *api, const PeEnemyBattleFoe *foes, int n) {
    for (int i = 0; i < s_trip.count; i++) {
        int k = 0;
        while (k < n && foes[k].slot != s_trip.slot[i]) k++;
        if (k < n) handoff(api, s_trip.slot[i], 1);
        else reject(api, s_trip.slot[i]);
    }
}

/* One battle frame: the foes' room positions and deaths to the director, its step (pursuit and
 * proximity while the clock runs), and the joiners into the battle */
static void direct(const PeRePlayApi *api) {
    FieldActor *aya = g_PlayerEntity;
    double ax, az;
    if (!api || !aya || api->battle_point(1, aya->pos_x / 65536.0, aya->pos_z / 65536.0, &ax, &az)) return;
    PeEnemyBattleFoe foes[PE_ENEMY_BATTLE_FOES];
    const int nf = s_eb->foes(foes, PE_ENEMY_BATTLE_FOES);
    if (!s.confirmed) confirm_roster(api, foes, nf), s.confirmed = 1;
    if (HAS(api, battle_outside_pace)) api->battle_outside_pace(s_outside_pace);
    for (int i = 0; i < nf && !s.tally.fled; i++) {        /* (the ones cleared away as she runs aren't beaten) */
        const unsigned slot = (unsigned)foes[i].slot;
        if (slot >= 32) continue;
        if (foes[i].alive > 0) {
            double rx, rz;
            if (api->battle_foe_moved && !api->battle_point(1, foes[i].x, foes[i].z, &rx, &rz))
                api->battle_foe_moved((uint8_t)slot, rx, rz);
            if (pe_re_enemy_rules_beaten(foes[i].foe)) s.dead |= 1u << slot;
        } else if (foes[i].alive == 0 || foes[i].alive == -2) {   /* beaten: its death over, or under way */
            s.dead |= 1u << slot;
            if (!(s.reported & (1u << slot))) {
                s.reported |= 1u << slot;
                if (api->battle_foe_died) api->battle_foe_died((uint8_t)slot);
            }
        }
    }
    if (HAS(api, battle_adds)) choose(api->battle_adds(s_call_add, clock_runs() || s.choosing));
    const int time_runs = clock_runs();
    PeReEnemyPlacement joins[FOES];
    const int nj = api->battle_step(ax, az, time_runs, joins, FOES);
    int joined = 0;
    for (int i = 0; i < nj; i++) {
        char pack[64];
        double hx, hz;
        handoff(api, joins[i].slot, 0);
        pe_re_enemy_rules_joins(&joins[i]);
        const int got = pack_for(api, &joins[i], pack), pt = api->battle_point(0, joins[i].x, joins[i].z, &hx, &hz);
        if (!got || pt || s_eb->join(pack, joins[i].slot, hx, hz) < 0) {
            reject(api, joins[i].slot);
            continue;
        }
        handoff(api, joins[i].slot, 1);
        pe_trip_add_slot(&s_trip, joins[i].slot);
        joined = 1;
    }
    if (joined && s_join_sound) Menu_PlayConfirmSound();
    /* D10: on screen first, nearest first; the chosen one's arrow while it is off the picture */
    if (api->battle_target_order) {
        uint8_t order[FOES];
        int slots[FOES];
        const int n = api->battle_target_order(order, FOES);
        for (int i = 0; i < n; i++) slots[i] = order[i];
        s_eb->order_targets(slots, n > 0 ? n : 0);
    }
    if (!HAS(api, battle_mark)) return;
    double tx, tz;
    int chosen = !s_eb->chosen_target(&tx, &tz);
    for (int i = 0; chosen && i < nf; i++)   /* gone behind a wall since, or dying */
        if ((pe_re_enemy_rules_walled(foes[i].foe) || pe_re_enemy_rules_dying(foes[i].foe)) && fabs(foes[i].x - tx) < 1 && fabs(foes[i].z - tz) < 1) chosen = 0;
    if (chosen) api->battle_mark(0, PE_RE_MARK_TARGET, tx, tz);
    else api->battle_mark(0, 0, 0, 0);
    /* mark 0 is the chosen target's arrow; only standing foes get a gold triangle, so a field bystander,
     * or one Aya can't hurt, never looks like one to aim at, one behind a wall isn't given away, and one dying is done with */
    int mark = 1;
    for (int i = 0; i < nf; ++i)
        if (foes[i].alive > 0 && !pe_re_enemy_rules_unhurt(foes[i].foe) && !pe_re_enemy_rules_walled(foes[i].foe) &&
            !pe_re_enemy_rules_dying(foes[i].foe)) {
            double x = foes[i].x, z = foes[i].z;
            pe_re_enemy_rules_seen(foes[i].foe, &x, &z);
            api->battle_mark(mark++, foes[i].winding_up ? PE_RE_MARK_WINDUP : PE_RE_MARK_CUE, x, z);
        }
    while (mark <= FOES) api->battle_mark(mark++, 0, 0, 0);
}

static void fight_over(void) {
    pe_re_throw_over(), pe_re_slip_over();
    /* won only once its enemies were up and fell: one that closed before they were ever up beat nobody, and
     * those in it get away as from an escape (pe_re_battle_tally_won) */
    const int won = pe_re_battle_tally_won(&s.tally);
    pe_mod_log(MOD_ID, "battle: %s", won ? "won" : s.tally.saw || s.tally.fled ? "ran away" : "closed before anyone was up");
    if (!won) s_ap.latched = 0;   /* a directed battle's survivors get their own grace (D18) */
    if (!s.directed && !won) s_ap.retry = 180;
    if (s.kind == PROXIMITY) s_ap.won = won;
    const PeRePlayApi *api = api_of();
    if (s.directed) {
        PeEnemyBattleFoe foes[PE_ENEMY_BATTLE_FOES];
        const int nf = s_eb->foes(foes, PE_ENEMY_BATTLE_FOES);
        for (int i = 0; i < nf && !s.tally.fled; i++) {
            const unsigned slot = (unsigned)foes[i].slot;
            if (slot >= 32) continue;
            if (won || pe_re_enemy_rules_beaten(foes[i].foe) || foes[i].alive == 0 || foes[i].alive == -2) s.dead |= 1u << slot;
            if (api && api->battle_foe_died && (s.dead & (1u << slot)) && !(s.reported & (1u << slot))) {
                s.reported |= 1u << slot;
                api->battle_foe_died((uint8_t)slot);
            }
        }
        unsigned mask = 0, survivors = 0;
        int beaten = 0;
        for (int t = 0; t < s_trip.count; t++) {
            const unsigned slot = 1u << s_trip.slot[t];
            if (s.dead & slot) mask |= 1u << t, beaten++;
            else survivors |= slot;
        }
        if (!won) pe_mod_log(MOD_ID, "battle: escape survivor slots 0x%04x", survivors);
        for (int i = 0; !won && i < nf; i++)   /* those she ran from keep their wounds while she stays */
            if (foes[i].alive > 0 && (unsigned)foes[i].slot < 32 && !(s.dead & (1u << foes[i].slot)) &&
                !pe_re_enemy_rules_beaten(foes[i].foe))
                pe_re_enemy_rules_fled(foes[i].foe);
        pe_trip_defeated(&s_trip, mask);
        if (api && api->battle_end) api->battle_end(!won);
        pe_mod_log(MOD_ID, "battle: end %s, %d of %d in it beaten", won ? "won" : "escaped", beaten, s_trip.count);
    } else {
        pe_trip_defeated(&s_trip, s_eb->defeated());
    }
    s_trip.canister_detonated = s.kind == SCRIPTED && s_ap.effect == PE_RE_BOSS_CANISTER && pe_re_enemy_rules_canister_detonated();
    /* the fight's marks go with it: the room's picture stays up until she is back (D_AFTER), and nobody in it
     * is a target any more */
    if (api && HAS(api, battle_mark))
        for (int mark = 0; mark <= FOES; mark++) api->battle_mark(mark, 0, 0, 0);
    s_trip_wait = 1800;   /* half a minute, then the wait is logged; a win is never dropped for it */
    s.state = D_AFTER;
    s.frames = 0;
}

static void step(void) {
    /* The steps into the battle go on after it is on: the last one closes them, and until then the game
     * refuses every other battle (enemy_battle's here_step). */
    int entered = 0;
    if (s.entering && (entered = s_eb->here_step())) s.entering = 0;
    if (s.state == D_IDLE) return;
    if (!pe_save_loaded() || (unsigned)g_SceneDispatchToken == TOKEN_TITLE) {   /* Game Over, the title */
        end_trip();
        return;
    }
    switch (s.state) {
    case D_LEAVE:
        leave();
        break;
    case D_HERE:
        if (pe_in_battle()) {
            s.state = D_FIGHT, s.frames = 0;
            if (s.kind == SCRIPTED) s_boss_tries = 0;
            break;
        }
        if (entered < 0 || ++s.frames > START_FRAMES) {
            pe_mod_log(MOD_ID, "battle: it didn't start");
            boss_waits(api_of(), "the game didn't open the battle");
            try_again();
            go_home();
        }
        break;
    case D_FIGHT:
        if (!pe_in_battle()) fight_over();
        break;
    case D_AFTER:
        if (!field_ready()) {
            s.frames = 0;
            break;
        }
        if (++s.frames >= SETTLE_FRAMES) go_home();
        break;
    }
}

static void begin(int kind) {
    s.kind = kind;
    s.room_pos_known = 0;
    s.tally = (PeReBattleTally){0};
    s_trip.armed = 0;
    s.state = D_LEAVE;
}

/* Whether the room's game fights in the field at all, and its part of the game has battles on: only the first
 * pack's parts have switches, another game's are all on */
static int battles_on(const PeReRoomEvent *room) {
    const PeReBattleRules *rules = pe_re_battle_rules(room->game);
    const PeReGamePack *first = pe_re_game_pack_first();
    if (!rules || !rules->approach_reach) return 0;
    if (!first || first->battle != rules || !rules->zone || !rules->nzones) return 1;
    const unsigned zone = rules->zone(room->stage, room->room);
    return zone >= ZONES_MAX || s_zone_on[zone];
}

static void check_approach(void) {
    const PeRePlayApi *api = api_of();
    const int calls = api && HAS(api, battle_called);
    if (s.state != D_IDLE || s_trip.armed || !field_ready()) {
        if (calls) api->battle_called(0);
        return;
    }
    if (!api || !HAS(api, encounter_position) || !api->room) return;
    PeReRoomEvent room = {sizeof room};
    if (api->room(&room)) return;
    /* With battles off (Combat > No random battles, or the room's part of the game), only a boss its game
     * says always fights starts one */
    const unsigned boss_rules = pe_re_battle_boss_rules(room.game);
    const int skipping = !!(g_ScriptVariableBank[VAR_BATTLE_FLAGS] & SKIP_BATTLES);
    const int fights = !skipping && battles_on(&room);
    PeReEnemyPlacement boss[FOES];
    const int boss_anyway = !fights && (boss_rules & PE_RE_BOSS_RULE_ALWAYS_FIGHTS) && pe_trip_select_boss(api, &room, boss);
    if (skipping && !boss_anyway) {
        if (calls) api->battle_called(0);
        return;
    }
    /* one she calls for herself waits for nothing the last fight left behind */
    if (HAS(api, battle_call_rules)) api->battle_call_rules(s_call_pick, s_call_only);
    if (HAS(api, battle_starts)) api->battle_starts(s_starts == STARTS_HIT ? pe_re_enemy_rules_grab : s_starts == STARTS_CAUGHT ? pe_re_enemy_rules_reach : NULL);
    if (HAS(api, field_strikes)) {
        const Combatant *aya = pe_aya_core();
        api->field_strikes(s_starts == STARTS_HIT && aya, aya ? aya->curHP : 0, aya ? aya->maxHP : 0);
    }
    if (calls && api->battle_called(fights && s_call_button) && fights) s_ap.latched = s_ap.retry = 0;
    if (!fights) {
        s_ap.latched = 0;
        if (!boss_anyway) return;
    }
    pe_re_ahead_packs(0);
    pe_re_director_room_ahead(room.game, room.enemies, room.count);   /* those a door didn't bring */
    double x, z;
    int floor;
    if (api->encounter_position(&x, &z, &floor)) return;
    const int same_room = room.stage == s_ap.stage && room.room == s_ap.room;
    if (!same_room) s_ap.retry = 0;
    PeReEnemyPlacement close[FOES];
    const int scripted = pe_trip_select_boss(api, &room, close);
    if (s_ap.retry > 0) {
        s_ap.retry--;
        return;
    }
    if (s_ap.latched) {
        const double dx = x - s_ap.x, dz = z - s_ap.z;
        int anchor_alive = 0;
        for (int i = 0; i < room.count; i++) anchor_alive |= room.enemies[i].slot == s_ap.slot;
        if (!scripted && same_room && floor == s_ap.floor && (!s_ap.won || anchor_alive) &&
            dx * dx + dz * dz < PE_TRIP_APPROACH_REARM * PE_TRIP_APPROACH_REARM)
            return;
        s_ap.latched = 0;
    }
    if (!scripted && !fights) return;
    if (!scripted && api->struct_size >= sizeof *api && api->advance_enemies) api->advance_enemies(x, z, floor);
    if (!scripted && !available_approach(api, &room, x, z, floor, close)) return;
    const int effect = scripted && HAS(api, prepare_boss) ? api->prepare_boss(close[0].slot) : PE_RE_BOSS_STANDARD;
    if (effect == PE_RE_BOSS_WAIT) return;
    s_ap.stage = room.stage, s_ap.room = room.room, s_ap.floor = floor;
    s_ap.x = (int16_t)close[0].x, s_ap.z = (int16_t)close[0].z;
    s_ap.slot = close[0].slot, s_ap.won = 0, s_ap.latched = !scripted;
    s_ap.effect = effect;
    s.boss_rules = scripted ? boss_rules : 0;
    begin(scripted ? SCRIPTED : PROXIMITY);
    pe_mod_log(MOD_ID, "room %u-%02X: encounter with enemy slot %u at %d,%d", (unsigned)room.stage + 1,
               (unsigned)room.room, close[0].slot, s_ap.x, s_ap.z);
}

/* ---- hooks ---- */

static int on_frame(void *ctx, void *user) {
    (void)ctx, (void)user;
    step();
    if (s_trip.armed && s.state == D_IDLE) {   /* the defeats, once the imported room is back */
        /* Kept until the room takes them, the session changes or a new game starts (pe_trip_report): a
         * dropped defeat would stand a beaten boss up again */
        const int beaten = pe_trip_report(&s_trip, api_of());
        if (beaten > 0) pe_mod_log(MOD_ID, "imported room: %d placements beaten", beaten);
        else if (!beaten && --s_trip_wait == 0) pe_mod_log(MOD_ID, "imported room: still waiting to report the battle's defeats");
    }
    check_approach();
    return 0;
}

enum { AT_FULL = 0x2328 };                              /* the game's own limit (Battle_Update) */
/* The half frames this battle frame takes of the escape clock (battle_clock). None before Aya's AT bar is
 * first full: until then she can't answer an attack, and RE2 had no such wait. */
static int escape_time(void) {
    const Combatant *aya = pe_aya_core();
    if (clock_runs() && aya && aya->atb >= AT_FULL) s.readied = 1;
    if (!s.readied || !clock_runs() || s_clock_fight == CLOCK_STOPPED) return 0;
    return s_clock_fight == CLOCK_FULL ? 2 : 1;
}

/* One who throws instead of shooting: her throw, and the door she may leave by, whatever the fight is doing */
static void throws(const PeRePlayApi *api) {
    const FieldActor *her = g_PlayerEntity;
    const int runs = clock_runs() && !s.entering && !s.choosing;
    pe_re_throw_frame(runs);
    if (!api || !HAS(api, battle_door) || !her) return;
    const int can = runs && !pe_re_throw_busy() && pe_re_enemy_rules_player_free();
    if (!api->battle_door(can, her->pos_x / 65536.0, her->pos_z / 65536.0, her->rot_y)) return;
    g_FieldPadPressed = 0;                                  /* (the same button would pick a target) */
    g_BattleModeState = RUNNING_AWAY;
}

static int on_battle(void *ctx, void *user) {
    (void)ctx, (void)user;
    if (s.entering && pe_in_battle() && s_eb->here_step()) s.entering = 0;
    if (s.state != D_FIGHT) return 0;
    if (s.boss_rules & PE_RE_BOSS_RULE_NO_RUNNING) pe_re_enemy_rules_no_running();
    if (s.called && (s_call_ready || pe_re_throw_can()) && !s.primed && !s.entering && clock_runs()) {
        Combatant *aya = pe_aya_core();
        if (aya) aya->atb = AT_FULL, s.primed = 1;
    }
    pe_re_slip_frame(clock_runs() && !s.entering && !s.choosing);
    if (pe_re_throw_can()) throws(api_of());
    if (g_BattleModeState == RUNNING_AWAY) pe_re_battle_tally(&s.tally, 0, 1);
    if (s.directed && s_eb->active()) direct(api_of());
    const PeRePlayApi *api = api_of();
    if (api && HAS(api, battle_clock))
        api->battle_clock(escape_time());
    pe_re_battle_tally(&s.tally, live_foes(), 0);
    return 0;
}

/* A shot is a noise the room's enemies hear (D10) */
static int on_shot(void *ctx, void *user) {
    (void)ctx, (void)user;
    if (!s.directed || !s.paused || !g_PlayerEntity) return 0;
    const PeRePlayApi *api = api_of();
    double x, z;
    if (api && HAS(api, battle_noise) && api->battle_point &&
        !api->battle_point(1, g_PlayerEntity->pos_x / 65536.0, g_PlayerEntity->pos_z / 65536.0, &x, &z))
        api->battle_noise(x, z);
    return 0;
}

/* After a Game Over the field frames stop with the trip still on and the game goes to the title, which
 * draws without PE_HOOK_FRAME_DRAWN */
static int on_drawn(void *ctx, void *user) {
    (void)ctx, (void)user;
    if (s.state != D_IDLE && ((unsigned)g_SceneDispatchToken == TOKEN_TITLE || !pe_save_loaded())) end_trip();
    return 0;
}

static int on_new_game(void *ctx, void *user) {
    (void)ctx, (void)user;
    s_trip.armed = 0;
    s_boss_tries = 0;
    s_ap.latched = 0;
    s_ap.retry = 0;
    end_trip();
    return 0;
}

int pe_re_director_busy(void) { return s.state != D_IDLE; }
int pe_re_director_boss_effect(void) { return s.state != D_IDLE && s.kind == SCRIPTED ? s_ap.effect : PE_RE_BOSS_STANDARD; }

void pe_re_director_menu(const char *sub) {
    const PeReGamePack *first = pe_re_game_pack_first();
    const PeReBattleRules *rules = first ? first->battle : NULL;
    for (unsigned i = 0; rules && rules->zone_names && i < rules->nzones && i < ZONES_MAX; i++)
        pe_menu_register_toggle(sub, rules->zone_names[i], rules->zone_help ? rules->zone_help[i] : "", &s_zone_on[i], NULL);
    pe_menu_register_toggle(sub, "R1 starts a fight", "Tap R1 to fight the nearest enemy you can see, hold it to fight several (up to 7).", &s_call_button, NULL);
    static const char *const k_starts[] = {"When you get close", "When you're caught", "When you're hit (RE2)"};
    pe_menu_register_choice(sub, "Fights start", "When you get close: as soon as an enemy near you has noticed you. When you're caught: only once one is near enough to grab or strike you and faces you, so you can run past. When you're hit: enemies grab, bite and strike at you in the room, and the fight opens with the one that lands. R1 and bosses start fights in all three.",
                            &s_starts, k_starts, 3);
    pe_menu_register_toggle(sub, "R1 fights start ready", "A fight you start with R1 begins with your AT bar full, so you shoot first.", &s_call_ready, NULL);
    pe_menu_register_toggle(sub, "Hold R1 to choose", "Holding R1 stops the room while you choose whom to fight: Left and Right move, Cross switches one on or off, Square all of them, Circle backs out, letting go of R1 fights. Off: holding R1 fights all you can see.", &s_call_pick, NULL);
    static const char *const k_who[] = {"Anyone close", "Only who I pick"};
    pe_menu_register_choice(sub, "Who joins a fight you start", "In a fight you start with R1. Anyone close: the room's other enemies come and join as they reach you. Only who I pick: they keep where they are until it's over. Bosses keep their own rules.",
                            &s_call_only, k_who, 2);
    pe_menu_register_toggle(sub, "Ada's time bar is faster", "While you play as Ada, her time bar fills half again as fast as Aya's. She has no powers to fall back on.", pe_re_stand_in_quick(), NULL);
    pe_menu_register_toggle(sub, "R1 adds enemies during a fight", "Tap R1 in a fight to bring in the enemy with the arrow over it, hold it to choose several. Your time bar and target stay as they are. Not in boss fights, or once a fight is full.", &s_call_add, NULL);
    pe_menu_register_int(sub, "Grace after running (s)", "After you run from a battle its survivors can't start another for this long...",
                         &s_grace_seconds, 0, 30, 1);
    pe_menu_register_int(sub, "Grace distance", "...or until you're this far from them (room units).", &s_grace_distance, 0, 20000, 250);
    pe_menu_register_toggle(sub, "Shorter grace each time", "Each further escape from the same enemies halves it.", &s_grace_halve, NULL);
    static const char *const k_clock[] = {"Half speed", "Full speed", "Stopped"};
    pe_menu_register_choice(sub, "Escape clock in battles", "How fast RE2's countdown runs in a battle. It always waits until your first AT bar is full, and while a menu is open. The play time your rank is judged by goes the same way.",
                            &s_clock_fight, k_clock, 3);
    pe_menu_register_int(sub, "Pace outside a fight (%)", "How fast the room's other enemies come for you while you fight: 100 as before it, 0 they stand still.",
                         &s_outside_pace, 0, 200, 25);
    pe_menu_register_toggle(sub, "Sound when one joins", "A chime when another of the room's enemies joins the battle.", &s_join_sound, NULL);
}

int pe_re_director_install(void) {
    s_eb = pe_service_get(PE_ENEMY_BATTLE, PE_ENEMY_BATTLE_VERSION);
    if (!s_eb || s_eb->struct_size < sizeof *s_eb) return -1;
    pe_hook_add(PE_HOOK_FRAME, on_frame, NULL, PE_PRIORITY_LATE, MOD_ID);
    pe_hook_add(PE_HOOK_WEAPON_FIRED, on_shot, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_BATTLE_UPDATE, on_battle, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_NEW_GAME, on_new_game, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_SAVE_READ, on_new_game, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_FRAME_DRAWN, on_drawn, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    pe_hook_add(PE_HOOK_TITLE_FRAME, on_drawn, NULL, PE_PRIORITY_NORMAL, MOD_ID);
    return 0;
}
