/* What a run is ranked by (pe_re_run.h): the time, the bytes kept beside the save, the endless weapon, and
 * RE2's scoring at each of its limits (ENDING.C Ending_score_set). */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "pe_re_game_re2.h"
#include "pe_re_run.h"

static PeReProgress p;
static PeReRunScore r;

static void score(uint32_t time, int saves, int cures, int endless) {
    memset(&p, 0, sizeof p);
    p.run.time = time, p.save_count = (uint16_t)saves, p.run.recoveries = (uint16_t)cures;
    pe_re_flag_set(&p.flags, PE_RE_FG_STATUS, PE_RE_STAT_INF_AMMO, endless);
    pe_re2_score_run(&p, &r);
}

static int hunk(int seconds) {
    memset(&p, 0, sizeof p);
    pe_re_flag_set(&p.flags, PE_RE_FG_STATUS, 6, 1);
    p.flags.work[0x23] = (int16_t)seconds;
    pe_re2_score_run(&p, &r);
    assert(r.timed_only && r.seconds == (uint32_t)seconds);
    return r.rank;
}

int main(void) {
    /* the time: ten points at 2:30:00, then every hour, to nothing */
    score(0, 0, 0, 0);
    assert(r.time_points == 100 && r.total == 300 && r.rank == 0 && !r.timed_only);
    for (int i = 0; i < 10; i++) {
        score(540000u + 216000u * (unsigned)i, 0, 0, 0);
        assert(r.time_points == 100 - i * 10 && r.seconds == 9000u + 3600u * (unsigned)i);
        score(540001u + 216000u * (unsigned)i, 0, 0, 0);
        assert(r.time_points == 90 - i * 10);
    }
    score(UINT32_MAX, 0, 0, 0);
    assert(r.time_points == 0);

    /* saves and sprays */
    score(0, 19, 0, 0), assert(r.save_points == 5);
    score(0, 20, 0, 0), assert(r.save_points == 0);
    score(0, 65535, 0, 0), assert(r.save_points == 0);
    score(0, 0, 5, 0), assert(r.recovery_points == 25);
    score(0, 0, 6, 0), assert(r.recovery_points == 0);
    score(0, 0, 65535, 0), assert(r.recovery_points == 0);

    /* the letters, on both sides of what the points can reach: 269, 199, 144, 99 */
    score(0, 6, 0, 0), assert(r.total == 270 && r.rank == 0);
    score(0, 7, 0, 0), assert(r.total == 265 && r.rank == 1);
    score(0, 20, 0, 0), assert(r.total == 200 && r.rank == 1);
    score(0, 17, 1, 1), assert(r.total == 150 && r.rank == 2);
    score(0, 18, 1, 1), assert(r.total == 145 && r.rank == 2);
    score(0, 19, 1, 1), assert(r.total == 140 && r.rank == 3);
    score(0, 20, 6, 0), assert(r.total == 100 && r.rank == 3);
    score(540001, 19, 6, 0), assert(r.total == 95 && r.rank == 4);

    /* an endless weapon takes 50, never below nothing */
    score(0, 0, 0, 1), assert(r.total == 250 && r.rank == 1);
    score(UINT32_MAX, 12, 6, 1), assert(r.total == 0 && r.rank == 4);

    /* The 4th Survivor: its own clock, 4, 5, 6 and 7 minutes */
    assert(hunk(0) == 0 && hunk(240) == 0 && hunk(241) == 1 && hunk(300) == 1 && hunk(301) == 2);
    assert(hunk(360) == 2 && hunk(361) == 3 && hunk(420) == 3 && hunk(421) == 4 && hunk(32767) == 4);

    /* the time taken: between steps that count, over a wrap of the host's counter, and never past its end */
    PeReRunTimer t = {0};
    memset(&p, 0, sizeof p);
    pe_re_run_time(&t, &p, 5000, 1), assert(p.run.time == 0);           /* what went before isn't the run's */
    pe_re_run_time(&t, &p, 5002, 1), assert(p.run.time == 2);
    pe_re_run_time(&t, &p, 5602, 1), assert(p.run.time == 602);         /* a movie or menu without frames */
    pe_re_run_time(&t, &p, 9000, 0), assert(p.run.time == 602);         /* a battle */
    pe_re_run_time(&t, &p, 9001, 1), assert(p.run.time == 603);
    pe_re_run_restart(&t);
    pe_re_run_time(&t, &p, UINT32_MAX, 1), assert(p.run.time == 603);
    pe_re_run_time(&t, &p, 1, 1), assert(p.run.time == 605);
    pe_re_run_add(&p, 1), assert(p.run.time == 606);
    p.run.time = UINT32_MAX - 1;
    pe_re_run_add(&p, 5), assert(p.run.time == UINT32_MAX);

    /* the bytes */
    uint8_t bytes[PE_RE_RUN_SIZE], none[PE_RE_RUN_SIZE] = {0};
    PeReProgress q;
    memset(&p, 0, sizeof p);
    p.run = (PeReRun){.time = 0x12345678, .recoveries = 0x0203, .known = 1}, p.save_count = 0x0104;
    pe_re_run_encode(&p, bytes);
    memset(&q, 0, sizeof q), q.save_count = 0x0104;
    pe_re_run_decode(bytes, &q);
    assert(q.run.known && q.run.time == 0x12345678 && q.run.recoveries == 0x0203);
    q.save_count = 0x0105;                                                /* another save's */
    pe_re_run_decode(bytes, &q), assert(!q.run.known && !q.run.time && !q.run.recoveries);
    q.save_count = 0, q.run.known = 1;                                    /* a save from before */
    pe_re_run_decode(none, &q), assert(!q.run.known);
    p.run.known = 0;                                                      /* it stays unknown */
    pe_re_run_encode(&p, bytes), assert(!memcmp(bytes, none, sizeof none));

    /* an endless weapon counts in the hand, not in the pocket or the item box */
    const PeReItemRules *rules = pe_re_item_rules("re2");
    static const struct { uint16_t item, loaded; int endless; } k_guns[] = {
        {0x0F, 0xFF, 1}, {0x11, 0xFF, 1}, {0x12, 0xFF, 1}, {0x0F, 100, 0}, {0x11, 4, 0}, {0x02, 0xFF, 0}};
    for (unsigned i = 0; i < sizeof k_guns / sizeof *k_guns; i++) {
        memset(&p, 0, sizeof p);
        p.weapons[1].item = k_guns[i].item, p.weapons[1].loaded = k_guns[i].loaded;
        pe_re_run_held(&p, rules);
        assert(!pe_re_flag(&p.flags, PE_RE_FG_STATUS, PE_RE_STAT_INF_AMMO));
        p.equipped_weapon = k_guns[i].item, p.weapons[1].stored = 1;
        pe_re_run_held(&p, rules);
        assert(!pe_re_flag(&p.flags, PE_RE_FG_STATUS, PE_RE_STAT_INF_AMMO));
        p.weapons[1].stored = 0;
        pe_re_run_held(&p, rules);
        assert(pe_re_flag(&p.flags, PE_RE_FG_STATUS, PE_RE_STAT_INF_AMMO) == k_guns[i].endless);
    }
    puts("run: ok");
    return 0;
}
