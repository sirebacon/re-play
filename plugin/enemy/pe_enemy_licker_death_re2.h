#ifndef PE_ENEMY_LICKER_DEATH_RE2_H
#define PE_ENEMY_LICKER_DEATH_RE2_H

typedef struct {
    int move, frame, offset;
} PeRe2LickerDeath;

void pe_re2_licker_death_begin(PeRe2LickerDeath *death, int facing, int player, int offset);
void pe_re2_licker2_death_begin(PeRe2LickerDeath *death, int facing, int player, int offset);
int pe_re2_licker_death_step(PeRe2LickerDeath *death, int frames);
#endif
