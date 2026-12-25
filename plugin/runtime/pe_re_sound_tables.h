/* The enemies' sound tables ("<game>:soundtable/enemyNN": which waves each of a bank's sound effects plays),
 * each read from the store once and kept while play lasts: a read takes a store that lives on the disc
 * several frames, and a fight changes banks as it goes. Main thread only. */
#ifndef PE_RE_SOUND_TABLES_H
#define PE_RE_SOUND_TABLES_H
#include <stddef.h>
#include "pe_imp_logic.h"

enum { PE_RE_ENEMY_BANKS = 100 };

/* The bank's table, or NULL when it can't be read: asked of the store once either way. Never to free. */
const PeImpRoomLogic *pe_re_enemy_sound_table(const char *store, const char *game, unsigned bank);
/* 1 once it has been asked for (read or not). */
int pe_re_enemy_sound_table_kept(const char *store, const char *game, unsigned bank);
/* The banks an enemy of `kind` sounds from, by the game's cues for the player (pe_re_feedback.h), for its
 * reaches (pe_re_reach.h) and for its scenes in a battle (pe_re_battle_rules.h): each once, up to `max`; how many. */
int pe_re_enemy_sound_banks(const char *game, unsigned kind, uint8_t *out, int max);
/* How a table is read: the host's reader, that may have it ready; NULL: pe_imp_catalog_roomlogic. The table
 * is one block, freed with free. */
typedef int (*PeReSoundTableRead)(const char *store, const char *asset, PeImpRoomLogic **table, char *why, size_t n);
void pe_re_enemy_sound_reader(PeReSoundTableRead read);
/* Lets go of every table: play ended, or the store changed. */
void pe_re_enemy_sound_clear(void);

#endif
