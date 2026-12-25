/* Resident Evil 2's G (last form, EM36): its mouth, its eyes, its entrance and its long death, as
 * RE-Play's own steps written to RE2's behaviour (EM36.C, read as a reference: Em37_K_mv00..05 for
 * the mouth, Em36_core_me_mv for the eyes, mv02 for the entrance, die00 for the death).
 *
 * The mouth is four morph weights (RE2's Sa words 6, 8, 10 and 12; targets 0..3 here, 4096 all the
 * way): 0 opens and closes it, 1 lifts it as it rises, 2 sinks it as it dies, 3 pushes it out to bite.
 * The eyes are two texture groups (0 and 1) that slide up to 15 texels each way.
 *
 * The host gives a draw (0..255, as RE2's Rnd) and what it sees; the steps say what to send (through
 * a PeFace, so only changes go out) and what to do: a sound, how far to move forward, when the bite
 * can land. Units are RE2's: positions in its world units, frames at 30 a second. */
#ifndef PE_ENEMY_FACE_RE2_H
#define PE_ENEMY_FACE_RE2_H

#include "pe_enemy_face.h"
#include "pe_enemy_stage.h"

/* the mouth's modes (RE2's Kuchi_r0; its 2 is never entered and left out) */
enum { PE_G5_MOUTH_IDLE, PE_G5_MOUTH_BITE, PE_G5_MOUTH_ENTER = 3, PE_G5_MOUTH_CHEW, PE_G5_MOUTH_DYING };

/* its morph targets and eye groups */
enum { PE_G5_OPEN, PE_G5_RISE, PE_G5_SINK, PE_G5_REACH };
#define PE_G5_EYES 2

/* how far from its body the mouth reaches (RE2's Atd[1].Ofs_x): it grows as it bites */
#define PE_G5_REACH_MIN 2200
#define PE_G5_REACH_MAX 3700
/* a bite lands on Aya within this of the mouth point, 900 past its reach (RE2's L_pos_ckXZ) */
#define PE_G5_BITE_AHEAD 900
#define PE_G5_BITE_RANGE 1500
#define PE_G5_BITE_NEAR 3000   /* closer than this, the mouth draws back faster */
#define PE_G5_BITE_LOSS 40     /* of Aya's 200 */

typedef struct {
    int mode, step, t0, t1, t2, t3;
    int w[4];                     /* the weights (targets PE_G5_OPEN..PE_G5_REACH) */
    int reach;                    /* PE_G5_REACH_MIN..PE_G5_REACH_MAX */
    int rest;                     /* frames before it can bite again (RE2's Kuchi_at_timer) */
    int hit_frames;               /* frames of blood after a bite lands (RE2's T1) */
    PeSwingState swing;
    PeWanderState eye[PE_G5_EYES];
    int eyes_still;               /* no new places for the eyes (dying): they settle where they go */
} PeG5Face;

typedef struct {
    int (*rnd)(void *user);       /* 0..255 */
    void *user;
    unsigned frame;               /* its own frame count (RE2's Move_cnt) */
    int may_bite;                 /* Aya within 6000, in front within 128, not hurt; it isn't dying */
    int aya_at_mouth;             /* Aya within PE_G5_BITE_RANGE of the mouth point (for the bite) */
    int aya_by_mouth;             /* Aya within PE_G5_BITE_NEAR of the mouth point */
} PeG5FaceIn;

typedef struct {
    int sound;                    /* its own sound to play this frame, -1: none */
    int forward;                  /* how far it moves toward Aya this frame (the bite's lunge) */
    int bite_lands;               /* the bite lands on Aya now (aya_at_mouth was set, it's live) */
    int bit;                      /* it started a bite this frame */
    int quake;                    /* the floor shakes (RE2's Q_timer): no host takes it yet */
    int bleed;                    /* blood from the mouth this frame */
} PeG5FaceOut;

void pe_g5_face_begin(PeG5Face *g);
void pe_g5_mouth_set(PeG5Face *g, int mode);
/* One frame: eyes and mouth, as RE2's think runs them after its routine. Writes the weights and eye
 * places into `face` (send what pe_face_*_due says). */
void pe_g5_face_step(PeG5Face *g, const PeG5FaceIn *in, PeG5FaceOut *out, PeFace *face);

/* the eye number a texture group is (0 and 1) and the place a group draws from */
int pe_g5_eye_du(const PeG5Face *g, int eye);
int pe_g5_eye_dv(const PeG5Face *g, int eye);

/* ---- its scenes, in the host's clip roles (PE_STAGE_ROLE) ---- */
/* marks the host does on every frame of a stage */
enum { PE_G5_MARK_NONE, PE_G5_MARK_RISE, PE_G5_MARK_FLAT, PE_G5_MARK_SINK };
/* the entrance (mv02, when the room starts it): tentacles out, slide in, rise, advance, settle */
extern const PeStage pe_g5_entrance[];
extern const int pe_g5_entrance_stages;
/* the death (die00): spray, writhe for a long while, go still, sink */
extern const PeStage pe_g5_death[];
extern const int pe_g5_death_stages;
/* the swallow once Aya is dead (mv04): the bite that takes her, then it chews */
extern const PeStage pe_g5_swallow[];
extern const int pe_g5_swallow_stages;
#define PE_G5_CHEW_FRAMES 150

/* the rise weight from how far its root has gone up since the stage began (RE2: dy * 8830 >> 12) */
int pe_g5_rise_weight(int root_up);
/* one frame of the sink weight (RE2: 16, then 12, 8 and 4 past 0x400, 0x800, 0xC00); 1 once past 4096 */
int pe_g5_sink_step(int *weight);

#endif
