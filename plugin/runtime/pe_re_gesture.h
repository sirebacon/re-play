#ifndef PE_RE_GESTURE_H
#define PE_RE_GESTURE_H
/* pe_re_gesture.h - a movement made by hand, for one whose game has no clip for it: a few poses of some of her parts, laid
 * over whatever she is doing, and what she lets go of in it. The rest of her goes on as it was. */
#include <stdint.h>

enum { PE_RE_GESTURE_PARTS = 16 };
typedef struct {
    uint8_t part;
    int16_t turn[3];                            /* on its parent, as a clip has it (4096 a turn, X * Y * Z); part 0: on the way she faces, as one that `stays` */
} PeReGestureTurn;
typedef struct {
    uint8_t frame;
    int16_t ahead, height;                      /* her first part: that far ahead of its place, and so high over the floor; 0 high: as it was */
    PeReGestureTurn turn[PE_RE_GESTURE_PARTS];  /* the first `turns` of a pose: the same parts in each */
} PeReGesturePose;
typedef struct PeReGesture {
    unsigned frames;                            /* 30 a second; over the first and last pose she comes out of her own, and goes back */
    unsigned poses, turns;
    const PeReGesturePose *pose;
    uint32_t stays;                             /* parts that keep their own way round whatever their parent does (bit n: part n) */
    unsigned takes_over;                        /* for so many frames it comes out of the pose she was last seen in, a clip's; 0: out of her own */
    /* What she has in her hand till frame `leaves`, and that then flies the way she faces. NULL: nothing */
    const char *thing;                          /* its model, without the game's prefix */
    uint8_t hand;
    int16_t grip[3];                            /* its middle, in the hand's own frame */
    unsigned leaves;
    double ahead, up, gravity;                  /* the room's units a frame */
} PeReGesture;

typedef double PeReTurn[3][3];
/* She stands with her `bones` turned `r` (in the room) and at `t`: as she is in `frame` instead. `faces`: the way she faces,
 * her own ahead (+X) in the room. The others follow her first part. */
void pe_re_gesture_pose(const PeReGesture *g, double frame, const PeReTurn faces, unsigned bones, const int16_t *parent,
                        const int32_t (*rel)[3], PeReTurn *r, double (*t)[3]);
/* From turn `a` to `b` the short way round, `k` of it */
void pe_re_gesture_between(const PeReTurn a, const PeReTurn b, double k, PeReTurn out);
/* She was last seen turned `was`, her first part at `at` (all in the room): `k` of the way from there to how she is now */
void pe_re_gesture_out_of(double k, const PeReTurn *was, const double at[3], unsigned bones, const int16_t *parent,
                          const int32_t (*rel)[3], PeReTurn *r, double (*t)[3]);
/* What has left her hand at `from`, `frames` later: 1 and where, or 0 once it lies on the floor (y `floor`, down) */
/* What has left her hand at `from` for `to` (as high as it is to strike), `frames` later: PE_RE_GESTURE_FLIES and where,
 * _MEETS on the frame it is there, then _FLIES as it falls back off that; _NONE once it lies on the floor */
enum { PE_RE_GESTURE_NONE, PE_RE_GESTURE_HELD, PE_RE_GESTURE_FLIES, PE_RE_GESTURE_MEETS, PE_RE_GESTURE_BROKEN };
int pe_re_gesture_flies_to(const PeReGesture *g, unsigned frames, const double from[3], const double to[3], double floor, double at[3]);
int pe_re_gesture_flies(const PeReGesture *g, double frames, const double from[3], const PeReTurn faces, double floor, double at[3]);
#endif
