/* See pe_enemy_scene_re2.h. */
#include "pe_enemy_scene_re2.h"

#include "pe_re_shape_re2.h"

#define ROLE_IDLE PE_STAGE_ROLE(0)
#define SOUND(f, n) {(f), PE_CUE_SOUND, (n)}
#define MOUTH(f, m) {(f), PE_CUE_MOUTH, (m)}

const PeG5SceneClip pe_g5_scene_clips[] = {
    {"enter_slide", 1}, {"rear", 2}, {"enter_rise", 3}, {"enter_advance", 4}, {"dying", 6},
    {"dying_wait", 7},  {"dying_alt", 8}, {"finish", 9}, {"dying_end", 10},
};
const int pe_g5_scene_clip_count = sizeof pe_g5_scene_clips / sizeof *pe_g5_scene_clips;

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
    {.clip = "dying", .cue = {MOUTH(0, PE_RE2_G5_MOUTH_DIES), SOUND(0, 10), SOUND(0, 13)}},
    {.clip = "dying_wait", .frames = 250, .again_clip = "dying", .alt_clip = "dying_alt", .alt_in = 4},
    {.clip = "dying_end", .mark = PE_G5_MARK_SLOW, .cue = {{0, PE_CUE_EYES, 0}}},
    {.frames = -1, .mark = PE_G5_MARK_SINK},   /* its last pose holds; the host ends it once sunk */
};
const int pe_g5_death_stages = sizeof pe_g5_death / sizeof *pe_g5_death;

const PeStage pe_g5_swallow[] = {
    {.clip = "finish", .cue = {MOUTH(0, PE_RE2_G5_MOUTH_CHEWS), SOUND(0, 6), SOUND(10, 7)}},
    {.clip = "rear", .loop = 1, .frames = PE_G5_CHEW_FRAMES, .cue = {SOUND(0, 10)}},
};
const int pe_g5_swallow_stages = sizeof pe_g5_swallow / sizeof *pe_g5_swallow;
