/* pe-re-room-audit: every room as the player would find it, held against the room's own data.
 *
 *   pe-re-room-audit <store root> [checkpoint.resave ...]
 *
 * With checkpoints: each room as that save comes back to it. Without: every room the store has, by the door that
 * leads in, in a new game. The room's scripts run on the plugin's own session, then three seconds of play. One line
 * a finding, tab-separated: room, player, where from, "bad" or "note", what kind, what. A room with nothing wrong has
 * one "ok" line. Exit 0, 1 with anything bad, 2 when the store can't be read. re_play_rooms.py makes the report. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_imp.h"
#include "pe_imp_world.h"
#include "pe_re_clips.h"
#include "pe_re_play_internal.h"
#include "pe_re_save.h"
#include "pe_re_skip.h"
#include "pe_src_re2.h"

void pe_imp_registry_reset(void);
#define GAME "re2"
enum { TICKS = 90, KINDS = 256 };

static const char *s_store, *s_from;
static char s_room[16];
static unsigned s_player;
static int s_bad, s_said;

static void say(int bad, const char *kind, const char *fmt, ...) {
    char text[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    printf("%s\t%u\t%s\t%s\t%s\t%s\n", s_room, s_player, s_from, bad ? "bad" : "note", kind, text);
    s_bad += bad, s_said++;
}

/* A kind's model, read once: its bones, 0 when there is none */
static unsigned model_bones(unsigned kind) {
    static uint8_t tried[KINDS];
    static unsigned bones[KINDS];
    if (kind >= KINDS) return 0;
    if (!tried[kind]) {
        PeImpModel m;
        char id[PE_IMP_ID_MAX], why[160];
        memset(&m, 0, sizeof m);
        tried[kind] = 1;
        snprintf(id, sizeof id, GAME ":enemy/em%02x", kind);
        if (!pe_imp_catalog_model(s_store, id, &m, why, sizeof why)) bones[kind] = m.bones;
        pe_imp_model_free(&m);
    }
    return bones[kind];
}

static int has_logic(unsigned stage, unsigned room, unsigned player) {
    char id[PE_IMP_ID_MAX];
    PeImpRoomLogic *l = NULL;
    pe_re_logic_id(GAME, stage, room, player, id, sizeof id);
    const int there = !pe_imp_catalog_roomlogic(s_store, id, &l, NULL, 0) && l;
    free(l);
    return there;
}

/* Everybody a script placed is listed, or gone for a reason the game has */
static void check_placed(const PeReSession *s) {
    PeReEnemyPlacement listed[PE_RE_ENEMIES_MAX];
    const int n = pe_re_session_enemies(s, listed, PE_RE_ENEMIES_MAX);
    uint32_t size = 0;
    const uint8_t *rdt = pe_imp_logic_section(s->logic, PE_IMP_LOGIC_RDT0, NULL, &size);
    const unsigned group = s->stage >= 3 || pe_re_flag(&s->progress.flags, PE_RE_FG_STATUS, 6) ? PE_RE_FG_ENEMY + 1 : PE_RE_FG_ENEMY;
    for (int i = 0; rdt && i < s->run.nenemy; i++) {
        const uint32_t at = s->run.enemy[i] & PE_RE_ENEMY_AT;
        if (at + 22 > size) { say(1, "placement", "record %d lies past the room's end", i); continue; }
        const uint8_t *e = rdt + at;
        const unsigned slot = (unsigned)pe_re_scd_enemy_slot(rdt, s->run.enemy[i]), kind = e[3];
        int seen = 0;
        for (int k = 0; k < n; k++) seen |= listed[k].slot == slot && listed[k].kind == kind;
        if (seen) continue;
        const int work = slot == 0xFF ? 1 : slot < 16 ? 2 + (int)slot : -1;
        if (e[9] != 0xFF && pe_re_flag(&s->progress.flags, group, e[9])) continue;              /* killed before */
        if (work < 0) say(1, "placement", "EM%02X has slot %u, which nothing holds", kind, slot);
        else if (slot < 16 && s->run.em_dead[slot]) continue;
        else if ((uint16_t)s->run.works[work][PE_RE_MEMBER_ID] != kind) continue;               /* the slot is another's now */
        else if (!s->run.works[work][0]) continue;                                              /* a script took it away */
        else say(0, "held back", "EM%02X slot %u is there and not shown (the game's own rule, pe_re2_list_enemy)", kind, slot);
    }
    for (int k = 0; k < n; k++)
        if (!model_bones(listed[k].kind)) say(1, "model", "EM%02X slot %u has no model in the store", listed[k].kind, listed[k].slot);
}

/* As the room opens: whoever the room's data gives a clip is in that clip (ROOM.C Em_init_move) */
static void check_start_poses(const PeReSession *s) {
    PeReSceneActor actors[17];
    const int n = pe_re_scd_scene_actors(&s->run, actors, 17);
    for (int work = 1; work < 18; work++) {
        const unsigned motion = s->run.em_start[work].motion, slot = work == 1 ? 0xFFu : (unsigned)work - 2;
        const int16_t *w = s->run.works[work];
        if (!motion || !((uint16_t)w[0] & 1u)) continue;
        const PeReSceneActor *a = NULL;
        for (int i = 0; i < n; i++) if (actors[i].slot == slot) a = &actors[i];
        const unsigned kind = (uint16_t)w[PE_RE_MEMBER_ID];
        if (!a || !a->direct) say(1, "pose", "EM%02X slot %u starts in move %u by the room's data and has no clip", kind, slot, motion & 0xFF);
        else if (a->move != (motion & 0xFF))
            say(1, "pose", "EM%02X slot %u starts in move %u by the room's data, and is in %u", kind, slot, motion & 0xFF, a->move);
    }
}

/* Every clip somebody is in can be played: its list is in the store, has the move, and fits the body */
static void check_clips(PeReSession *s, uint8_t told[18]) {
    PeReSceneActor actors[17];
    const int n = pe_re_scd_scene_actors(&s->run, actors, 17);
    for (int i = 0; i < n; i++) {
        PeReSceneActor *a = &actors[i];
        const unsigned at = a->slot == 0xFF ? 17 : a->slot;
        if (!a->direct || at > 17 || told[at]) continue;
        pe_re_session_actor_clip(s, a);
        char why[160] = "";
        const PeImpAnimation *set = a->bank[0] ? pe_re_clips(s_store, a->bank, why, sizeof why) : NULL;
        const char *what = !a->bank[0] ? "no list of clips is named" : !set ? "that list is not in the store" :
                           a->move >= set->moves ? "the list is shorter" : !set->move[a->move].frames ? "the move is empty" :
                           model_bones(a->kind) && set->bones != model_bones(a->kind) ? "its bones are another body's" : NULL;
        if (!what) continue;
        told[at] = 1;
        say(1, "clip", "EM%02X slot %u move %u of %s: %s", a->kind, a->slot, a->move, a->bank[0] ? a->bank : "?", what);
    }
}

static void check_skips(const PeReSession *s) {
    const PeReSkipRules *rules = pe_re_skip_rules(GAME);
    for (unsigned f = 0; f < PE_RE_SKIP_FORMS; f++) {
        if (!s->run.skipped_by_form[f]) continue;
        const PeReSkipRule *r = rules ? pe_re_skip_rule(rules, f) : NULL;
        say(!r || r->kind == PE_RE_SKIP_NEVER, "skipped", "%s, %u times: %s", pe_re_skip_form_name(f),
            s->run.skipped_by_form[f], r ? r->lost : "not on the game's list");
    }
    if (s->run.stopped) say(1, "script", "a task never yielded (level %u, at 0x%X)", s->run.hung_level, (unsigned)s->run.hung_at);
}

static void check_ways(const PeReSession *s) {
    char id[PE_IMP_ID_MAX], why[160];
    uint32_t n = 0;
    pe_imp_logic_section(s->logic, PE_IMP_LOGIC_DOOR, &n, NULL);
    for (uint32_t i = 0; i < n; i++) {
        PeImpDoor d;
        if (pe_imp_logic_door(s->logic, i, &d) || !pe_re_scd_live(&s->run, d.at)) continue;
        const unsigned stage = d.stage == 0xFF ? s->stage : d.stage;
        if (!has_logic(stage, d.room, s->player)) say(1, "door", "zone %u leads to %x-%02X, which the store does not have", d.zone.id, stage + 1, d.room);
    }
    pe_imp_logic_section(s->logic, PE_IMP_LOGIC_PICK, &n, NULL);
    for (uint32_t i = 0; i < n; i++) {
        PeImpPickup p;
        if (pe_imp_logic_pickup(s->logic, i, &p) || !pe_re_scd_live(&s->run, p.at) || p.model >= 32) continue;
        PeImpModel m;
        memset(&m, 0, sizeof m);
        snprintf(id, sizeof id, GAME ":object/%x%02x-%u", s->stage + 1, s->room, p.model);
        if (pe_imp_catalog_model(s_store, id, &m, why, sizeof why))
            say(0, "pickup", "item %02X in zone %u has model %u, which the store does not have: %s", p.item, p.zone.id, p.model, why);
        pe_imp_model_free(&m);
    }
}

static void check_room(PeReSession *s) {
    uint8_t told[18] = {0};
    const int bad = s_said;
    snprintf(s_room, sizeof s_room, "%x-%02X", s->stage + 1, s->room), s_player = s->player;
    if (!s->run.ran) {
        const int none = !s->run.sec[0] && !s->run.sec[1];   /* an ending's room: a picture and nothing to run */
        say(!none, "script", none ? "the room has no scripts" : "the room's scripts did not run");
        return;
    }
    check_placed(s);
    check_start_poses(s);
    check_clips(s, told);
    check_ways(s);
    const unsigned stage = s->stage, room = s->room;
    for (int i = 0; i < TICKS; i++) {
        pe_re_session_tick(s);
        if (s->stage != stage || s->room != room) break;    /* its scene went on to the next room */
        check_clips(s, told);
    }
    check_skips(s);
    if (s_said == bad) printf("%s\t%u\t%s\tok\t\t%d placed\n", s_room, s_player, s_from, s->run.nenemy);
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: pe-re-room-audit <store root> [checkpoint.resave ...]\n"); return 2; }
    s_store = argv[1];
    pe_imp_registry_reset();
    static const PeImpReader *const k_readers[] = {
        &g_re2_logic_ps1, &g_re2_rooms_ps1, &g_re2_items_ps1, &g_re2_objects_ps1, &g_re2_exe_tables_ps1, &g_re2_emd_ps1,
        &g_re2_pld_ps1, &g_re2_player_moves_ps1, &g_re2_rbj_ps1, &g_re2_core_effects_ps1,
        &g_re2_core_bank_ps1, &g_re2_core_palette_ps1};
    for (size_t i = 0; i < sizeof k_readers / sizeof *k_readers; i++) pe_imp_add_reader(k_readers[i]);
    pe_imp_set_naming(GAME, g_re2_naming);
    const PeReGame *game = pe_re_game_named(GAME);
    static PeReSession s;
    char why[200];
    int rooms = 0;
    if (argc > 2) {
        for (int i = 2; i < argc; i++) {
            static uint8_t bytes[PE_RE_SAVE_SIZE];
            static PeReSaved saved;
            const char *name = strrchr(argv[i], '/');
            snprintf(s_room, sizeof s_room, "?"), s_from = argv[i], s_player = 0;
            FILE *f = fopen(argv[i], "rb");
            const size_t size = f ? fread(bytes, 1, sizeof bytes, f) : 0;
            if (f) fclose(f);
            (void)name;
            if (!f || pe_re_save_decode_checkpoint(bytes, size, &saved)) { say(1, "save", "not a checkpoint"); continue; }
            snprintf(s_room, sizeof s_room, "%x-%02X", (unsigned)saved.stage + 1, (unsigned)saved.room), s_player = saved.player;
            memset(&s, 0, sizeof s);
            if (pe_re_session_resume(&s, s_store, &saved, why, sizeof why)) { say(1, "save", "the room did not come up: %s", why); continue; }
            rooms++;
            check_room(&s);
            pe_re_session_end(&s);
        }
    } else {
        s_from = "data";
        for (unsigned player = 0; player < 2; player++)
            for (unsigned stage = 0; stage < 7; stage++)
                for (unsigned room = 0; room < 64; room++) {
                    if (!has_logic(stage, room, player)) continue;
                    snprintf(s_room, sizeof s_room, "%x-%02X", stage + 1, room), s_player = player;
                    memset(&s, 0, sizeof s);
                    PeImpDoor way = {0};
                    if (pe_re_session_start(&s, s_store, game, player, why, sizeof why)) { say(1, "room", "no new game: %s", why); continue; }
                    if (pe_re_session_entrance(&s, s_store, stage, room, &way)) way = (PeImpDoor){0};
                    if (pe_re_session_enter(&s, s_store, stage, room, way.camera, way.next_x, way.next_z, way.next_dir, why, sizeof why)) {
                        say(1, "room", "it did not come up: %s", why);
                        pe_re_session_end(&s);
                        continue;
                    }
                    rooms++;
                    check_room(&s);
                    pe_re_session_end(&s);
                }
    }
    if (!rooms) { fprintf(stderr, "no rooms in %s\n", s_store); return 2; }
    return s_bad ? 1 : 0;
}
