#ifndef PE_RE_SHOP_ROW_H
#define PE_RE_SHOP_ROW_H
/* The Bonus Point row of Aya's menu while an imported game is played. PE's own story turns the row on, and an
 * imported game skips that story: without this her BP could never be spent. The row is there when the active
 * preset sells anything (pe_re_shop_open) and Aya herself is played, and gone when not. Main thread only. */

/* Each frame a game is played. An open menu keeps the rows it has: a change waits until it closes. */
void pe_re_shop_row_play(const char *game, int powerless);
/* No game is played any more. The row goes back to what it was, unless a loaded save or a new game has just
 * brought its own (`replaced`). */
void pe_re_shop_row_leave(int replaced);

#endif
