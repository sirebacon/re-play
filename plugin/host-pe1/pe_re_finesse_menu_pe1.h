#ifndef PE_RE_FINESSE_MENU_PE1_H
#define PE_RE_FINESSE_MENU_PE1_H
/* pe_re_finesse_menu_pe1.h - Finesse's menu entry (PeReFinesseRule.aim_menu) in PE's menus, in place of the P.E. tab of
 * one with no powers: the tab is named for her Finesse, its list holds the one entry, and the entry fires her aimed
 * shot as a plain shot of her gun, with none of the power's own doing. */

/* PE's own numbers it rides on: Energy Shot, the one power that aims at a foe with her gun (battle/turn.c queues
 * PE_SPELL_COMMAND_BASE + it on the target she picks) */
#define PE_RE_FINESSE_CARRIER 6
#define PE_RE_FINESSE_TAB 1     /* Menu_StepItemSelectScreen's row for the P.E. tab */
#define PE_RE_FINESSE_NAMES 0xEB /* Text_LookupTable8 / C: a power's name and help, its index from here */

/* The hooks (PE_HOOK_LIST_ROWS, POWER_COST, POWER_AVAILABLE, TEXT_LOOKUP, MAIN_MENU_ICON, PLAYER_ACTION). */
void pe_re_finesse_menu_hooks(void);

/* The steps the hooks take, each 1 when it changed something (for the tests). `queue`/`count`: the committed
 * action queue, each entry's command at `command[i]`. */
int pe_re_finesse_menu_list(short *packed, int *count);
int pe_re_finesse_menu_cost(int power, int *cost);
int pe_re_finesse_menu_available(int power, int in_battle, int *enabled);
const char *pe_re_finesse_menu_text(unsigned table, unsigned index);
const char *pe_re_finesse_menu_tab(int action);
/* Turns the menu's entries in a committed queue into plain shots. 1 if it did (the act is the aimed shot); *dispatch: 1
 * when the queue had no plain shot before, so the host must set the shot going itself */
int pe_re_finesse_menu_commit(short *command, int count, int *dispatch);

#endif
