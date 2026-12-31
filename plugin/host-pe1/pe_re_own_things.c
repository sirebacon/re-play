/* See pe_re_own_things.h. */
#include "pe_re_own_things.h"

#include <string.h>

#include "pe1/aya.h"
#include "pe1/battle_modifiers.h"
#include "pe1/battle_saved_state.h"
#include "pe1/inventory_slots.h"
#include "pe1/weapon_list_output.h"
#include "pe_game.h"
#include "pe_hooks.h"
#include "pe_mod_api.h"
#include "pe_re_pocket_pe1.h"
#include "re_play_api.h"

int pe_re_weapon_item(const void *weapon);          /* pe_re_weapons.c */

enum { SLOTS = 50, RECORDS = 0x100, RECORDS_END = 0x180, NONE = -1 };   /* a bag slot: a plain item, 0x100 + a record, 0x200 + ammo */

static s16 s_kept[SLOTS];
static int s_away, s_refused, s_weapon, s_armor;

/* What is the player's own at `slot`: not the game's guns and items on PE's records, nor the ammo. */
static int hers(int slot) {
    const int value = (u16)g_AyaInventoryItems[slot];
    if (!value || value >= RECORDS_END) return 0;
    return value < RECORDS || (!pe_re_weapon_item(&g_InventoryRuntime.equipment[value - RECORDS]) && !pe_re_pocket_holds(value));
}

static void take(void) {
    s_weapon = g_AyaSaveState.equipped_weapon_slot, s_armor = g_AyaSaveState.equipped_armor_slot;
    if (s_weapon < 0 || s_weapon >= SLOTS || !hers(s_weapon)) s_weapon = NONE;      /* one of the game's: its own code sees to it */
    memset(s_kept, 0, sizeof s_kept);
    for (int i = 0; i < SLOTS; i++) if (hers(i)) s_kept[i] = g_AyaInventoryItems[i], g_AyaInventoryItems[i] = 0;
    g_AyaSaveState.equipped_armor_slot = NONE;
    s_away = 1;
    BattleCmd_LoadWeaponModifiers();                /* counts what is worn again, for all its name */
}

static void give(void) {
    s16 found[SLOTS];
    int equipped = g_AyaSaveState.equipped_weapon_slot;
    s_away = 0;
    memcpy(found, g_AyaInventoryItems, sizeof found);
    for (int i = 0; i < SLOTS; i++) if (s_kept[i]) g_AyaInventoryItems[i] = s_kept[i];      /* each in its own place */
    for (int i = 0; i < SLOTS; i++) {               /* what has come into one meanwhile goes to the next free place */
        if (!s_kept[i] || !found[i]) continue;
        int j = 0;
        while (j < SLOTS && g_AyaInventoryItems[j]) j++;
        if (j == SLOTS) break;                      /* never: the two together are fewer than PE's fifty */
        g_AyaInventoryItems[j] = found[i];
        if (g_AyaSaveState.equipped_weapon_slot == i) equipped = j;
    }
    g_AyaSaveState.equipped_armor_slot = (s8)s_armor;
    g_AyaSaveState.equipped_weapon_slot = (s8)(s_weapon != NONE ? s_weapon : equipped);
    BattleCmd_LoadWeaponModifiers();                /* counts what is worn again, for all its name */
    Inv_BuildWeaponList(0, &g_SavedBattleStateTail.weapon);
}

void pe_re_own_things_play(int on) {
    if (!on) s_refused = 0;
    if (on && !s_away && !s_refused) {
        take();
        pe_mod_log("pe_re_play", "bag: the player's own things put away");
    } else if (!on && s_away) {
        pe_re_own_things_leave(0);
    }
}

void pe_re_own_things_check(void) {
    if (!s_away) return;
    const int slot = g_AyaSaveState.equipped_weapon_slot, value = slot >= 0 && slot < SLOTS ? (u16)g_AyaInventoryItems[slot] : 0;
    if (value >= RECORDS && value < RECORDS_END && pe_re_weapon_item(&g_InventoryRuntime.equipment[value - RECORDS])) return;
    s_refused = 1;
    pe_re_own_things_leave(0);
}

void pe_re_own_things_leave(int replaced) {
    if (s_away && !replaced) {
        give();
        pe_mod_log("pe_re_play", "bag: the player's own things back");
    }
    s_away = 0;
}

int pe_re_own_things_away(void) { return s_away; }

/* Around the writing of a save, outside what takes the game's own gear off and puts it on again */
static int s_saving;
static int before_save(void *ctx, void *user) {
    (void)user;
    if (*(const int *)ctx || !s_away) return 0;
    give();
    s_saving = 1;
    return 0;
}
static int after_save(void *ctx, void *user) {
    (void)user;
    if (!*(const int *)ctx || !s_saving) return 0;
    s_saving = 0;
    take();
    return 0;
}

void pe_re_own_things_hooks(void) {
    pe_hook_add(PE_HOOK_SAVE_INVENTORY, before_save, NULL, PE_PRIORITY_LATE, "pe_re_play");
    pe_hook_add(PE_HOOK_SAVE_INVENTORY, after_save, NULL, PE_PRIORITY_EARLY, "pe_re_play");
}
