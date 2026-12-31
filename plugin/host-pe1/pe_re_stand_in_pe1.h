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
/* Each frame of a battle, before the enemies' rules; `her`: the player's record in it */
struct Combatant;
void pe_re_stand_in_battle_frame(struct Combatant *her);
/* How many presses the player's struggle counts for this frame: 1 when one of `keys` was pressed, or, for one who slips
 * away, more, for any button, and for a moment after */
int pe_re_struggles(uint32_t keys);

/* Finesse (pe_re_finesse.h): how she fights her own way, NULL for as Aya. Sent with the traits. */
struct PeReFinesseRule;
void pe_re_stand_in_finesse(const struct PeReFinesseRule *rule);
/* Each battle frame, after the enemies' rules have moved her: `free`, she stands on her own (nothing holds or knocks her
 * about); `per`, the room's units to a field unit. Steadies her aim and takes her sidestep. */
struct FieldActor;
void pe_re_stand_in_finesse_frame(struct FieldActor *aya, struct Combatant *her, int free, double per);
/* 1 while a sidestep is under way: an enemy's blow doesn't land, and no hold starts. */
int pe_re_stand_in_dodging(void);
/* What a hit of hers does in place of `damage`, with the aim she had as she acted. */
int pe_re_stand_in_aimed(int damage);
/* Her act starts (her turn spent), or is over or given up. */
void pe_re_stand_in_acts(int starts);

#endif
