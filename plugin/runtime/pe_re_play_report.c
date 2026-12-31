/* Diagnostic text formatters, crash notes, and bug report writer for RE-Play (runtime). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pe_re_play_report.h"
#include "pe_re_door.h"
#include "pe_re_game_pack.h"
#include "pe_re_save.h"
#include "pe_mod_api.h"
#include "re_host.h"

const char *pe_re_play_scenario_name(const PeReSession *session) {
    static char name[40];
    const PeReGamePack *pack = pe_re_session_pack(session);
    if (pack && pack->extra_player_name && pack->extra_player && session->player_id == pack->extra_player)
        return pack->extra_player_name;
    const int b = pe_re_flag(&session->progress.flags, PE_RE_FG_STATUS, 1);
    /* (somebody played for a while is still in that player's scenario) */
    snprintf(name, sizeof name, "%s %c", pe_re_player_name(pack, session->player), b ? 'B' : 'A');
    return name;
}

void pe_re_play_text_scripts(const PeReSession *session, int playing, char *out, unsigned size) {
    const PeReScdRun *r = &session->run;
    if (!playing || !r->ran) { snprintf(out, size, playing ? "Not run (every zone counts)." : "-"); return; }
    snprintf(out, size, "%d tasks running; %d instructions, %d skipped (first 0x%02X), %d never yielded (at 0x%X), longest run %u; %d zones, %d changed; %d events; F/U zone %d/%d.",
             r->waiting, r->executed, r->skipped, r->skipped ? r->first_skipped : 0, r->stopped, r->stopped ? r->hung_at : 0,
             r->guard.longest, r->nlive, r->nreset,
             session->events, session->progress.flags.work[PE_RE_WORK_F_ATARI], session->progress.flags.work[PE_RE_WORK_U_ATARI]);
}

void pe_re_play_text_pocket(const PeReSession *session, int playing, char *out, unsigned size) {
    size_t w = 0;
    out[0] = 0;
    if (!playing || !session->progress.held) { snprintf(out, size, "Empty."); return; }
    for (int i = 0; i < session->progress.held && w + 1 < size; i++) {
        char name[48];
        const PeReHeld *h = &session->progress.pocket[i];
        pe_re_item_name(session->items, h->item, name, sizeof name);
        int k = h->count > 1 ? snprintf(out + w, size - w, "%s%s x%u", i ? ", " : "", name, (unsigned)h->count)
                             : snprintf(out + w, size - w, "%s%s", i ? ", " : "", name);
        if (k < 0) break;
        w += (size_t)k;
    }
}

void pe_re_play_text_scene(const PeReSession *session, int playing, int scene_locked, char *out, unsigned size) {
    snprintf(out, size, "%s", !playing ? "-" : session->run.player_dest.moving ? "Scripted movement" :
                              scene_locked ? "Input locked" : "Player control");
}

void pe_re_play_text_status(const PeReSession *session, int playing, const char *status, char *out, unsigned size) {
    if (playing) snprintf(out, size, "%s x %.0f, z %.0f, floor %d, doors %d, scale %.1f.", status, session->x,
                          session->z, session->floor, session->doors_taken, re_host()->player_scale());
    else snprintf(out, size, "%s", status);
}

/* PE_TEST_RE_PLACES=<file> (tools/balance): a line a tick, the camera, Aya's place and each enemy's, and in a
 * fight one for each round she fires and each that lands */
static FILE *trace_file(void) {
    static FILE *file;
    static int asked;
    if (!asked) {
        const char *path = getenv("PE_TEST_RE_PLACES");
        asked = 1;
        if (path && *path) file = fopen(path, "w");
    }
    return file;
}

void pe_re_play_trace_event(const char *what) {
    FILE *file = trace_file();
    if (file) fprintf(file, "%s\n", what), fflush(file);
}

void pe_re_play_trace_places(const PeReSession *session, const PeReEnemyPlacement *enemies, int count) {
    FILE *file = trace_file();
    if (!file) return;
    fprintf(file, "%d %.0f %.0f", session->camera, session->x, session->z);
    for (int i = 0; i < count; i++) fprintf(file, " %u,%d,%d", (unsigned)enemies[i].slot, enemies[i].x, enemies[i].z);
    fputc('\n', file);
    fflush(file);
}

void pe_re_play_update_crash_note(const PeRePlayReportView *v, int force) {
    static unsigned ticks;
    char scene[400], note[512];
    if (!force && ++ticks % 30) return;
    if (!v->playing || !v->session->game) { pe_mod_crash_note("pe_re_play", v->status); return; }
    pe_re_session_describe_scene(v->session, scene, sizeof scene);
    snprintf(note, sizeof note, "%s %s at %.0f,%.0f floor %d%s%s; %s", v->session->game->game,
             pe_re_play_scenario_name(v->session), v->session->x, v->session->z, v->session->floor,
             v->scene_locked ? ", held by a scene" : "", v->movie_playing ? ", movie playing" : "", scene);
    pe_mod_crash_note("pe_re_play", note);
}

int pe_re_play_write_bug_report(const PeRePlayReportView *v, char *where, size_t where_size) {
    static char text[16384];
    static uint8_t progress[PE_RE_SAVE_SIZE];
    char line[1024];
    size_t n = 0;
    const ReHost *host = re_host();
#define REPORT(...) do { const int w_ = snprintf(text + n, sizeof text - n, __VA_ARGS__); \
                         if (w_ > 0) n = n + (size_t)w_ < sizeof text ? n + (size_t)w_ : sizeof text - 1; } while (0)
    if (!RE_HOST_HAS(host, write_report)) { pe_toast("This build can't write bug reports."); return -1; }
    REPORT("RE play bug report\n\nWhat happened (write it here before sending):\n\n\n");
    if (v->playing && v->session->game) {
        REPORT("Game: %s, %s (player %d, id %d)\n", v->session->game->title, pe_re_play_scenario_name(v->session),
               v->session->player, v->session->player_id);
        REPORT("Room: %d-%02X, camera %d%s, at x %.0f z %.0f floor %d facing %d\n", v->session->stage + 1,
               (unsigned)v->session->room, v->session->camera, v->session->run.camera_lock ? " (held by the scripts)" : "",
               v->session->x, v->session->z, v->session->floor, v->session->facing);
        pe_re_session_describe_scene(v->session, line, sizeof line);
        REPORT("Scene: %s\n", line);
        pe_re_play_text_scene(v->session, v->playing, v->scene_locked, line, sizeof line);
        REPORT("Control: %s%s%s%s\n", line, v->movie_playing ? ", movie playing" : "",
               pe_re_door_busy() ? ", door busy" : "", host->dialogue_busy() ? ", a box is up" : "");
        pe_re_play_text_status(v->session, v->playing, v->status, line, sizeof line);
        REPORT("Status: %s\n", line);
        if (v->session->said[0]) REPORT("Last message: %s\n", v->session->said);
        pe_re_play_text_pocket(v->session, v->playing, line, sizeof line);
        REPORT("Pocket: %s\nItem box: %d items\n", line, v->session->progress.boxed);
        pe_re_play_text_scripts(v->session, v->playing, line, sizeof line);
        REPORT("Scripts: %s\n", line);
        if (v->text_enemies) {
            v->text_enemies(line, sizeof line);
            REPORT("Enemies: %s\n", line);
        }
        REPORT("Doors taken: %d\n", v->session->doors_taken);
        static const struct { unsigned group; const char *name; } groups[] = {
            {1, "Status"}, {3, "Scenario"}, {4, "Common"}, {5, "Room"}, {31, "Key"}};
        for (size_t g = 0; g < sizeof groups / sizeof *groups; g++) {
            REPORT("%s flags:", groups[g].name);
            for (int b = 0; b < 32; b++) REPORT(" %02X", v->session->progress.flags.bits[groups[g].group][b]);
            REPORT("\n");
        }
        pe_re_save_encode(v->session, 1, progress);
    } else {
        REPORT("Not playing an imported game. Status: %s\n", v->status);
        if (v->saved && v->saved_size <= sizeof progress) memcpy(progress, v->saved, v->saved_size);
        else memset(progress, 0, sizeof progress);
    }
#undef REPORT
    if (host->write_report(text, progress, sizeof progress, where, where_size)) {
        pe_toast("Couldn't write the bug report (see pe_mods.log).");
        return -1;
    }
    pe_mod_log("pe_re_play", "bug report written: %s", where);
    return 0;
}
