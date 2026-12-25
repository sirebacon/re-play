/* RE2's death-demo lookup tables (DIEDEMO.C: Critical_id, Die_wait_tbl, Cutinfo, Die_move_fade_out,
 * Die_move_delay, Die_move_wait, Die_move_pause, Die_move_main, Die_move_out, Die_move_end). */
#include "pe_re_diedemo_re2.h"

#include <string.h>

static const uint8_t k_critical_id[16] = {
    0x00, 0x10, 0x22, 0x20, 0x30, 0x27, 0x2E, 0x33,
    0x31, 0x23, 0x2A, 0x2B, 0x34, 0x36, 0x24, 0xFF,
};

static const uint16_t k_die_wait[16] = {
    180, 95, 10, 90, 145, 145, 0, 84, 81, 0, 0, 90, 95, 100, 10, 0,
};

static const PeReDieCut k_cutinfo[15] = {
    {3000,  8,  -5,  2,  600,  2, 1500, -1000,  91, 0, 0, 0,  0},
    {3000,  8,  -5,  2,  600,  2, 1500, -1000,  91, 0, 0, 0, 35},
    {3500,  8,  -4,  7,    0, -7, 2048, -1000,  96, 0, 0, 0, 35},
    {3500, 10,  20,  4,  600, -4, 1500,  -600,  86, 0, 2, 0, 35},
    {3000,  8,   2,  4,  600, -4, 1500,  -600, 150, 0, 1, 0, 35},
    {3000,  8,   2,  4,  600, -4, 1500,  -600, 120, 0, 8, 0, 35},
    {3000,  8,   2,  4,  600, -4, 1500,  -600, 120, 0, 8, 0, 25},
    {3600,  8,   2,  4,  600, -4, 1500,  -600,  86, 0, 0, 0,  0},
    {3000, -6,   8,  8,  600, -8, 1500,  -600,  82, 0, 0, 0,  0},
    {4000,  8, -10, 12,  600, 12, 1500, -2000,  75, 0, 0, 0,  0},
    {3000,  8, -10,  2,  600,  2, 1500,  -600,  83, 0, 0, 0, 35},
    {3000,  8, -10,  2,  600,  2, 1500,  -600,  81, 0, 0, 0, 35},
    {3500,  8, -10,  2,  600,  2, 1500,  -600,  81, 0, 0, 0,  0},
    {8600,  4, -10,  2, 2148, -2, 1948,  1800,  85, 1, 0, 0,  0},
    {3500,  8,  -4,  7,    0, -7, 2048, -1000,  96, 0, 0, 0, 35},
};

int pe_re2_diedemo_cut(unsigned enemy_id, unsigned enemy_type, PeReDieCut *out) {
    int idx = 14;
    if (enemy_id == 0x34 && !(enemy_type & 1u)) {
        idx = 15; /* G4 upright (Id 52, Type bit 0 clear): immediate fade */
    } else if (enemy_id < 0x20) {
        idx = 1;  /* all zombies (0x10..0x1F) */
    } else {
        if (enemy_id == 0x39) enemy_id = 0x2E; /* poison ivy -> ivy */
        while (idx > 0 && k_critical_id[idx] != (uint8_t)enemy_id) idx--;
    }
    if (out) {
        *out = k_cutinfo[idx < 15 ? idx : 12];
        out->delay_frames = k_die_wait[idx];
    }
    return idx;
}
