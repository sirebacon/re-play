#ifndef PE_RE_RUN_H
#define PE_RE_RUN_H
/* What a run is ranked by at its end (PeReRun, in the progress): the time played, the counted recoveries and
 * whether an endless weapon was held. The saves are the progress's own save_count. Each game scores them its
 * own way (PeReGamePack.score_run). Kept with the save in a section of its own, beside pe_re_save.h's, which
 * has no room left, and after a room checkpoint's bytes.
 *
 * Time is in the host's vertical blanks, 60 a second, as RE2 counts it (Game_play_time, from VSync(-1)): it
 * never stops, menus, doors, movies and the save screen included. RE-Play's own: a battle takes what its
 * escape clock setting takes (re_play_api.h battle_clock), since the host's battles are longer than RE2's. */
#include <stdint.h>

#include "pe_re_item_rules.h"
#include "pe_re_rules.h"

#define PE_RE_RUN_KEY "pe_re_play/run"
#define PE_RE_RUN_VERSION 1
#define PE_RE_RUN_READER 1
#define PE_RE_RUN_SIZE 16
#define PE_RE_STAT_INF_AMMO 8                   /* Status_flg 1 << 23: an endless weapon was held */

/* The time since the last call, for the frames of a run. */
typedef struct PeReRunTimer {
    uint32_t last;                              /* the blanks counted so far, at the last step */
    int started;
} PeReRunTimer;

/* A session began or a battle ended: what went before isn't the run's. */
void pe_re_run_restart(PeReRunTimer *t);
/* `now`: the host's blanks so far. `counts` 0: this stretch isn't the run's (it is in a battle, or over). */
void pe_re_run_time(PeReRunTimer *t, PeReProgress *p, uint32_t now, int counts);
/* Blanks of a battle. */
void pe_re_run_add(PeReProgress *p, unsigned blanks);
/* The weapon in hand as a room starts (RE2: PLAYER.C's Tama_ck_i): endless ones are remembered. */
void pe_re_run_held(PeReProgress *p, const PeReItemRules *rules);

/* 16 bytes, little-endian: u8 1, u8 0, u16 recoveries, u32 time, u16 the save count it goes with, zeros. All
 * zero for a run that isn't known from its start. */
void pe_re_run_encode(const PeReProgress *p, uint8_t out[PE_RE_RUN_SIZE]);
/* Into `p`, whose save_count is read already. Bytes that are absent, or go with another save, leave the run
 * unknown: it gets no rank, and never a wrong one. */
void pe_re_run_decode(const uint8_t in[PE_RE_RUN_SIZE], PeReProgress *p);

/* How a run did. */
typedef struct PeReRunScore {
    uint32_t ticks, seconds;                    /* the time it is ranked by, in 60ths and whole seconds */
    int timed_only;                             /* ranked by time alone (RE2's 4th Survivor): no points */
    int time_points, save_points, recovery_points, total;
    int rank;                                   /* 0 A to 4 E */
} PeReRunScore;

#endif
