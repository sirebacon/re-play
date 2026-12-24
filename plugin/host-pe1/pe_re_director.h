#ifndef PE_RE_DIRECTOR_H
#define PE_RE_DIRECTOR_H
/* RE-Play's room battles (docs/RE_PLAY_BATTLES.md): when one of the imported room's enemies reaches
 * Aya, or a boss is ready, a battle starts where she stands with the enemies RE-Play picks, through
 * the game's enemy_battle service. While it lasts the room's other enemies keep coming and join; after
 * it the beaten ones stay dead in the room. Ported from the game's old pe_enemy_import director. */

/* Needs the game's enemy_battle service (pe_enemy_import). 0, or -1 when it isn't there. */
int pe_re_director_install(void);
/* Its options, on RE-Play's page under `sub` */
void pe_re_director_menu(const char *sub);
/* 1 while a room battle is on its way or being fought */
int pe_re_director_busy(void);
/* The pack the room's enemies of RE2 kind `kind` fight with in this battle (a newborn's). 0, or -1 */
int pe_re_director_pack(unsigned kind, char pack[64]);
/* The scripted boss's finish for the battle on now (PE_RE_BOSS_*), PE_RE_BOSS_STANDARD when none */
int pe_re_director_boss_effect(void);

struct PeReEnemyPlacement;
/* The packs these enemies of the next (or this) room would fight with, made in the background. */
void pe_re_director_room_ahead(const char *game, const struct PeReEnemyPlacement *enemies, int count);

#endif
