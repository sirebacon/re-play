/* RE2's ranking (Bio2/prog/ENDING.C, Ending_score_set), number for number. */
#include "pe_re_game_re2.h"
#include "pe_re_run.h"

#include <string.h>

enum { SECOND = 60, MINUTE = 0xE10, HOUR = 0x34BC0 };      /* in VSync ticks */
enum { STAT_SPECIAL_RUN = 6, WORK_TIMER = 0x23 };           /* 1 << 25; Count_down_timer, in seconds */

/* The steps past `first` that `time` is into, `each` apart, at most `most`. */
static int steps(uint32_t time, uint32_t first, uint32_t each, int most) {
    int n = 0;
    for (uint32_t t = first; t < time; t += each)
        if (++n >= most) return most;
    return n;
}

void pe_re2_score_run(const PeReProgress *p, PeReRunScore *out) {
    static const int k_least[5] = {0x10D, 0xC7, 0x90, 0x63, 0};    /* rank_thr: A to E */
    memset(out, 0, sizeof *out);
    if (pe_re_flag(&p->flags, PE_RE_FG_STATUS, STAT_SPECIAL_RUN)) {
        const int left = p->flags.work[WORK_TIMER];
        out->seconds = left > 0 ? (uint32_t)left : 0;
        out->ticks = out->seconds * SECOND;
        out->timed_only = 1;
        out->rank = steps(out->ticks, 0x3840, MINUTE, 4);
        return;
    }
    const uint32_t time = p->run.time;
    out->ticks = time, out->seconds = time / SECOND;
    out->time_points = 100 - steps(time, 540000, HOUR, 10) * 10;
    out->save_points = p->save_count >= 0x14 ? 0 : 100 - p->save_count * 5;
    out->recovery_points = p->run.recoveries >= 6 ? 0 : 100 - p->run.recoveries * 15;
    out->total = out->recovery_points + out->time_points + out->save_points;
    if (pe_re_flag(&p->flags, PE_RE_FG_STATUS, PE_RE_STAT_INF_AMMO))
        out->total = out->total >= 50 ? out->total - 50 : 0;
    while (out->total < k_least[out->rank]) out->rank++;
}
