#include "pe_re_finesse.h"

#include <string.h>

int pe_re_aim_percent(const PeReFinesseRule *r, int steady) {
    if (!r || r->aim_frames <= 0 || r->aim_most <= 100 || steady <= 0) return 100;
    if (steady >= r->aim_frames) return r->aim_most;
    return 100 + (int)((long long)(r->aim_most - 100) * steady / r->aim_frames);
}

int pe_re_aim_step(PeReAim *a, const PeReFinesseRule *r, int ready, int moved) {
    if (!a) return 100;
    if (!a->spent) a->spent = 100;
    if (!r || r->aim_frames <= 0 || !ready || moved) a->steady = 0;
    else if (a->steady < r->aim_frames) a->steady++;
    return pe_re_aim_percent(r, a->steady);
}

int pe_re_aim_by_menu(const PeReFinesseRule *r) {
    return r && r->aim_menu && r->aim_menu[0] && r->aim_frames > 0 && r->aim_most > 100;
}

void pe_re_aim_act_as(PeReAim *a, const PeReFinesseRule *r, int aimed) {
    if (!a) return;
    a->spent = !pe_re_aim_by_menu(r) || aimed ? pe_re_aim_percent(r, a->steady) : 100;
    a->steady = 0;
}

int pe_re_aim_ready(const PeReAim *a, const PeReFinesseRule *r) {
    return a && r && r->aim_frames > 0 && a->steady >= r->aim_frames;
}

int pe_re_aim_hit(const PeReAim *a, int damage) {
    if (!a || a->spent <= 100 || damage <= 0) return damage;
    const long long d = (long long)damage * a->spent / 100;
    return d > 0x7FFFFFFF ? 0x7FFFFFFF : (int)d;
}

void pe_re_aim_done(PeReAim *a) {
    if (a) a->spent = 100;
}

int pe_re_sidestep_step(PeReSidestep *s, const PeReFinesseRule *r, int press, int free, int *move) {
    int dummy;
    if (!move) move = &dummy;
    *move = 0;
    if (!s) return 0;
    if (!r || r->step_frames <= 0 || !free) {
        if (s->left) s->left = 0, s->rest = r ? r->step_rest : 0;
        else if (s->rest > 0) s->rest--;
        return 0;
    }
    if (!s->left) {
        if (s->rest > 0) { s->rest--; return 0; }
        if (!press) return 0;
        s->left = r->step_frames, s->done = 0;
    }
    /* even steps that add up to exactly step_reach */
    const int k = r->step_frames - s->left + 1;
    const int step = (int)((long long)r->step_reach * k / r->step_frames) - s->done;
    s->done += step, s->left--;
    if (!s->left) s->rest = r->step_rest;
    *move = step;
    return 1;
}

int pe_re_sidestep_dodging(const PeReSidestep *s) { return s && s->left > 0; }

void pe_re_sidestep_reset(PeReSidestep *s) {
    if (s) memset(s, 0, sizeof *s);
}

double pe_re_finesse_notice_reach(const PeReFinesseRule *r, double reach) {
    return r && r->notice_reach > 0 ? reach * r->notice_reach / 100.0 : reach;
}

unsigned pe_re_finesse_notice_ticks(const PeReFinesseRule *r, unsigned ticks) {
    return r && r->notice_slow > 0 ? (unsigned)(((unsigned long long)ticks * (unsigned)r->notice_slow + 50) / 100) : ticks;
}
