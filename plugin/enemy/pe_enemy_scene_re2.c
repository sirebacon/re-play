/* See pe_enemy_scene_re2.h. */
#include "pe_enemy_scene_re2.h"

#include <stddef.h>

#include "pe_re_shape_re2.h"

#define ROLE_IDLE PE_STAGE_ROLE(0)
#define SOUND(f, n) {(f), PE_CUE_SOUND, (n)}
#define MOUTH(f, m) {(f), PE_CUE_MOUTH, (m)}
#define SHAKE(f, n) {(f), PE_CUE_SHAKE, (n)}

const PeG5SceneClip pe_g5_scene_clips[] = {
    {"enter_slide", 1}, {"rear", 2}, {"enter_rise", 3}, {"enter_advance", 4}, {"dying", 6},
    {"dying_wait", 7},  {"dying_alt", 8}, {"finish", 9}, {"dying_end", 10},
};
const int pe_g5_scene_clip_count = sizeof pe_g5_scene_clips / sizeof *pe_g5_scene_clips;
static const PeG5SceneClip k_adult_clips[] = {{"dying", 7}, {"sinks", 14}, {"sinks_on", 15}, {"sunk", 16}};
static const PeG5SceneClip k_g4_clips[] = {{"dying", 0x11}, {"swells", 0x1C}};

const PeG5SceneClip *pe_g_scene_clips(int kind, int *n) {
    *n = kind == 0x36 ? pe_g5_scene_clip_count : kind == 0x28 ? 4 : kind == 0x34 ? 2 : 0;
    return kind == 0x36 ? pe_g5_scene_clips : kind == 0x28 ? k_adult_clips : kind == 0x34 ? k_g4_clips : NULL;
}

/* {large motor, frames, from, to, delay} */
static const PeSceneShake k_g5_dies[] = {
    {1, 250, 180, 180, 0},   {1, 150, 180, 0, 250},   {1, 10, 180, 220, 20}, {1, 10, 220, 180, 30}, {1, 10, 180, 220, 40},
    {1, 10, 220, 180, 50},   {1, 10, 180, 220, 65},   {1, 10, 220, 180, 75}, {1, 10, 180, 220, 230}, {1, 10, 220, 180, 240},
};
static const PeSceneShake k_g5_still[] = {
    {1, 5, 200, 200, 0},  {1, 200, 200, 0, 5},  {0, 3, 255, 255, 0},   {0, 3, 255, 255, 5},   {0, 2, 255, 255, 15},
    {0, 3, 255, 255, 60}, {0, 3, 255, 255, 65}, {0, 2, 255, 255, 75},  {0, 3, 255, 255, 90},  {0, 3, 255, 255, 95},
    {0, 2, 255, 255, 105}, {0, 2, 255, 255, 110}, {0, 2, 255, 255, 115}, {0, 1, 255, 255, 120},
};
static const PeSceneShake k_adult_falls[] = {{1, 8, 150, 150, 5}};
#define SHAKES(a) *n = sizeof a / sizeof *a; return a
const PeSceneShake *pe_g_scene_shakes(int which, int *n) {
    if (which == PE_G5_SHAKE_DIES) { SHAKES(k_g5_dies); }
    if (which == PE_G5_SHAKE_STILL) { SHAKES(k_g5_still); }
    if (which == PE_ADULT_SHAKE_FALLS) { SHAKES(k_adult_falls); }
    *n = 0;
    return NULL;
}

const PeStage pe_g5_entrance[] = {
    /* its tentacles come out while it waits on the slide's first frame */
    {.clip = "enter_slide", .hold = 1, .frames = 90, .mark = PE_G5_MARK_FLAT,
     .cue = {MOUTH(0, PE_RE2_G5_MOUTH_ENTERS), SOUND(0, 10), SOUND(40, 9)}},
    {.clip = "enter_slide", .travel = 1, .mark = PE_G5_MARK_RISE, .cue = {SOUND(0, 11), SOUND(0, 10)}},
    {.clip = "enter_rise", .loop = 1, .frames = 90, .cue = {SOUND(0, 9), SOUND(30, 0)}},
    {.frames = 110, .cue = {SOUND(0, 10), SOUND(20, 0), SOUND(40, 0), SOUND(45, 0), SOUND(56, 0)}},
    {.clip = "enter_advance", .travel = 1, .mark = PE_G5_MARK_RISE, .cue = {SOUND(0, 11)}},
    {.clip = "rear", .mark = PE_G5_MARK_FLAT, .cue = {SOUND(0, 10)}},
    {.role = ROLE_IDLE, .loop = 1, .frames = 110, .cue = {SOUND(0, 9), SOUND(20, 0), SOUND(35, 0), SOUND(40, 0), SOUND(50, 0)}},
    {.clip = "rear", .cue = {SOUND(0, 10)}},
    {.role = ROLE_IDLE, .loop = 1, .frames = 61,
     .cue = {MOUTH(0, PE_RE2_G5_MOUTH_SWAYS), SOUND(0, 9), SOUND(60, 10), SOUND(60, 9)}},
};
const int pe_g5_entrance_stages = sizeof pe_g5_entrance / sizeof *pe_g5_entrance;

const PeStage pe_g5_death[] = {
    {.clip = "dying", .mark = PE_G5_MARK_BLEEDS,
     .cue = {MOUTH(0, PE_RE2_G5_MOUTH_DIES), SOUND(0, 10), SOUND(0, 13), SHAKE(0, PE_G5_SHAKE_DIES)}},
    {.clip = "dying_wait", .frames = 250, .again_clip = "dying", .alt_clip = "dying_alt", .alt_in = 4},
    {.clip = "dying_end", .mark = PE_G5_MARK_SLOW, .cue = {{0, PE_CUE_EYES, 0}, SHAKE(0, PE_G5_SHAKE_STILL)}},
    {.frames = -1, .mark = PE_G5_MARK_SINK},   /* its last pose holds; the host ends it once sunk */
};
const int pe_g5_death_stages = sizeof pe_g5_death / sizeof *pe_g5_death;

const PeStage pe_adult_g_death[] = {
    {.clip = "dying", .travel = 1, .mark = PE_ADULT_MARK_FALLS, .cue = {SHAKE(48, PE_ADULT_SHAKE_FALLS)}},
    {.clip = "sinks", .loop = 1, .frames = 61, .mark = PE_ADULT_MARK_SWELLS, .cue = {SOUND(0, 12)}},
    {.clip = "sinks_on", .loop = 1, .frames = 60, .mark = PE_ADULT_MARK_SWELLS},
    {.clip = "sunk", .loop = 1, .frames = -1, .mark = PE_ADULT_MARK_SWELLS},   /* until its back has swollen whole */
    {.frames = -1, .mark = PE_ADULT_MARK_WOBBLES},
};
const int pe_adult_g_death_stages = sizeof pe_adult_g_death / sizeof *pe_adult_g_death;

const PeStage pe_g4_death[] = {
    /* (die00 asks for its sound 13, which its set, 24, has no entry for: RE2 is silent here) */
    {.clip = "dying", .mark = PE_G4_MARK_FALLS},
    {.clip = "swells", .loop = 1, .frames = -1, .mark = PE_G4_MARK_SWELLS},
    {.frames = -1, .mark = PE_G4_MARK_STILL},   /* its pose holds while its eyes settle */
};
const int pe_g4_death_stages = sizeof pe_g4_death / sizeof *pe_g4_death;

const PeStage pe_g5_swallow[] = {
    {.clip = "finish", .cue = {MOUTH(0, PE_RE2_G5_MOUTH_CHEWS), SOUND(0, 6), SOUND(10, 7)}},
    {.clip = "rear", .loop = 1, .frames = PE_G5_CHEW_FRAMES, .cue = {SOUND(0, 10)}},
};
const int pe_g5_swallow_stages = sizeof pe_g5_swallow / sizeof *pe_g5_swallow;
