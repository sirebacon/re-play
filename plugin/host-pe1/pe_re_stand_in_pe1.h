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
/* A fight starts (1) or is over (0): what the one before left of her aim, sidestep and act goes. */
void pe_re_stand_in_fight(int on);
/* Her act starts (her turn spent), or is over or given up. While it is under way she doesn't sidestep. */
void pe_re_stand_in_acts(int starts);
/* 1 once her aim is at its steadiest (the menu's entry can be picked); the act about to start is the menu's aimed
 * shot (called before pe_re_stand_in_acts(1)). */
int pe_re_stand_in_aim_ready(void);
void pe_re_stand_in_menu_shot(void);
/* The host's menu can show her Finesse's entry (pe_re_finesse_menu_pe1.c, once the game shares what it needs); until
 * then a rule's entry is left out and her every shot takes the aim. The rule, while its entry is shown, else NULL. */
void pe_re_stand_in_menu_on(int on);
const struct PeReFinesseRule *pe_re_stand_in_menu_rule(void);

/* Signs of her Finesse at work, each with its switch in RE-Play's menu (pe_re_finesse_signs, on at first):
 *   aim glow     her drawing in gold as she steadies, brighter once steady (pe_re_finesse_sign)
 *   dodge flash  pale for the whole sidestep, and "Dodged!" when a blow misses because of it
 *   quiet mark   a mark in the field's corner while no enemy has begun to notice her */
/* Asked each frame she is drawn: 1 with the colour to tint her by (128ths), 0 to draw her as she is. Only in a fight
 * that is on (her Finesse's frames still come). */
int pe_re_stand_in_tint(uint8_t rgb[3]);
/* A blow or a hold missed her because she was sidestepping. */
void pe_re_stand_in_dodged(void);
/* ReHost.stand_in_unnoticed; and asked each frame the field is drawn: 1 to show the quiet mark. */
void pe_re_stand_in_unnoticed(int unnoticed);
int pe_re_stand_in_quiet_mark(void);

#endif
