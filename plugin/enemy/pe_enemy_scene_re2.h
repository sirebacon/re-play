/* Resident Evil 2's G, last form (EM36): the scenes it plays in a battle, as lists for the game-neutral
 * stage runner (pe_enemy_stage.h). RE-Play's own tables, written to the behaviour of EM36.C (a reference
 * only): mv02 for its entrance, die00 for its death, mv04 for taking Aya.
 *
 * Clips are by name, as the battle adds them from its own moves (pe_re_battle_re2.c battle_clips), the idle
 * by role. Sounds are its own (Snd_se_enem). A mouth cue sets its mouth's mode (pe_re_shape_re2.h
 * PE_RE2_G5_MOUTH_*), an eyes cue holds its eyes. Frames are RE2's, 30 a second. */
#ifndef PE_ENEMY_SCENE_RE2_H
#define PE_ENEMY_SCENE_RE2_H

#include "pe_enemy_stage.h"

/* the host's own work on every frame of a stage: lift its mouth with its body (from the root's height
 * since the scene began), put it back down, sink it as it dies, play the clip at half its pace */
enum { PE_G5_MARK_NONE, PE_G5_MARK_RISE, PE_G5_MARK_FLAT, PE_G5_MARK_SINK, PE_G5_MARK_SLOW };

/* its entrance (mv02, when the room starts it): tentacles out, it slides in, rises, lashes out, comes on,
 * flails and settles */
extern const PeStage pe_g5_entrance[];
extern const int pe_g5_entrance_stages;
/* its death (die00): spray, writhe for 250 frames, go still at half pace, then sink */
extern const PeStage pe_g5_death[];
extern const int pe_g5_death_stages;
/* taking Aya once she is down in front of it (mv04): the bite, then 150 frames of chewing */
extern const PeStage pe_g5_swallow[];
extern const int pe_g5_swallow_stages;
#define PE_G5_CHEW_FRAMES 150

/* the clips its scenes play (its idle aside), for the battle to add from its moves */
typedef struct { const char *name; unsigned move; } PeG5SceneClip;
extern const PeG5SceneClip pe_g5_scene_clips[];
extern const int pe_g5_scene_clip_count;

#endif
