/* Imported-game pocket items mounted directly inside Aya's native PE1 bag (pe_re_pocket_pe1.h).
 * Mirrors PeReProgress.pocket[] into g_InventoryRuntime.equipment[] slots (kind = 10 usable item)
 * so Aya's Triangle inventory displays the real RE2 item names (Herb G, Herb R, First Aid Spray,
 * Ink Ribbon x2, Spade Key, etc.), takes real bag slots (with PE1's Key Item Pocket disabled),
 * and supports Use, Move, Discard, and Combine directly from Aya's native item popup. */
#include "pe_re_pocket_pe1.h"
#include "pe_re_item_rules.h"
#include "pe_re_play_runtime.h"
#include "pe_re_rules.h"
#include "pe_re_weapon_names.h"
#include "re_host.h"

#include "pe_game.h"
#include "pe_gametext.h"
#include "pe_hooks.h"
#include "pe_mod_host.h"
#include "pe1/inventory.h"
#include "pe1/inventory_slots.h"
#include "pe1/item_ids.h"
#include "pe1/menu_sound.h"
#include "pe1/menu_widget.h"

#include <stdio.h>
#include <string.h>

#define POCKET_NAME_CHARS 28
#define POCKET_ACCEPT     0x10000u
#define POCKET_CANCEL     0x40u

static const char *s_game;
static PeReProgress *s_progress;

/* One mounted PE1 equipment record (0x100 + eq_idx) per PeReProgress.pocket[] entry. */
static int s_mounted[PE_RE_POCKET_MAX];
static uint16_t s_item[PE_RE_POCKET_MAX];
static uint16_t s_count[PE_RE_POCKET_MAX];
static unsigned char s_name[PE_RE_POCKET_MAX][POCKET_NAME_CHARS + 1];

/* Active item-action popup state when Aya opens Use / Move / Discard on a mounted RE2 item. */
static int (*s_orig_update)(MenuWidgetNode *, unsigned int);
static MenuWidgetNode *s_action_list;
static int s_action_slot = -1;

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
    s_name[i][0] = 0;
}

static void unmount_all(void) {
    for (unsigned i = 0; i < PE_RE_POCKET_MAX; i++) remove_mounted(i);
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

static int mount_slot(unsigned i, const PeReHeld *h) {
    const int eq = find_free_eq_slot();
    const int bag = find_free_bag_slot();
    if (eq < 0 || bag < 0) return 0;
    const PeReItemRules *rules = pe_re_item_rules(s_game);
    const PeReItemCategory cat = rules && rules->category ? rules->category(h->item) : PE_RE_CAT_MISC;
    ItemDataRecord *r = &g_InventoryRuntime.equipment[eq];
    memset(r, 0, sizeof *r);
    r->itemId = ITEM_MEDICINE_1;
    r->kind = 10;                                   /* usable item in PE1's native item panel */
    r->iconId = (u8)(cat == PE_RE_CAT_RECOVERY ? 0x0A : 0x0B);
    g_AyaInventoryItems[bag] = (s16)(0x100 + eq);
    s_mounted[i] = 0x100 + eq;
    s_item[i] = h->item;
    s_count[i] = h->count;
    format_name(i, h->item, h->count);
    return 1;
}

static void sync_pocket(void) {
    if (!s_progress || !s_game) return;
    const unsigned held = s_progress->held < PE_RE_POCKET_MAX ? s_progress->held : PE_RE_POCKET_MAX;
    for (unsigned i = 0; i < PE_RE_POCKET_MAX; i++) {
        if (i >= held) {
            if (s_mounted[i]) remove_mounted(i);
            continue;
        }
        const PeReHeld *h = &s_progress->pocket[i];
        if (!h->item) {
            if (s_mounted[i]) remove_mounted(i);
            continue;
        }
        if (s_mounted[i]) {
            /* Verify it is still present in Aya's bag and matches item/count. */
            int in_bag = 0;
            for (int j = 0; j < 50; j++)
                if (g_AyaInventoryItems[j] == s_mounted[i]) { in_bag = 1; break; }
            if (!in_bag || s_item[i] != h->item) {
                remove_mounted(i);
            } else if (s_count[i] != h->count) {
                s_count[i] = h->count;
                format_name(i, h->item, h->count);
                continue;
            } else {
                continue;
            }
        }
        mount_slot(i, h);
    }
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

static int find_combine_partner(unsigned idx, uint16_t *out_partner, uint16_t *out_result) {
    if (!s_progress || !s_game || idx >= s_progress->held) return 0;
    const PeReItemRules *rules = pe_re_item_rules(s_game);
    if (!rules || !rules->combine_recipe) return 0;
    const uint16_t a = s_progress->pocket[idx].item;
    for (unsigned j = 0; j < s_progress->held && j < PE_RE_POCKET_MAX; j++) {
        if (j == idx) continue;
        const uint16_t b = s_progress->pocket[j].item;
        const PeReCombineRecipe *r = rules->combine_recipe(a, b);
        if (r && r->result) {
            if (out_partner) *out_partner = b;
            if (out_result) *out_result = r->result;
            return 1;
        }
    }
    return 0;
}

static int pocket_menu_step(MenuWidgetNode *panel, unsigned int flags) {
    if (!(flags & POCKET_ACCEPT) || !s_action_list || s_action_slot < 0 || !s_progress || !s_game)
        return s_orig_update ? s_orig_update(panel, flags) : 1;

    const int row = s_action_list->cursor_y;
    if (row == 1) return s_orig_update ? s_orig_update(panel, flags) : 1;   /* Move: native PE1 bag move */

    const int val = s_action_slot < 50 ? g_AyaInventoryItems[s_action_slot] : 0;
    const int idx = mounted_index_of_value(val);
    if (idx < 0 || (unsigned)idx >= s_progress->held)
        return s_orig_update ? s_orig_update(panel, flags) : 1;

    const PeReHeld h = s_progress->pocket[idx];
    const PeReItemRules *rules = pe_re_item_rules(s_game);
    char name[48] = "";
    if (pe_re_play_item_name(s_game, h.item, name, sizeof name) || !name[0])
        snprintf(name, sizeof name, "Item %02X", (unsigned)h.item);

    if (row == 0) {                                 /* Use (or Combine for non-healable combinables like Herb R) */
        PeReHealSpec spec;
        memset(&spec, 0, sizeof spec);
        if (rules && rules->heal_spec && rules->heal_spec(h.item, &spec) && spec.usable_in_field) {
            char msg[128] = "";
            const ReHost *host = re_host();
            const int rc = host && host->player_recover ? host->player_recover(spec.heal_pct, spec.cure_poison, 0, msg, sizeof msg) : 0;
            if (rc > 0) {
                pe_re_lose(s_progress, h.item, 1);
                if (spec.ranked && s_progress->run.recoveries < 0xFFFF) s_progress->run.recoveries++;
                sync_pocket();
                Menu_PlayConfirmSound();
                pe_toast(msg[0] ? msg : "Recovered.");
                return s_orig_update ? s_orig_update(panel, POCKET_CANCEL) : 1;
            }
            Menu_PlayCancelSound();
            pe_toast(msg[0] ? msg : "No need to use that now.");
            return 1;
        }
        uint16_t partner = 0, made = 0;
        if (find_combine_partner((unsigned)idx, &partner, &made)) {
            char made_name[48] = "";
            if (pe_re_play_item_name(s_game, made, made_name, sizeof made_name) || !made_name[0])
                snprintf(made_name, sizeof made_name, "Item %02X", (unsigned)made);
            pe_re_lose(s_progress, h.item, 1);
            pe_re_lose(s_progress, partner, 1);
            pe_re_give(s_progress, made, 1);
            sync_pocket();
            Menu_PlayConfirmSound();
            char msg[96];
            snprintf(msg, sizeof msg, "Combined into %s.", made_name);
            pe_toast(msg);
            return s_orig_update ? s_orig_update(panel, POCKET_CANCEL) : 1;
        }
        Menu_PlayConfirmSound();
        char msg[112];
        snprintf(msg, sizeof msg, "%s: use at a door, puzzle, or typewriter with Square/Cross.", name);
        pe_toast(msg);
        return s_orig_update ? s_orig_update(panel, POCKET_CANCEL) : 1;
    }

    if (row == 2) {                                 /* Discard */
        const PeReItemCategory cat = rules && rules->category ? rules->category(h.item) : PE_RE_CAT_MISC;
        if (cat == PE_RE_CAT_KEY || cat == PE_RE_CAT_FILE) {
            Menu_PlayCancelSound();
            pe_toast("You can't discard a key item.");
            return 1;
        }
        pe_re_lose(s_progress, h.item, 0);
        sync_pocket();
        Menu_PlayConfirmSound();
        char msg[96];
        snprintf(msg, sizeof msg, "Discarded %s.", name);
        pe_toast(msg);
        return s_orig_update ? s_orig_update(panel, POCKET_CANCEL) : 1;
    }

    return s_orig_update ? s_orig_update(panel, flags) : 1;
}

static int on_text_lookup(void *ctx, void *user) {
    PeHookTextLookup *lookup = ctx;
    (void)user;
    if (!lookup || lookup->table != 8 || !lookup->text || !s_progress) return 0;
    const int i = mounted_index_of_record(pe_re_named_record());
    if (i < 0 || !s_name[i][0]) return 0;
    *lookup->text = (void *)s_name[i];
    return 0;
}

static int on_inventory_row(void *ctx, void *user) {
    PeHookInventoryRow *row = ctx;
    (void)user;
    if (!row || !row->dimmed || !s_progress || row->slot < 0 || row->slot >= 50) return 0;
    if (mounted_index_of_value(g_AyaInventoryItems[row->slot]) >= 0) *row->dimmed = 0;
    return 0;
}

static int on_item_actions(void *ctx, void *user) {
    PeHookItemActions *a = ctx;
    (void)user;
    if (!a || !a->panel || !a->list || a->list_id != 0 || !s_progress || a->slot < 0 || a->slot >= 50) return 0;
    if (mounted_index_of_value(g_AyaInventoryItems[a->slot]) < 0) return 0;
    s_orig_update = a->panel->update;
    s_action_list = a->list;
    s_action_slot = a->slot;
    a->panel->update = pocket_menu_step;
    return 0;
}

static int on_save_inventory(void *ctx, void *user) {
    (void)user;
    if (!s_progress) return 0;
    if (*(const int *)ctx) sync_pocket();
    else unmount_all();
    return 0;
}

static int on_equipment_guard(void *ctx, void *user) {
    (void)user;
    const PeHookEquipmentGuard *guard = ctx;
    if (!guard || !s_progress) return 0;
    if (guard->kind == 0 || guard->kind == 3) return mounted_index_of_value(guard->value) >= 0;
    if (guard->kind == 1) return mounted_index_of_record(guard->record) >= 0;
    return 0;
}

void pe_re_pocket_loadout(const char *game, PeReProgress *progress) {
    s_game = game;
    s_progress = progress;
    sync_pocket();
}

void pe_re_pocket_unload(int inventory_replaced) {
    if (s_progress && !inventory_replaced) unmount_all();
    else {
        memset(s_mounted, 0, sizeof s_mounted);
        memset(s_item, 0, sizeof s_item);
        memset(s_count, 0, sizeof s_count);
        memset(s_name, 0, sizeof s_name);
    }
    s_orig_update = NULL;
    s_action_list = NULL;
    s_action_slot = -1;
    s_progress = NULL;
    s_game = NULL;
}

void pe_re_pocket_hooks(void) {
    pe_hook_add(PE_HOOK_TEXT_LOOKUP, on_text_lookup, NULL, PE_PRIORITY_LATE, "pe_re_play");
    pe_hook_add(PE_HOOK_INVENTORY_ROW, on_inventory_row, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_hook_add(PE_HOOK_ITEM_ACTIONS, on_item_actions, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_hook_add(PE_HOOK_SAVE_INVENTORY, on_save_inventory, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_hook_add(PE_HOOK_EQUIPMENT_GUARD, on_equipment_guard, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
}
