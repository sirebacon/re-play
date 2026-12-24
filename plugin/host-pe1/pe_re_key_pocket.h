#ifndef PE_RE_KEY_POCKET_H
#define PE_RE_KEY_POCKET_H
/* Key items in the normal inventory (plugin/docs: menu improvements, step 8). A game whose own keys share
 * the inventory with everything else (its pack's keys_in_bag) sets PE's key item pocket aside while it is
 * played, through the game's key_pocket service (key_pocket_api.h): Aya's PE keys go back into her bag as
 * space allows, any that don't fit stay safely pocketed and still count for PE's story, and the Key Items
 * row leaves her menu. Leaving the game lets go, and the pocket works again as the player set it; their
 * setting is never changed. A game without the service (an older kit, or quality of life off) keeps the
 * pocket as it is. Main thread only. */

struct PeReGamePack;

/* Each frame a game is played: set the pocket aside when the pack asks for it, or let go when it doesn't. */
void pe_re_key_pocket_play(const struct PeReGamePack *pack);
/* No game is played any more (it ended, a save or new game replaced it, the mod shuts down). */
void pe_re_key_pocket_leave(void);
/* 1 while RE-Play holds the pocket aside. */
int pe_re_key_pocket_held(void);

#endif
