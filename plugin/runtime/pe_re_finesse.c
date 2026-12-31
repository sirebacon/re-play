#include "pe_re_finesse.h"

#include <stdio.h>
#include <string.h>

static int out(char *why, size_t n, const char *what, int value) {
    if (why && n) snprintf(why, n, "%s %d", what, value);
    return 1;
}

const PeReFinesseRule *pe_re_finesse_usable(const PeReFinesseRule *r, char *why, size_t n) {
    if (why && n) why[0] = 0;
    if (!r) return NULL;
    if ((r->aim_frames < 0 || r->aim_frames > 600) && out(why, n, "aim_frames", r->aim_frames)) return NULL;
    if (r->aim_frames > 0 && (r->aim_most <= 100 || r->aim_most > 500) && out(why, n, "aim_most", r->aim_most)) return NULL;
    if ((r->step_frames < 0 || r->step_frames > 60) && out(why, n, "step_frames", r->step_frames)) return NULL;
    if ((r->step_rest < 0 || r->step_rest > 600) && out(why, n, "step_rest", r->step_rest)) return NULL;
    if ((r->step_reach < 0 || r->step_reach > 5000) && out(why, n, "step_reach", r->step_reach)) return NULL;
    if ((r->notice_reach < 0 || r->notice_reach > 200) && out(why, n, "notice_reach", r->notice_reach)) return NULL;
    if ((r->notice_slow < 0 || r->notice_slow > 1000) && out(why, n, "notice_slow", r->notice_slow)) return NULL;
    return r;
}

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

int pe_re_finesse_quiet(const PeReFinesseRule *r) { return r && (r->notice_reach > 0 || r->notice_slow > 0); }

PeReFinesseSigns *pe_re_finesse_signs(void) {
    static PeReFinesseSigns signs = {1, 1, 1};
    return &signs;
}

static const uint8_t k_gold[3] = {176, 154, 96}, k_bright[3] = {204, 176, 92}, k_pale[3] = {184, 190, 236};

PeReSign pe_re_finesse_sign(const PeReFinesseRule *r, const PeReAim *a, const PeReSidestep *s, unsigned frame,
                            uint8_t rgb[3]) {
    uint8_t dummy[3];
    if (!rgb) rgb = dummy;
    rgb[0] = rgb[1] = rgb[2] = 128;
    if (!r) return PE_RE_SIGN_NONE;
    if (pe_re_sidestep_dodging(s) && r->step_frames > 0) {
        memcpy(rgb, k_pale, 3);
        return PE_RE_SIGN_SIDESTEP;
    }
    if (!a || r->aim_frames <= 0 || r->aim_most <= 100 || a->steady <= 0) return PE_RE_SIGN_NONE;
    if (pe_re_aim_ready(a, r)) {
        const int t = (int)(frame % 48u), up = t < 24 ? t : 48 - t;      /* 0..24..0 over 48 frames */
        for (int c = 0; c < 3; c++) rgb[c] = (uint8_t)(k_bright[c] + (k_bright[c] - 128) * (up - 12) / 48);
        return PE_RE_SIGN_STEADY;
    }
    for (int c = 0; c < 3; c++) rgb[c] = (uint8_t)(128 + (k_gold[c] - 128) * a->steady / r->aim_frames);
    return PE_RE_SIGN_STEADYING;
}
