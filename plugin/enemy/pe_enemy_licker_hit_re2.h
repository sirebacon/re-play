#ifndef PE_ENEMY_LICKER_HIT_RE2_H
#define PE_ENEMY_LICKER_HIT_RE2_H

typedef struct {
    int move, frame, hold, time, facing, evolved, turn, contact, escape;
} PeRe2LickerHit;

int pe_re2_licker_hit(PeRe2LickerHit *hit, int evolved, int weapon, int facing, int player, unsigned roll, unsigned hold);
int pe_re2_licker_recover(int distance, int bearing, unsigned roll);
/* The routine number chosen by Em22_mv0f or Em24_mv0f after a reaction. */
int pe_re2_licker_dispatch(int evolved, int distance, int bearing, int life, int wait, int recovering, unsigned roll, unsigned next);
int pe_re2_licker_hit_speed(const PeRe2LickerHit *hit);
void pe_re2_licker_hit_step(PeRe2LickerHit *hit, int frames, int distance, int bearing, unsigned roll);
#include <stdint.h>
typedef struct {
    unsigned part, effect;
    const int16_t *local;
} PeLickerBlood;
int pe_re2_licker_blood(int weapon, int back, unsigned roll, PeLickerBlood *out);
#endif
