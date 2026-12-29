#ifndef PE_RE_MENU_ROWS_H
#define PE_RE_MENU_ROWS_H
/* Rows PE's mods add to Aya's menu that an imported game has no use for: the Mod Catalog's, whose junk and
 * weapon mods it doesn't have, and Key Items', as its keys are listed with everything else. While such a game
 * is played they are left out, through the host's main_menu_rows service (main_menu_rows_api.h); F1's
 * "Catalog and Key Items" brings them back. Leaving the game gives them back as they were, and PE's own
 * settings never change. A host without the service keeps the rows. Main thread only. */

/* Each frame a game is played. An open menu keeps the rows it has: a change waits until it closes. */
void pe_re_menu_rows_play(void);
/* No game is played any more (it ended, a save or new game replaced it, the mod shuts down). */
void pe_re_menu_rows_leave(void);
/* F1's choice: 1 to show the rows during a game, 0 (as it starts) to leave them out. */
int *pe_re_menu_rows_shown(void);

#endif
