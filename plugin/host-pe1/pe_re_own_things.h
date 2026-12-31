/* Somebody else is played with what is hers alone (RE_STAND_IN_OWN_THINGS): the player's own PE things - her guns, her
 * club, what she wears and uses - are out of the bag meanwhile, and back in their places after. A save has them in the
 * bag always, so nothing is lost if the game ends in between. Game-neutral. Main thread only. */
#ifndef PE_RE_OWN_THINGS_H
#define PE_RE_OWN_THINGS_H

/* Each free-field frame before the game's own gear goes in, `on` while such a one is played. */
void pe_re_own_things_play(int on);
/* And after it: with no weapon in hand PE has no fight, so the player's things come back. */
void pe_re_own_things_check(void);
/* The game stops or the other's gear has just been taken off. `replaced`: a load brought its own bag. */
void pe_re_own_things_leave(int replaced);
int pe_re_own_things_away(void);
/* ReHost.stand_in_armor: what she wears meanwhile, a PE armour record of her own by this name. Before pe_re_own_things_play. */
void pe_re_own_things_armor(const char *name, const char *about);
/* ReHost.stand_in_hands: and, for one with no weapon, what is in its place: a PE weapon record that reaches nobody. */
void pe_re_own_things_hands(const char *name, const char *about);
int pe_re_own_things_unarmed(void);                 /* 1 while that is what she holds */
int pe_re_own_things_is_hands(const void *record);  /* 1: this record of PE's is that */
int pe_re_own_things_made(int value);               /* 1: this bag value is one of the two */
void pe_re_own_things_hooks(void);

#endif
