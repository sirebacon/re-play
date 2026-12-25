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
#endif
