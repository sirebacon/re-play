/* A scene an enemy plays in a battle, for any source game: an entrance, a long death. A scene is a
 * list of stages, each a clip (by name or by role) played for a number of frames or until it ends,
 * with cues on its frames (a sound, a change of mouth, the eyes held still, a mark for the host's own
 * work). This file only keeps the place in the list; the host plays what it asks for and does the cues.
 *
 * Frames are the source's (RE: 30 a second). */
#ifndef PE_ENEMY_STAGE_H
#define PE_ENEMY_STAGE_H

#define PE_STAGE_CUES 8

/* a cue's kind; PE_CUE_END ends the list. PE_CUE_SHAKE: the pad shakes, by the scene's own list `value` */
enum { PE_CUE_END, PE_CUE_SOUND, PE_CUE_MOUTH, PE_CUE_EYES, PE_CUE_MARK, PE_CUE_SHAKE };

typedef struct { short at; unsigned char what; short value; } PeStageCue;

/* A role in a stage's tables is the host's role number plus 1, so a field left out (0) names none */
#define PE_STAGE_ROLE(role) ((role) + 1)

typedef struct {
    const char *clip;            /* the clip it plays, by name; NULL: by `role` */
    signed char role;            /* PE_STAGE_ROLE(the host's role: its idle, walk...) when `clip` is NULL;
                                  * 0 with no clip: the clip playing goes on */
    unsigned char loop;          /* the clip goes round */
    unsigned char hold;          /* the clip holds its first frame */
    unsigned char travel;        /* the clip's own travel moves the body */
    short frames;                /* it lasts this many frames; 0: until its clip ends; -1: until the host
                                  * ends it (pe_stage_next) */
    /* a clip that ends before `frames` is over: `again` plays (NULL and -1: the stage's own clip
     * again), or one time in `alt_in` the `alt` clip instead (roles as `role`) */
    const char *again_clip;
    signed char again_role;
    const char *alt_clip;
    signed char alt_role;
    unsigned char alt_in;
    short mark;                  /* the host's own work for every frame of it (0: none) */
    PeStageCue cue[PE_STAGE_CUES];
} PeStage;

typedef struct { int at, frame; } PeStageRun;

/* What the host does this frame */
typedef struct {
    const PeStage *stage;        /* the stage now (NULL: the scene is over) */
    int start;                   /* play a clip from frame 0 now: clip (by name, NULL by role) */
    const char *clip;
    int role, loop, hold;        /* role: the host's own number, -1 when `clip` names it */
    int fired;                   /* how many of the stage's cues fall on this frame */
    const PeStageCue *cue[PE_STAGE_CUES];
} PeStageDo;

void pe_stage_begin(PeStageRun *r);
/* One frame, given whether the clip playing ended (on its last frame) and a draw in [0, 1). Returns 1
 * while the scene goes on, 0 once its last stage is over (and the host goes on with its own rules). */
int pe_stage_step(const PeStage *list, int n, PeStageRun *r, int clip_done, double coin, PeStageDo *out);
/* Ends the stage now (one that lasts until the host ends it); the next starts on the next step. */
void pe_stage_next(PeStageRun *r);

#endif
