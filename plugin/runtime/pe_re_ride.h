/* Effects that ride on a part of the player's body: blood started where a blow lands on her goes along with
 * that part, frame by frame, as the host draws her. The source game puts blood like this on a part of its own
 * player (Set_blood: the ivy's on her neck, Pl part 8; an effect on a part's matrix is placed from it each
 * frame, ESP.C Esp_pos_matrix), and its player's parts sit where its own model has them. Another game's player has a body of
 * her own, shorter or taller and lying another way when knocked down, so a height counted up from her feet
 * misses her: the blood hangs in the air beside her head, or where she stood before she fell. Here it starts
 * at her own joint for that part and moves with it.
 *
 * Game- and host-neutral: the caller says where the part is now (pe_re_ride_at), in the room's units; the
 * effect pool is the source game's (pe_re_esp.h). RE-Play's own code. */
#ifndef PE_RE_RIDE_H
#define PE_RE_RIDE_H

#include <stdint.h>

#include "pe_re_esp.h"

enum { PE_RE_RIDERS_MAX = 24 };

typedef struct PeReRider {
    uint8_t on, slot, id, type;             /* the effect it moves, while that slot still runs it */
    uint8_t part;                           /* the game's own part of the player's body */
    int32_t at[3];                          /* where that part was last frame, in the room */
} PeReRider;

typedef struct PeReRiders {
    PeReRider rider[PE_RE_RIDERS_MAX];
} PeReRiders;

/* Where part `part` of the player is now, in the room (y grows downward): 1, or 0 when the host can't tell. */
typedef int (*PeReRideAt)(void *ctx, unsigned part, int32_t out[3]);

void pe_re_riders_clear(PeReRiders *r);
/* Effect slot `slot` of `pool`, just started at `at`, rides on part `part` from now on: 1, or 0 when the slot
 * isn't running (or the list is full: the oldest gives way). */
int pe_re_riders_add(PeReRiders *r, const PeReEspPool *pool, unsigned slot, unsigned part, const int32_t at[3]);
/* One frame, before the pool moves: each effect still running is carried by as far as its part went since the
 * last frame. A part the host can't place this frame leaves its effect where it is. The count carried. */
int pe_re_riders_step(PeReRiders *r, PeReEspPool *pool, PeReRideAt where, void *ctx);

#endif
