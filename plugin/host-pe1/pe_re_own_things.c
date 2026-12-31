/* See pe_re_own_things.h. */
#include "pe_re_own_things.h"

#include <string.h>

#include "pe1/aya.h"
#include "pe1/battle_modifiers.h"
#include "pe1/battle_runtime.h"
#include "pe1/battle_saved_state.h"
#include "pe1/inventory_slots.h"
#include "pe1/item_ids.h"
#include "pe1/game_state.h"
#include "pe1/weapon_list_output.h"
#include "pe_game.h"
#include "pe_gametext.h"
#include "pe_hooks.h"
#include "pe_mod_api.h"
#include "pe_re_pocket_pe1.h"
#include "pe_re_throw_pe1.h"
#include "pe_re_weapon_names.h"
#include "re_play_api.h"

int pe_re_weapon_item(const void *weapon);          /* pe_re_weapons.c */
int pe_re_weapon_native_slot(void);

/* g_FieldPadPressed, as Battle_HandleItemMenu reads it: take this target, open the item list */
#define STRIKE 0x200u
#define ITEMS 0x80u
#define GO 0x400u               /* the panel closes: with nothing picked in it, that is all */

enum { SLOTS = 50, RECORDS = 0x100, RECORDS_END = 0x180, NONE = -1 };   /* a bag slot: a plain item, 0x100 + a record, 0x200 + ammo */

static s16 s_kept[SLOTS];
static int s_away, s_refused, s_weapon, s_armor;

/* ---- what the other wears, and holds with no weapon ---- */
enum { ARMOR, HANDS, PIECES };
/* PE's plainest armour, which its own player starts in; and a club, which has no rounds to load */
static const unsigned k_base[PIECES] = {ITEM_N_VEST, ITEM_CLUB_1};
static struct {
    const char *name, *about;
    unsigned char text[2][48];
    int made, off;                                  /* its bag value, 0 none; she has taken it off herself */
} s_piece[PIECES];

static void piece_named(int k, const char *name, const char *about) {
    if (name == s_piece[k].name && about == s_piece[k].about) return;
    s_piece[k].name = name, s_piece[k].about = about;
    pe_text_from_ascii(s_piece[k].text[0], sizeof s_piece[k].text[0], name ? name : "");
    pe_text_from_ascii(s_piece[k].text[1], sizeof s_piece[k].text[1], about ? about : "");
}
void pe_re_own_things_armor(const char *name, const char *about) { piece_named(ARMOR, name, about); }
void pe_re_own_things_hands(const char *name, const char *about) { piece_named(HANDS, name, about); }

static s8 *piece_slot(int k) { return k == ARMOR ? &g_AyaSaveState.equipped_armor_slot : &g_AyaSaveState.equipped_weapon_slot; }
static ItemDataRecord *record_of(int k) { return &g_InventoryRuntime.equipment[s_piece[k].made - RECORDS]; }

static int bag_slot(int value) {
    for (int i = 0; i < SLOTS; i++) if (g_AyaInventoryItems[i] == value) return i;
    return NONE;
}

static void dress(void) {
    for (int k = 0; k < PIECES; k++) {
        if (!s_piece[k].name) continue;
        const int override = Inv_IsActiveListOverrideSelected();
        Inv_SelectActiveList(0);
        ItemDataRecord *record = Inv_FindSlotByIndex((int)k_base[k]);
        Inv_SelectActiveList(override);
        if (!record) continue;
        s_piece[k].made = RECORDS + (int)(record - g_InventoryRuntime.equipment);
        if (k == HANDS) {                           /* no strength and no reach */
            memset(record->baseStats, 0, sizeof record->baseStats);
            memset(record->bonusStats, 0, sizeof record->bonusStats);
        }
        if (!s_piece[k].off) *piece_slot(k) = (s8)bag_slot(s_piece[k].made);
    }
}

static void undress(void) {
    for (int k = 0; k < PIECES; k++) {
        if (!s_piece[k].made) continue;
        const int slot = bag_slot(s_piece[k].made);
        s_piece[k].off = slot != *piece_slot(k);
        if (slot != NONE) g_AyaInventoryItems[slot] = 0;
        memset(record_of(k), 0, sizeof(ItemDataRecord));
        s_piece[k].made = 0;
    }
}

int pe_re_own_things_made(int value) {
    for (int k = 0; k < PIECES; k++) if (value && s_piece[k].made == value) return 1;
    return 0;
}

int pe_re_own_things_is_hands(const void *record) { return s_piece[HANDS].made && record == record_of(HANDS); }

static int held(void) {
    const int slot = g_AyaSaveState.equipped_weapon_slot;
    return slot >= 0 && slot < SLOTS ? (u16)g_AyaInventoryItems[slot] : 0;
}
int pe_re_own_things_unarmed(void) { return s_piece[HANDS].made && held() == s_piece[HANDS].made; }

/* She aims at someone (the panel's modes 0 to 3 are blows, the others what an item or a power is for), and PE looks at the
 * buttons next (Battle_HandleItemMenu): the one that strikes has her throw at them, or, for one who doesn't, opens her items as the other does */
static int on_aim(void *ctx, void *user) {
    const PeHookTargetPreview *panel = ctx;
    (void)user;
    if (!panel || panel->phase || panel->mode > 3 || !pe_re_own_things_unarmed()) return 0;
    if (!(g_FieldPadPressed & STRIKE)) return 0;
    g_FieldPadPressed &= ~STRIKE;
    if (!pe_re_throw_can()) g_FieldPadPressed |= ITEMS;
    else if (pe_re_throw_at(panel->object)) g_FieldPadPressed |= GO;
    return 0;
}

/* Her hand is empty in a fight too: what PE has set up in it isn't drawn. PE sets it up anew, drawn, for the next weapon */
static int on_battle(void *ctx, void *user) {
    static int hidden;
    (void)ctx, (void)user;
    const int empty = pe_re_own_things_unarmed();
    if (empty || hidden) g_GameState.scene_object.variant_visible = !empty;
    hidden = empty;
    return 0;
}

static int name_piece(void *ctx, void *user) {
    PeHookTextLookup *lookup = ctx;
    (void)user;
    if (!lookup || !lookup->text || (lookup->table != 8 && lookup->table != 12)) return 0;
    for (int k = 0; k < PIECES; k++) {
        if (!s_piece[k].made || lookup->index != k_base[k] - 1) continue;
        const void *named = pe_re_record_named(lookup);
        if (lookup->table == 8 && named && named != record_of(k)) return 0;     /* the player's, in the item box */
        const unsigned char *text = s_piece[k].text[lookup->table == 12];
        if (text[0] != 0xFF) *lookup->text = (void *)text;
    }
    return 0;
}

/* They aren't thrown away, stored or worked on: they are not there after her */
static int guard_pieces(void *ctx, void *user) {
    const PeHookEquipmentGuard *guard = ctx;
    (void)user;
    if (!guard) return 0;
    if (guard->kind == 0) return pe_re_own_things_made(guard->value);
    for (int k = 0; k < PIECES; k++) if (guard->kind == 1 && s_piece[k].made && guard->record == record_of(k)) return 1;
    return 0;
}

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
    dress();
    BattleCmd_LoadWeaponModifiers();                /* counts what is worn again, for all its name */
    if (pe_re_own_things_unarmed()) Inv_BuildWeaponList(0, &g_SavedBattleStateTail.weapon);
}

static void give(void) {
    s16 found[SLOTS];
    undress();
    s_away = 0;
    memcpy(found, g_AyaInventoryItems, sizeof found);
    for (int i = 0; i < SLOTS; i++) if (s_kept[i]) g_AyaInventoryItems[i] = s_kept[i];      /* each in its own place */
    for (int i = 0; i < SLOTS; i++) {               /* what has come into one meanwhile goes to the next free place */
        if (!s_kept[i] || !found[i]) continue;
        int j = 0;
        while (j < SLOTS && g_AyaInventoryItems[j]) j++;
        if (j == SLOTS) break;                      /* never: the two together are fewer than PE's fifty */
        g_AyaInventoryItems[j] = found[i];
    }
    g_AyaSaveState.equipped_armor_slot = (s8)s_armor;
    const int slot = s_weapon != NONE ? s_weapon : pe_re_weapon_native_slot();     /* she held one of the game's: it isn't there now */
    if (slot != NONE) g_AyaSaveState.equipped_weapon_slot = (s8)slot;
    BattleCmd_LoadWeaponModifiers();                /* counts what is worn again, for all its name */
    Inv_BuildWeaponList(0, &g_SavedBattleStateTail.weapon);
}

void pe_re_own_things_play(int on) {
    if (!on) s_refused = 0;
    if (on && !s_away && !s_refused) {
        for (int k = 0; k < PIECES; k++) s_piece[k].off = 0;
        take();
        pe_mod_log("pe_re_play", "bag: the player's own things put away");
    } else if (!on && s_away) {
        pe_re_own_things_leave(0);
    }
}

void pe_re_own_things_check(void) {
    if (!s_away) return;
    const int value = held();
    if (pe_re_own_things_unarmed()) return;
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
    for (int k = 0; k < PIECES; k++) s_piece[k].made = 0;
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
    pe_hook_add(PE_HOOK_TEXT_LOOKUP, name_piece, NULL, PE_PRIORITY_LATE, "pe_re_play");
    pe_hook_add(PE_HOOK_EQUIPMENT_GUARD, guard_pieces, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_hook_add(PE_HOOK_BATTLE_UPDATE, on_battle, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_hook_add(PE_HOOK_TARGET_PREVIEW, on_aim, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
}
