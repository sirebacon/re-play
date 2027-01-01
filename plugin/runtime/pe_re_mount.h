#ifndef PE_RE_MOUNT_H
#define PE_RE_MOUNT_H
/* An enemy a game keeps on another one's body (RE2's G arms on G's last form): each game's battle rules list
 * its own (PeReBattleRules.mounts). */
typedef struct PeReMount {
    unsigned rider, parent, type_mask, type;
    int part, seats, unhurt;
    int seat[4][3];               /* the game's model units, in the parent part's own axes */
} PeReMount;
/* What a foe of this kind rides on in `game`, or NULL */
const PeReMount *pe_re_mount_of(const char *game, unsigned rider_kind);
/* The seat a `rider` placement (its kind, behaviour and room slot) has on the `parent` one in `game`, or -1. */
int pe_re_mount_seat(const char *game, unsigned rider_kind, unsigned behaviour, int rider_slot, unsigned parent_kind,
                     int parent_slot);

/* A body whose skin is one mesh bent along several parts, in one of two ways.
 * Rings (RE2's G arms): the mesh lies along x, and each ring of it hangs on `part` for `share` of 4096 and on the
 * next part for the rest. Rings go by where the model at rest has them.
 * Points (RE2's Ada): only part `mesh` bends, and each of its points, by its number in the model's own file,
 * hangs on `part` for `share` of 4096 and on `other` for the rest. Of two rows for a point the later one holds. */
typedef struct { short x, part, share; } PeReBendRing;
typedef struct { short number, part, other, share; } PeReBendPoint;
/* A limb whose upper half is in the bending mesh and whose lower half is a part of its own (an elbow): lit apart,
 * its two halves meet in a hard line where it bends, so near it their light runs together (RE2 leaves the line). */
typedef struct { short upper, lower; } PeReBendJoint;
typedef struct PeReBend {
    unsigned kind;
    const PeReBendRing *ring;
    unsigned rings;
    unsigned mesh;
    const PeReBendPoint *point;
    unsigned points;
    const PeReBendJoint *joint;
    unsigned joints;
} PeReBend;
/* How a kind of `game`'s bends, or NULL: each part of it is stiff */
const PeReBend *pe_re_bend_of(const char *game, unsigned kind);
/* The ring nearest to x */
const PeReBendRing *pe_re_bend_at(const PeReBend *bend, double x);
/* The row of the point that lies at `v`, of the mesh's `count` points as its file has them; -1: none does, or it
 * has no row and is stiff */
int pe_re_bend_point_at(const PeReBend *bend, const short (*at)[3], unsigned count, const short v[3]);
/* The row of the point nearest `v`, no further than `within` from it, of the mesh's `count` points as its file
 * has them (a fight's pack keeps them rounded to its own size): as pe_re_bend_point_at, -1 none */
int pe_re_bend_point_near(const PeReBend *bend, const short (*at)[3], unsigned count, const double v[3], double within);
/* How a part stands now: a point `l` of it, from its joint and on its axes as they were at rest, is at t + m l */
typedef struct { double m[3][3], t[3]; } PeReBendPose;
/* Where to put a point `v` of the mesh (in the model's frame at rest) so that, moved with the mesh's own part
 * alone (pose[0]), it stands where its row's two parts take it between them: pose[1] for `share` of 4096, pose[2]
 * for the rest (EM_SUB.C MulJh). rest[]: the three parts' joints at rest. 0, or -1: the mesh's part is flat. */
int pe_re_bend_onto(const PeReBendPose pose[3], const double rest[3][3], int share, const double v[3], double out[3]);
/* The joint a corner's light runs over: a corner of the bending mesh by its `row`, of any other part `part` with none;
 * NULL: its light is its own */
const PeReBendJoint *pe_re_bend_joint(const PeReBend *bend, unsigned part, const PeReBendPoint *row);
/* The normal `n` such a corner is lit by, still in the parts' own frame, and the share of it that turns with the other
 * half: a half at the joint, none `reach` from it. `y`: how far the corner is below the joint, at rest. */
double pe_re_bend_light(int lower, double y, double reach, const double n[3], double out[3]);
/* Parts a game draws or not each by where its own joint stands, at the edge of the shown camera's area; the rest of
 * the body goes by where the body stands (JOINT.C Joint_trans2). Kinds `from` to `to`, while `when`. */
enum { PE_RE_LONE_ALIVE = 1, PE_RE_LONE_DEAD = 2, PE_RE_LONE_HALVED = 4 };
typedef struct PeReLoneParts { unsigned from, to, when; unsigned parts; } PeReLoneParts;
/* Those of this kind in `game` as it is now (one of PE_RE_LONE_*), a bit a part; 0: it goes as one */
unsigned pe_re_lone_parts(const char *game, unsigned kind, unsigned now);
/* Of a body's `count` parts the ones not drawn: `lone` ones whose joint `outside` says is out of the area, the others
 * while the body is (`out`) */
unsigned pe_re_lone_unseen(unsigned lone, unsigned count, int out, int (*outside)(void *ctx, unsigned part), void *ctx);
#endif
