#ifndef PE_RE_ENEMY_PACKS_H
#define PE_RE_ENEMY_PACKS_H
#include <stddef.h>

#include "pe_re_enemy_clips.h"

/* Builds the enemy pack of `asset` ("re2:enemy/em10") when there is none, or it is out of date, with
 * the plugin's own readers. The game builds one too ("enemy_build"), but it reads the disc through the
 * add-on's sandbox, which stops the game for seconds. The files and their stamp are the ones the game
 * writes, so it finds the pack current; if it doesn't agree (another builder version), it builds its
 * own. The moves its kind fights with that the builder leaves out go in too (pe_re_enemy_clips.h).
 * 1 when the pack is there, else 0; the game's service says what went wrong with an enemy. `said`:
 * a line for the log when it built one or couldn't. Runs on any thread, one at a time. */
int pe_re_enemy_pack_prepare(const char *asset, char *said, size_t n);

/* The current room's own moves into that pack (pe_re_enemy_clips_room), before a fight loads it */
int pe_re_enemy_pack_room(const char *asset, const PeReRoomClip *clips, unsigned count, char *said, size_t n);
#endif
