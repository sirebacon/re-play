#ifndef PE_RE_STAND_IN_PE1_H
#define PE_RE_STAND_IN_PE1_H
/* pe_re_stand_in_pe1.h - what is different in PE's fights while somebody else is played (ReHost.set_stand_in's traits). */
#include <stdint.h>

/* RE_STAND_IN_* of who is played, 0 for Aya. Called every frame the room runs, as PE's menus and loads set the same words. */
void pe_re_stand_in_traits(unsigned traits);
/* 1 while whoever is played has no powers of her own (RE_STAND_IN_NO_POWERS). */
int pe_re_stand_in_powerless(void);
/* 1 while she has only her own things (RE_STAND_IN_OWN_THINGS). */
int pe_re_stand_in_own_things(void);
/* PE's hooks; and the setting for how fast the time bar of one who is quick (RE_STAND_IN_QUICK) fills: 0 as the player's */
void pe_re_stand_in_hooks(void);
int *pe_re_stand_in_quick(void);
/* Each frame of a battle, before the enemies' rules; `her`: the player's record in it */
struct Combatant;
void pe_re_stand_in_battle_frame(struct Combatant *her);
/* How many presses the player's struggle counts for this frame: 1 when one of `keys` was pressed, or, for one who slips
 * away, more, for any button, and for a moment after */
int pe_re_struggles(uint32_t keys);

#endif
