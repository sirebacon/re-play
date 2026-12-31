/* Imported-game pocket items mounted directly inside Aya's native PE1 bag (pe_re_pocket_pe1.h).
 * Mirrors PeReProgress.pocket[] into g_InventoryRuntime.equipment[] slots (kind = 10 usable item)
 * so Aya's Triangle inventory displays the real RE2 item names (Herb G, Herb R, First Aid Spray,
 * Ink Ribbon x2, Spade Key, etc.), takes real bag slots (with PE1's Key Item Pocket disabled),
 * and supports Use, Move, Discard, and RE2-style 2-step manual Combine directly from Aya's native
 * item popup. */
#include "pe_re_ammo_types.h"
#include "pe_re_bag_room.h"
#include "pe_re_inv.h"
#include "pe_re_pocket_pe1.h"
#include "ammo_types_api.h"
#include "pe_re_gear.h"
#include "pe_re_item_rules.h"
#include "pe_re_look_pe1.h"
#include "pe_re_play_runtime.h"
#include "pe_re_rules.h"
#include "pe_re_row_fit.h"
#include "pe_re_row_icon.h"
#include "pe_re_told.h"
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
static const unsigned char *s_row_label;                 /* the next action PE names is called this instead */
static int s_action_use;                                 /* the first action is ours, where PE has a dimmed Reload */
static unsigned char s_combine_label[16], s_use_label[8], s_check_label[8];

/* RE2's Check, the last action of anything the game says something of (pe_re_look_pe1.h). */
static uint16_t s_check_item;
static int s_check_row;
static int (*s_check_update)(MenuWidgetNode *, unsigned int);   /* what the other actions do */
static MenuWidgetNode *s_looked_panel, *s_looked_list;           /* the actions, kept still while it is up */
static int (*s_looked_update)(MenuWidgetNode *, unsigned int);
static int (*s_looked_close)(MenuWidgetNode *, unsigned int);

/* Highlighted RE2 item/weapon/ammo in Aya's native PE1 bag (for full-color RE2 TIM preview). */
static uint16_t s_hover_item, s_hover_made;      /* and what it would make with the one chosen, 0 for nothing */
static char s_hover_label[64];
static int s_hover_seen;

/* What a record of ours is made with. PE frees a used item's record by its icon alone and may give it to the next gun
 * found, so the number in s_mounted says nothing on its own: a record is ours while it is still the kind we made.
 * PE's own bag never keeps kinds 10 and 11 in one (they are its numbered items). */
#define KIND_HEAL 10
#define KIND_OTHER 11
#define ICON_HEAL 0x0A
#define ICON_OTHER 0x0B
#define ICON_AMMO 0x01
#define USE_IN_ROOM 1        /* ItemDataRecord.flags, as Inv_RebuildSelectableMask reads them */
#define USE_IN_FIGHT 2

static ItemDataRecord *record_of(int value, int kind) {
    if (value < 0x100 || value >= 0x180) return NULL;
    ItemDataRecord *r = &g_InventoryRuntime.equipment[value - 0x100];
    return r->kind == kind ? r : NULL;
}
static ItemDataRecord *pocket_record(unsigned i) { return record_of(s_mounted[i], s_battle_heal[i] ? KIND_HEAL : KIND_OTHER); }
static int in_bag(int value) {
    for (int j = 0; j < 50; j++) if (g_AyaInventoryItems[j] == value) return 1;
    return 0;
}

static void cancel_combine(void) {
    s_combine_src_slot = -1;
    s_combine_src_item = 0;
    s_combine_dst_slot = -1;
}

/* Take a record of ours out of every list and free it */
static void drop_record(int value, ItemDataRecord *r) {
    for (int j = 0; j < 50; j++) if (g_AyaInventoryItems[j] == value) g_AyaInventoryItems[j] = 0;
    for (int j = 0; j < 100; j++) if (g_InventoryRuntime.storage[j] == value) g_InventoryRuntime.storage[j] = 0;
    for (int j = 0; j < 82; j++) if (g_InventoryRuntime.specialStorage[j] == value) g_InventoryRuntime.specialStorage[j] = 0;
    memset(r, 0, sizeof *r);
}

static void forget_mounted(unsigned i) {
    s_mounted[i] = 0;
    s_item[i] = 0;
    s_count[i] = 0;
    s_battle_heal[i] = 0;
    s_battle_ranked[i] = 0;
    s_name[i][0] = 0;
}

static void remove_mounted(unsigned i) {
    ItemDataRecord *r = pocket_record(i);
    if (r) drop_record(s_mounted[i], r);
    forget_mounted(i);
}

static void remove_ammo_mounted(unsigned k) {
    ItemDataRecord *r = record_of(s_ammo_mounted[k], KIND_OTHER);
    if (r) drop_record(s_ammo_mounted[k], r);
    if (s_ammo_mounted[k]) pe_re_ammo_types_own_row(s_ammo_type[k], 0);
    s_ammo_mounted[k] = 0;
    s_ammo_item[k] = 0;
    s_ammo_type[k] = NULL;
    s_ammo_count[k] = 0;
    s_ammo_name[k][0] = 0;
}

/* PE's battle menu threw a herb or spray away: it left the bag and its record was freed (or is another item's by now).
 * It leaves the pocket too, once. One only moved out of the bag keeps its record and stays hers. */
static void take_used(void) {
    if (!s_progress) return;
    for (unsigned i = 0; i < PE_RE_POCKET_MAX; i++) {
        if (!s_mounted[i] || !s_battle_heal[i]) continue;
        const ItemDataRecord *r = pocket_record(i);
        if (r && (r->iconId || in_bag(s_mounted[i]))) continue;
        const uint16_t item = s_item[i];
        forget_mounted(i);
        pe_re_lose(s_progress, item, 1);
    }
}

/* A battle turn taken back puts the item in the bag again but leaves its record free: PE would give it away */
static void keep_restored(void) {
    for (unsigned i = 0; i < PE_RE_POCKET_MAX; i++) {
        ItemDataRecord *r = s_mounted[i] && s_battle_heal[i] ? pocket_record(i) : NULL;
        if (r && !r->iconId && in_bag(s_mounted[i])) r->iconId = ICON_HEAL;
    }
}

static void unmount_all(void) {
    take_used();
    for (unsigned i = 0; i < PE_RE_POCKET_MAX; i++) remove_mounted(i);
    for (unsigned k = 0; k < POCKET_AMMO_MAX; k++) remove_ammo_mounted(k);
}

static int find_free_eq_slot(void) {
    for (int eq = 0; eq < 128; eq++) {
        if (!g_InventoryRuntime.equipment[eq].iconId && !in_bag(0x100 + eq)) return eq;   /* PE's own test for a free one */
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

static int letters(const char *text) { return (int)strlen(text); }

/* `raw` in `room`, by `size`, without its brackets or "&", which PE's font lacks: "Mixed Herb (G+R)" is "Mixed Herb G+R"
 * where that fits, else "Mixed G+R"; "Green Stone (right piece)" is "Green right". What tells two of them apart stays. */
static void plain_name(char *raw, int room, int (*size)(const char *)) {
    char inside[48] = "";
    for (char *c = raw; *c; c++) if (*c == '&') *c = '+';
    char *open = strstr(raw, " (");
    if (!open) return;
    snprintf(inside, sizeof inside, "%s", open + 2);
    inside[strcspn(inside, ")")] = 0;
    *open = 0;
    if (size(raw) + size(" ") + size(inside) > room) inside[strcspn(inside, " ")] = 0;
    char *last = strrchr(raw, ' ');
    if (last && size(raw) + size(" ") + size(inside) > room) *last = 0;
    const size_t at = strlen(raw);
    raw[at] = ' ';
    memmove(raw + at + 1, inside, strlen(inside) + 1);     /* never longer than it was */
}

/* A name that stays in its column: the game's short form of it (PeReItemRules.short_name), else it loses its last word, and what is still too long its end. The
 * picture beside the list has the whole name. */
static void row_label(unsigned char *out, unsigned size, char raw[48], unsigned count) {
    char tail[12] = "";
    if (count) snprintf(tail, sizeof tail, " x%u", count);
    const int room = PE_RE_ROW_ITEM - pe_re_row_width(tail);
    const PeReItemRules *rules = pe_re_item_rules(s_game);
    const char *brief = rules && rules->short_name && (pe_re_row_width(raw) > room || strpbrk(raw, "(&")) ? rules->short_name(raw) : NULL;
    if (brief) snprintf(raw, 48, "%s", brief);
    plain_name(raw, room, pe_re_row_width);
    if (count && pe_re_row_width(raw) > room) {
        char *last = strrchr(raw, ' ');
        if (last) *last = 0;
    }
    pe_re_row_cut(raw, room);
    char label[48 + sizeof tail];
    snprintf(label, sizeof label, "%s%s", raw, tail);
    pe_text_from_ascii(out, size, label);
}

static void format_name(unsigned i, uint16_t item, uint16_t count) {
    char raw[48] = "";
    if (pe_re_play_item_name(s_game, item, raw, sizeof raw) || !raw[0])
        snprintf(raw, sizeof raw, "Item %02X", (unsigned)item);
    row_label(s_name[i], sizeof s_name[i], raw, count > 1 && count < 255 ? count : 0);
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
    r->kind = (u8)(battle_heal ? KIND_HEAL : KIND_OTHER);
    r->iconId = (u8)(cat == PE_RE_CAT_RECOVERY ? ICON_HEAL : ICON_OTHER);
    r->flags = (u8)(battle_heal ? USE_IN_ROOM | USE_IN_FIGHT : USE_IN_ROOM);   /* or PE greys Use out */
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
    if (!pe_in_battle()) take_used();                       /* in a fight a turn may still be waiting: on_item_use */
    keep_restored();
    /* The game's own bag item (RE2's Side Pack) grows the case: her bag grows with it, before anything is put in
     * it, so the case's last places have one here too. Only that item and BP's Item Capacity grow it. */
    pe_re_bag_room_set(PE_RE_BAG_ROOM_CASE, pe_re_inv_case_growth(s_progress, pe_re_item_rules(s_game)));
    const unsigned held = s_progress->held < PE_RE_POCKET_MAX ? s_progress->held : PE_RE_POCKET_MAX;
    /* Pass 1: unmount removed or shifted slots first so freed bag slots are immediately
     * available to Pass 2 even when Aya's bag is 100% full. */
    for (unsigned i = 0; i < PE_RE_POCKET_MAX; i++) {
        if (!s_mounted[i]) continue;
        if (i >= held || !s_progress->pocket[i].item || s_item[i] != s_progress->pocket[i].item) {
            remove_mounted(i);
            continue;
        }
        const ItemDataRecord *r = pocket_record(i);
        if (r && !r->iconId && s_battle_heal[i] && pe_in_battle()) continue;   /* waiting for Aya's turn */
        if (!r || !in_bag(s_mounted[i])) remove_mounted(i);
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
    if (pe_re_play_item_name(s_game, item, raw, sizeof raw) || !raw[0])
        snprintf(raw, sizeof raw, "Ammo %02X", (unsigned)item);
    row_label(s_ammo_name[k], sizeof s_ammo_name[k], raw, (unsigned)rounds);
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
    r->kind = KIND_OTHER;
    r->iconId = ICON_AMMO;
    r->flags = USE_IN_ROOM;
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
        if (rounds == 0) pe_re_ammo_types_own_row(type, 1);      /* PE keeps a stack of none in the bag; the source has no such row */
        if (rounds <= 0) continue;
        if (s_ammo_mounted[k]) {
            if (!record_of(s_ammo_mounted[k], KIND_OTHER) || !in_bag(s_ammo_mounted[k]) || s_ammo_item[k] != item) {
                remove_ammo_mounted(k);
            } else {
                if (s_ammo_count[k] != rounds) {
                    s_ammo_count[k] = rounds;
                    if (s_ammo_mounted[k] >= 0x100 && s_ammo_mounted[k] < 0x180)
                        g_InventoryRuntime.equipment[s_ammo_mounted[k] - 0x100].ammo =
                            (u16)(rounds > 999 ? 999 : rounds);
                    format_ammo_name(k, item, rounds);
                }
                pe_re_ammo_types_own_row(type, 1);
                continue;
            }
        }
        pe_re_ammo_types_own_row(type, 1);           /* first: PE's stack of the same rounds gives its slot up */
        if (!mount_ammo_slot(k, item, type, rounds)) pe_re_ammo_types_own_row(type, 0);
    }
}

static int mounted_ammo_index_of_value(int value) {
    if (value < 0x100 || value >= 0x180) return -1;
    for (unsigned k = 0; k < POCKET_AMMO_MAX; k++)
        if (s_ammo_mounted[k] == value && record_of(value, KIND_OTHER)) return (int)k;
    return -1;
}

static int mounted_ammo_index_of_record(const void *rec) {
    if (!rec) return -1;
    for (unsigned k = 0; k < POCKET_AMMO_MAX; k++)
        if (rec == record_of(s_ammo_mounted[k], KIND_OTHER)) return (int)k;
    return -1;
}

static void clear_action_popup(void) {
    s_check_item = 0;
    s_action_has_combine = s_action_use = 0;
    s_row_label = NULL;
    s_action_list = NULL;
    s_action_slot = -1;
}

/* ---- Check ---- */

static int keep_still(MenuWidgetNode *node, unsigned int flags) { (void)node, (void)flags; pe_re_look_heard(); return 1; }

static int check_menu_step(MenuWidgetNode *panel, unsigned int flags) {
    if (!(flags & POCKET_ACCEPT) || !s_check_item || !s_action_list || s_action_list->cursor_y != s_check_row)
        return s_check_update ? s_check_update(panel, flags) : 1;
    char text[PE_RE_TOLD_MAX], name[48] = "";
    const uint16_t item = s_check_item;
    if (pe_re_play_check_words(s_game, item, text, sizeof text)) return 1;
    if (pe_re_play_item_name(s_game, item, name, sizeof name)) name[0] = 0;
    MenuWidgetNode *const list = s_action_list;
    Menu_PlayConfirmSound();
    if (pe_re_look_open(item, name, text)) {
        s_looked_panel = panel, s_looked_list = list, s_looked_update = list->update, s_looked_close = s_orig_update;
        list->update = keep_still;                  /* it has the input, and passes on what it doesn't take */
        s_hover_seen = 0;
    } else {                                        /* the plain look: said as everything else is */
        char plain[PE_RE_TOLD_MAX];
        pe_re_told_plain(text, plain, sizeof plain);
        pe_toast(plain);
        if (s_orig_update) s_orig_update(panel, POCKET_CANCEL);
    }
    pe_re_play_check_done(s_game, item);
    clear_action_popup();
    return 1;
}

/* Over, and the buttons let go: back to the bag, its actions gone. */
static void look_over(int menu_up) {
    if (!s_looked_list || (menu_up && (pe_re_look_up() || pe_re_look_held()))) return;
    pe_re_look_close();
    if (menu_up) {
        s_looked_list->update = s_looked_update;
        if (s_looked_close) s_looked_close(s_looked_panel, POCKET_CANCEL);
        for (unsigned i = 0; i < PE_RE_POCKET_MAX; i++)                      /* it may be called something else now */
            if (s_mounted[i]) format_name(i, s_item[i], s_count[i]);
    }
    s_looked_list = s_looked_panel = NULL;
}

/* One more action under the ones there are, whatever they do */
static void add_check(PeHookItemActions *a, uint16_t item) {
    char text[PE_RE_TOLD_MAX];
    if (!item || pe_re_play_check_words(s_game, item, text, sizeof text)) return;
    pe_text_from_ascii(s_check_label, sizeof s_check_label, "Check");
    s_check_item = item, s_check_row = a->list->y_limit;
    a->list->y_limit++, a->list->visible_rows++, a->list->visible_rows_mirror++;
    a->panel->visible_rows += POCKET_ROW_HEIGHT;
    if (!s_action_list) s_orig_update = a->panel->update, s_action_list = a->list, s_action_slot = a->slot;
    s_check_update = a->panel->update;
    a->panel->update = check_menu_step;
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
        if (s_mounted[i] == value && pocket_record(i)) return (int)i;
    return -1;
}
int pe_re_pocket_holds(int value) { return mounted_index_of_value(value) >= 0 || mounted_ammo_index_of_value(value) >= 0; }

static int mounted_index_of_record(const void *rec) {
    if (!rec) return -1;
    for (unsigned i = 0; i < PE_RE_POCKET_MAX; i++)
        if (rec == pocket_record(i)) return (int)i;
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

/* The game's weapon in a bag slot, 0 for anything else */
static uint16_t weapon_in(int value) {
    const int item = value >= 0x100 && value < 0x180 ? pe_re_weapon_item(&g_InventoryRuntime.equipment[value - 0x100]) : 0;
    return item > 0 ? (uint16_t)item : 0;
}

/* What `item` makes with what a bag value stands for: another of the pocket's, or the weapon a part fits. 0: nothing */
static uint16_t made_with(uint16_t item, int value) {
    const int i = mounted_index_of_value(value);
    if (i >= 0) return combine_result_of(item, s_item[i]);
    const PeReItemRules *rules = pe_re_item_rules(s_game);
    const uint16_t weapon = rules && rules->weapon_recipe && item ? weapon_in(value) : 0;
    const PeReCombineRecipe *r = weapon ? rules->weapon_recipe(item, weapon) : NULL;
    return r ? r->result : 0;
}

/* The bag slot of the first thing the one in `slot` goes with, -1 when nothing carried does */
static int partner_of(int slot) {
    const int i = slot >= 0 && slot < 50 ? mounted_index_of_value(g_AyaInventoryItems[slot]) : -1;
    for (int j = 0; i >= 0 && s_game && j < 50; j++)
        if (j != slot && made_with(s_item[i], g_AyaInventoryItems[j])) return j;
    return -1;
}

/* The two are mixed, in full or not at all; the same thing again, or one it doesn't go with, ends the choice. */
static void combine_now(void) {
    const int src_slot = s_combine_src_slot, dst_slot = s_combine_dst_slot;
    const uint16_t src_item = s_combine_src_item;
    char made_name[48] = "", msg[128] = "";
    int done = 0;
    cancel_combine();
    const int apart = src_slot >= 0 && dst_slot >= 0 && src_slot != dst_slot && src_slot < 50 && dst_slot < 50;
    const int src_idx = apart && s_progress && s_game ? mounted_index_of_value(g_AyaInventoryItems[src_slot]) : -1;
    if (src_idx >= 0 && (unsigned)src_idx < s_progress->held && s_progress->pocket[src_idx].item == src_item) {
        const int dst_idx = mounted_index_of_value(g_AyaInventoryItems[dst_slot]);
        const uint16_t weapon = dst_idx < 0 ? weapon_in(g_AyaInventoryItems[dst_slot]) : 0;
        if (weapon && made_with(src_item, g_AyaInventoryItems[dst_slot])) {
            done = pe_re_play_fit_part(s_game, src_item, weapon, msg, sizeof msg);
            sync_pocket();
        } else if (dst_idx >= 0 && (unsigned)dst_idx < s_progress->held) {
            const uint16_t dst_item = s_progress->pocket[dst_idx].item;
            const PeReCombineRecipe *r = combine_recipe_of(src_item, dst_item);
            if (r) {
                const uint16_t qa = r->item_a == src_item ? r->qty_a : r->qty_b, qb = r->item_a == src_item ? r->qty_b : r->qty_a;
                const PeReProgress before = *s_progress;
                done = !pe_re_lose(s_progress, src_item, qa ? qa : 1) && !pe_re_lose(s_progress, dst_item, qb ? qb : 1) &&
                       !pe_re_give(s_progress, r->result, r->result_qty ? r->result_qty : 1);
                if (!done) *s_progress = before;                       /* never lose an item */
                sync_pocket();
                if (pe_re_play_item_name(s_game, r->result, made_name, sizeof made_name) || !made_name[0])
                    snprintf(made_name, sizeof made_name, "Item %02X", (unsigned)r->result);
                if (done) snprintf(msg, sizeof msg, "Combined into %s.", made_name);
                else snprintf(msg, sizeof msg, "Not enough room to combine.");
            }
        }
        if (!msg[0]) snprintf(msg, sizeof msg, "Those don't mix.");
    }
    if (done) Menu_PlayConfirmSound();
    else Menu_PlayCancelSound();
    pe_toast(msg[0] ? msg : "Combine cancelled.");
}

/* For a PE that doesn't say when its actions are ready (on_item_actions_ready): at the next press. */
static int combine_commit_step(MenuWidgetNode *panel, unsigned int flags) {
    (void)flags;
    combine_now();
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
        char msg[128] = "";
        if (pe_re_play_use_here(s_game, h.item, msg, sizeof msg)) sync_pocket();     /* the room waits for it, and goes on as the bag closes */
        else snprintf(msg, sizeof msg, "%s: use at a door, puzzle, or typewriter with Square/Cross.", name);
        Menu_PlayConfirmSound();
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
        Menu_PlayConfirmSound();
        clear_action_popup();
        return s_orig_update ? s_orig_update(panel, POCKET_CANCEL) : 1;
    }

    return s_orig_update ? s_orig_update(panel, flags) : 1;
}

/* PE_HOOK_ITEM_USE: Aya's turn to use the item has come. For one of ours PE has only our record's number, which means
 * nothing to it: give what the item gives, a share of her health as the Battle Recovery box does, and count it as used.
 * One that would do nothing (a Blue Herb with no poison) is kept; the next sync puts it back in the bag. */
static int on_item_use(void *ctx, void *user) {
    int *item = ctx;
    (void)user;
    const int i = item && s_progress && pe_in_battle() ? mounted_index_of_value(*item) : -1;
    if (i < 0 || !s_battle_heal[i]) return 0;
    const PeReItemRules *rules = pe_re_item_rules(s_game);
    PeReHealSpec spec;
    memset(&spec, 0, sizeof spec);
    const uint16_t held = s_item[i];
    const int ranked = s_battle_ranked[i];
    const ReHost *host = re_host();
    char msg[128] = "";
    forget_mounted((unsigned)i);
    if (!pe_re_carries(s_progress, held) || !rules || !rules->heal_spec || !rules->heal_spec(held, &spec) ||
        !host || !host->player_recover)
        return 0;
    if (host->player_recover(spec.heal_pct, spec.cure_poison, 1, msg, sizeof msg) > 0) {
        pe_re_lose(s_progress, held, 1);
        if (ranked && s_progress->run.recoveries < 0xFFFF) s_progress->run.recoveries++;
    }
    if (spec.heal_pct > 0) *item = 0;                       /* PE's own glow for health; its amounts are for its own items */
    if (msg[0]) pe_toast(msg);
    return 0;
}

static int s_cursor_value;                      /* the bag value under the cursor, when its row was last drawn */
static const ItemDataRecord *s_row_record;      /* what the bag row being drawn holds, until its name is looked up */

/* The record a name lookup is for. A PE without the kit's named_record still says which bag row it is about to draw. */
const void *pe_re_record_named(const PeHookTextLookup *lookup) {
    const void *rec = pe_re_named_record();
    if (rec || lookup->table != 8) return rec;
    return s_row_record && s_row_record->itemId == lookup->index + 1 ? s_row_record : NULL;
}
static int on_row_named(void *ctx, void *user) {
    (void)user;
    if (((const PeHookTextLookup *)ctx)->table == 8) s_row_record = NULL;   /* one row, one name */
    return 0;
}

/* An item's name for that line, in the letters PE has and no longer than leaves room for what is said of it */
static void line_name(uint16_t item, char *out, size_t n) {
    enum { MOST = 24 };
    if (pe_re_play_item_name(s_game, item, out, (unsigned)n) || !out[0]) snprintf(out, n, "Item %02X", (unsigned)item);
    const PeReItemRules *rules = pe_re_item_rules(s_game);
    const char *brief = rules && rules->short_name && strlen(out) > MOST ? rules->short_name(out) : NULL;
    if (brief) snprintf(out, n, "%s", brief);
    plain_name(out, MOST, letters);
    if (n > MOST) out[MOST] = 0;
}

/* The line above the list, for the row under the cursor: what one of ours does, not the PE item it stands on */
static void describe(PeHookTextLookup *lookup) {
    static unsigned char text[48];
    const int v = s_cursor_value;
    const int i = mounted_index_of_value(v), k = i < 0 ? mounted_ammo_index_of_value(v) : -1;
    const int mixing = s_combine_src_slot >= 0;
    if (v < 0x100 || v >= 0x180 || (i < 0 && k < 0 && !(mixing && weapon_in(v)))) return;
    if (g_InventoryRuntime.equipment[v - 0x100].itemId != lookup->index + 1) return;
    char say[48] = "", other[48] = "";
    if (mixing) {
        const int same = i >= 0 && s_combine_src_slot < 50 && g_AyaInventoryItems[s_combine_src_slot] == v;
        const uint16_t made = same ? 0 : made_with(s_combine_src_item, v);
        line_name(made ? made : s_combine_src_item, other, sizeof other);
        if (same) snprintf(say, sizeof say, "Combine %.24s with?", other);
        else snprintf(say, sizeof say, "%s %.24s", made ? "Makes" : "Doesn't mix with", other);
        pe_text_from_ascii(text, sizeof text, say);
        *lookup->text = (void *)text;
        return;
    }
    const uint16_t item = i >= 0 ? s_item[i] : s_ammo_item[k];
    const PeReItemRules *rules = pe_re_item_rules(s_game);
    PeReHealSpec spec;
    memset(&spec, 0, sizeof spec);
    if (i >= 0 && s_battle_heal[i] && rules && rules->heal_spec && rules->heal_spec(item, &spec)) {
        const char *cure = !spec.cure_poison ? "" : spec.heal_pct ? " & Cures Poison" : "Cures Poison";
        if (spec.heal_pct >= 100) snprintf(say, sizeof say, "Restores All HP%s", cure);
        else if (spec.heal_pct) snprintf(say, sizeof say, "Restores %d%% HP%s", spec.heal_pct, cure);
        else snprintf(say, sizeof say, "%s", cure);
    } else {
        int with = -1;
        for (int j = 0; i >= 0 && j < 50 && with < 0; j++) if (g_AyaInventoryItems[j] == v) with = partner_of(j);
        const int w = with >= 0 ? mounted_index_of_value(g_AyaInventoryItems[with]) : -1;
        if (with >= 0) {
            line_name(w >= 0 ? s_item[w] : weapon_in(g_AyaInventoryItems[with]), other, sizeof other);
            snprintf(say, sizeof say, "Goes with %.24s", other);
        } else if (i >= 0 && rules && rules->category && rules->category(item) == PE_RE_CAT_KEY) {
            snprintf(say, sizeof say, "Key item: use at locks and puzzles");
        } else if (pe_re_play_item_name(s_game, item, say, sizeof say) || !say[0]) return;
    }
    pe_text_from_ascii(text, sizeof text, say);
    *lookup->text = (void *)text;
}

static int on_text_lookup(void *ctx, void *user) {
    PeHookTextLookup *lookup = ctx;
    (void)user;
    if (!lookup || !lookup->text || !s_progress) return 0;
    if (lookup->table == 12) { describe(lookup); return 0; }
    if (lookup->table == 4 && s_row_label) {
        *lookup->text = (void *)s_row_label;
        s_row_label = NULL;
        return 0;
    }
    if (lookup->table != 8) return 0;
    const void *rec = pe_re_record_named(lookup);
    const int i = mounted_index_of_record(rec);
    if (i >= 0 && s_name[i][0]) {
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
    if (!a || !s_action_list || a->list != s_action_list) return 0;
    s_row_label = s_action_has_combine && a->row == POCKET_COMBINE_ROW ? s_combine_label
                : s_check_item && a->row == s_check_row ? s_check_label
                : s_action_use && a->row == 0 ? s_use_label : NULL;
    if (s_row_label) a->row = 1;    /* render via Menu_ContextPick(1), which is never dimmed */
    return 0;
}

/* The played game's item that a record of PE's stands for, 0 for one of PE's own */
static uint16_t item_of_record(const ItemDataRecord *r) {
    for (unsigned i = 0; i < PE_RE_POCKET_MAX; i++)
        if (s_mounted[i] && s_item[i] && pocket_record(i) == r) return s_item[i];
    for (unsigned k = 0; k < POCKET_AMMO_MAX; k++)
        if (s_ammo_mounted[k] && record_of(s_ammo_mounted[k], KIND_OTHER) == r) return s_ammo_item[k];
    const int weapon = pe_re_weapon_item(r);
    return weapon > 0 ? (uint16_t)weapon : 0;
}

/* PE has just drawn a row's icon, wherever it lists items */
static int on_equip_row(void *ctx, void *user) {
    const PeHookEquipRow *row = ctx;
    (void)user;
    const uint16_t item = row && row->entry && s_progress && s_game ? item_of_record(row->entry) : 0;
    if (item) pe_re_row_icon_draw(s_game, item);
    return 0;
}

/* PE's MenuWidget_GridCellIndex: the row counts from the top of the bag, however far it is scrolled */
static int cursor_slot(const MenuWidgetNode *n) { return n->grid_width * n->cursor_y + n->cursor_x; }

static int on_inventory_row(void *ctx, void *user) {
    PeHookInventoryRow *row = ctx;
    (void)user;
    s_row_record = NULL;
    if (row && s_progress && row->slot >= 0 && row->slot < g_InvSlotLimit && g_InvItemPtr) {
        const int v = g_InvItemPtr[row->slot];
        if (v >= 0x100 && v < 0x180) s_row_record = &g_InventoryRuntime.equipment[v - 0x100];
        const MenuWidgetNode *n = row->node;
        if (n && n->grid_width > 0 && row->slot == cursor_slot(n)) s_cursor_value = v;
    }
    if (!row || !row->dimmed || !s_progress || row->slot < 0 || row->slot >= 50) return 0;
    /* Only operate on Aya's own bag list (never Wayne's storage or secondary panes). */
    if (g_InvItemPtr != g_AyaInventoryItems) return 0;
    const int val = g_AyaInventoryItems[row->slot];
    const int idx = mounted_index_of_value(val);
    const int aidx = mounted_ammo_index_of_value(val);
    if (row->node && row->node->grid_width > 0) {
        if (row->slot == cursor_slot(row->node)) {
            uint16_t item = 0;
            char raw[48] = "";
            s_hover_label[0] = 0;
            if (idx >= 0 && (unsigned)idx < s_progress->held) {
                item = s_progress->pocket[idx].item;
                if (pe_re_play_item_name(s_game, item, raw, sizeof raw) || !raw[0])
                    snprintf(raw, sizeof raw, "Item %02X", (unsigned)item);
                if (s_progress->pocket[idx].count > 1 && s_progress->pocket[idx].count < 255)
                    snprintf(s_hover_label, sizeof s_hover_label, "%.22s x%u", raw,
                             (unsigned)s_progress->pocket[idx].count);
                else
                    snprintf(s_hover_label, sizeof s_hover_label, "%.26s", raw);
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
            s_hover_made = s_combine_src_slot >= 0 && s_combine_src_slot != row->slot ? made_with(s_combine_src_item, val) : 0;
            s_hover_item = item;
            s_hover_seen = 2;
        }
    }
    if (s_combine_src_slot >= 0) {
        /* While picking a Combine partner, highlight ONLY valid partners and dim everything else. */
        *row->dimmed = row->slot == s_combine_src_slot || !made_with(s_combine_src_item, val);
        return 0;
    }
    if ((idx >= 0 || aidx >= 0) && !pe_in_battle()) *row->dimmed = 0;   /* in a fight PE knows what can be used */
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
        /* The second one of a mix: no actions for it, on_item_actions_ready mixes them at once. */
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
        s_action_has_combine = partner_of(a->slot) >= 0;
        s_action_use = !s_battle_heal[idx];
        pe_text_from_ascii(s_use_label, sizeof s_use_label, "Use");
        if (s_action_has_combine) {
            pe_text_from_ascii(s_combine_label, sizeof s_combine_label, "Combine");
            a->list->y_limit = POCKET_COMBINE_ROW + 1;
            a->list->visible_rows = POCKET_COMBINE_ROW + 1;
            a->list->visible_rows_mirror = POCKET_COMBINE_ROW + 1;
            a->panel->visible_rows += POCKET_ROW_HEIGHT;
        }
        a->panel->update = pocket_menu_step;
        add_check(a, s_item[idx]);
        return 0;
    }
    if (mounted_ammo_index_of_value(g_AyaInventoryItems[a->slot]) >= 0) {
        s_orig_update = a->panel->update;
        s_action_list = a->list;
        s_action_slot = a->slot;
        s_action_has_combine = 0;
        a->panel->update = ammo_menu_step;
        add_check(a, s_ammo_item[mounted_ammo_index_of_value(g_AyaInventoryItems[a->slot])]);
        return 0;
    }
    add_check(a, weapon_in(g_AyaInventoryItems[a->slot]));   /* a gun: PE's own actions, and this */
    return 0;
}

/* PE has built the second one's actions and won't touch them again: they go as Circle would send them off, before they
 * are ever drawn, and the two are mixed (last, so that its sound is the one heard). */
static int on_item_actions_ready(void *ctx, void *user) {
    const PeHookItemActions *a = ctx;
    (void)user;
    if (a && a->list && a->list == s_action_list && s_action_use) a->list->cursor_y = 0;   /* PE stepped over its Reload */
    if (a && a->panel && s_check_item && a->list == s_action_list) {     /* as Quick Send does: all of it on the screen */
        int over = a->panel->visible_rows - 224;
        for (const MenuWidgetNode *n = a->panel; n; n = n->parent) over += n->y;       /* PE's MenuWidget_ScreenPosition */
        if (over > 0) a->panel->y -= over;
    }
    if (!a || !a->panel || a->panel->update != combine_commit_step || !s_orig_update) return 0;
    int (*const pe_update)(MenuWidgetNode *, unsigned int) = s_orig_update;
    a->panel->update = pe_update;
    clear_action_popup();
    pe_update(a->panel, POCKET_CANCEL);
    combine_now();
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
    if (guard->kind == 0 && pe_in_battle()) {                 /* PE's battle menu uses or drops one */
        const int i = mounted_index_of_value(guard->value);
        if (i >= 0 && s_battle_heal[i]) return 0;
    }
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
    keep_restored();
    const ReHost *host = re_host();
    const int menu_up = host && RE_HOST_HAS(host, native_menu_active) && host->native_menu_active();
    if (s_combine_src_slot >= 0 && !menu_up) cancel_combine();
    look_over(menu_up);
    if (menu_up && !pe_in_battle() && s_hover_seen > 0 && s_hover_item) {
        s_hover_seen--;
        if (s_hover_made && s_combine_src_slot >= 0) pe_re_ui_pe1_recipe_preview(s_game, s_combine_src_item, s_hover_item, s_hover_made);
        else pe_re_ui_pe1_item_preview(s_game, s_hover_item, s_hover_label);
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

int pe_re_pocket_all_in_bag(void) {
    if (!s_progress) return 0;
    for (unsigned i = 0; i < s_progress->held && i < PE_RE_POCKET_MAX; i++)
        if (s_progress->pocket[i].item && (!s_mounted[i] || s_item[i] != s_progress->pocket[i].item)) return 0;
    return 1;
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
    pe_re_row_icon_forget();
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
    pe_re_bag_room_set(PE_RE_BAG_ROOM_CASE, 0);     /* the case's places go with it; PE's bag is hers again */
    cancel_combine();
    look_over(0);
    s_check_item = 0;
    s_orig_update = NULL;
    s_action_list = NULL;
    s_action_slot = -1;
    s_action_has_combine = s_action_use = 0;
    s_row_label = NULL;
    s_progress = NULL;
    s_game = NULL;
}

void pe_re_pocket_hooks(void) {
    pe_hook_add(PE_HOOK_TEXT_LOOKUP, on_text_lookup, NULL, PE_PRIORITY_LATE, "pe_re_play");
    pe_hook_add(PE_HOOK_TEXT_LOOKUP, on_row_named, NULL, PE_PRIORITY_LATE + 1, "pe_re_play");
    pe_hook_add(PE_HOOK_ITEM_USE, on_item_use, NULL, PE_PRIORITY_EARLY, "pe_re_play");
    pe_hook_add(PE_HOOK_ITEM_ACTION_ROW, on_item_action_row, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_hook_add(PE_HOOK_INVENTORY_ROW, on_inventory_row, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_hook_add(PE_HOOK_EQUIP_ROW, on_equip_row, NULL, PE_PRIORITY_EARLY, "pe_re_play");
    pe_hook_add(PE_HOOK_ITEM_ACTIONS, on_item_actions, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_hook_add(PE_HOOK_ITEM_ACTIONS_READY, on_item_actions_ready, NULL, PE_PRIORITY_LATE, "pe_re_play");
    pe_hook_add(PE_HOOK_INVENTORY_SORTED, on_inventory_sorted, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_hook_add(PE_HOOK_FRAME, on_frame, NULL, PE_PRIORITY_LATE, "pe_re_play");
    pe_hook_add(PE_HOOK_SAVE_INVENTORY, on_save_inventory, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
    pe_hook_add(PE_HOOK_EQUIPMENT_GUARD, on_equipment_guard, NULL, PE_PRIORITY_NORMAL, "pe_re_play");
}
