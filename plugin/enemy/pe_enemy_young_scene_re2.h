#ifndef PE_ENEMY_YOUNG_SCENE_RE2_H
#define PE_ENEMY_YOUNG_SCENE_RE2_H
#include <stdint.h>

typedef struct {
    int move, attached, effect, advance, turn, release;
    unsigned hidden;
} PeYoungSceneFrame;

PeYoungSceneFrame pe_re2_young_scene_step(uint8_t *step, uint8_t *timer, int signal, int current,
                                         int ended, int grounded, int (*rnd)(void *), void *ctx);
#endif
