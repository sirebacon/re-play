#ifndef PE_RE_ENEMY_CLIPS_H
#define PE_RE_ENEMY_CLIPS_H
#include <stddef.h>

#include "pe_imp.h"
#include "pe_re_battle_rules.h"

/* The moves a kind fights with that its pack doesn't have (PeReBattleRules.battle_clips), kept in the pack.
 * The game's add_clip reads each from the disc again, through the add-on's sandbox, as every fight starts:
 * over half a second a move, with the game stopped. One the pack already has it takes from there.
 *
 * The pack's own moves.txt says which went in, so a changed list is noticed: a clip keeps its name when its
 * move changes. */

/* One set of moves ("own", "sub0") of the kind, into `out` (the caller's to free). 0, or -1 */
typedef int (*PeReClipRead)(void *ctx, const char *set, PeImpAnimation *out, char *why, size_t n);

enum { PE_RE_CLIPS_CURRENT, PE_RE_CLIPS_MISSING, PE_RE_CLIPS_STALE };   /* STALE: other clips went in: build the pack anew */
int pe_re_enemy_clips_state(const char *folder, const PeReBattleClip *clips, unsigned count);

/* Before the pack is built anew: nothing is in it */
void pe_re_enemy_clips_forget(const char *folder);

/* Puts them in. How many the pack got (a set that can't be read, or a pack that is full, leaves some to the
 * game), or -1 and why: the pack is as it was. Any thread, but no fight may be loading the pack. */
int pe_re_enemy_clips_add(const char *folder, const PeReBattleClip *clips, unsigned count, PeReClipRead read,
                          void *ctx, char *why, size_t n);

/* What a foe was busy at in its room, for the fight there: animation `asset`'s first move as `name`. In the pack
 * in place of the last room's (room.txt says which those are): names are the same from room to room. `read` gets
 * the asset for its set. How many the pack has, or -1 and why. */
typedef struct { char asset[PE_IMP_ID_MAX], name[24]; } PeReRoomClip;
int pe_re_enemy_clips_room(const char *folder, const PeReRoomClip *clips, unsigned count, PeReClipRead read,
                           void *ctx, char *why, size_t n);
#endif
