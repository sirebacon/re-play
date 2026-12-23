#ifndef PE_RE_MOUNT_H
#define PE_RE_MOUNT_H
/* An enemy RE2 keeps on another one's body (its G arms on G's last form). */
typedef struct {
    unsigned rider, parent, type_mask, type;
    int part, seats, unhurt;
    int seat[4][3];               /* RE2 model units, in the parent part's own axes */
} PeReMount;
const PeReMount *pe_re_mount_of(unsigned rider_kind);
/* The seat a `rider` placement (its RE2 kind, behaviour and room slot) has on the `parent` one, or -1. */
int pe_re_mount_seat(const char *game, unsigned rider_kind, unsigned behaviour, int rider_slot, unsigned parent_kind,
                     int parent_slot);
#endif
