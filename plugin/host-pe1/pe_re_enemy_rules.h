#ifndef PE_RE_ENEMY_RULES_H
#define PE_RE_ENEMY_RULES_H
/* RE2's enemies fight by RE2's rules, through the game's enemy_control service (pe_re_enemy_rules.c).
 * In init: 0, or -1 (the game has no enemy_control, or no room for another controller). */
int pe_re_enemy_rules_install(void);
#endif
