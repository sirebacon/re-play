/* The points bought for an RE2 gun stay with it (host-pe1/pe_re_weapons.c), on a made-up PE bag: through a part, the
 * item box, RE-Play stopped and gone on with, and a save loaded into a new bag. PE's copy of the gun is wiped at each. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "pe_game.h"
#include "pe_mod_host.h"
#include "pe1/aya.h"
#include "pe1/battle_modifiers.h"
#include "pe1/battle_saved_state.h"
#include "pe1/inventory.h"
#include "pe1/item_ids.h"
#include "pe1/inventory_queries.h"
#include "pe1/inventory_slots.h"
#include "pe1/save_blob.h"
#include "pe1/weapon_list_output.h"
#include "pe_re_gear.h"
#include "pe_re_melee.h"
#include "pe_re_plus.h"
#include "pe_re_stage.h"
#include "pe_re_weapon_names.h"
#include "re_host.h"
#include "pe1/textbox.h"

void pe_re_weapon_loadout(const char *game, PeReProgress *state);
void pe_re_weapon_unload(int inventory_replaced);
int pe_re_weapon_store(const char *game, uint16_t item, char *say, size_t n);
int pe_re_weapon_withdraw(const char *game, uint16_t item, char *say, size_t n);
int pe_re_weapon_upgrade(const char *game, uint16_t from, uint16_t to, char *say, size_t n);

enum { PLAIN = 0x02, CUSTOM = 0x04, OWN = 0x100 };

/* ---- PE, as far as this needs it ---- */
SaveRuntimeState g_SaveRuntimeState;
BattleStateTail g_SavedBattleStateTail;
InventoryItemWorkspace g_InventoryItemWorkspace;
int g_InvExtraSlotCount;
s32 g_InvSlotLimit = 20;
s16 *g_InvItemPtr;
const TextboxGlyphSpacing *g_TextboxGlyphWidths;
unsigned g_TextboxGlyphCount;
struct FieldActor *g_PlayerEntity;
int pe_re_own_things_away(void) { return 0; }
int pe_re_own_things_made(int value) { (void)value; return 0; }
int pe_re_own_things_unarmed(void) { return 0; }
void pe_toast(const char *text) { (void)text; }
void pe_mod_crash_note(const char *mod, const char *text) { (void)mod, (void)text; }
int pe_event_id(const char *name) { (void)name; return -1; }
int pe_event_emit(int id, void *ctx) { (void)id, (void)ctx; return 0; }
int pe_service_publish(const char *name, int version, const void *api, const char *mod) { (void)name, (void)version, (void)api, (void)mod; return 0; }
const void *pe_re_named_record(void) { return NULL; }
const void *pe_re_record_named(const struct PeHookTextLookup *lookup) { (void)lookup; return NULL; }
static ItemDataRecord s_base;
ItemDataRecord *pe_base_item(unsigned id) {
    memset(&s_base, 0, sizeof s_base);
    s_base.iconId = 1, s_base.itemId = (u8)id, s_base.kind = id == ITEM_CLUB_3 ? 8 : 1;
    s_base.baseStats[0] = 17, s_base.baseStats[1] = 53, s_base.baseStats[2] = 8, s_base.bonusStats[2] = 1;
    return &s_base;
}
ItemDataRecord *Inv_FindSlotByIndex(int id) {
    for (int i = 1; i < 20; i++) {
        ItemDataRecord *r = &g_InventoryRuntime.equipment[i];
        if (r->iconId) continue;
        *r = *pe_base_item(id);
        for (int k = 0; k < 50; k++) if (!g_AyaInventoryItems[k]) { g_AyaInventoryItems[k] = (s16)(OWN + i); return r; }
    }
    return NULL;
}
int Inv_GetAyaSlotLimit(void) { return 20; }
void Inv_RecalcSlotStats(void) {}
void Inv_BuildWeaponList(int unused, WeaponListOutput *out) { (void)unused, (void)out; }
void Inv_SelectActiveList(int on) { (void)on; }
int Inv_IsActiveListOverrideSelected(void) { return 0; }
void BattleCmd_LoadWeaponModifiers(void) {}
ItemDataRecord *Inv_EquippedWeaponRecord(void) { return NULL; }
int pe_hook_add(int id, PeHookFn fn, void *user, int priority, const char *mod) {
    (void)id, (void)fn, (void)user, (void)priority, (void)mod;
    return 0;
}
void pe_mod_log(const char *mod, const char *fmt, ...) { (void)mod, (void)fmt; }
const void *pe_service_get(const char *name, int version) { (void)name, (void)version; return NULL; }
int pe_re_ammo_pickup(const char *game, uint16_t item, unsigned count) { (void)game, (void)item, (void)count; return 1; }

static ItemDataRecord *only(int kind) {
    ItemDataRecord *found = NULL;
    for (int i = 1; i < 20; i++)
        if (g_InventoryRuntime.equipment[i].iconId && g_InventoryRuntime.equipment[i].kind == kind) assert(!found), found = &g_InventoryRuntime.equipment[i];
    return found;
}
static ItemDataRecord *gun(void) { return only(1); }
static ItemDataRecord *baton(void) { return only(8); }
static void bought(int attack, int bullets) {
    assert(gun() && gun()->bonusStats[0] == attack && !gun()->bonusStats[1] && gun()->bonusStats[2] == 1 + bullets);
}
static void own_gun(void) {
    memset(&g_InventoryRuntime, 0, sizeof g_InventoryRuntime);
    memset(g_AyaInventoryItems, 0, sizeof g_AyaInventoryItems);
    g_InventoryRuntime.equipment[0] = *pe_base_item(0x44);   /* Aya's own pistol */
    g_AyaInventoryItems[0] = OWN, g_AyaSaveState.equipped_weapon_slot = 0;
}

int main(void) {
    static PeReProgress p, loaded;
    char say[120];
    own_gun();
    p.weapons[0] = (PeReOwnedWeapon){PLAIN, 6, 0x14, 0};
    pe_re_weapon_loadout("re2", &p);
    bought(0, 0);
    assert(gun()->ammo == 6);

    /* she buys: twelve points of Attack, three rounds */
    gun()->bonusStats[0] += 12, gun()->bonusStats[2] += 3;
    pe_re_weapon_loadout("re2", &p);                          /* the next frame */
    assert(p.weapons[0].plus[0] == 12 && p.weapons[0].plus[2] == 3);
    bought(12, 3);                                            /* counted once, however many frames */

    /* the baton's too */
    assert(baton() && baton()->bonusStats[0] == 0);
    baton()->bonusStats[0] = 9;

    /* the item box and back, and one bought just before */
    gun()->bonusStats[0]++;
    assert(pe_re_weapon_store("re2", PLAIN, say, sizeof say) && !gun());
    pe_re_weapon_loadout("re2", &p);
    assert(!gun() && p.weapons[0].plus[0] == 13);
    assert(pe_re_weapon_withdraw("re2", PLAIN, say, sizeof say));
    bought(13, 3);

    /* the gun part: the made gun has them too, and comes with its bought rounds loaded */
    assert(pe_re_weapon_upgrade("re2", PLAIN, CUSTOM, say, sizeof say) && p.weapons[0].item == CUSTOM);
    bought(13, 3);
    assert(gun()->ammo == gun()->baseStats[2] + gun()->bonusStats[2]);

    /* saved, and loaded into a bag of its own */
    uint8_t bytes[PE_RE_PLUS_SIZE];
    pe_re_plus_encode(&p, bytes);
    loaded.weapons[0] = (PeReOwnedWeapon){CUSTOM, 4, 0x14, 0};
    pe_re_plus_decode(bytes, &loaded);

    /* stopped, and gone on with */
    pe_re_weapon_unload(0);
    assert(!gun() && !baton());
    pe_re_weapon_loadout("re2", &p);
    bought(13, 3);
    assert(baton()->bonusStats[0] == 9 && baton()->bonusStats[2] == 1);

    pe_re_weapon_unload(1);
    own_gun();
    pe_re_weapon_loadout("re2", &loaded);
    bought(13, 3);
    assert(gun()->ammo == 4 && baton()->bonusStats[0] == 9);

    /* points taken back are gone; another gun has none of them */
    gun()->bonusStats[0] = 0, gun()->bonusStats[2] = 1;
    pe_re_weapon_loadout("re2", &loaded);
    assert(!loaded.weapons[0].plus[0] && !loaded.weapons[0].plus[2]);
    /* a club she brought from PE is the melee slot's: its points are its own, not a baton's */
    static PeReProgress other;
    pe_re_weapon_unload(1);
    own_gun();
    g_InventoryRuntime.equipment[1] = *pe_base_item(ITEM_CLUB_3);
    g_InventoryRuntime.equipment[1].itemId = ITEM_CLUB_3 - 1, g_InventoryRuntime.equipment[1].bonusStats[0] = 4;
    g_AyaInventoryItems[1] = OWN + 1;
    pe_re_weapon_loadout("re2", &other);
    assert(baton()->bonusStats[0] == 4 && !other.melee_plus[0]);
    puts("weapon points: ok");
    return 0;
}
