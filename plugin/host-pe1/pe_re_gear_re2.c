/* RE2's guns and ammo on Parasite Eve's gear (pe_re_gear.h). RE2 gives each weapon its own ammunition;
 * each kind of PE gun Aya carries takes the RE2 ammo closest to it. PE has no Magnum: its rifles stand
 * in for RE2's Magnum. Rocket launchers keep PE's Rockets pool, Maeda's gun his own bullets. */
#include "pe_re_gear.h"
#include "re_play_api.h"
#include "pe1/item_ids.h"

static const PeAmmoType k_re2_types[] = {
    {"re2.handgun", "Hand Gun Bullets", PE_AMMO_POOL_BULLETS, PE_AMMO_KIND_HANDGUN},
    {"re2.shotgun", "Shotgun Shells", PE_AMMO_POOL_BULLETS, PE_AMMO_KIND_SHOTGUN},
    {"re2.smg", "Machine Gun Bullets", PE_AMMO_POOL_BULLETS, PE_AMMO_KIND_MACHINE_GUN},
    {"re2.magnum", "Magnum Bullets", PE_AMMO_POOL_BULLETS, PE_AMMO_KIND_RIFLE},
    {"re2.grenade", "Grenade Rounds", PE_AMMO_POOL_BULLETS, PE_AMMO_KIND_GRENADE},
    {"re2.rocket", "Rockets", PE_AMMO_POOL_ROCKETS, PE_AMMO_KIND_ROCKET},
    {"re2.bolts", "Bow Gun Bolts", PE_AMMO_POOL_BULLETS, 0},
    {"re2.spark", "Spark Shot Bullets", PE_AMMO_POOL_BULLETS, 0},
    /* Appended (never reorder: the saved split follows this order).
     * Flame and acid rounds load in the launcher (pe_re_weapon_next_round). */
    {"re2.fuel", "Fuel", PE_AMMO_POOL_BULLETS, 0},
    {"re2.flame", "Flame Rounds", PE_AMMO_POOL_BULLETS, 0},
    {"re2.acid", "Acid Rounds", PE_AMMO_POOL_BULLETS, 0},
};
static const PeAmmoScheme k_ammo = {"re2", "Resident Evil 2", sizeof k_re2_types / sizeof *k_re2_types, k_re2_types};

static const ReAmmoPickup k_pickups[] = {
    {0x14, "re2.handgun"}, {0x15, "re2.shotgun"}, {0x16, "re2.magnum"},
    {0x18, "re2.grenade"}, {0x19, "re2.flame"}, {0x1A, "re2.acid"},
    {0x17, "re2.fuel"}, {0x1B, "re2.smg"}, {0x1C, "re2.spark"}, {0x1D, "re2.bolts"},
};

/* Rounds a weapon can load (RE2's launcher): the source ammo item, its ammo type and the native PE
 * weapon effect the loaded rounds add (0 none, 9 Heat Bullets, 12 Acid Bullets). The loaded kind is
 * the owned weapon's saved ammo_item. */
static const ReRound k_re2_launcher_rounds[] = {
    {0x18, "re2.grenade", 0}, {0x19, "re2.flame", 9}, {0x1A, "re2.acid", 12},
};

/* RE2's single-shot power weapons (Shotgun, Magnum, Grenade Launcher) ride PE's single-shot guns,
 * which otherwise lose in single-target DPS to the 3-shot boosted handgun (LEON_HANDGUN 235%).
 * Boost them so Shotgun, Grenade Launcher, and Magnum hit like RE2's heavy weapons; custom parts
 * add 25-30% Attack and RE2's extra magazine rounds (Item_data_tbl: handgun 15->18, Magnum 6->8,
 * shotgun 5->7). */
#define CUSTOM_HANDGUN 294, 3       /* 125% of LEON_HANDGUN */
#define BASE_MAGNUM 280, 0
#define CUSTOM_MAGNUM 360, 2        /* ~129% of BASE_MAGNUM */
#define BASE_SHOTGUN 200, 0
#define CUSTOM_SHOTGUN 250, 2       /* 125% of BASE_SHOTGUN */
#define BASE_GRENADE 240, 0

/* Leon's handgun: PE's M9 fires three weak shots a turn, 7 each on RE2's zombie at level 1. Attack 17 to 40
 * makes them 16, what RE2's own handgun does, so it costs no more bullets a kill than Aya's starting pistol
 * (PeReCombatTuning.starter_attack) and kills sooner. */
#define LEON_HANDGUN 235, 0
/* Claire's hits like Leon's, as in RE2, with her own 13 rounds (the M9 holds 9). PE's P228 did 58 a hit. */
#define CLAIRE_HANDGUN 235, 4

static const ReWeapon k_weapons[] = {
    {0x05, 0x16, ITEM_SAR, NULL, PE_RE_WEAPON_DEFAULT, NULL, 0, BASE_MAGNUM},
    {0x07, 0x15, ITEM_M870, NULL, PE_RE_WEAPON_CLOSE_SHOTGUN, NULL, 0, BASE_SHOTGUN},
    /* Leon's handgun (Handgun Parts fit it) and Claire's, both on PE's M9: they wait in the first
     * item box, Aya's own handgun stays in hand. */
    {0x02, 0x14, ITEM_M9, NULL, PE_RE_WEAPON_DEFAULT, NULL, 0, LEON_HANDGUN},
    {0x03, 0x14, ITEM_M9, NULL, PE_RE_WEAPON_DEFAULT, NULL, 0, CLAIRE_HANDGUN},
    {0x04, 0x14, ITEM_M9, NULL, PE_RE_WEAPON_DEFAULT, NULL, 0, CUSTOM_HANDGUN},
    {0x06, 0x16, ITEM_SAR, NULL, PE_RE_WEAPON_PIERCING, NULL, 0, CUSTOM_MAGNUM},
    {0x08, 0x15, ITEM_M870, NULL, PE_RE_WEAPON_CLOSE_SHOTGUN, NULL, 0, CUSTOM_SHOTGUN},
    {0x09, 0x18, ITEM_M203_5, NULL, PE_RE_WEAPON_GRENADE_SPLASH, k_re2_launcher_rounds,
     sizeof k_re2_launcher_rounds / sizeof *k_re2_launcher_rounds, BASE_GRENADE},
    {0x0C, 0x1D, ITEM_MP5K, "re2.bolts", PE_RE_WEAPON_DEFAULT, NULL, 0},
    {0x0E, 0x1C, ITEM_MP5A5, "re2.spark", PE_RE_WEAPON_SPARK_BEAM, NULL, 0},
    {0x0F, 0x1B, ITEM_MP5K, NULL, PE_RE_WEAPON_DEFAULT, NULL, 0},
    /* its flames meet a zombie up to 4500 of RE2's units off (1080 to the nozzle, 2720 of flight, and the
     * boxes): Range 27, PE's reach being 150 times its root and RE-Play's scale 5.7 */
    {0x10, 0x17, ITEM_MP5A5, "re2.fuel", PE_RE_WEAPON_FLAMES, NULL, 0, .range = 27},
    /* the arrange box's: the Rocket Launcher on PE's, with its Rockets, and the Gatling Gun on PE's
     * strongest machine gun. Neither has rounds to pick up in RE2. */
    {0x11, 0, ITEM_AT4, "re2.rocket", PE_RE_WEAPON_ROCKET, NULL, 0},
    {0x12, 0, ITEM_P90, "re2.smg", PE_RE_WEAPON_DEFAULT, NULL, 0},
};

const PeRePe1Gear pe_re_pe1_gear_re2 = {
    .ammo = &k_ammo,
    .pickups = k_pickups, .npickups = sizeof k_pickups / sizeof *k_pickups,
    .weapons = k_weapons, .nweapons = sizeof k_weapons / sizeof *k_weapons,
};
