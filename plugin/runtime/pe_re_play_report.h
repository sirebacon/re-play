/* Diagnostic text formatters, crash notes, and bug report writer for RE-Play (runtime).
 * Split from pe_re_play.c to keep testing/diagnostic reporting out of the core session loop. */
#pragma once

#include <stddef.h>
#include <stdint.h>
#include "pe_re_session.h"

typedef struct {
    const PeReSession *session;
    int playing;
    int scene_locked;
    int movie_playing;
    const char *status;
    const uint8_t *saved;
    size_t saved_size;
    void (*text_enemies)(char *out, unsigned size);
} PeRePlayReportView;

const char *pe_re_play_scenario_name(const PeReSession *session);
void pe_re_play_text_scripts(const PeReSession *session, int playing, char *out, unsigned size);
void pe_re_play_text_pocket(const PeReSession *session, int playing, char *out, unsigned size);
void pe_re_play_text_scene(const PeReSession *session, int playing, int scene_locked, char *out, unsigned size);
void pe_re_play_text_status(const PeReSession *session, int playing, const char *status, char *out, unsigned size);
void pe_re_play_trace_event(const char *what);
void pe_re_play_trace_places(const PeReSession *session, const PeReEnemyPlacement *enemies, int count);
void pe_re_play_update_crash_note(const PeRePlayReportView *v, int force);
int pe_re_play_write_bug_report(const PeRePlayReportView *v, char *where, size_t where_size);
