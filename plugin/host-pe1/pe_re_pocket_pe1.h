#ifndef PE_RE_POCKET_PE1_H
#define PE_RE_POCKET_PE1_H
/* Mirror an imported game's pocket items (herbs, sprays, ink ribbons, keys, puzzle items)
 * directly inside Aya's native PE1 bag with their source-game names, Use, Combine, and Discard
 * actions, while keeping PE1's Key Item Pocket disabled for authentic RE2 inventory management. */

struct PeReProgress;

void pe_re_pocket_hooks(void);
void pe_re_pocket_loadout(const char *game, struct PeReProgress *progress);
void pe_re_pocket_unload(int inventory_replaced);
void pe_re_pocket_sync_now(void);
int  pe_re_pocket_free_bag_slots(void);
int  pe_re_pocket_holds(int value);            /* 1: this bag value is one of the game's items or its ammo */
int  pe_re_pocket_all_in_bag(void);            /* ReHost.items_in_bag: 0 while one found no room in it */

#endif
