#include "pe_re_assist.h"

/* The numbers are played by tools/sims/re2_preset_check.py, which reads this table. */
static const PeReAssist k_levels[PE_RE_ASSIST_LEVELS] = {
    [PE_RE_ASSIST_OFF] = {"Off", 100, 100, 100, 100, 2, 2},
    [PE_RE_ASSIST_EASIER] = {"Easier", 45, 65, 160, 150, 2, 0},
    [PE_RE_ASSIST_VERY_EASY] = {"Very easy", 25, 45, 200, 200, 1, 0},
};
static int s_level;

int *pe_re_assist_level(void) { return &s_level; }

const PeReAssist *pe_re_assist_at(int level) {
    return &k_levels[level > 0 && level < PE_RE_ASSIST_LEVELS ? level : PE_RE_ASSIST_OFF];
}
const PeReAssist *pe_re_assist(void) { return pe_re_assist_at(s_level); }
const char *pe_re_assist_name(int level) { return pe_re_assist_at(level)->name; }

/* `v` times `percent`, rounded up; what isn't above 0 stays */
static int share(int v, int percent) { return v > 0 ? (int)(((long long)v * percent + 99) / 100) : v; }

int pe_re_assist_hurt(int loss) { return share(loss, pe_re_assist()->hurt_pct); }
int pe_re_assist_foe_life(int percent) { return share(percent, pe_re_assist()->foe_life_pct); }
unsigned pe_re_assist_gap(unsigned ticks) { return (unsigned)share((int)ticks, pe_re_assist()->gap_pct); }
int pe_re_assist_ammo(int rounds) { return share(rounds, pe_re_assist()->ammo_pct); }

int pe_re_assist_clock(int half_frames, int fight) {
    const int most = fight ? pe_re_assist()->clock_fight : pe_re_assist()->clock_field;
    return half_frames < most ? half_frames : most;
}
