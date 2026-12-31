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
typedef struct PeReBend {
    unsigned kind;
    const PeReBendRing *ring;
    unsigned rings;
    unsigned mesh;
    const PeReBendPoint *point;
    unsigned points;
} PeReBend;
/* How a kind of `game`'s bends, or NULL: each part of it is stiff */
const PeReBend *pe_re_bend_of(const char *game, unsigned kind);
/* The ring nearest to x */
const PeReBendRing *pe_re_bend_at(const PeReBend *bend, double x);
/* The row of the point that lies at `v`, of the mesh's `count` points as its file has them; -1: none does, or it
 * has no row and is stiff */
int pe_re_bend_point_at(const PeReBend *bend, const short (*at)[3], unsigned count, const short v[3]);
#endif
