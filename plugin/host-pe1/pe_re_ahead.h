/* What the next room needs, read from the disc in the background while its door plays: its people's models
 * and moves, their sound tables, and the packs its enemies fight with. Anything not asked for ahead, or not started yet, is
 * read when it's wanted, as before. Main thread only. */
#ifndef PE_RE_AHEAD_H
#define PE_RE_AHEAD_H
#include "pe_imp.h"
#include "pe_imp_logic.h"

/* Another room comes: the models and moves asked for before and never taken are let go. */
void pe_re_ahead_new_room(void);
void pe_re_ahead_want_model(const char *store, const char *asset);
void pe_re_ahead_want_moves(const char *store, const char *asset);
void pe_re_ahead_want_table(const char *store, const char *asset);
/* pe_imp_catalog_model, _animation and _roomlogic, from what was read ahead when it was. */
int pe_re_ahead_model(const char *store, const char *asset, PeImpModel *model, char *why, size_t n);
int pe_re_ahead_moves(const char *store, const char *asset, PeImpAnimation *moves, char *why, size_t n);

int pe_re_ahead_table(const char *store, const char *asset, PeImpRoomLogic **table, char *why, size_t n);

/* The first of `count` (up to 3) assets that a pack can be made of (pe_re_enemy_packs.h). 0, or -1 when it
 * can't be done in the background. */
int pe_re_ahead_want_pack(const char *const assets[], int count);
/* Logs the packs that are done; `wait`: for all that were asked for. */
void pe_re_ahead_packs(int wait);

void pe_re_ahead_shutdown(void);

#endif
