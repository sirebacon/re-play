#ifndef PE_RE_PLUS_H
#define PE_RE_PLUS_H
/* The points the player bought for each owned weapon (PeReOwnedWeapon.plus: what the host's shop adds to a gun, the
 * host's three weapon stats in its own order). The host's copy of a gun is made anew each time it is mounted, so they
 * stay with the owned weapon: through a part, the item box, a stop and a save. Kept with the save (pe_re_beside.h) and at
 * the end of a room checkpoint. */
#include <stdint.h>

#include "pe_re_rules.h"

#define PE_RE_PLUS_KEY "pe_re_play/plus"        /* the section of its own it had: read, not written */
#define PE_RE_PLUS_VERSION 1
#define PE_RE_PLUS_READER 1
#define PE_RE_PLUS_MAX 999                      /* PE's own limit for a bought stat */
#define PE_RE_PLUS_RECORDS (PE_RE_OWNED_WEAPONS + 1)
#define PE_RE_PLUS_SIZE (8 * PE_RE_PLUS_RECORDS)
#define PE_RE_PLUS_MELEE 0xFFFFu                /* the melee slot's weapon, in place of an item */

/* From the host's copy (`now`) and what such a gun has unbought (`base`) into `plus`, and back onto a fresh copy. */
void pe_re_plus_take(int16_t plus[3], const int16_t now[3], const int16_t base[3]);
void pe_re_plus_put(const int16_t plus[3], int16_t stats[3]);

/* 25 x (u16 weapon, 3 x s16), little-endian: the owned weapons in their order, then the melee slot's; one without
 * any is all zero. */
void pe_re_plus_encode(const PeReProgress *p, uint8_t out[PE_RE_PLUS_SIZE]);
/* Into `p`, whose weapons are read already. A record for a weapon not owned (an older RE-Play saved over it) is left. */
void pe_re_plus_decode(const uint8_t in[PE_RE_PLUS_SIZE], PeReProgress *p);
/* `from`'s points too, the greater of the two for a weapon in both. The host's money isn't put back with an older
 * progress (the last room's), so what was bought since stays. */
void pe_re_plus_merge(uint8_t into[PE_RE_PLUS_SIZE], const uint8_t from[PE_RE_PLUS_SIZE]);

#endif
