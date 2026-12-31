/* RE2's items in Aya's PE bag (host-pe1/pe_re_pocket_pe1.c, pe_re_ammo.c) on a made-up bag: a herb used in a fight is
 * used up once, given back when the turn is undone, and its record may go to something else before the field is back;
 * discarding, combining and saving; and ammo out of the item box, as much as fits. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "ammo_types_api.h"
#include "pe_game.h"
#include "pe_gametext.h"
#include "pe_hooks.h"
#include "pe_mod_api.h"
#include "pe_mod_host.h"
#include "pe1/aya.h"
#include "pe1/inventory.h"
#include "pe1/inventory_queries.h"
#include "pe1/inventory_slots.h"
#include "pe1/item_ids.h"
#include "pe1/menu_widget.h"
#include "pe1/save_blob.h"
#include "pe_re_item_rules.h"
#include "pe_re_pocket_pe1.h"
#include "pe_re_ammo_types.h"
#include "pe_re_row_fit.h"
#include "pe1/textbox.h"
#include "pe_re_rules.h"
#include "pe_re_stage.h"
#include "pe_re_tuning.h"
#include "re_host.h"
#include "pe_re_weapon_names.h"
#include "pe_re_bag_room.h"
#include "pe_re_game_re2.h"
#include "pe_re_inv.h"
#include "pe_re_scd.h"

enum { GREEN = 0x26, RED = 0x27, BLUE = 0x28, SPRAY = 0x23, MIXED_GR = 0x2A, HANDGUN_AMMO = 0x14, FLAME = 0x19, SLOTS = 10 };

/* ---- PE, as far as this needs it ---- */
SaveRuntimeState g_SaveRuntimeState;
InventoryItemWorkspace g_InventoryItemWorkspace;
s16 *g_InvItemPtr;
s32 g_InvSlotLimit = 10;
/* a made-up font: capitals 9 wide, small letters 6, i and l 4, digits 6, the space 14 */
static TextboxGlyphSpacing s_font[78];
const TextboxGlyphSpacing *g_TextboxGlyphWidths = s_font;
unsigned g_TextboxGlyphCount = 78;
static void font(void) {
    for (int i = 0; i < 78; i++) s_font[i].left = 1, s_font[i].right = i < 10 ? 7 : i == 0x0F ? 15 : i < 0x2A ? 10 : 7;
    s_font[pe_glyph('i')].right = s_font[pe_glyph('l')].right = 5;
}
static int s_fight, s_types = 1, s_cap_calls;
static int s_rounds[16];
static struct { int id; PeHookFn fn; } s_hook[16];
static int s_hooks;

int g_InvExtraSlotCount;                        /* what RE-Play adds: pe_re_bag_room.c */
int Inv_GetAyaSlotLimit(void) { return SLOTS + g_InvExtraSlotCount; }
ItemDataRecord *Inv_EquippedWeaponRecord(void) { return NULL; }
void Menu_PlayCancelSound(void) {}
void Menu_PlayConfirmSound(void) {}
static char s_toast[128];
void pe_toast(const char *text) { snprintf(s_toast, sizeof s_toast, "%s", text); }
void pe_mod_log(const char *mod, const char *fmt, ...) { (void)mod, (void)fmt; }
int pe_in_battle(void) { return s_fight; }
int pe_save_loaded(void) { return 1; }
int pe_hook_add(int id, PeHookFn fn, void *user, int priority, const char *mod) {
    (void)user, (void)priority, (void)mod;
    s_hook[s_hooks].id = id, s_hook[s_hooks++].fn = fn;
    return 0;
}
static int raise(int id, void *ctx) {
    int r = 0;
    for (int i = 0; i < s_hooks; i++) if (s_hook[i].id == id) r |= s_hook[i].fn(ctx, NULL);
    return r;
}
const void *pe_re_named_record(void) { return NULL; }
static const char *s_long;
int pe_re_play_item_name(const char *game, uint16_t item, char *out, size_t n) {
    (void)game;
    if (s_long) snprintf(out, n, "%s", s_long);
    else snprintf(out, n, "I%02X", item);
    return 0;
}
static uint16_t s_card[3];                                   /* what the card shows: an item, or two and what they make */
void pe_re_ui_pe1_item_preview(const char *game, uint16_t item, const char *label) { (void)game, (void)label, s_card[0] = item, s_card[1] = s_card[2] = 0; }
void pe_re_ui_pe1_recipe_preview(const char *game, uint16_t a, uint16_t b, uint16_t made) { (void)game, s_card[0] = a, s_card[1] = b, s_card[2] = made; }
static int s_icon;
int pe_re_row_icon_draw(const char *game, uint16_t item) { assert(!strcmp(game, "re2")); s_icon = item; return 1; }
void pe_re_row_icon_forget(void) {}
static const void *s_gun;
/* what is said of an item, and the picture of it */
static uint16_t s_said_item, s_checked, s_looked;
static int s_look_up, s_look_held, s_look_can = 1;
int pe_re_play_check_words(const char *game, uint16_t item, char *out, size_t n) {
    (void)game;
    if (item != s_said_item) return -1;
    snprintf(out, n, "It says\nthis.");
    return 0;
}
void pe_re_play_check_done(const char *game, uint16_t item) { (void)game, s_checked = item; }
int pe_re_look_open(uint16_t item, const char *name, const char *text) {
    assert(name[0] && !strcmp(text, "It says\nthis."));
    if (s_look_can) s_looked = item, s_look_up = s_look_held = 1;
    return s_look_can;
}
int pe_re_look_up(void) { return s_look_up; }
int pe_re_look_held(void) { return s_look_held; }
static int s_heard;
void pe_re_look_heard(void) { s_heard++; }
void pe_re_look_close(void) { s_look_up = 0; }
static int s_gun_item = 0x07, s_fitted, s_waits, s_used, s_destroyed, s_dimmed;
int pe_re_play_fit_part(const char *game, uint16_t part, uint16_t weapon, char *say, size_t n) {
    (void)game, s_fitted = part * 0x100 + weapon;
    snprintf(say, n, "Made it.");
    return 1;
}
int pe_re_play_use_here(const char *game, uint16_t item, char *say, size_t n) {
    (void)game;
    if (item != s_waits) return 0;
    snprintf(say, n, "Used it.");
    return ++s_used, 1;
}
static int pe_popup(MenuWidgetNode *panel, unsigned int flags) { (void)panel, s_destroyed += (flags & 0x40) != 0; return 1; }   /* PE's own actions */
int pe_re_weapon_item(const void *weapon) { return weapon == s_gun && weapon ? s_gun_item : 0; }
int pe_re_weapon_load_round(const char *game, uint16_t item, char *say, size_t n) { (void)game, (void)item, (void)say, (void)n; return 0; }
const char *pe_re_weapon_ammo_type(const struct ItemDataRecord *weapon) { (void)weapon; return NULL; }

static int type_at(const char *id) {
    static const char *const k_ids[] = {"re2.handgun", "re2.flame"};
    for (int i = 0; i < 2; i++) if (!strcmp(id, k_ids[i])) return i;
    return 15;
}
static int rounds(const char *id) { return s_types ? s_rounds[type_at(id)] : -1; }
static int add(const char *id, int n) { s_cap_calls++; return s_types ? s_rounds[type_at(id)] += n, n : -1; }
static int take(const char *id, int n) { s_rounds[type_at(id)] -= n; return n; }
static const PeAmmoTypesApi s_api = {.struct_size = sizeof s_api, .rounds = rounds, .add = add, .take = take};
const void *pe_service_get(const char *name, int version) { (void)version; return strcmp(name, PE_AMMO_TYPES_SERVICE) ? NULL : &s_api; }

/* PE's own stack of the handgun's rounds (value 0x200), as pe_re_ammo_types.c keeps it */
static int s_own_row, s_crates;
static int crate(void) { for (int i = 0; i < SLOTS; i++) if (g_AyaInventoryItems[i] == 0x200) return 1; return 0; }
void pe_re_ammo_types_own_row(const char *id, int shown) {
    if (!s_crates || type_at(id)) return;
    s_own_row = shown;
    for (int i = 0; shown && i < SLOTS; i++) if (g_AyaInventoryItems[i] == 0x200) g_AyaInventoryItems[i] = 0;
    for (int i = 0; !shown && s_rounds[0] && !crate() && i < SLOTS; i++)
        if (!g_AyaInventoryItems[i]) { g_AyaInventoryItems[i] = 0x200; break; }
}

/* Aya's health, of 200 */
static int s_hp, s_poison;
static int recover(int pct, int cure, int in_battle, char *say, size_t n) {
    assert(in_battle == s_fight);
    snprintf(say, n, "recover %d %d", pct, cure);
    if (!(pct && s_hp < 200) && !(cure && s_poison)) return 0;
    s_hp += 2 * pct;
    if (s_hp > 200) s_hp = 200;
    if (cure) s_poison = 0;
    return 1;
}

static int s_ui_menu;
static int menu_active(void) { return s_ui_menu; }
static const ReHost s_host = {.struct_size = sizeof s_host, .player_recover = recover, .native_menu_active = menu_active};
const ReHost *re_host(void) { return &s_host; }

static PeReProgress p;

static int slot_of(int kind, int id) {
    for (int i = 0; i < SLOTS; i++) {
        const int v = g_AyaInventoryItems[i];
        if (v < 0x100 || v >= 0x180) continue;
        const ItemDataRecord *r = &g_InventoryRuntime.equipment[v - 0x100];
        if (r->kind == kind && (id < 0 || r->itemId == id)) return i;
    }
    return -1;
}
static int in_bag(void) {
    int n = 0;
    for (int i = 0; i < SLOTS; i++) n += g_AyaInventoryItems[i] != 0;
    return n;
}
/* Inv_RemoveActiveListItem, with the guard first as PE asks it */
static int pe_removes(int slot) {
    PeHookEquipmentGuard guard = {.kind = 0, .value = g_AyaInventoryItems[slot]};
    if (raise(PE_HOOK_EQUIPMENT_GUARD, &guard)) return 0;
    const int v = g_AyaInventoryItems[slot];
    g_AyaInventoryItems[slot] = 0;
    g_InventoryRuntime.equipment[v - 0x100].iconId = 0;
    return v;
}
static void start(void) {
    pe_re_pocket_unload(1);
    memset(&g_InventoryRuntime, 0, sizeof g_InventoryRuntime);
    memset(g_AyaInventoryItems, 0, sizeof g_AyaInventoryItems);
    memset(s_rounds, 0, sizeof s_rounds);
    memset(&p, 0, sizeof p);
    s_fight = 0, s_types = 1;
    g_InvItemPtr = g_AyaInventoryItems;
}
static void field(void) { s_fight = 0; pe_re_pocket_loadout("re2", &p); }

/* The turn comes: Battle_ApplyDamage with what the menu took out. What PE is left to do for it. */
static int turn(int value) { raise(PE_HOOK_ITEM_USE, &value); return value; }

static void used_in_a_fight(void) {
    start();
    pe_re_give(&p, GREEN, 1), pe_re_give(&p, SPRAY, 1), pe_re_give(&p, 0x38, 1), pe_re_give(&p, BLUE, 1);
    field();
    assert(in_bag() == 4);
    /* in a room PE may not take it: RE-Play's own Use and Discard do */
    assert(!pe_removes(slot_of(10, -1)) && in_bag() == 4);
    /* PE offers Use by the record's flags: a room, a fight */
    const ItemDataRecord *key = &g_InventoryRuntime.equipment[g_AyaInventoryItems[slot_of(11, -1)] - 0x100];
    const ItemDataRecord *herb = &g_InventoryRuntime.equipment[g_AyaInventoryItems[slot_of(10, ITEM_MEDICINE_1)] - 0x100];
    assert(key->flags == 1 && herb->flags == 3);
    s_fight = 1, s_hp = 60;
    assert(!pe_removes(slot_of(11, -1)));                    /* a key: never */
    int v = pe_removes(slot_of(10, ITEM_MEDICINE_1));
    assert(v && s_hp == 60 && p.held == 4);                  /* not until her turn */
    pe_re_pocket_sync_now();
    assert(p.held == 4);
    assert(turn(v) == 0 && s_hp == 110 && p.held == 3 && !pe_re_carries(&p, GREEN) && s_toast[0]);
    turn(v);
    assert(s_hp == 110);                                     /* once */
    v = pe_removes(slot_of(10, ITEM_FULL_RECOVER));          /* the spray */
    turn(v);
    assert(s_hp == 200 && p.held == 2 && p.run.recoveries == 1);
    v = pe_removes(slot_of(10, ITEM_CURE_P));                /* a Blue Herb and no poison: kept */
    turn(v);
    assert(p.held == 2 && in_bag() == 1);
    assert(turn(7) == 7);                                    /* PE's own medicine is PE's */
    field();
    assert(p.held == 2 && in_bag() == 2 && p.run.recoveries == 1);
    s_fight = 1, s_poison = 1;
    turn(pe_removes(slot_of(10, ITEM_CURE_P)));
    assert(!s_poison && p.held == 1);
    /* one used from the Battle Recovery box while the turn waited: nothing left to give */
    start();
    pe_re_give(&p, GREEN, 1);
    field();
    s_fight = 1, s_hp = 60;
    v = pe_removes(slot_of(10, -1));
    pe_re_lose(&p, GREEN, 1);
    turn(v);
    assert(s_hp == 60);
}

/* thrown away in a fight: gone, and no recovery for the ranking */
static void dropped_in_a_fight(void) {
    start();
    pe_re_give(&p, SPRAY, 1), pe_re_give(&p, GREEN, 1);
    field();
    s_fight = 1;
    assert(pe_removes(slot_of(10, ITEM_FULL_RECOVER)));
    field();
    assert(p.held == 1 && p.pocket[0].item == GREEN && !p.run.recoveries && in_bag() == 1);
}

/* PE looks a row's name up right after it says which row it draws; two rows of one PE item have two names */
static const char *row_name(int slot, unsigned index) {
    int dimmed = 1;
    void *text = "PE's";
    PeHookInventoryRow row = {NULL, slot, &dimmed};
    PeHookTextLookup lookup = {8, index, &text};
    raise(PE_HOOK_INVENTORY_ROW, &row);
    raise(PE_HOOK_TEXT_LOOKUP, &lookup);
    return text;
}
static int says(const char *text, const char *want) {
    unsigned char code[64];
    pe_text_from_ascii(code, sizeof code, want);
    for (unsigned i = 0; i < strlen(want); i++) if ((unsigned char)text[i] != code[i]) return 0;
    return (unsigned char)text[strlen(want)] == code[strlen(want)];
}
static void names(void) {
    start();
    g_AyaInventoryItems[0] = 7;                              /* PE's own Medicine */
    pe_re_give(&p, 0x38, 1), pe_re_give(&p, 0x39, 1);
    field();
    assert(!strcmp(row_name(0, 6), "PE's"));
    assert(says(row_name(1, ITEM_JUNK - 1), "I38") && says(row_name(2, ITEM_JUNK - 1), "I39"));
    /* the next Junk PE names isn't in a row: the count under the list */
    void *text = "PE's";
    PeHookTextLookup foot = {8, ITEM_JUNK - 1, &text};
    raise(PE_HOOK_TEXT_LOOKUP, &foot);
    assert(!strcmp(text, "PE's"));
    /* the line above the list tells what the one under the cursor does; PE's own keep PE's */
    pe_re_give(&p, GREEN, 1);
    field();
    static MenuWidgetNode list;
    list.grid_width = 2, list.cursor_y = 1, list.cursor_x = 1;
    int dimmed = 1;
    PeHookInventoryRow row = {&list, 3, &dimmed};
    raise(PE_HOOK_INVENTORY_ROW, &row);
    PeHookTextLookup line = {12, ITEM_MEDICINE_1 - 1, &text};
    raise(PE_HOOK_TEXT_LOOKUP, &line);
    assert(says(text, "Restores 25% HP"));
    list.cursor_y = list.cursor_x = 0, row.slot = 0, text = "PE's";
    raise(PE_HOOK_INVENTORY_ROW, &row);
    raise(PE_HOOK_TEXT_LOOKUP, &line);
    assert(!strcmp(text, "PE's"));
    /* a long name with a count stays in its column */
    s_long = "Hand Gun Bullets", s_rounds[0] = 15;
    start(), s_rounds[0] = 15;
    field();
    assert(says(row_name(0, ITEM_JUNK - 1), "HG Bullets x15"));
    /* names longer than the column, or in letters PE's font lacks: what tells them apart stays */
    static const char *const k_short[][2] = {{"First Aid Spray", "First Aid Spray"}, {"Power Room Key", "Power Room Key"}, {"Mixed Herb (G+R)", "Mixed Herb G+R"}, {"MIXED HERB (G+R)", "MIXED G+R"}, {"Ivy (G+R)", "Ivy G+R"},
        {"Mixed Herb (G+G+B)", "Mixed G+G+B"}, {"Blue Stone (left piece)", "Blue Stone L"},
        {"Blue Stone (right piece)", "Blue Stone R"}, {"Green Stone (right piece)", "Green right"}, {"Bomb & Det.", "Bomb + Det."}, {"Sherry's Picture", "Sherry's Picture"}, {"Remington M1100-P", "M1100-P"}, {"Photo de Sherry B", "Photo de Sherr."}};
    for (unsigned i = 0; i < sizeof k_short / sizeof *k_short; i++) {
        s_long = k_short[i][0], s_rounds[0] = 0;
        start(), s_rounds[0] = 0;
        pe_re_give(&p, RED, 1);
        field();
        assert(says(row_name(0, ITEM_JUNK - 1), k_short[i][1]));
    }
    s_long = NULL;
}

/* Measured, not counted: the same number of letters fits or doesn't by which they are, and a cut one says so */
static void columns(void) {
    assert(pe_re_row_width("Mi 1") == 9 + 4 + 8 + 7);
    char wide[48] = "Mannnnnnnnnnnnnnnn", thin[48] = "Milililililililil", word[48] = "Mannnnnnnnnnn nnnn";
    pe_re_row_cut(wide, PE_RE_ROW_ITEM), pe_re_row_cut(thin, PE_RE_ROW_ITEM), pe_re_row_cut(word, PE_RE_ROW_GUN + 10);
    assert(!strcmp(wide, "Mannnnnnnnnnnnn.") && pe_re_row_width(wide) <= PE_RE_ROW_ITEM);
    assert(!strcmp(thin, "Milililililililil") && !strcmp(word, "Mannnnnnnnnnn."));
    char none[48] = "WW";
    pe_re_row_cut(none, 3);
    assert(strlen(none) == 1);
    /* RE2's long names have a short form, shown whole; a gun's leaves room for its rounds */
    static const char *const k_guns[] = {"Browning HP", "H&K VP70", "H&K VP70 Burst", "Desert Eagle 50A.E Custom", "Remington M1100",
        "Remington M1100-P", "M79 Grenade Launcher", "MAC11 Sub Machine Gun", "Flamethrower", "Rocket Launcher"};
    static const char *const k_items[] = {"First Aid Spray", "Hand Gun Parts", "Antivirus Bomb", "Chemical AC-W24", "Weapon Box Key",
        "Manhole Opener", "Power Room Key", "Sherry's Picture"};
    const PeReItemRules *rules = pe_re_item_rules("re2");
    for (unsigned i = 0; i < sizeof k_guns / sizeof *k_guns; i++)
        assert(rules->short_name(k_guns[i]) && pe_re_row_width(rules->short_name(k_guns[i])) <= PE_RE_ROW_GUN);
    for (unsigned i = 0; i < sizeof k_items / sizeof *k_items; i++)
        assert(rules->short_name(k_items[i]) && pe_re_row_width(rules->short_name(k_items[i])) <= PE_RE_ROW_ITEM);
}

static void undone(void) {
    start();
    pe_re_give(&p, GREEN, 1);
    field();
    s_fight = 1;
    const int at = slot_of(10, -1), v = pe_removes(at);
    assert(v);
    g_AyaInventoryItems[at] = (s16)v;                        /* BattleCmd: the turn taken back */
    raise(PE_HOOK_FRAME, NULL);
    assert(g_InventoryRuntime.equipment[v - 0x100].iconId);  /* or PE would give the record away */
    field();
    assert(p.held == 1 && in_bag() == 1 && g_AyaInventoryItems[at] == v);
}

static void record_given_away(void) {
    start();
    pe_re_give(&p, GREEN, 1);
    field();
    s_fight = 1;
    const int v = pe_removes(slot_of(10, -1));
    assert(v);
    ItemDataRecord *gun = &g_InventoryRuntime.equipment[v - 0x100];   /* a gun found after the fight */
    *gun = (ItemDataRecord){.iconId = 1, .itemId = 0x44, .kind = 1, .ammo = 9};
    g_AyaInventoryItems[4] = (s16)v;
    field();
    assert(!p.held && gun->kind == 1 && gun->ammo == 9 && g_AyaInventoryItems[4] == v);
    s_fight = 1;
    assert(pe_removes(4) == v);                              /* and it is PE's to drop */
}

static void saved_and_left(void) {
    for (int leave = 0; leave < 2; leave++) {
        start();
        pe_re_give(&p, GREEN, 1), pe_re_give(&p, 0x38, 1);
        field();
        s_fight = 1;
        assert(pe_removes(slot_of(10, -1)));
        s_fight = 0;
        int phase = 0;
        if (leave) pe_re_pocket_unload(0);
        else raise(PE_HOOK_SAVE_INVENTORY, &phase);
        assert(p.held == 1 && p.pocket[0].item == 0x38 && !in_bag());   /* the save has it used, and none of ours */
        phase = 1;
        if (!leave) { raise(PE_HOOK_SAVE_INVENTORY, &phase); assert(in_bag() == 1); }
    }
}

/* PE marks a record free by its icon alone: what the last item left in it doesn't matter */
static void records_reused(void) {
    start();
    for (int i = 0; i < 128; i++) g_InventoryRuntime.equipment[i].itemId = 0x44, g_InventoryRuntime.equipment[i].kind = 1;
    pe_re_give(&p, GREEN, 1);
    field();
    assert(in_bag() == 1);
}

static void moved_to_storage(void) {
    start();
    pe_re_give(&p, GREEN, 1);
    field();
    const int at = slot_of(10, -1);
    g_InventoryRuntime.storage[3] = g_AyaInventoryItems[at], g_AyaInventoryItems[at] = 0;
    field();
    assert(p.held == 1 && in_bag() == 1 && !g_InventoryRuntime.storage[3]);   /* not used: it comes back */
}

static int s_ready = 1;                                      /* a PE that says when its actions are ready */
static void popup(int slot, MenuWidgetNode *panel, MenuWidgetNode *list) {
    memset(panel, 0, sizeof *panel), memset(list, 0, sizeof *list);
    panel->update = pe_popup;
    PeHookItemActions a = {panel, list, 0, 0, slot};
    raise(PE_HOOK_ITEM_ACTIONS, &a);
    if (s_ready) raise(PE_HOOK_ITEM_ACTIONS_READY, &a);
}
/* what the line above the list says with the cursor on that slot */
static const char *line_at(int slot) {
    static MenuWidgetNode list;
    static void *text;
    list.grid_width = 2, list.cursor_y = slot / 2, list.cursor_x = slot % 2;
    list.scroll_y = slot >= 4 ? 2 : 0;                       /* a scrolled bag: cursor_y still counts from its top */
    int dimmed = 1;
    PeHookInventoryRow row = {&list, slot, &dimmed};
    raise(PE_HOOK_INVENTORY_ROW, &row);
    s_dimmed = dimmed;
    const int v = g_AyaInventoryItems[slot];
    text = "PE's";
    PeHookTextLookup line = {12, (unsigned)(v >= 0x100 ? g_InventoryRuntime.equipment[v - 0x100].itemId : v) - 1, &text};
    raise(PE_HOOK_TEXT_LOOKUP, &line);
    return text;
}
/* and the card under it */
static void card_at(int slot) {
    line_at(slot), s_ui_menu = 1;
    raise(PE_HOOK_FRAME, NULL);
    s_ui_menu = 0;
}
static const char *action_name(MenuWidgetNode *list, int row) {
    static void *text;
    text = "PE's";
    PeHookItemActionRow a = {.list = list, .row = row};
    raise(PE_HOOK_ITEM_ACTION_ROW, &a);
    PeHookTextLookup label = {4, 0, &text};
    raise(PE_HOOK_TEXT_LOOKUP, &label);
    return text;
}
static void choose_combine(int slot, MenuWidgetNode *panel, MenuWidgetNode *list) {
    popup(slot, panel, list);
    assert(panel->update != pe_popup && list->y_limit == 4);
    list->cursor_y = 3;
    panel->update(panel, 0x10000u);
}
static void mixing(void) {
    static MenuWidgetNode panel, list;
    for (s_ready = 1; s_ready >= 0; s_ready--) {             /* at the one press, or on an older PE at the next */
        s_destroyed = 0;
        start();
        pe_re_give(&p, GREEN, 1), pe_re_give(&p, 0x38, 1), pe_re_give(&p, RED, 1);
        field();
        assert(says(line_at(0), "Restores 25% HP") && says(line_at(1), "Key item: use at locks and puzzles"));
        assert(says(line_at(2), "Goes with I26"));           /* what Check told */
        choose_combine(0, &panel, &list);
        assert(says(row_name(0, ITEM_MEDICINE_1 - 1), "I26"));   /* its name stays as it was */
        assert(says(line_at(0), "Combine I26 with?") && s_dimmed);
        assert(says(line_at(1), "Doesn't mix with I26") && s_dimmed);
        assert(says(line_at(2), "Makes I2A") && !s_dimmed);
        card_at(2), assert(s_card[0] == GREEN && s_card[1] == RED && s_card[2] == MIXED_GR);   /* the two, and that */
        card_at(1), assert(s_card[0] == 0x38 && !s_card[2]);                                  /* no partner: itself */
        card_at(0), assert(s_card[0] == GREEN && !s_card[2]);
        popup(1, &panel, &list);                             /* not a partner */
        if (!s_ready) panel.update(&panel, 0);
        assert(p.held == 3 && s_destroyed == 2 && !strcmp(s_toast, "Those don't mix."));
        assert(says(line_at(0), "Restores 25% HP"));         /* the choice is over */
        choose_combine(0, &panel, &list);
        popup(0, &panel, &list);                             /* itself again: called off */
        if (!s_ready) panel.update(&panel, 0);
        assert(p.held == 3 && !strcmp(s_toast, "Combine cancelled."));
        choose_combine(0, &panel, &list);
        popup(2, &panel, &list);
        if (!s_ready) assert(p.held == 3), panel.update(&panel, 0);
        assert(p.held == 2 && pe_re_carries(&p, MIXED_GR) && !pe_re_carries(&p, GREEN) && in_bag() == 2);
        assert(!strcmp(s_toast, "Combined into I2A."));
        popup(0, &panel, &list);                             /* the next actions are a menu again */
        assert(panel.update != pe_popup && panel.update);
    }
    s_ready = 1;
}

/* A gun part goes with the gun in the bag that it fits, and with no other */
static void parts(void) {
    static MenuWidgetNode panel, list;
    const PeReItemRules *rules = pe_re_item_rules("re2");
    uint16_t part = 0, gun = 0, made = 0;
    for (uint16_t i = 1; i < 0x80 && !part; i++)
        for (uint16_t w = 1; w < 0x20 && !part; w++) {
            const PeReCombineRecipe *r = rules->weapon_recipe(i, w);
            if (r) part = i, gun = w, made = r->result;
        }
    assert(part && gun && made && part != gun);
    start();
    pe_re_give(&p, part, 1);
    field();
    popup(0, &panel, &list);
    assert(list.y_limit != 4);                               /* nothing it fits: no Combine */
    ItemDataRecord *own = &g_InventoryRuntime.equipment[100];
    own->itemId = 0x44, own->kind = 1, own->iconId = 1;
    g_AyaInventoryItems[4] = 0x100 + 100;
    s_gun = own, s_gun_item = gun, s_fitted = 0;
    choose_combine(0, &panel, &list);
    char want[24];
    snprintf(want, sizeof want, "Makes I%02X", made);
    assert(says(line_at(4), want) && !s_dimmed);
    card_at(4), assert(s_card[0] == part && s_card[1] == gun && s_card[2] == made);
    popup(4, &panel, &list);
    assert(s_fitted == part * 0x100 + gun && !strcmp(s_toast, "Made it."));
    s_gun = NULL, s_gun_item = 0x07;
    memset(own, 0, sizeof *own);
    g_AyaInventoryItems[4] = 0;
}

/* A key item where the room waits for it is used from the bag; elsewhere she is told where to */
static void used_here(void) {
    static MenuWidgetNode panel, list;
    start();
    pe_re_give(&p, 0x38, 1);
    field();
    s_waits = 0, s_used = 0;
    popup(0, &panel, &list);
    assert(list.cursor_y == 0 && says(action_name(&list, 0), "Use") && !strcmp(action_name(&list, 1), "PE's"));   /* not Reload */
    panel.update(&panel, 0x10000u);
    assert(!s_used && strstr(s_toast, "use at a door") && p.held == 1);
    s_waits = 0x38;
    popup(0, &panel, &list), panel.update(&panel, 0x10000u);
    assert(s_used == 1 && !strcmp(s_toast, "Used it."));
    s_waits = 0;
}

/* Check: under the other actions of what the game says something of; the menu waits while it is up, and until the
 * button that ended it is let go */
static int s_moved;
static int pe_cursor(MenuWidgetNode *list, unsigned int flags) { (void)list, (void)flags; return ++s_moved, 1; }
static void checked(void) {
    static MenuWidgetNode panel, list;
    start();
    pe_re_give(&p, 0x38, 1), pe_re_give(&p, GREEN, 1), pe_re_give(&p, RED, 1);
    field();
    s_said_item = 0x38, s_checked = s_looked = 0;
    popup(1, &panel, &list);
    assert(list.y_limit == 4 && says(action_name(&list, 3), "Combine"));     /* a herb: nothing is said of it */
    memset(&list, 0, sizeof list), list.y_limit = 3;
    memset(&panel, 0, sizeof panel), panel.update = pe_popup, panel.y = 215;
    PeHookItemActions a = {&panel, &list, 0, 0, 0};
    raise(PE_HOOK_ITEM_ACTIONS, &a), raise(PE_HOOK_ITEM_ACTIONS_READY, &a);
    assert(list.y_limit == 4 && says(action_name(&list, 3), "Check") && says(action_name(&list, 0), "Use"));
    assert(panel.y + panel.visible_rows <= 224);
    s_destroyed = 0, s_ui_menu = 1, list.update = pe_cursor, list.cursor_y = 3;
    panel.update(&panel, 0x10000u);
    assert(s_looked == 0x38 && s_checked == 0x38 && !s_destroyed && p.held == 3);
    raise(PE_HOOK_FRAME, NULL);
    assert(list.update(&list, 0x10000u) == 1 && !s_moved && s_heard == 1);
    s_look_up = 0;                                           /* read, the button still down */
    raise(PE_HOOK_FRAME, NULL);
    assert(list.update != pe_cursor && !s_destroyed);
    s_look_held = 0;
    raise(PE_HOOK_FRAME, NULL);
    assert(list.update == pe_cursor && s_destroyed == 1);
    /* the menu gone under it: nothing of it is touched */
    panel.update = pe_popup, s_ui_menu = 1;
    raise(PE_HOOK_ITEM_ACTIONS, &a), list.cursor_y = list.y_limit - 1, panel.update(&panel, 0x10000u);
    s_ui_menu = 0;
    raise(PE_HOOK_FRAME, NULL);
    assert(!s_look_up && s_destroyed == 1);
    /* the plain look has no picture: it is only said */
    s_look_can = 0, s_look_held = 0;
    panel.update = pe_popup, s_ui_menu = 1;
    raise(PE_HOOK_ITEM_ACTIONS, &a), list.cursor_y = list.y_limit - 1, panel.update(&panel, 0x10000u);
    assert(!strcmp(s_toast, "It says this.") && s_destroyed == 2);
    s_ui_menu = 0;
    s_look_can = 1;
    /* a gun keeps PE's actions, with this under them */
    ItemDataRecord *own = &g_InventoryRuntime.equipment[100];
    own->itemId = 0x44, own->kind = 1, own->iconId = 1;
    g_AyaInventoryItems[4] = 0x100 + 100;
    s_gun = own, s_said_item = (uint16_t)s_gun_item;
    memset(&list, 0, sizeof list), list.y_limit = 3, panel.update = pe_popup, a.slot = 4;
    raise(PE_HOOK_ITEM_ACTIONS, &a), raise(PE_HOOK_ITEM_ACTIONS_READY, &a);
    assert(list.y_limit == 4 && !strcmp(action_name(&list, 0), "PE's") && says(action_name(&list, 3), "Check"));
    s_destroyed = 0;
    panel.update(&panel, 0x40u);
    assert(s_destroyed == 1);
    s_gun = NULL, s_said_item = 0;
    memset(own, 0, sizeof *own);
    g_AyaInventoryItems[4] = 0;
}

/* Everything is in the bag, or one found no room there */
static void all_in(void) {
    start();
    pe_re_give(&p, GREEN, 1), pe_re_give(&p, RED, 1);
    field();
    assert(pe_re_pocket_all_in_bag() == 1);
    start();
    for (int i = 0; i < SLOTS - 1; i++) g_AyaInventoryItems[i] = 7;
    pe_re_give(&p, GREEN, 1), pe_re_give(&p, RED, 1);
    field();
    assert(in_bag() == SLOTS && pe_re_pocket_all_in_bag() == 0);
}

static void ammo(void) {
    char say[120];
    unsigned stored = 0;
    start();
    field();
    const int cap = pe_re_ammo_carry_cap("re2", HANDGUN_AMMO);
    assert(cap > 20);
    s_rounds[0] = cap - 10;
    field();
    /* the Item Box lists what she carries, with how much of it */
    ReRoundEntry carried[16];
    memset(carried, 0xFF, sizeof carried);
    assert(pe_re_ammo_entries("re2", carried, 16) == 1);
    assert(carried[0].item == HANDGUN_AMMO && carried[0].count == (unsigned)cap - 10 && !carried[0].loaded);
    /* the box holds more than she can carry: what fits comes out, no more */
    assert(pe_re_ammo_withdraw("re2", HANDGUN_AMMO, 50, say, sizeof say) == 10 && s_rounds[0] == cap);
    assert(!pe_re_ammo_withdraw("re2", HANDGUN_AMMO, 50, say, sizeof say) && say[0] && s_rounds[0] == cap);
    assert(pe_re_ammo_store("re2", HANDGUN_AMMO, &stored, say, sizeof say) && (int)stored == cap && !s_rounds[0] && !in_bag());
    assert(pe_re_ammo_withdraw("re2", HANDGUN_AMMO, 5, say, sizeof say) == 5 && in_bag() == 1);
    /* a full bag: no new box of ammo, but more of one she has */
    for (int i = 0; i < SLOTS; i++) if (!g_AyaInventoryItems[i]) g_AyaInventoryItems[i] = 1;
    assert(!pe_re_ammo_withdraw("re2", FLAME, 5, say, sizeof say) && !s_rounds[1]);
    assert(pe_re_ammo_withdraw("re2", HANDGUN_AMMO, 5, say, sizeof say) == 5);
    /* separate ammo turned off: PE's Bullets take it, up to their own 999 */
    s_types = 0;
    g_KeyItemRecords[0].ammo = 990;
    assert(pe_re_ammo_withdraw("re2", HANDGUN_AMMO, 30, say, sizeof say) == 9 && g_KeyItemRecords[0].ammo == 999);
    assert(!pe_re_ammo_withdraw("re2", HANDGUN_AMMO, 30, say, sizeof say) && say[0]);
}

static int boxes(void) { int n = 0; for (int i = 0; i < SLOTS; i++) n += g_AyaInventoryItems[i] >= 0x100 && g_AyaInventoryItems[i] < 0x180; return n; }
/* The same rounds aren't in the bag twice: PE's stack is out while the game's own box is in, takes no slot from it in
 * a full bag, and is what a save or a return to PE keeps. */
static void one_row_of_ammo(void) {
    start();
    s_crates = 1;
    s_rounds[0] = 24;
    for (int i = 0; i < SLOTS - 1; i++) g_AyaInventoryItems[i] = 1;
    g_AyaInventoryItems[SLOTS - 1] = 0x200;
    field();
    assert(!crate() && s_own_row && boxes() == 1);
    g_AyaInventoryItems[0] = 0x200;                 /* PE puts it back with ammo picked up */
    field();
    assert(!crate() && boxes() == 1);
    int phase = 0;
    raise(PE_HOOK_SAVE_INVENTORY, &phase);
    assert(crate() && !boxes());
    phase = 1;
    raise(PE_HOOK_SAVE_INVENTORY, &phase);
    field();
    assert(!crate() && boxes() == 1);
    s_rounds[0] = 0;                                /* all fired */
    field();
    assert(!crate() && !boxes());
    s_rounds[0] = 6;
    field();
    pe_re_pocket_unload(0);
    assert(crate() && !boxes());
    s_crates = 0;
}

/* The row PE has just drawn the icon of: the game's picture for what is the game's, nothing for PE's own */
static int icon_of(const ItemDataRecord *r) {
    PeHookEquipRow row = {r, NULL};
    s_icon = 0;
    raise(PE_HOOK_EQUIP_ROW, &row);
    return s_icon;
}
static void icons(void) {
    start();
    p.pocket[0].item = GREEN, p.pocket[0].count = 1, p.held = 1;
    s_rounds[0] = 12;
    field();
    int green = 0, ammo_rows = 0;
    for (int i = 0; i < SLOTS; i++) {
        const int v = g_AyaInventoryItems[i];
        if (v < 0x100 || v >= 0x180) continue;
        const int item = icon_of(&g_InventoryRuntime.equipment[v - 0x100]);
        green += item == GREEN, ammo_rows += item == HANDGUN_AMMO;
    }
    assert(green && ammo_rows == 1);
    ItemDataRecord *own = &g_InventoryRuntime.equipment[100];
    *own = (ItemDataRecord){.iconId = 3, .itemId = 0x44, .kind = 11};
    assert(!icon_of(own) && !icon_of(NULL));
    s_gun = own;
    assert(icon_of(own) == 0x07);
    s_gun = NULL;
    memset(own, 0, sizeof *own);
}

/* The Side Pack grows the case to 10, and Aya's bag by the same 2, so the case's last two have a place in it; a
 * level-up doesn't (pe_re_level_bag), only BP and the pack (Chris 2026-12-31). Her own things stay where they were. */
static void side_pack_room(void) {
    start();
    const PeReItemRules *rules = pe_re_item_rules("re2");
    p.pocket_slots = rules->pocket_slots;
    assert(rules->pocket_start == PE_RE2_POCKET_SLOTS && !pe_re_inv_case_growth(&p, rules));
    assert(!pe_re_inv_case_growth(NULL, rules));
    s_rounds[0] = 12;                                /* one ammo row */
    g_AyaInventoryItems[0] = 1;                      /* one thing of hers */
    for (int i = 0; i < PE_RE2_POCKET_SLOTS; i++) p.pocket[i] = (PeReHeld){(uint16_t)(0x40 + i), 1};
    p.held = PE_RE2_POCKET_SLOTS;
    field();
    assert(!g_InvExtraSlotCount && in_bag() == SLOTS && pe_re_pocket_all_in_bag());   /* a full bag of 10 */
    assert(pe_re_give(&p, 0x50, 1) == -1);           /* and a full case */
    pe_re_flag_set(&p.flags, PE_RE_FG_ITEM, PE_RE2_SIDE_PACK_FLAG, 1);          /* the Side Pack */
    assert(pe_re_inv_case_growth(&p, rules) == 2);
    assert(!pe_re_give(&p, 0x50, 1) && !pe_re_give(&p, 0x51, 1) && p.held == PE_RE2_POCKET_SIDE_PACK);
    field();
    assert(g_InvExtraSlotCount == 2 && pe_re_pocket_all_in_bag());
    int n = 0;
    for (int i = 0; i < SLOTS + 2; i++) n += g_AyaInventoryItems[i] != 0;
    assert(n == SLOTS + 2 && g_AyaInventoryItems[0] == 1 && pe_re_pocket_free_bag_slots() == 0);
    field();
    assert(g_InvExtraSlotCount == 2);                /* asked again, nothing more */
    p.aside.on = 1, p.aside.slots = PE_RE2_POCKET_SLOTS;                         /* another's case: not grown */
    assert(!pe_re_inv_case_growth(&p, rules));
    p.aside.on = 0, p.aside.slots = 0;
    pe_re_pocket_unload(0);                          /* the session ends: the places go with the case */
    assert(!g_InvExtraSlotCount && g_AyaInventoryItems[0] == 1);
    for (int i = 1; i < SLOTS + 2; i++) assert(!g_AyaInventoryItems[i]);
    /* A place given back with something in it: what is there moves down, or the place is kept while there is no room */
    assert(pe_re_bag_room_set(PE_RE_BAG_ROOM_CASE, 2) == 2 && g_InvExtraSlotCount == 2);
    g_AyaInventoryItems[SLOTS + 1] = 7;
    g_AyaSaveState.equipped_weapon_slot = SLOTS + 1;
    assert(!pe_re_bag_room_set(PE_RE_BAG_ROOM_CASE, 0) && !g_InvExtraSlotCount);
    assert(g_AyaInventoryItems[1] == 7 && !g_AyaInventoryItems[SLOTS + 1] && g_AyaSaveState.equipped_weapon_slot == 1);
    assert(pe_re_bag_room_set(PE_RE_BAG_ROOM_CASE, 2) == 2);
    for (int i = 0; i < SLOTS; i++) g_AyaInventoryItems[i] = 1;
    g_AyaInventoryItems[SLOTS] = 9;
    assert(pe_re_bag_room_set(PE_RE_BAG_ROOM_CASE, 0) == 2 && g_InvExtraSlotCount == 2 && g_AyaInventoryItems[SLOTS] == 9);
    /* the baton's place and the case's add up, and one going leaves the other */
    assert(pe_re_bag_room_set(PE_RE_BAG_ROOM_BATON, 1) == 1 && g_InvExtraSlotCount == 3);
    memset(g_AyaInventoryItems, 0, sizeof g_AyaInventoryItems);
    g_AyaSaveState.equipped_weapon_slot = 0;
    assert(!pe_re_bag_room_set(PE_RE_BAG_ROOM_CASE, 0) && g_InvExtraSlotCount == 1);
    assert(!pe_re_bag_room_set(PE_RE_BAG_ROOM_BATON, 0) && !g_InvExtraSlotCount);
    start();
}

int main(void) {
    pe_re_pocket_hooks();
    used_in_a_fight();
    dropped_in_a_fight();
    font();
    names();
    columns();
    undone();
    record_given_away();
    saved_and_left();
    records_reused();
    moved_to_storage();
    mixing();
    parts();
    used_here();
    checked();
    all_in();
    ammo();
    one_row_of_ammo();
    icons();
    side_pack_room();
    puts("pe_re_pocket_test: passed");
    return 0;
}
