#ifndef PE_ENEMY_YOUNG_BIRTH_RE2_H
#define PE_ENEMY_YOUNG_BIRTH_RE2_H

enum { PE_YOUNG_ATTACHED, PE_YOUNG_FALLING, PE_YOUNG_GROWING, PE_YOUNG_READY, PE_YOUNG_CRUSHED };
typedef struct {
    int phase, age, height, velocity, timer, size, shade, move;
    unsigned hidden;
} PeRe2YoungBirth;

typedef struct {
    int offset[3], dx, dz, turn, sound;
} PeYoungMotion;

void pe_re2_young_birth_begin(PeRe2YoungBirth *birth);
PeYoungMotion pe_re2_young_birth_step(PeRe2YoungBirth *birth, int height, int crushed, int (*rnd)(void));
int pe_re2_young_call(int age, int count, int facing, int (*rnd)(void), int *direction);
#endif
