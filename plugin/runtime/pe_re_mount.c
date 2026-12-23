/* See pe_re_mount.h. In the game this was a move hint of RE2's reader; only RE-Play plays it. */
#include <stddef.h>
#include <string.h>
#include "pe_re_mount.h"

/* RE2's G arms ride on G's last form (EM37.C EM_MAIN): with its Type's low bits 0, arm n (G.pEnemy[3 + n],
 * the n + 1st after G's in the room) stands each frame where G's part 2 puts its seat (Em37_pos_xyz);
 * Em37_Init gives it no life and its damage and death routines do nothing. */
static const PeReMount k_mounts[] = {
    {0x37, 0x36, 0xFFF, 0, 2, 4, 1, {{965, -2243, -1933}, {1615, -706, -2440}, {1409, -683, 2495}, {957, -2426, 1958}}},
};

const PeReMount *pe_re_mount_of(unsigned rider_kind) {
    for (unsigned i = 0; i < sizeof k_mounts / sizeof *k_mounts; i++)
        if (k_mounts[i].rider == rider_kind) return &k_mounts[i];
    return NULL;
}

int pe_re_mount_seat(const char *game, unsigned rider_kind, unsigned behaviour, int rider_slot, unsigned parent_kind,
                     int parent_slot) {
    const PeReMount *m = game && !strcmp(game, "re2") ? pe_re_mount_of(rider_kind) : NULL;
    const int seat = rider_slot - parent_slot - 1;
    if (!m || m->parent != parent_kind || (behaviour & m->type_mask) != m->type) return -1;
    return seat >= 0 && seat < m->seats ? seat : -1;
}
