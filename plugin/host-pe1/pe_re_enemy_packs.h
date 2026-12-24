#ifndef PE_RE_ENEMY_PACKS_H
#define PE_RE_ENEMY_PACKS_H
#include <stddef.h>

/* Builds the enemy pack of `asset` ("re2:enemy/em10") when there is none, or it is out of date, with
 * the plugin's own readers. The game builds one too ("enemy_build"), but it reads the disc through the
 * add-on's sandbox, which stops the game for seconds. The files and their stamp are the ones the game
 * writes, so it finds the pack current; if it doesn't agree (another builder version), it builds its
 * own. 1 when the pack is there, else 0; the game's service says what went wrong with an enemy. `said`:
 * a line for the log when it built one or couldn't. Runs on any thread, one at a time. */
int pe_re_enemy_pack_prepare(const char *asset, char *said, size_t n);
#endif
