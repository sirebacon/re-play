/* Each game's ammo types for Parasite Eve's guns (service "ammo_types", host/ammo_types_api.h), from
 * the game's gear (pe_re_gear.h): while the game is played, each kind of PE gun Aya carries takes the
 * game's ammo closest to it. Registered once the service is up. */
#include "ammo_types_api.h"
#include "pe_mod_api.h"
#include "pe_re_stage.h"
#include "pe_re_gear.h"
#include "pe_re_pocket_pe1.h"
#include "pe_re_tuning.h"
#include "pe_re_rules.h"
#include <stdio.h>
#include <string.h>

#include "pe_game.h"
#include "pe1/inventory.h"
#include "pe1/inventory_queries.h"
#include "pe1/inventory_slots.h"

static const char *pickup_type(const char *game, uint16_t item) {
    const PeRePe1Gear *gear = pe_re_pe1_gear(game);
    for (unsigned i = 0; gear && i < gear->npickups; i++)
        if (gear->pickups[i].item == item) return gear->pickups[i].type;
    return NULL;
}

/* rounds of a game's ammo item into its type, under the carry cap (a pickup's are scaled by the preset
 * first, a drop's are the preset's own) */
static int ammo_give(const char *game, uint16_t item, unsigned count);

int pe_re_ammo_pickup(const char *game, uint16_t item, unsigned count) {
    if (!pickup_type(game, item)) return 0;
    return ammo_give(game, item, pe_re_ammo_found(game, count));
}

int pe_re_ammo_drop(const char *game, uint16_t item, unsigned count) { return ammo_give(game, item, count); }

const char *pe_re_ammo_label(const char *game, uint16_t item) {
    const PeRePe1Gear *gear = pe_re_pe1_gear(game);
    const char *type = pickup_type(game, item);
    for (int i = 0; gear && gear->ammo && type && i < gear->ammo->count; i++)
        if (!strcmp(gear->ammo->types[i].id, type)) return gear->ammo->types[i].label;
    return NULL;
}

/* re_host ammo_carried: a gun in hand or in the bag fires it; with per-type ammo off, any gun in hand
 * fires PE's shared Bullets */
int pe_re_ammo_carried(const char *game, uint16_t item) {
    const char *type = pickup_type(game, item);
    if (!type) return 0;
    const PeAmmoTypesApi *api = pe_service_get(PE_AMMO_TYPES_SERVICE, PE_AMMO_TYPES_SERVICE_VERSION);
    const int carried = api && api->struct_size >= offsetof(PeAmmoTypesApi, carried) + sizeof api->carried &&
                        api->carried ? api->carried(type) : -1;
    if (carried >= 0) return carried;
    const ItemDataRecord *gun = Inv_EquippedWeaponRecord();
    return gun && gun->kind >= 1 && gun->kind <= 7;
}

static int ammo_give(const char *game, uint16_t item, unsigned count) {
    const char *type = pickup_type(game, item);
    if (!type) return 0;
    const PeAmmoTypesApi *api = pe_service_get(PE_AMMO_TYPES_SERVICE, PE_AMMO_TYPES_SERVICE_VERSION);
    const int rounds = api && api->rounds ? api->rounds(type) : -1;
    if (rounds >= 0) {
        /* A brand-new ammo type needs one free bag slot in Aya's bag so it can be mounted there
         * alongside RE2 items without creating invisible reserve ammo. */
        if (rounds == 0 && pe_save_loaded()) {
            const int n = Inv_GetAyaSlotLimit() < 50 ? Inv_GetAyaSlotLimit() : 50;
            int has_free = 0;
            for (int i = 0; i < n; i++) if (!g_AyaInventoryItems[i]) { has_free = 1; break; }
            if (!has_free) return -1;
        }
        /* each type's carry cap (the game's case slot times the preset); over it, the pickup stays whole */
        if (!pe_re_ammo_fits(game, item, rounds, count)) return rounds >= PE_RE_AMMO_CEILING ? -1 : PE_RE_ROUTE_CAPPED;
        return api->add(type, (int)count) == (int)count ? 1 : -1;
    }
    /* Per-type ammo is off (F1 > Ammo, or the mod is off): every gun shares PE's Bullets, as in
     * Parasite Eve. Every game's gun ammo here is Bullets-class (handguns to grenade launchers). */
    if (!pe_save_loaded()) return 0;
    ItemDataRecord *bullets = &g_KeyItemRecords[0];
    if (bullets->ammo >= 999 || count > (unsigned)(999 - bullets->ammo)) return -1;
    bullets->ammo = (u16)(bullets->ammo + count);
    {   /* its bag stack, if there's room for one */
        const int n = Inv_GetAyaSlotLimit();
        int at = -1, free_slot = -1;
        for (int i = 0; i < n && i < 50; ++i) {
            if (g_AyaInventoryItems[i] == 0x200) at = i;
            if (!g_AyaInventoryItems[i] && free_slot < 0) free_slot = i;
        }
        if (at < 0 && free_slot >= 0) g_AyaInventoryItems[free_slot] = 0x200;
    }
    return 1;
}

void pe_re_ammo_register(void) {
    static int registered;
    if (registered) return;
    const PeAmmoTypesApi *api = pe_service_get(PE_AMMO_TYPES_SERVICE, PE_AMMO_TYPES_SERVICE_VERSION);
    if (!api || api->struct_size < offsetof(PeAmmoTypesApi, register_weapon_scheme) + sizeof api->register_weapon_scheme ||
        !api->register_weapon_scheme) return;
    int ok = 1;
    for (unsigned i = 0; pe_re_pe1_gear_at(i); i++) {
        const PeRePe1Gear *gear = pe_re_pe1_gear_at(i);
        if (gear->ammo && api->register_weapon_scheme(gear->ammo, pe_re_weapon_ammo_type)) ok = 0;
    }
    registered = ok;
}

int pe_re_ammo_entries(const char *game, ReRoundEntry *out, int max) {
    if (!game || !out || max <= 0) return 0;
    const PeRePe1Gear *gear = pe_re_pe1_gear(game);
    const PeAmmoTypesApi *api = pe_service_get(PE_AMMO_TYPES_SERVICE, PE_AMMO_TYPES_SERVICE_VERSION);
    if (!gear || !api || !api->rounds) return 0;
    int count = 0;
    for (unsigned k = 0; k < gear->npickups && count < max; k++) {
        const int rounds = api->rounds(gear->pickups[k].type);
        if (rounds <= 0) continue;
        out[count++] = (ReRoundEntry){.item = gear->pickups[k].item, .count = (unsigned)rounds};
    }
    return count;
}

int pe_re_ammo_store(const char *game, uint16_t item, unsigned *out_count, char *say, size_t n) {
    if (out_count) *out_count = 0;
    if (say && n) say[0] = 0;
    const char *type = pickup_type(game, item);
    const PeAmmoTypesApi *api = pe_service_get(PE_AMMO_TYPES_SERVICE, PE_AMMO_TYPES_SERVICE_VERSION);
    if (!type || !api || api->struct_size < offsetof(PeAmmoTypesApi, take) + sizeof api->take ||
        !api->rounds || !api->take) {
        if (say && n) snprintf(say, n, "Ammo storage isn't available right now.");
        return 0;
    }
    const int rounds = api->rounds(type);
    if (rounds <= 0) {
        if (say && n) snprintf(say, n, "You have none of that ammo.");
        return 0;
    }
    const int taken = api->take(type, rounds);
    if (taken <= 0) {
        if (say && n) snprintf(say, n, "Couldn't store that ammo.");
        return 0;
    }
    pe_re_pocket_sync_now();
    if (out_count) *out_count = (unsigned)taken;
    return 1;
}

int pe_re_ammo_withdraw(const char *game, uint16_t item, unsigned count, char *say, size_t n) {
    if (say && n) say[0] = 0;
    const char *type = pickup_type(game, item);
    const PeAmmoTypesApi *api = pe_service_get(PE_AMMO_TYPES_SERVICE, PE_AMMO_TYPES_SERVICE_VERSION);
    if (!type || !count || !api || !api->rounds || !api->add) {
        if (say && n) snprintf(say, n, "Ammo withdrawal isn't available right now.");
        return 0;
    }
    const int rounds = api->rounds(type);
    if (rounds < 0) {                                        /* per-type ammo is off: PE's Bullets take it, as a pickup */
        const int left = pe_save_loaded() ? 999 - g_KeyItemRecords[0].ammo : 0;
        if (left > 0 && count > (unsigned)left) count = (unsigned)left;
        if (left > 0 && ammo_give(game, item, count) == 1) return (int)count;
        if (say && n) snprintf(say, n, "Can't carry any more of that ammo.");
        return 0;
    }
    if (rounds == 0 && pe_re_pocket_free_bag_slots() == 0) {
        if (say && n) snprintf(say, n, "Aya's bag is full.");
        return 0;
    }
    /* As many as fit under the carry cap, one for one: no preset scales them, so the box makes and loses none. */
    const int room = pe_re_ammo_carry_cap(game, item) - rounds;
    const int took = room > 0 ? api->add(type, count < (unsigned)room ? (int)count : room) : 0;
    if (took <= 0) {
        if (say && n) snprintf(say, n, "Can't carry any more of that ammo.");
        return 0;
    }
    pe_re_pocket_sync_now();
    return took;
}
