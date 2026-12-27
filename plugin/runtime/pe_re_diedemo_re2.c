/* RE2's deaths: which camera each killer gets (DIEDEMO.C Critical_id, Cutinfo, Die_move_set_cut and
 * Die_move_set_cut_usual), and which deaths are a killer's own (the enemies' own routines set SYS_DIE_BLOOD). */
#include "pe_re_diedemo_re2.h"

#include <string.h>

#include "re_play_api.h"

static const uint8_t k_critical_id[15] = {
    0x00, 0x10, 0x22, 0x20, 0x30, 0x27, 0x2E, 0x33,
    0x31, 0x23, 0x2A, 0x2B, 0x34, 0x36, 0x24,
};

static const PeReDieCut k_cutinfo[15] = {
    {3000,  8,  -5,  2,  600,  2, 1500, -1000,  91, 0, 0, 0},
    {3000,  8,  -5,  2,  600,  2, 1500, -1000,  91, 0, 0, 0},
    {3500,  8,  -4,  7,    0, -7, 2048, -1000,  96, 0, 0, 0},
    {3500, 10,  20,  4,  600, -4, 1500,  -600,  86, 0, 2, 0},
    {3000,  8,   2,  4,  600, -4, 1500,  -600, 150, 0, 1, 0},
    {3000,  8,   2,  4,  600, -4, 1500,  -600, 120, 0, 8, 0},
    {3000,  8,   2,  4,  600, -4, 1500,  -600, 120, 0, 8, 0},
    {3600,  8,   2,  4,  600, -4, 1500,  -600,  86, 0, 0, 0},
    {3000, -6,   8,  8,  600, -8, 1500,  -600,  82, 0, 0, 0},
    {4000,  8, -10, 12,  600, 12, 1500, -2000,  75, 0, 0, 0},
    {3000,  8, -10,  2,  600,  2, 1500,  -600,  83, 0, 0, 0},
    {3000,  8, -10,  2,  600,  2, 1500,  -600,  81, 0, 0, 0},
    {3500,  8, -10,  2,  600,  2, 1500,  -600,  81, 0, 0, 0},
    {8600,  4, -10,  2, 2148, -2, 1948,  1800,  85, 1, 0, 0},
    {3500,  8,  -4,  7,    0, -7, 2048, -1000,  96, 0, 0, 0},
};

/* Die_move_set_cut_usual: no killer's camera, from the front, turning faster and rising ever faster */
static const PeReDieCut k_usual = {3000, 0, 8, 0x10, 0, 0x10, 0, -1000, 0, 0, 0, 1};

static const PeReDieCut *killer_cut(unsigned id, unsigned type) {
    if (id == 0x34 && !(type & 1u)) id = 0x33;      /* G4 upright gets G3's */
    if (id == 0x39) id = 0x2E;                      /* the poison ivy, the ivy's */
    int i = 14;
    while (i > 0 && k_critical_id[i] != id) i--;
    return &k_cutinfo[i];
}

/* The kills that are the killer's own: held (a zombie's bite EM10.C, the tentacle's EM27.C, both ivies' EM2E.C), or by
 * one of its blows; `player` 1: how long before the scene begins with Claire's numbers (odd ids) */
typedef struct { uint8_t lo, hi; int16_t blow; uint8_t delay, delay_odd; } OwnKill;
enum { HELD = -2, ANY = -1 };
static const OwnKill k_own[] = {
    {0x10, 0x1F, HELD, 0, 0}, {0x27, 0x27, HELD, 0, 0}, {0x2E, 0x2E, HELD, 0, 0}, {0x39, 0x39, HELD, 0, 0},
    {0x2E, 0x2E, 10, 0, 0}, {0x39, 0x39, 10, 0, 0}, /* the ivies' bite, drawn in first (Em2e_Mv_neck10) */
    {0x20, 0x20, 23, 12, 0},                        /* EM20.C: once its Timer2 is out, at once for an odd player */
    {0x22, 0x22, 32, 0, 0}, {0x24, 0x24, 32, 0, 0}, /* the Lickers' leaping slash (EM22.C, EM24.C) */
    {0x23, 0x23, 4, 13, 13},                        /* EM23.C: its bite's frame 0xD; run over is a plain death */
    {0x2A, 0x2A, 2, 0, 0}, {0x2B, 0x2B, 4, 0, 0}, {0x2B, 0x2B, 9, 0, 0},
    {0x30, 0x30, 6, 0, 0}, {0x31, 0x31, 5, 0, 0}, {0x33, 0x33, ANY, 0, 0},
    {0x34, 0x34, 27, 0, 0}, {0x34, 0x34, 3, 0, 0}, {0x34, 0x34, 4, 0, 0}, {0x36, 0x36, ANY, 0, 0},
};

static int death_cut(const PeReDeath *d, PeReDieCut *cut, int *delay) {
    const int held = d->state == PE_RE_PLAYER_DIED_HELD;
    *cut = k_usual;
    *delay = 0;
    for (size_t i = 0; i < sizeof k_own / sizeof *k_own; i++) {
        const OwnKill *k = &k_own[i];
        if (d->kind < k->lo || d->kind > k->hi || held != (k->blow == HELD)) continue;
        if (k->blow >= 0 && k->blow != d->blow) continue;
        *cut = *killer_cut((unsigned)d->kind, d->type);
        *delay = d->player & 1 ? k->delay_odd : k->delay;
        return 1;
    }
    return 0;
}

/* Die_spr_load: the picture (and sound) by the player */
static const char *picture(unsigned player) {
    switch (player) {
    case 1: case 3: case 5: case 7: case 9: return "died/01";
    case 11: return "died/0b";
    case 12: return "died/0c";
    case 13: return "died/0d";
    default: return "died/00";
    }
}

/* Die_enemy_set */
static int hides(int kind, unsigned type, double dist) {
    return (type & 0xC400) || (dist > 0x1C20 && kind != 0x29);
}

const PeReDeathRules pe_re2_death_rules = {
    .cut = death_cut, .card_new = pe_re2_die_card_new, .card_step = pe_re2_die_card_step, .picture = picture,
    .main_frames = 0xAA, .out_frames = 0xA2, .dark_from = 0x6E, .hides = hides,
};
