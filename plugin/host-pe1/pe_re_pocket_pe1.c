/* Imported-game pocket items mounted directly inside Aya's native PE1 bag (pe_re_pocket_pe1.h).
 * Mirrors PeReProgress.pocket[] into g_InventoryRuntime.equipment[] slots (kind = 10 usable item)
 * so Aya's Triangle inventory displays the real RE2 item names (Herb G, Herb R, First Aid Spray,
 * Ink Ribbon x2, Spade Key, etc.), takes real bag slots (with PE1's Key Item Pocket disabled),
 * and supports Use, Move, Discard, and RE2-style 2-step manual Combine directly from Aya's native
 * item popup. */
#include "pe_re_pocket_pe1.h"
#include "ammo_types_api.h"
#include "pe_re_gear.h"
#include "pe_re_item_rules.h"
#include "pe_re_play_runtime.h"
#include "pe_re_rules.h"
#include "pe_re_ui_pe1.h"
#include "pe_re_weapon_names.h"
#include "re_host.h"

#include "pe_game.h"
#include "pe_gametext.h"
#include "pe_hooks.h"
#include "pe_mod_api.h"
#include "pe_mod_host.h"
#include "pe1/inventory.h"
#include "pe1/inventory_slots.h"
#include "pe1/item_ids.h"
#include "pe1/menu_sound.h"
#include "pe1/menu_widget.h"

#include <stdio.h>
#include <string.h>

int pe_re_weapon_load_round(const char *game, uint16_t item, char *say, size_t n);
int pe_re_weapon_item(const void *weapon);

#define POCKET_NAME_CHARS  28
#define POCKET_AMMO_MAX    16
#define POCKET_COMBINE_ROW 3
#define POCKET_ROW_HEIGHT  16
#define POCKET_ACCEPT      0x10000u
#define POCKET_CANCEL      0x40u

static const char *s_game;
static PeReProgress *s_progress;

/* One mounted PE1 equipment record (0x100 + eq_idx) per PeReProgress.pocket[] entry. */
static int s_mounted[PE_RE_POCKET_MAX];
static uint16_t s_item[PE_RE_POCKET_MAX];
static uint16_t s_count[PE_RE_POCKET_MAX];
static uint8_t s_battle_heal[PE_RE_POCKET_MAX];
static uint8_t s_battle_ranked[PE_RE_POCKET_MAX];
static unsigned char s_name[PE_RE_POCKET_MAX][POCKET_NAME_CHARS + 1];

/* One mounted PE1 equipment record per non-empty RE2 per-type ammo reserve pool. */
static int s_ammo_mounted[POCKET_AMMO_MAX];
static uint16_t s_ammo_item[POCKET_AMMO_MAX];
static const char *s_ammo_type[POCKET_AMMO_MAX];
static int s_ammo_count[POCKET_AMMO_MAX];
static unsigned char s_ammo_name[POCKET_AMMO_MAX][POCKET_NAME_CHARS + 1];

/* Active item-action popup state when Aya opens Use / Move / Discard [/ Combine] on an RE2 item. */
static int (*s_orig_update)(MenuWidgetNode *, unsigned int);
static MenuWidgetNode *s_action_list;
static int s_action_slot = -1;
static int s_action_has_combine;

/* 2-step RE2 manual Combine state: player picks "Combine" on item A, then chooses partner B. */
static int s_combine_src_slot = -1;
static uint16_t s_combine_src_item;
static int s_combine_dst_slot = -1;
static int s_draw_combine_label;
static unsigned char s_combine_label[16];
static unsigned char s_combine_src_name[POCKET_NAME_CHARS + 1];

/* Highlighted RE2 item/weapon/ammo in Aya's native PE1 bag (for full-color RE2 TIM preview). */
static uint16_t s_hover_item;
static char s_hover_label[64];
static int s_hover_seen;

static void cancel_combine(void) {
    s_combine_src_slot = -1;
    s_combine_src_item = 0;
    s_combine_dst_slot = -1;
    s_combine_src_name[0] = 0;
}

static void remove_mounted(unsigned i) {
    const int value = s_mounted[i];
    if (!value) return;
    for (int j = 0; j < 50; j++) if (g_AyaInventoryItems[j] == value) g_AyaInventoryItems[j] = 0;
    for (int j = 0; j < 100; j++) if (g_InventoryRuntime.storage[j] == value) g_InventoryRuntime.storage[j] = 0;
    for (int j = 0; j < 82; j++) if (g_InventoryRuntime.specialStorage[j] == value) g_InventoryRuntime.specialStorage[j] = 0;
    if (value >= 0x100 && value < 0x180)
        memset(&g_InventoryRuntime.equipment[value - 0x100], 0, sizeof(ItemDataRecord));
    s_mounted[i] = 0;
    s_item[i] = 0;
    s_count[i] = 0;
    s_battle_heal[i] = 0;
    s_battle_ranked[i] = 0;
    s_name[i][0] = 0;
}

static void remove_ammo_mounted(unsigned k) {
    const int value = s_ammo_mounted[k];
    if (!value) return;
    for (int j = 0; j < 50; j++) if (g_AyaInventoryItems[j] == value) g_AyaInventoryItems[j] = 0;
    for (int j = 0; j < 100; j++) if (g_InventoryRuntime.storage[j] == value) g_InventoryRuntime.storage[j] = 0;
    for (int j = 0; j < 82; j++) if (g_InventoryRuntime.specialStorage[j] == value) g_InventoryRuntime.specialStorage[j] = 0;
    if (value >= 0x100 && value < 0x180)
        memset(&g_InventoryRuntime.equipment[value - 0x100], 0, sizeof(ItemDataRecord));
    s_ammo_mounted[k] = 0;
    s_ammo_item[k] = 0;
    s_ammo_type[k] = NULL;
    s_ammo_count[k] = 0;
    s_ammo_name[k][0] = 0;
}

static void unmount_all(void) {
    for (unsigned i = 0; i < PE_RE_POCKET_MAX; i++) remove_mounted(i);
    for (unsigned k = 0; k < POCKET_AMMO_MAX; k++) remove_ammo_mounted(k);
}

static int find_free_eq_slot(void) {
    for (int eq = 0; eq < 128; eq++) {
        const ItemDataRecord *r = &g_InventoryRuntime.equipment[eq];
        if (!r->iconId && !r->itemId && !r->kind) return eq;
    }
    return -1;
}

static int find_free_bag_slot(void) {
    const int limit = Inv_GetAyaSlotLimit() < 50 ? Inv_GetAyaSlotLimit() : 50;
    for (int j = 0; j < limit; j++) {
        if (!g_AyaInventoryItems[j]) return j;
    }
    return -1;
}

static void format_name(unsigned i, uint16_t item, uint16_t count) {
    char raw[48] = "";
    char label[64] = "";
    if (pe_re_play_item_name(s_game, item, raw, sizeof raw) || !raw[0])
        snprintf(raw, sizeof raw, "Item %02X", (unsigned)item);
    if (count > 1 && count < 255)
        snprintf(label, sizeof label, "%.20s x%u", raw, (unsigned)count);
    else
        snprintf(label, sizeof label, "%.26s", raw);
    pe_text_from_ascii(s_name[i], sizeof s_name[i], label);
}

static u8 battle_item_id_for_heal(const PeReHealSpec *spec) {
    if (spec->heal_pct >= 100) return ITEM_FULL_RECOVER;
    if (spec->cure_poison && spec->heal_pct > 0) return ITEM_FULL_CURE;
    if (spec->cure_poison) return ITEM_CURE_P;
    if (spec->heal_pct >= 50) return ITEM_MEDICINE_2;
    return ITEM_MEDICINE_1;
}

static int mount_slot(unsigned i, const PeReHeld *h) {
    const int eq = find_free_eq_slot();
    const int bag = find_free_bag_slot();
    if (eq < 0 || bag < 0) return 0;
    const PeReItemRules *rules = pe_re_item_rules(s_game);
    const PeReItemCategory cat = rules && rules->category ? rules->category(h->item) : PE_RE_CAT_MISC;
    PeReHealSpec spec;
    memset(&spec, 0, sizeof spec);
    const int battle_heal = rules && rules->heal_spec && rules->heal_spec(h->item, &spec) && spec.usable_in_battle;
    ItemDataRecord *r = &g_InventoryRuntime.equipment[eq];
    memset(r, 0, sizeof *r);
    /* Only battle-usable recovery items get kind=10 with a matching PE1 battle heal/cure itemId;
     * keys, ink ribbons, upgrades, and standalone Red Herbs get kind=11 / ITEM_JUNK so PE1's
     * Battle Item menu can never list or consume them as medicine. Both still open Use/Move/Discard
     * in the field. */
    r->itemId = (u8)(battle_heal ? battle_item_id_for_heal(&spec) : ITEM_JUNK);
    r->kind = (u8)(battle_heal ? 10 : 11);
    r->iconId = (u8)(cat == PE_RE_CAT_RECOVERY ? 0x0A : 0x0B);
    g_AyaInventoryItems[bag] = (s16)(0x100 + eq);
    s_mounted[i] = 0x100 + eq;
    s_item[i] = h->item;
    s_count[i] = h->count;
    s_battle_heal[i] = (uint8_t)(battle_heal ? 1 : 0);
    s_battle_ranked[i] = (uint8_t)(battle_heal && spec.ranked ? 1 : 0);
    format_name(i, h->item, h->count);
    return 1;
}

static void sync_pocket(void) {
    if (!s_progress || !s_game) return;
    /* Pass 0: if PE1's native battle item menu consumed a mounted battle-usable RE2 herb/spray
     * (its slot vanished from g_AyaInventoryItems while s_mounted[i] was still live), consume it
     * from PeReProgress.pocket[] too so it does not respawn infinitely after battle. */
    for (unsigned i = 0; i < PE_RE_POCKET_MAX; i++) {
        if (!s_mounted[i] || !s_battle_heal[i]) continue;
        int in_bag = 0;
        for (int j = 0; j < 50; j++)
            if (g_AyaInventoryItems[j] == s_mounted[i]) { in_bag = 1; break; }
        if (!in_bag) {
            const uint16_t used_item = s_item[i];
            const int ranked = s_battle_ranked[i];
            remove_mounted(i);
            if (used_item && !pe_re_lose(s_progress, used_item, 1) && ranked &&
                s_progress->run.recoveries < 0xFFFF)
                s_progress->run.recoveries++;
        }
    }
    const unsigned held = s_progress->held < PE_RE_POCKET_MAX ? s_progress->held : PE_RE_POCKET_MAX;
    /* Pass 1: unmount removed or shifted slots first so freed bag slots are immediately
     * available to Pass 2 even when Aya's bag is 100% full. */
    for (unsigned i = 0; i < PE_RE_POCKET_MAX; i++) {
        if (!s_mounted[i]) continue;
        if (i >= held || !s_progress->pocket[i].item || s_item[i] != s_progress->pocket[i].item) {
            remove_mounted(i);
            continue;
        }
        int in_bag = 0;
        for (int j = 0; j < 50; j++)
            if (g_AyaInventoryItems[j] == s_mounted[i]) { in_bag = 1; break; }
        if (!in_bag) remove_mounted(i);
    }
    /* Pass 2: mount missing entries and refresh changed stack counts. */
    for (unsigned i = 0; i < held; i++) {
        const PeReHeld *h = &s_progress->pocket[i];
        if (!h->item) continue;
        if (s_mounted[i]) {
            if (s_count[i] != h->count) {
                s_count[i] = h->count;
                format_name(i, h->item, h->count);
            }
            continue;
        }
        mount_slot(i, h);
    }
}

static const PeAmmoTypesApi *ammo_api(void) {
    const PeAmmoTypesApi *api = pe_service_get(PE_AMMO_TYPES_SERVICE, PE_AMMO_TYPES_SERVICE_VERSION);
    return api && api->struct_size >= offsetof(PeAmmoTypesApi, take) + sizeof api->take &&
                   api->rounds && api->take
               ? api
               : NULL;
}

static void format_ammo_name(unsigned k, uint16_t item, int rounds) {
    char raw[48] = "";
    char label[64] = "";
    if (pe_re_play_item_name(s_game, item, raw, sizeof raw) || !raw[0])
        snprintf(raw, sizeof raw, "Ammo %02X", (unsigned)item);
    snprintf(label, sizeof label, "%.20s x%d", raw, rounds);
    pe_text_from_ascii(s_ammo_name[k], sizeof s_ammo_name[k], label);
}

static int mount_ammo_slot(unsigned k, uint16_t item, const char *type, int rounds) {
    const int eq = find_free_eq_slot();
    const int bag = find_free_bag_slot();
    if (eq < 0 || bag < 0) return 0;
    ItemDataRecord *r = &g_InventoryRuntime.equipment[eq];
    memset(r, 0, sizeof *r);
    /* kind=11 / ITEM_JUNK keeps ammo boxes out of PE1's Battle Item menu while keeping
     * Use / Move / Discard available in the field inventory. */
    r->itemId = ITEM_JUNK;
    r->kind = 11;
    r->iconId = 0x01;                               /* bullet / ammo icon */
    r->ammo = (u16)(rounds > 999 ? 999 : rounds);
    g_AyaInventoryItems[bag] = (s16)(0x100 + eq);
    s_ammo_mounted[k] = 0x100 + eq;
    s_ammo_item[k] = item;
    s_ammo_type[k] = type;
    s_ammo_count[k] = rounds;
    format_ammo_name(k, item, rounds);
    return 1;
}

static void sync_ammo(void) {
    if (!s_progress || !s_game) return;
    const PeRePe1Gear *gear = pe_re_pe1_gear(s_game);
    const PeAmmoTypesApi *api = ammo_api();
    const unsigned n = gear && api ? (gear->npickups < POCKET_AMMO_MAX ? gear->npickups : POCKET_AMMO_MAX) : 0;
    /* Pass 1: unmount depleted ammo boxes first so swapped rounds can reuse freed bag slots. */
    for (unsigned k = 0; k < POCKET_AMMO_MAX; k++) {
        if (k >= n) {
            if (s_ammo_mounted[k]) remove_ammo_mounted(k);
            continue;
        }
        const int rounds = api->rounds(gear->pickups[k].type);
        if (rounds <= 0 && s_ammo_mounted[k]) remove_ammo_mounted(k);
    }
    /* Pass 2: mount or update non-empty ammo boxes in Aya's bag. */
    for (unsigned k = 0; k < n; k++) {
        const uint16_t item = gear->pickups[k].item;
        const char *type = gear->pickups[k].type;
        const int rounds = api->rounds(type);
        if (rounds <= 0) continue;
        if (s_ammo_mounted[k]) {
            int in_bag = 0;
            for (int j = 0; j < 50; j++)
                if (g_AyaInventoryItems[j] == s_ammo_mounted[k]) { in_bag = 1; break; }
            if (!in_bag || s_ammo_item[k] != item) {
                remove_ammo_mounted(k);
            } else {
                if (s_ammo_count[k] != rounds) {
                    s_ammo_count[k] = rounds;
                    if (s_ammo_mounted[k] >= 0x100 && s_ammo_mounted[k] < 0x180)
                        g_InventoryRuntime.equipment[s_ammo_mounted[k] - 0x100].ammo =
                            (u16)(rounds > 999 ? 999 : rounds);
                    format_ammo_name(k, item, rounds);
                }
                continue;
            }
        }
        mount_ammo_slot(k, item, type, rounds);
    }
}

static int mounted_ammo_index_of_value(int value) {
    if (value < 0x100 || value >= 0x180) return -1;
    for (unsigned k = 0; k < POCKET_AMMO_MAX; k++)
        if (s_ammo_mounted[k] == value) return (int)k;
    return -1;
}

static int mounted_ammo_index_of_record(const void *rec) {
    if (!rec) return -1;
    for (unsigned k = 0; k < POCKET_AMMO_MAX; k++)
        if (s_ammo_mounted[k] && rec == &g_InventoryRuntime.equipment[s_ammo_mounted[k] - 0x100]) return (int)k;
    return -1;
}

static void clear_action_popup(void) {
    s_action_has_combine = 0;
    s_draw_combine_label = 0;
    s_action_list = NULL;
    s_action_slot = -1;
}

/* Check whether loading `new_item` into the Grenade Launcher would return currently loaded
 * rounds into a previously empty reserve pool while `new_item`'s own box stays non-empty,
 * which requires 1 free bag slot to avoid creating invisible reserve ammo. */
static int round_swap_needs_slot(uint16_t new_item, int new_rounds) {
    const PeRePe1Gear *gear = pe_re_pe1_gear(s_game);
    const PeAmmoTypesApi *api = ammo_api();
    if (!gear || !api || !s_progress) return 0;
    for (unsigned w = 0; w < PE_RE_OWNED_WEAPONS; w++) {
        const PeReOwnedWeapon *ow = &s_progress->weapons[w];
        if (!ow->item || ow->stored || !ow->loaded || ow->ammo_item == new_item) continue;
        for (unsigned g = 0; g < gear->nweapons; g++) {
            if (gear->weapons[g].item != ow->item || gear->weapons[g].nrounds <= 1) continue;
            const char *old_type = NULL;
            for (unsigned r = 0; r < gear->weapons[g].nrounds; r++)
                if (gear->weapons[g].rounds[r].item == ow->ammo_item) old_type = gear->weapons[g].rounds[r].type;
            /* Old round type has 0 reserve now (will need a new box) AND new box won't empty (> 6). */
            if (old_type && api->rounds(old_type) == 0 && new_rounds > 6) return 1;
        }
    }
    return 0;
}

static int ammo_menu_step(MenuWidgetNode *panel, unsigned int flags) {
    if (!(flags & POCKET_ACCEPT) || !s_action_list || s_action_slot < 0 || !s_progress || !s_game) {
        if (flags & POCKET_CANCEL) clear_action_popup();
        return s_orig_update ? s_orig_update(panel, flags) : 1;
    }

    const int row = s_action_list->cursor_y;
    if (row == 1) {                                 /* Move: native PE1 bag move */
        clear_action_popup();
        return s_orig_update ? s_orig_update(panel, flags) : 1;
    }

    const int val = s_action_slot < 50 ? g_AyaInventoryItems[s_action_slot] : 0;
    const int k = mounted_ammo_index_of_value(val);
    if (k < 0) return s_orig_update ? s_orig_update(panel, flags) : 1;

    const uint16_t item = s_ammo_item[k];
    const char *type = s_ammo_type[k];
    char name[48] = "";
    if (pe_re_play_item_name(s_game, item, name, sizeof name) || !name[0])
        snprintf(name, sizeof name, "Ammo %02X", (unsigned)item);

    if (row == 0) {                                 /* Use: load into Grenade Launcher if applicable */
        char msg[128] = "";
        if (round_swap_needs_slot(item, s_ammo_count[k]) && find_free_bag_slot() < 0) {
            Menu_PlayCancelSound();
            pe_toast("Free 1 bag slot to swap rounds.");
            clear_action_popup();
            return s_orig_update ? s_orig_update(panel, POCKET_CANCEL) : 1;
        }
        if (pe_re_weapon_load_round(s_game, item, msg, sizeof msg)) {
            sync_ammo();
            Menu_PlayConfirmSound();
            snprintf(msg, sizeof msg, "Loaded %s.", name);
            pe_toast(msg);
            clear_action_popup();
            return s_orig_update ? s_orig_update(panel, POCKET_CANCEL) : 1;
        }
        /* Check if this ammo belongs to a multi-round weapon (e.g. Grenade/Flame/Acid rounds). */
        const PeRePe1Gear *gear = pe_re_pe1_gear(s_game);
        int is_launcher_round = 0;
        for (unsigned w = 0; gear && w < gear->nweapons && !is_launcher_round; w++) {
            for (unsigned r = 0; r < gear->weapons[w].nrounds; r++) {
                if (gear->weapons[w].rounds[r].item == item) { is_launcher_round = 1; break; }
            }
        }
        if (is_launcher_round && msg[0]) {
            Menu_PlayCancelSound();
            pe_toast(msg);
        } else {
            Menu_PlayConfirmSound();
            snprintf(msg, sizeof msg, "%s x%d: feeds your matching weapon automatically.", name, s_ammo_count[k]);
            pe_toast(msg);
        }
        clear_action_popup();
        return s_orig_update ? s_orig_update(panel, POCKET_CANCEL) : 1;
    }

    if (row == 2) {                                 /* Discard: drain reserve pool so it doesn't respawn */
        const PeAmmoTypesApi *api = ammo_api();
        const int rounds = api && type ? api->rounds(type) : 0;
        if (api && type && rounds > 0) api->take(type, rounds);
        sync_ammo();
        Menu_PlayConfirmSound();
        char msg[96];
        snprintf(msg, sizeof msg, "Discarded %s.", name);
        pe_toast(msg);
        clear_action_popup();
        return s_orig_update ? s_orig_update(panel, POCKET_CANCEL) : 1;
    }

    return s_orig_update ? s_orig_update(panel, flags) : 1;
}

static int mounted_index_of_value(int value) {
    if (value < 0x100 || value >= 0x180) return -1;
    for (unsigned i = 0; i < PE_RE_POCKET_MAX; i++)
        if (s_mounted[i] == value) return (int)i;
    return -1;
}

static int mounted_index_of_record(const void *rec) {
    if (!rec) return -1;
    for (unsigned i = 0; i < PE_RE_POCKET_MAX; i++)
        if (s_mounted[i] && rec == &g_InventoryRuntime.equipment[s_mounted[i] - 0x100]) return (int)i;
    return -1;
}

static const PeReCombineRecipe *combine_recipe_of(uint16_t a, uint16_t b) {
    const PeReItemRules *rules = pe_re_item_rules(s_game);
    if (!rules || !rules->combine_recipe || !a || !b) return NULL;
    const PeReCombineRecipe *r = rules->combine_recipe(a, b);
    return r && r->result ? r : NULL;
}

static uint16_t combine_result_of(uint16_t a, uint16_t b) {
    const PeReCombineRecipe *r = combine_recipe_of(a, b);
    return r ? r->result : 0;
}

static int has_any_combine_partner(unsigned idx) {
    if (!s_progress || !s_game || idx >= s_progress->held) return 0;
    const uint16_t a = s_progress->pocket[idx].item;
    for (unsigned j = 0; j < s_progress->held && j < PE_RE_POCKET_MAX; j++) {
        if (j == idx) continue;
        if (combine_result_of(a, s_progress->pocket[j].item)) return 1;
    }
    return 0;
}

/* Executes immediately when the player clicks a second item while Combine mode is armed:
 * combines atomically (with full rollback if pocket has no room) if valid, or cancels Combine
 * mode with zero item changes if they clicked the same or an incompatible item. */
static int combine_commit_step(MenuWidgetNode *panel, unsigned int flags) {
    (void)flags;
    const int src_slot = s_combine_src_slot;
    const uint16_t src_item = s_combine_src_item;
    const int dst_slot = s_combine_dst_slot;
    cancel_combine();
    if (s_progress && s_game && src_slot >= 0 && dst_slot >= 0 && src_slot != dst_slot &&
        src_slot < 50 && dst_slot < 50) {
        const int src_idx = mounted_index_of_value(g_AyaInventoryItems[src_slot]);
        const int dst_idx = mounted_index_of_value(g_AyaInventoryItems[dst_slot]);
        if (src_idx >= 0 && (unsigned)src_idx < s_progress->held &&
            dst_idx >= 0 && (unsigned)dst_idx < s_progress->held &&
            s_progress->pocket[src_idx].item == src_item) {
            const uint16_t dst_item = s_progress->pocket[dst_idx].item;
            const PeReCombineRecipe *r = combine_recipe_of(src_item, dst_item);
            if (r && r->result) {
                const uint16_t qa = (r->item_a == src_item ? r->qty_a : r->qty_b);
                const uint16_t qb = (r->item_a == src_item ? r->qty_b : r->qty_a);
                const uint16_t qout = r->result_qty ? r->result_qty : 1;
                const PeReProgress before = *s_progress;
                if (!pe_re_lose(s_progress, src_item, qa ? qa : 1) &&
                    !pe_re_lose(s_progress, dst_item, qb ? qb : 1) &&
                    !pe_re_give(s_progress, r->result, qout)) {
                    char made_name[48] = "";
                    if (pe_re_play_item_name(s_game, r->result, made_name, sizeof made_name) || !made_name[0])
                        snprintf(made_name, sizeof made_name, "Item %02X", (unsigned)r->result);
                    sync_pocket();
                    Menu_PlayConfirmSound();
                    char msg[96];
                    snprintf(msg, sizeof msg, "Combined into %s.", made_name);
                    pe_toast(msg);
                    return s_orig_update ? s_orig_update(panel, POCKET_CANCEL) : 1;
                }
                *s_progress = before;               /* atomic rollback: never lose an item */
                sync_pocket();
                Menu_PlayCancelSound();
                pe_toast("Not enough room to combine.");
                return s_orig_update ? s_orig_update(panel, POCKET_CANCEL) : 1;
            }
        }
    }
    Menu_PlayCancelSound();
    pe_toast("Combine cancelled.");
    return s_orig_update ? s_orig_update(panel, POCKET_CANCEL) : 1;
}

static int pocket_menu_step(MenuWidgetNode *panel, unsigned int flags) {
    if (!(flags & POCKET_ACCEPT) || !s_action_list || s_action_slot < 0 || !s_progress || !s_game) {
        if (flags & POCKET_CANCEL) clear_action_popup();
        return s_orig_update ? s_orig_update(panel, flags) : 1;
    }

    const int row = s_action_list->cursor_y;
    if (row == 1) {                                 /* Move: native PE1 bag move */
        clear_action_popup();
        return s_orig_update ? s_orig_update(panel, flags) : 1;
    }

    const int val = s_action_slot < 50 ? g_AyaInventoryItems[s_action_slot] : 0;
    const int idx = mounted_index_of_value(val);
    if (idx < 0 || (unsigned)idx >= s_progress->held)
        return s_orig_update ? s_orig_update(panel, flags) : 1;

    const PeReHeld h = s_progress->pocket[idx];
    const PeReItemRules *rules = pe_re_item_rules(s_game);
    char name[48] = "";
    if (pe_re_play_item_name(s_game, h.item, name, sizeof name) || !name[0])
        snprintf(name, sizeof name, "Item %02X", (unsigned)h.item);

    if (row == 0) {                                 /* Use */
        PeReHealSpec spec;
        memset(&spec, 0, sizeof spec);
        if (rules && rules->heal_spec && rules->heal_spec(h.item, &spec) && spec.usable_in_field) {
            char msg[128] = "";
            const ReHost *host = re_host();
            const int rc = host && host->player_recover
                               ? host->player_recover(spec.heal_pct, spec.cure_poison, 0, msg, sizeof msg)
                               : 0;
            if (rc > 0) {
                pe_re_lose(s_progress, h.item, 1);
                if (spec.ranked && s_progress->run.recoveries < 0xFFFF) s_progress->run.recoveries++;
                sync_pocket();
                Menu_PlayConfirmSound();
                pe_toast(msg[0] ? msg : "Recovered.");
                clear_action_popup();
                return s_orig_update ? s_orig_update(panel, POCKET_CANCEL) : 1;
            }
            Menu_PlayCancelSound();
            pe_toast(msg[0] ? msg : "No need to use that now.");
            return 1;
        }
        Menu_PlayConfirmSound();
        char msg[112];
        snprintf(msg, sizeof msg, "%s: use at a door, puzzle, or typewriter with Square/Cross.", name);
        pe_toast(msg);
        clear_action_popup();
        return s_orig_update ? s_orig_update(panel, POCKET_CANCEL) : 1;
    }

    if (row == 2) {                                 /* Discard */
        const PeReItemCategory cat = rules && rules->category ? rules->category(h.item) : PE_RE_CAT_MISC;
        if (cat == PE_RE_CAT_KEY || cat == PE_RE_CAT_FILE || cat == PE_RE_CAT_UPGRADE ||
            cat == PE_RE_CAT_SAVE_TOKEN) {
            Menu_PlayCancelSound();
            pe_toast("You can't discard that item.");
            return 1;
        }
        pe_re_lose(s_progress, h.item, 0);
        sync_pocket();
        Menu_PlayConfirmSound();
        char msg[96];
        snprintf(msg, sizeof msg, "Discarded %s.", name);
        pe_toast(msg);
        clear_action_popup();
        return s_orig_update ? s_orig_update(panel, POCKET_CANCEL) : 1;
    }

    if (row == POCKET_COMBINE_ROW && s_action_has_combine) {   /* Combine: arm 2-step partner pick */
        s_combine_src_slot = s_action_slot;
        s_combine_src_item = h.item;
        s_combine_dst_slot = -1;
        char tagged[40];
        snprintf(tagged, sizeof tagged, "[MIX] %.20s", name);
        pe_text_from_ascii(s_combine_src_name, sizeof s_combine_src_name, tagged);
        Menu_PlayConfirmSound();
        char msg[128];
        snprintf(msg, sizeof msg, "Combine %s with... (pick bright partner, or select %s / close to cancel)", name, name);
        pe_toast(msg);
        clear_action_popup();
        return s_orig_update ? s_orig_update(panel, POCKET_CANCEL) : 1;
    }

    return s_orig_update ? s_orig_update(panel, flags) : 1;
}

static int on_text_lookup(void *ctx, void *user) {
    PeHookTextLookup *lookup = ctx;
    (void)user;
    if (!lookup || !lookup->text || !s_progress) return 0;
    if (lookup->table == 4 && s_draw_combine_label) {
        s_draw_combine_label = 0;
        *lookup->text = (void *)s_combine_label;
        return 0;
    }
    if (lookup->table != 8) return 0;
    const void *rec = pe_re_named_record();
    const int i = mounted_index_of_record(rec);
    if (i >= 0 && s_name[i][0]) {
        if (s_combine_src_slot >= 0 && s_combine_src_slot < 50 && s_combine_src_name[0] &&
            g_AyaInventoryItems[s_combine_src_slot] == s_mounted[i]) {
            *lookup->text = (void *)s_combine_src_name;
            return 0;
        }
        *lookup->text = (void *)s_name[i];
        return 0;
    }
    const int k = mounted_ammo_index_of_record(rec);
    if (k >= 0 && s_ammo_name[k][0]) *lookup->text = (void *)s_ammo_name[k];
    return 0;
}

static int on_item_action_row(void *ctx, void *user) {
    PeHookItemActionRow *a = ctx;
    (void)user;
    if (!a || !s_action_has_combine || a->list != s_action_list) return 0;
    if (a->row == POCKET_COMBINE_ROW) {
        a->row = 1;                 /* render via Menu_ContextPick(1) (never dimmed) with "Combine" text */
        s_draw_combine_label = 1;
    }
    return 0;
}

static int on_inventory_row(void *ctx, void *user) {
    PeHookInventoryRow *row = ctx;
    (void)user;
    if (!row || !row->dimmed || !s_progress || row->slot < 0 || row->slot >= 50) return 0;
    /* Only operate on Aya's own bag list (never Wayne's storage or secondary panes). */
    if (g_InvItemPtr != g_AyaInventoryItems) return 0;
    const int val = g_AyaInventoryItems[row->slot];
    const int idx = mounted_index_of_value(val);
    const int aidx = mounted_ammo_index_of_value(val);
    if (row->node && row->node->grid_width > 0) {
        const int cur = row->node->grid_width * (row->node->scroll_y + row->node->cursor_y) + row->node->cursor_x;
        if (row->slot == cur) {
            uint16_t item = 0;
            char raw[48] = "";
            s_hover_label[0] = 0;
            if (idx >= 0 && (unsigned)idx < s_progress->held) {
                item = s_progress->pocket[idx].item;
                if (pe_re_play_item_name(s_game, item, raw, sizeof raw) || !raw[0])
                    snprintf(raw, sizeof raw, "Item %02X", (unsigned)item);
                const char *pfx = (s_combine_src_slot == row->slot) ? "[MIX] " : "";
                if (s_progress->pocket[idx].count > 1 && s_progress->pocket[idx].count < 255)
                    snprintf(s_hover_label, sizeof s_hover_label, "%s%.22s x%u", pfx, raw,
                             (unsigned)s_progress->pocket[idx].count);
                else
                    snprintf(s_hover_label, sizeof s_hover_label, "%s%.26s", pfx, raw);
            } else if (aidx >= 0) {
                item = s_ammo_item[aidx];
                if (pe_re_play_item_name(s_game, item, raw, sizeof raw) || !raw[0])
                    snprintf(raw, sizeof raw, "Ammo %02X", (unsigned)item);
                snprintf(s_hover_label, sizeof s_hover_label, "%.22s x%d", raw, s_ammo_count[aidx]);
            } else if (val >= 0x100 && val < 0x180) {
                const int witem = pe_re_weapon_item(&g_InventoryRuntime.equipment[val - 0x100]);
                if (witem > 0) {
                    item = (uint16_t)witem;
                    if (pe_re_play_item_name(s_game, item, raw, sizeof raw) || !raw[0])
                        snprintf(raw, sizeof raw, "Weapon %02X", (unsigned)item);
                    snprintf(s_hover_label, sizeof s_hover_label, "%.26s", raw);
                }
            }
            s_hover_item = item;
            s_hover_seen = 2;
        }
    }
    if (s_combine_src_slot >= 0) {
        /* While picking a Combine partner, highlight ONLY valid partners and dim everything else. */
        if (row->slot != s_combine_src_slot && idx >= 0 && (unsigned)idx < s_progress->held &&
            combine_result_of(s_combine_src_item, s_progress->pocket[idx].item)) {
            *row->dimmed = 0;
        } else {
            *row->dimmed = 1;
        }
        return 0;
    }
    if (idx >= 0 || aidx >= 0) *row->dimmed = 0;
    return 0;
}

static int on_item_actions(void *ctx, void *user) {
    PeHookItemActions *a = ctx;
    (void)user;
    /* Always reset prior popup state first so an earlier RE2 popup can never leak its
     * 4th "Combine" row label into a non-RE2 PE1 popup that reuses the same widget node. */
    clear_action_popup();
    if (!a || !a->panel || !a->list || a->list_id != 0 || !s_progress || pe_in_battle() ||
        a->slot < 0 || a->slot >= 50)
        return 0;
    if (s_combine_src_slot >= 0) {
        /* Second step of RE2 manual Combine: commit (or cancel) immediately on partner selection. */
        s_orig_update = a->panel->update;
        s_action_list = a->list;
        s_action_slot = a->slot;
        s_action_has_combine = 0;
        s_combine_dst_slot = a->slot;
        a->panel->update = combine_commit_step;
        return 0;
    }
    const int idx = mounted_index_of_value(g_AyaInventoryItems[a->slot]);
    if (idx >= 0) {
        s_orig_update = a->panel->update;
        s_action_list = a->list;
        s_action_slot = a->slot;
        s_action_has_combine = has_any_combine_partner((unsigned)idx);
        if (s_action_has_combine) {
            pe_text_from_ascii(s_combine_label, sizeof s_combine_label, "Combine");
            a->list->y_limit = POCKET_COMBINE_ROW + 1;
            a->list->visible_rows = POCKET_COMBINE_ROW + 1;
            a->list->visible_rows_mirror = POCKET_COMBINE_ROW + 1;
            a->panel->visible_rows += POCKET_ROW_HEIGHT;
        }
        a->panel->update = pocket_menu_step;
        return 0;
    }
    if (mounted_ammo_index_of_value(g_AyaInventoryItems[a->slot]) >= 0) {
        s_orig_update = a->panel->update;
        s_action_list = a->list;
        s_action_slot = a->slot;
        s_action_has_combine = 0;
        a->panel->update = ammo_menu_step;
    }
    return 0;
}

static int on_inventory_sorted(void *ctx, void *user) {
    (void)ctx, (void)user;
    if (s_combine_src_slot >= 0) cancel_combine();
    return 0;
}

static int on_save_inventory(void *ctx, void *user) {
    (void)user;
    if (!s_progress) return 0;
    if (*(const int *)ctx) { sync_pocket(); sync_ammo(); }
    else unmount_all();
    return 0;
}

static int on_equipment_guard(void *ctx, void *user) {
    (void)user;
    const PeHookEquipmentGuard *guard = ctx;
    if (!guard || !s_progress) return 0;
    if (guard->kind == 0 || guard->kind == 3)
        return mounted_index_of_value(guard->value) >= 0 || mounted_ammo_index_of_value(guard->value) >= 0;
    if (guard->kind == 1)
        return mounted_index_of_record(guard->record) >= 0 || mounted_ammo_index_of_record(guard->record) >= 0;
    return 0;
}

/* Runs every frame (including while PE1's native inventory menu is open, when weapon_loadout
 * is paused because field_free() is 0) to keep the RE2 TIM preview pill and Combine cancel live. */
static int on_frame(void *ctx, void *user) {
    (void)ctx, (void)user;
    if (!s_progress || !s_game) return 0;
    const ReHost *host = re_host();
    const int menu_up = host && host->native_menu_active && host->native_menu_active();
    if (s_combine_src_slot >= 0 && !menu_up) cancel_combine();
    if (menu_up && !pe_in_battle() && s_hover_seen > 0 && s_hover_item) {
        s_hover_seen--;
        pe_re_ui_pe1_item_preview(s_game, s_hover_item, s_hover_label);
    } else if (!menu_up || pe_in_battle() || s_hover_seen == 0 || !s_hover_item) {
        s_hover_item = 0;
        s_hover_seen = 0;
        pe_re_ui_pe1_item_preview(NULL, 0, NULL);
    }
    return 0;
}

void pe_re_pocket_loadout(const char *game, PeReProgress *progress) {
    s_game = game;
    s_progress = progress;
    sync_pocket();
    sync_ammo();
}

void pe_re_pocket_sync_now(void) {
    sync_pocket();
    sync_ammo();
}

int pe_re_pocket_free_bag_slots(void) {
    if (!pe_save_loaded()) return -1;
    const int limit = Inv_GetAyaSlotLimit() < 50 ? Inv_GetAyaSlotLimit() : 50;
    int free_slots = 0;
    for (int j = 0; j < limit; j++)
        if (!g_AyaInventoryItems[j]) free_slots++;
    return free_slots;
}

void pe_re_pocket_unload(int inventory_replaced) {
    pe_re_ui_pe1_item_preview(NULL, 0, NULL);
    s_hover_item = 0;
    s_hover_seen = 0;
    s_hover_label[0] = 0;
    if (s_progress && !inventory_replaced) unmount_all();
    else {
        memset(s_mounted, 0, sizeof s_mounted);
        memset(s_item, 0, sizeof s_item);
        memset(s_count, 0, sizeof s_count);
        memset(s_battle_heal, 0, sizeof s_battle_heal);
        memset(s_battle_ranked, 0, sizeof s_battle_ranked);
        memset(s_name, 0, sizeof s_name);
        memset(s_ammo_mounted, 0, sizeof s_ammo_mounted);
        memset(s_ammo_item, 0, sizeof s_ammo_item);
        memset(s_ammo_type, 0, sizeof s_ammo_type);
        memset(s_ammo_count, 0, sizeof s_ammo_count);
        memset(s_ammo_name, 0, sizeof s_ammo_name);
    }
    cancel_combine();
    s_orig_update = NULL;
    s_action_list = NULL;
    s_action_slot = -1;
    s_action_has_combine = 0;
    s_draw_combine_label = 0;
    s_progress = NULL;
    s_game = NULL;
}

void pe_re_pocket_hooks(void) {
    pe_hook_add(PE_HOOK_TEXT_LOOKUP, on_text_lookup, NULL, PE_PRIORITY_LATE, "pe_re_play");
    pe_hook_add(PE_HOOK_ITEM_ACTION_ROW, on_item_action_row, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_hook_add(PE_HOOK_INVENTORY_ROW, on_inventory_row, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_hook_add(PE_HOOK_ITEM_ACTIONS, on_item_actions, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_hook_add(PE_HOOK_INVENTORY_SORTED, on_inventory_sorted, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_hook_add(PE_HOOK_FRAME, on_frame, NULL, PE_PRIORITY_LATE, "pe_re_play");
    pe_hook_add(PE_HOOK_SAVE_INVENTORY, on_save_inventory, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_hook_add(PE_HOOK_EQUIPMENT_GUARD, on_equipment_guard, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
}
