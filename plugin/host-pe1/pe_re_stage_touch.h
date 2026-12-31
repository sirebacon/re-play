#ifndef PE_RE_STAGE_TOUCH_H
#define PE_RE_STAGE_TOUCH_H
/* Two people who touch in a scene: Aya's face, hands and feet put where the source's person has theirs.
 * A retargeted clip gives her that person's turns on her own shorter bones, which is enough on her own and
 * leaves her short of someone she holds. Everything here is in PE units, in the frame of her model. */
#include "pe_imp_pe.h"

/* The row of her animations a person of the source is measured beside: she stands in it, in a room and in a fight alike, and
 * `rows` are the bank's. What she happens to be in would do for that only while she stands: a bite's flinch, three quarters
 * as high, had her held by a zombie down at its knees. `now` only when she has no such row. */
#define PE_RE_HER_STANDING_ROW 21
void *pe_re_her_standing(void *const *rows, void *now);

/* Where a pose's parts are. A part lies its `tz` down its parent's z (md->ptab). */
typedef struct {
    int parent[PE_IMP_PARTS_MAX];               /* -1: the root, or no such part */
    PeM3 turn[PE_IMP_PARTS_MAX];                /* in the model */
    double at[PE_IMP_PARTS_MAX][3];
    uint8_t has[PE_IMP_PARTS_MAX];
} PeReTouchPose;
void pe_re_touch_pose(const PeImpMd *md, const int (*angle)[3], int parts, const double root[3], PeReTouchPose *out);

/* When Aya's arm chain has a clavicle bone (skip > 0), blend 25% of the upper arm's angular delta
 * from idle onto the clavicle so shoulders follow arm raises, push-offs, and paired bite poses. The upper arm
 * is turned back by as much: it hangs from the clavicle, and the arm points where the source's does. */
void pe_re_touch_shoulder(int clav_out[3], const int clav_idle[3], int upper_out[3], const int upper_idle[3]);

/* Bend the limb upper -> lower -> end so its end is at `to`, or as near as it reaches, its middle joint towards
 * `bend` (in the model; NULL or 0: on the side it was); the end keeps its turn. The three are parts of `pose`, each the next one's parent; `angle` gets their own turns. */
void pe_re_touch_limb(PeReTouchPose *pose, int upper, int lower, int end, const double to[3], const double bend[3], int (*angle)[3]);

/* The whole of it for one frame: `root` moved so the point `face` of the part `head` is at face_to, then the limbs. */
typedef struct {
    int head;
    double face[3], face_to[3];                 /* in the head's own frame; in the model */
    int limbs;
    /* the point `mid` of the limb's end (a hand's middle, in its own frame; 0: the joint) goes to `to`; `turned`: with
     * the end turned to `turn` in the model, not as it was; `bend`: pe_re_touch_limb */
    struct { int part[3]; double to[3], mid[3], bend[3]; int turned; PeM3 turn; } limb[4];
} PeReTouch;
/* The turn of her left hand that points its fingers along `fingers` and its palm, as near as that lets it, along `palm`;
 * 0: no such turn. In its own frame the fingers lie down -z and the palm faces -x. */
int pe_re_touch_left_hand(const int fingers[3], const int palm[3], PeM3 out);
void pe_re_touch(const PeReTouch *t, const PeImpMd *md, int parts, double root[3], int (*angle)[3]);
#endif
