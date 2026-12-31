/* The player's own things while somebody else is played with only hers (host-pe1/pe_re_own_things.c): out of the bag and
 * back where they were, in the bag for every save, and never away when that would leave her without a weapon. */
#undef NDEBUG
#include <assert.h>
#include <string.h>

#include "pe1/aya.h"
#include "pe1/battle_modifiers.h"
#include "pe1/battle_runtime.h"
#include "pe1/battle_saved_state.h"
#include "pe1/inventory_slots.h"
#include "pe1/item_ids.h"
#include "pe1/save_blob.h"
#include "pe1/weapon_list_output.h"
#include "pe_game.h"
#include "pe_hooks.h"
#include "pe_mod_api.h"
#include "pe_re_own_things.h"
#include "pe_re_pocket_pe1.h"
#include "pe_re_weapon_names.h"
#include "re_host.h"

const ReHost *re_host(void) { return 0; }
SaveRuntimeState g_SaveRuntimeState;
BattleStateTail g_SavedBattleStateTail;
void BattleCmd_LoadWeaponModifiers(void) {}
#include "pe1/game_state.h"
Pe1GameState g_GameState;
unsigned int g_FieldPadPressed;
static int (*s_fight)(void *, void *);
static int s_throws, s_hits;                     /* pe_re_throw_pe1.h: she can throw; at this one */
int pe_re_throw_can(void) { return s_throws; }
int pe_re_throw_at(const void *object) { (void)object; return s_hits; }
void Inv_BuildWeaponList(int slot, WeaponListOutput *out) { (void)slot, (void)out; }
void pe_mod_log(const char *mod, const char *fmt, ...) { (void)mod, (void)fmt; }

static struct { PeHookFn fn; int priority; } s_hook[4];
static PeHookFn s_name, s_guard, s_aim;
static int s_hooks;
int pe_hook_add(int id, PeHookFn fn, void *user, int priority, const char *mod) {
    (void)user, (void)mod;
    if (id == PE_HOOK_TEXT_LOOKUP) return s_name = fn, 0;
    if (id == PE_HOOK_TARGET_PREVIEW) return s_aim = fn, 0;
    if (id == PE_HOOK_BATTLE_UPDATE) return s_fight = fn, 0;
    if (id == PE_HOOK_EQUIPMENT_GUARD) return s_guard = fn, 0;
    assert(id == PE_HOOK_SAVE_INVENTORY);
    s_hook[s_hooks].fn = fn, s_hook[s_hooks++].priority = priority;
    return 0;
}

int Inv_IsActiveListOverrideSelected(void) { return 0; }
void Inv_SelectActiveList(int list) { (void)list; }
static const void *s_named;
const void *pe_re_record_named(const PeHookTextLookup *lookup) { (void)lookup; return s_named; }

enum { MEDICINE = 5, GUN = 0x100, VEST = 0x101, CLUB = 0x102, HERS = 0x110, SLIP = 0x120, HANDS = 0x121, HERB = 0x111, ROUNDS = 0x200 };
static int s_herb = 1;
int pe_re_weapon_item(const void *weapon) { return weapon == &g_InventoryRuntime.equipment[HERS - 0x100] ? 3 : 0; }
int pe_re_pocket_holds(int value) { return value == HERB && s_herb; }

#define BAG g_AyaInventoryItems
#define ARMED g_AyaSaveState.equipped_weapon_slot
#define WORN g_AyaSaveState.equipped_armor_slot

ItemDataRecord *Inv_FindSlotByIndex(int id) {
    const int value = id == ITEM_CLUB_1 ? HANDS : SLIP;
    ItemDataRecord *r = &g_InventoryRuntime.equipment[value - 0x100];
    assert((id == ITEM_N_VEST || id == ITEM_CLUB_1) && !r->iconId);
    int i = 0;
    while (BAG[i]) i++;
    BAG[i] = (s16)value, r->iconId = 1, r->kind = value == SLIP ? 9 : 8, r->baseStats[0] = r->baseStats[1] = 20;
    return r;
}
static int find(int value) { for (int i = 0; i < 50; i++) if (BAG[i] == value) return i; return -1; }
int pe_re_weapon_native_slot(void) { return find(GUN); }
static void mount(void) { int i = 0; while (BAG[i]) i++; BAG[i] = HERS, ARMED = (s8)i; }      /* pe_re_weapons.c's */
static void unmount(void) { const int i = find(HERS); if (i >= 0) BAG[i] = 0; }
static void save(int phase) {                                    /* the game's own gear off or on, between the two */
    for (int k = 0; k < s_hooks; k++) if (s_hook[k].priority < PE_PRIORITY_NORMAL) s_hook[k].fn(&phase, 0);
    if (phase) mount(); else unmount();
    for (int k = 0; k < s_hooks; k++) if (s_hook[k].priority > PE_PRIORITY_NORMAL) s_hook[k].fn(&phase, 0);
}
static void start(void) {
    memset(BAG, 0, 50 * sizeof *BAG);
    BAG[0] = GUN, BAG[1] = VEST, BAG[2] = MEDICINE, BAG[4] = CLUB, BAG[5] = ROUNDS;
    ARMED = 4, WORN = 1;
}
static void all_back(void) {
    assert(BAG[0] == GUN && BAG[1] == VEST && BAG[2] == MEDICINE && !BAG[3] && BAG[4] == CLUB && BAG[5] == ROUNDS && ARMED == 4 && WORN == 1);
}

int main(void) {
    pe_re_own_things_hooks();
    assert(s_hooks == 2 && PE_PRIORITY_EARLY < PE_PRIORITY_NORMAL && PE_PRIORITY_NORMAL < PE_PRIORITY_LATE);
    start();
    pe_re_own_things_play(0), pe_re_own_things_check();
    all_back();

    /* hers alone, whatever Aya's bag was full of; the ammo isn't touched, nor the game's items */
    pe_re_own_things_play(1), mount(), pe_re_own_things_check();
    assert(pe_re_own_things_away() && find(GUN) < 0 && find(VEST) < 0 && find(CLUB) < 0 && find(MEDICINE) < 0);
    assert(find(HERS) == ARMED && BAG[5] == ROUNDS && WORN == -1);
    BAG[7] = HERB;
    pe_re_own_things_play(1), pe_re_own_things_check();
    assert(BAG[7] == HERB && find(HERS) == ARMED);
    BAG[7] = 0;

    /* a save meanwhile has Aya's bag as it was; the fight's bag comes back after it */
    save(0);
    all_back();
    save(1);
    assert(pe_re_own_things_away() && find(GUN) < 0 && find(HERS) == ARMED && WORN == -1);

    /* Aya again; hers go back to their own places, and what has come into one goes to the next */
    BAG[1] = MEDICINE + 1;
    unmount(), pe_re_own_things_leave(0);
    assert(!pe_re_own_things_away() && BAG[0] == GUN && BAG[1] == VEST && BAG[3] == MEDICINE + 1 && BAG[4] == CLUB && ARMED == 4 && WORN == 1);

    /* a load brings its own bag */
    start(), pe_re_own_things_play(1), start(), pe_re_own_things_leave(1);
    all_back();
    save(0), save(1);
    unmount(), ARMED = 4;
    all_back();

    /* no gun of hers to be had: Aya's are kept, and it isn't tried again every frame */
    start(), pe_re_own_things_play(1), pe_re_own_things_check();
    all_back();
    pe_re_own_things_play(1);
    all_back();
    pe_re_own_things_play(0), pe_re_own_things_play(1);
    assert(pe_re_own_things_away() && find(SLIP) < 0);
    pe_re_own_things_play(0);
    all_back();

    /* what she wears: on her at once, by its own name, not to be thrown away, and gone with her */
    static const char k_name[] = "Slip", k_about[] = "Thin";
    pe_re_own_things_armor(k_name, k_about), pe_re_own_things_play(1), mount(), pe_re_own_things_check();
    assert(find(SLIP) >= 0 && WORN == find(SLIP) && ARMED == find(HERS));
    static char theirs[] = "x";
    void *text = theirs;
    PeHookTextLookup name = {8, ITEM_N_VEST - 1, &text, 0}, about = {12, ITEM_N_VEST - 1, &text, 0}, other = {8, ITEM_N_VEST, &text, 0};
    s_name(&other, 0);
    s_named = &g_InventoryRuntime.equipment[VEST - 0x100], s_name(&name, 0);        /* Aya's own, in the item box */
    assert(text == theirs);
    s_named = &g_InventoryRuntime.equipment[SLIP - 0x100], s_name(&name, 0);
    assert(text != theirs);
    void *const first = text;
    s_named = 0, s_name(&about, 0);
    assert(text != first && text != theirs);
    PeHookEquipmentGuard mine = {.value = SLIP}, aya = {.value = VEST};
    assert(s_guard(&mine, 0) && !s_guard(&aya, 0));

    /* not in a save, and worn or not after it as before */
    save(0);
    all_back();
    assert(!g_InventoryRuntime.equipment[SLIP - 0x100].iconId);
    save(1);
    assert(WORN == find(SLIP) && WORN >= 0);
    WORN = -1, save(0), save(1);
    assert(find(SLIP) >= 0 && WORN == -1);
    unmount(), pe_re_own_things_play(0);
    all_back();
    assert(!g_InventoryRuntime.equipment[SLIP - 0x100].iconId && !s_guard(&mine, 0));
    pe_re_own_things_play(1);
    assert(WORN == find(SLIP));                                 /* the next time she has it on */
    pe_re_own_things_play(0);

    /* Aya held one of the game's guns, whose place is empty by then: she is left with her own, in a save too */
    start(), ARMED = 9, mount(), unmount();
    pe_re_own_things_play(1), mount(), pe_re_own_things_check();
    unmount();                                                  /* as a save begins */
    { int phase = 0; for (int k = 0; k < s_hooks; k++) if (s_hook[k].priority > PE_PRIORITY_NORMAL) s_hook[k].fn(&phase, 0); }
    assert(ARMED == find(GUN));
    pe_re_own_things_leave(1);

    /* one with no weapon: something in its place that has no strength and no reach, and can't strike */
    static const char k_hands[] = "Face", k_line[] = "All";
    start(), pe_re_own_things_hands(k_hands, k_line);
    assert(!pe_re_own_things_unarmed());
    pe_re_own_things_play(1), pe_re_own_things_check();
    const ItemDataRecord *hands = &g_InventoryRuntime.equipment[HANDS - 0x100];
    assert(pe_re_own_things_away() && ARMED == find(HANDS) && pe_re_own_things_unarmed() && !hands->baseStats[0] && !hands->baseStats[1]);
    assert(pe_re_own_things_is_hands(hands) && !pe_re_own_things_is_hands(&g_InventoryRuntime.equipment[SLIP - 0x100]));
    assert(pe_re_own_things_made(HANDS) && pe_re_own_things_made(SLIP) && !pe_re_own_things_made(GUN) && !pe_re_own_things_made(0));
    PeHookTargetPreview blow = {.mode = 3}, drawn = {.mode = 3, .phase = 1}, item = {.mode = 6};
    g_FieldPadPressed = 0x200, s_aim(&item, 0), s_aim(&drawn, 0);
    assert(g_FieldPadPressed == 0x200);                         /* an item's target is taken as ever */
    s_aim(&blow, 0);
    assert(g_FieldPadPressed == 0x80);                          /* a blow's isn't: her items open */
    g_FieldPadPressed = 0x400, s_aim(&blow, 0);
    assert(g_FieldPadPressed == 0x400);
    g_GameState.scene_object.variant_visible = 1, s_fight(0, 0);
    assert(!g_GameState.scene_object.variant_visible);          /* and nothing is in her hand */
    s_throws = 1, s_hits = 1, g_FieldPadPressed = 0x200, s_aim(&blow, 0);
    assert(g_FieldPadPressed == 0x400);                         /* one who throws: the panel closes, and she does */
    s_hits = 0, g_FieldPadPressed = 0x200, s_aim(&blow, 0);
    assert(g_FieldPadPressed == 0);                             /* at one that is down: nothing */
    s_throws = 0;
    mine.value = HANDS;
    assert(s_guard(&mine, 0));
    pe_re_own_things_play(0);
    all_back();
    assert(!hands->iconId && !pe_re_own_things_unarmed() && !pe_re_own_things_is_hands(hands));
    g_FieldPadPressed = 0x200, s_aim(&blow, 0);
    assert(g_FieldPadPressed == 0x200);                         /* Aya strikes */
    s_fight(0, 0);
    assert(g_GameState.scene_object.variant_visible == 1);      /* with what she holds */
    return 0;
}
