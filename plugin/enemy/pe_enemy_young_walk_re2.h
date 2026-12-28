#ifndef PE_ENEMY_YOUNG_WALK_RE2_H
#define PE_ENEMY_YOUNG_WALK_RE2_H
typedef struct {
    int routine, phase, speed, timer, beat, half, turn, height, vertical;
    int headings[6];
} PeYoungWalk;

typedef struct {
    int move, turn, speed, direction, grip;
} PeYoungStep;

void pe_re2_young_walk_begin(PeYoungWalk *walk);
PeYoungStep pe_re2_young_walk_step(PeYoungWalk *walk, int distance, int bearing, int route, int facing,
                                   int may, int ended, int (*rnd)(void));
#endif
